#!/usr/bin/env python3
"""Generic static ELF & safety verifier for ANY registered Sony BIONZ XR body.

Verifies bodies/<id>/addrs.json directly against the extracted appFw.so and libObj.so:
  1. Exact SHA-256 and file size of appFw.so & libObj.so
  2. Zero-tail cave is 100% 0x00 and >= 256 bytes (fits compact trampoline)
  3. All 4 hook prologues, guard words, and ARM64 branch encodings
  4. All event table records (id, len, NUL-terminated EVENT_* string)
  5. All 17 libObj.so exported GRM/GraphicsEngine symbols + 4 internal GRM prologues
  6. All pure 5-instruction model_data accessors (exact 5 words + ends in RET + target in seg1 BSS)
  7. All live RAM setters' prologue guards + 6-hop BFS audit verifying ZERO reachability to
     Backup_write*, format tools, or reboot/poweroff.

Usage:
  python x2d_menu/tools/verify_body_addrs.py --body a1m2_400
  python x2d_menu/tools/verify_body_addrs.py --all
"""
from __future__ import annotations

import argparse
import hashlib
import struct
import sys
from pathlib import Path

from elftools.elf.elffile import ELFFile

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "bodies"))
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "tools"))
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "platform" / "sony_xr"))
import registry as R  # noqa: E402
import discover_body as D  # noqa: E402
from gen_body_header import CAVE_TM_OFF, CAVE_TOTAL_SIZE, CAVE_TP_OFF, CAVE_TR_OFF  # noqa: E402


def verify_one(body: R.BodySpec, fw_override: str | None = None) -> None:
    a = body.require_addrs()
    appfw_p = body.appfw_path(fw_override)
    libobj_p = body.libobj_path(fw_override)
    if not appfw_p.is_file() or not libobj_p.is_file():
        raise AssertionError(f"{body.id}: extracted firmware missing ({appfw_p} / {libobj_p})")

    appfw = appfw_p.read_bytes()
    libobj = libobj_p.read_bytes()

    # 1. Binary identity
    assert len(appfw) == a["binaries"]["appFw.so"]["size"], f"{body.id}: appFw.so size mismatch"
    assert hashlib.sha256(appfw).hexdigest() == a["binaries"]["appFw.so"]["sha256"], f"{body.id}: appFw.so SHA-256 mismatch"
    assert len(libobj) == a["binaries"]["libObj.so"]["size"], f"{body.id}: libObj.so size mismatch"
    assert hashlib.sha256(libobj).hexdigest() == a["binaries"]["libObj.so"]["sha256"], f"{body.id}: libObj.so SHA-256 mismatch"

    # 2. Zero-tail cave
    cave_start = body.cave_start()
    cave_end = body.cave_end()
    cave_bytes = cave_end - cave_start
    assert cave_bytes >= CAVE_TOTAL_SIZE, f"{body.id}: cave too small ({cave_bytes} < {CAVE_TOTAL_SIZE})"
    assert not any(appfw[cave_start:cave_end]), f"{body.id}: cave {cave_start:#x}..{cave_end:#x} is not all zeros!"

    # 3. Hooks & branch encodings
    for name, off in (
        ("process_input_event", 0),
        ("touch_press", CAVE_TP_OFF),
        ("touch_move", CAVE_TM_OFF),
        ("touch_release", CAVE_TR_OFF),
    ):
        hk = a["hooks"][name]
        va = R.parse_int(hk["va"])
        want = tuple(R.parse_int(x) for x in hk["guard_words"])
        got = struct.unpack_from(f"<{len(want)}I", appfw, va)
        assert got == want, f"{body.id} hook {name}@{va:#x}: got {[hex(x) for x in got]} want {[hex(x) for x in want]}"
        # Verify branch encoding succeeds (within +/-128 MiB)
        b_insn = R.encode_arm64_b(va, cave_start + off)
        assert (b_insn & 0xFC000000) == 0x14000000

    # Reference getter guard
    anc = a["anchors"]
    if anc.get("get_iso_sensitivity"):
        gi = anc["get_iso_sensitivity"]
        va = R.parse_int(gi["va"])
        want = tuple(R.parse_int(x) for x in gi["guard_words"])
        got = struct.unpack_from(f"<{len(want)}I", appfw, va)
        assert got == want, f"{body.id} get_iso_sensitivity@{va:#x} guard mismatch"

    # Optional OSD sender guards
    for k in ("osd_sender_get_inst", "osd_sender_hide_cp"):
        if anc.get(k):
            va = R.parse_int(anc[k]["va"])
            want = tuple(R.parse_int(x) for x in anc[k]["guard_words"])
            got = struct.unpack_from(f"<{len(want)}I", appfw, va)
            assert got == want, f"{body.id} {k}@{va:#x} guard mismatch"

    # 4. Event table records
    seg1_delta = body.seg1_delta()
    ev_checked = 0
    for key, rec in a["events"].items():
        if "table_va" in rec and "sym" in rec:
            tva = R.parse_int(rec["table_va"])
            eid = R.parse_int(rec["id"])
            sym = rec["sym"]
            i, n, s = struct.unpack_from("<IIQ", appfw, tva - seg1_delta)
            assert i == eid and n == len(sym) + 1 and appfw[s:s + n] == sym.encode() + b"\0", (
                f"{body.id} event {key} ({sym})@{tva:#x} mismatch"
            )
            ev_checked += 1
    assert ev_checked >= 20, f"{body.id}: too few verified event table records ({ev_checked})"

    # 5. libObj.so dynsyms & internal GRM prologues
    with open(libobj_p, "rb") as f:
        e = ELFFile(f)
        dynsym = {
            s.name: s["st_value"]
            for s in e.get_section_by_name(".dynsym").iter_symbols()
            if s["st_shndx"] != "SHN_UNDEF"
        }
    for sym, va_s in a["libobj"]["dynsyms"].items():
        assert dynsym.get(sym) == R.parse_int(va_s), f"{body.id} libObj {sym} mismatch"
    for name, rec in a["libobj"]["internal"].items():
        va = R.parse_int(rec["va"])
        want = tuple(R.parse_int(x) for x in rec["guard_words"])
        got = struct.unpack_from(f"<{len(want)}I", libobj, va)
        assert got == want, f"{body.id} libObj.{name}@{va:#x} guard mismatch"

    # 6. Pure 5-instruction model_data accessors + 7. Setters + 6-hop Backup_write safety audit
    idx = D.AppFwIndex(appfw_p)
    for name, rec in a["accessors"].items():
        va = R.parse_int(rec["va"])
        want = tuple(R.parse_int(x) for x in rec["insns"])
        got = struct.unpack_from("<5I", appfw, va)
        assert got == want and got[4] == D.ARM64_RET, f"{body.id} accessor {name}@{va:#x} mismatch"
        ok, _ = idx.is_pure_5insn_accessor(va)
        assert ok, f"{body.id} accessor {name}@{va:#x} failed pure address-arithmetic check"

    for name, rec in a["setters"].items():
        va = R.parse_int(rec["va"])
        want = tuple(R.parse_int(x) for x in rec["guard_words"])
        got = struct.unpack_from(f"<{len(want)}I", appfw, va)
        assert got == want, f"{body.id} setter {name}@{va:#x} guard mismatch"
        bad = idx.audit_zero_forbidden(va, max_hops=6)
        assert not bad, f"{body.id} SAFETY FAILURE: setter {name}@{va:#x} reaches forbidden PLT: {bad}"

    print(
        f"PASS [{body.id}]: verified appFw.so ({a['binaries']['appFw.so']['sha256'][:12]}...), "
        f"libObj.so ({a['binaries']['libObj.so']['sha256'][:12]}...), "
        f"{ev_checked} events, {len(a['libobj']['dynsyms'])} libObj syms, "
        f"{len(a['accessors'])} pure accessors, {len(a['setters'])} 0-Backup_write setters, "
        f"4 hooks, and {cave_bytes}-byte zero cave."
    )


def main() -> int:
    ap = argparse.ArgumentParser(description="Verify body addrs.json against extracted Sony firmware.")
    ap.add_argument("--body", default=None, help="Body ID to verify (default: a1m2_400)")
    ap.add_argument("--all", action="store_true", help="Verify all bodies with addrs.json")
    ap.add_argument("--fw-dir", default=None, help="Override extracted firmware lib directory")
    args = ap.parse_args()

    if args.all:
        bodies = R.list_bodies(ready_only=True)
        assert bodies, "No ready bodies found"
        for b in bodies:
            verify_one(b)
    else:
        b = R.load_body(args.body or R.DEFAULT_BODY_ID)
        verify_one(b, args.fw_dir)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
