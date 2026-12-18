#!/usr/bin/env python3
"""Multi-body registry for x2d_menu (supports N Sony BIONZ XR bodies).

Each supported camera body + firmware lives in:
  x2d_menu/bodies/<body_id>/
    body.json     — model metadata, capability flags, readiness status, USB route
    addrs.json    — verified appFw.so & libObj.so addresses, guards, events, accessors, setters
    build/        — generated headers, pinned AArch64 binaries, hui_pins.json
    fixtures/     — optional captured live hardware recon fixtures
"""
from __future__ import annotations

import hashlib
import json
import os
from dataclasses import dataclass
from pathlib import Path
from typing import Any

BODIES_DIR = Path(__file__).resolve().parent
X2D_DIR = BODIES_DIR.parent
REPO_ROOT = X2D_DIR.parent
DEFAULT_FW_ROOT = Path(os.environ.get("HUI_FW_ROOT", "/Users/stef/src/ArcaneLantern/a1ii-work/extracted"))
DEFAULT_BODY_ID = "a1m2_400"

VALID_STATUSES = ("scaffolded", "emulated", "recon_verified", "hardware_verified")

FORBIDDEN_TOKENS = (
    b"ld.so.preload",
    b"Backup_write",
    b"mkdosfs",
    b"uc_mkfs",
    b"pformat",
    b"/dev/nflash",
    b"/dev/mmcb",
    b"reboot",
    b"poweroff",
    b"insmod",
    b"rmmod",
)


def parse_int(v: Any) -> int:
    if isinstance(v, int):
        return v
    if isinstance(v, str):
        return int(v, 0)
    raise TypeError(f"Expected int or hex string, got {v!r}")


def hex_u32(v: int) -> str:
    return f"0x{v & 0xFFFFFFFF:08X}"


def hex_va(v: int) -> str:
    return f"0x{v:08X}"


def encode_arm64_b(src_va: int, dst_va: int) -> int:
    """Encode an unconditional ARM64 relative branch `b dst_va` placed at `src_va`."""
    delta = dst_va - src_va
    if delta % 4 != 0:
        raise ValueError(f"Unaligned branch delta: {src_va:#x} -> {dst_va:#x}")
    imm26 = delta >> 2
    if not (-(1 << 25) <= imm26 < (1 << 25)):
        raise ValueError(f"Branch out of +/-128 MiB range: {src_va:#x} -> {dst_va:#x}")
    return 0x14000000 | (imm26 & 0x03FFFFFF)


@dataclass(frozen=True)
class BodySpec:
    id: str
    root: Path
    meta: dict[str, Any]
    addrs: dict[str, Any] | None

    @property
    def tag(self) -> str:
        return str(self.meta["tag"])

    @property
    def model(self) -> str:
        return str(self.meta["model"])

    @property
    def name(self) -> str:
        return str(self.meta["name"])

    @property
    def firmware(self) -> str:
        return str(self.meta["firmware"])

    @property
    def status(self) -> str:
        return str(self.meta["status"])

    @property
    def caps(self) -> dict[str, Any]:
        return dict(self.meta["capabilities"])

    @property
    def build_dir(self) -> Path:
        return self.root / "build"

    @property
    def pins_path(self) -> Path:
        return self.build_dir / "hui_pins.json"

    @property
    def has_addrs(self) -> bool:
        return self.addrs is not None and bool(self.addrs.get("hooks"))

    def resolve_fw_lib_dir(self, override: str | Path | None = None) -> Path:
        if override:
            p = Path(override)
            return p.parent if p.is_file() else p
        env_key = self.meta.get("firmware_env")
        if env_key and os.environ.get(env_key):
            p = Path(os.environ[env_key])
            return p.parent if p.is_file() or p.name.endswith(".so") else p
        sub = "firmware.tar_unpacked/0700_part_image/dev/nflasha15_unpacked/lib"
        cand = DEFAULT_FW_ROOT / self.id / sub
        if cand.is_dir():
            return cand
        default_dir = self.meta.get("default_fw_dir")
        if default_dir:
            return Path(default_dir) / sub
        return cand

    def appfw_path(self, override: str | Path | None = None) -> Path:
        return self.resolve_fw_lib_dir(override) / "appFw.so"

    def libobj_path(self, override: str | Path | None = None) -> Path:
        return self.resolve_fw_lib_dir(override) / "libObj.so"

    def require_addrs(self) -> dict[str, Any]:
        if not self.has_addrs or self.addrs is None:
            raise SystemExit(
                f"Body '{self.id}' has status '{self.status}' and no verified addrs.json yet. "
                f"Run: x2d_menu/tools/discover_body.py --body {self.id}"
            )
        return self.addrs

    def load_pins(self, verify_files: bool = True) -> dict[str, Any]:
        if not self.pins_path.is_file():
            raise SystemExit(
                f"Missing {self.pins_path}. Run: x2d_menu/platform/sony_xr/build_body.sh {self.id}"
            )
        pins = json.loads(self.pins_path.read_text(encoding="utf8"))
        if verify_files:
            recs = [pins["overlay"], pins["install"], pins["putback"]] + list(pins["stages"])
            for k in ("recon", "osd", "state_recon"):
                if k in pins and pins[k]:
                    recs.append(pins[k])
            for rec in recs:
                p = self.build_dir / rec["file"]
                if not p.is_file():
                    raise SystemExit(f"Missing built artifact: {p}")
                b = p.read_bytes()
                sha = hashlib.sha256(b).hexdigest()
                if sha != rec["sha256"] or len(b) != rec["size"]:
                    raise SystemExit(
                        f"Pin mismatch for {p}: got {len(b)} B sha256={sha[:16]}..., "
                        f"pinned {rec['size']} B sha256={rec['sha256'][:16]}..."
                    )
                for bad in FORBIDDEN_TOKENS:
                    if bad in b:
                        raise SystemExit(f"SAFETY REFUSAL: forbidden token {bad!r} in {p.name}")
        return pins

    def recon_fixture_path(self) -> Path | None:
        rel = self.meta.get("recon_fixture")
        if not rel:
            return None
        p = self.root / rel
        if p.is_file():
            return p
        p2 = X2D_DIR / rel
        return p2 if p2.is_file() else p

    def hook_info(self, name: str) -> dict[str, Any]:
        return self.require_addrs()["hooks"][name]

    def cave_start(self) -> int:
        return parse_int(self.require_addrs()["appfw_segments"]["cave_start"])

    def cave_end(self) -> int:
        return parse_int(self.require_addrs()["appfw_segments"]["cave_end"])

    def seg1_delta(self) -> int:
        return parse_int(self.require_addrs()["appfw_segments"]["seg1_delta"])

    def dlsym_plt(self) -> int:
        return parse_int(self.require_addrs()["anchors"]["dlsym_plt"])


def list_body_ids() -> list[str]:
    out = []
    for p in sorted(BODIES_DIR.iterdir()):
        if p.is_dir() and (p / "body.json").is_file():
            out.append(p.name)
    return out


def load_body(body_id: str = DEFAULT_BODY_ID) -> BodySpec:
    root = BODIES_DIR / body_id
    meta_p = root / "body.json"
    if not meta_p.is_file():
        avail = ", ".join(list_body_ids())
        raise SystemExit(f"Unknown body '{body_id}'. Available bodies: {avail}")
    meta = json.loads(meta_p.read_text(encoding="utf8"))
    assert meta["id"] == body_id, f"{meta_p}: id mismatch ({meta['id']} != {body_id})"
    assert meta["status"] in VALID_STATUSES, f"{meta_p}: invalid status {meta['status']!r}"
    addrs_p = root / "addrs.json"
    addrs = json.loads(addrs_p.read_text(encoding="utf8")) if addrs_p.is_file() else None
    return BodySpec(id=body_id, root=root, meta=meta, addrs=addrs)


def list_bodies(ready_only: bool = False) -> list[BodySpec]:
    bodies = [load_body(bid) for bid in list_body_ids()]
    if ready_only:
        bodies = [b for b in bodies if b.has_addrs]
    return bodies


if __name__ == "__main__":
    print(f"{'BODY ID':12s} {'MODEL':11s} {'FW':5s} {'STATUS':18s} {'APPFW PRESENT':14s} NAME")
    for b in list_bodies():
        present = "yes" if b.appfw_path().is_file() else "no"
        print(f"{b.id:12s} {b.model:11s} {b.firmware:5s} {b.status:18s} {present:14s} {b.name}")
