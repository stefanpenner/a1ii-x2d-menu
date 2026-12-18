#!/usr/bin/env python3
"""Multi-Body Sony BIONZ XR — Strictly READ-ONLY HUI Recon Runner & Unicorn Emulator.

Usage:
  python x2d_menu/tools/hui_recon_run.py --selftest [--body <id> | --all]
  python x2d_menu/tools/hui_recon_run.py --dry-run  [--body <id> | --all]
  python x2d_menu/tools/hui_recon_run.py --go --body <id> --firmware-shown 4.00

SAFETY (AGENTS.md):
  - RAM-only USB service mode ONLY. Never writes flash, /etc/ld.so.preload, /setting/, or Backup.bin.
  - Probe only creates /tmp_wbshd/readcheck_result.txt (O_CREAT|O_EXCL) and reads live state.
"""
import argparse
import hashlib
import io
import os
import platform
import struct
import sys
import time
from pathlib import Path

from elftools.elf.elffile import ELFFile
import unicorn as U
import unicorn.arm64_const as A

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "bodies"))
import registry as REG  # noqa: E402

FORBIDDEN_STRINGS = (
    b"ld.so.preload", b"Backup_write", b"mkdosfs", b"uc_mkfs", b"pformat",
    b"/dev/nflash", b"/dev/mmcb", b"reboot", b"poweroff", b"insmod", b"rmmod",
)

# Pinned default (a1m2_400) — updated dynamically via select_body(body_id) for any registered body.
ACTIVE_BODY = REG.load_body(REG.DEFAULT_BODY_ID)
PROBE_SO = REPO_ROOT / "x2d_menu" / "probe" / "libJit_a1m2_hui_recon.so"
FW_APPFW = ACTIVE_BODY.appfw_path()
APPFW_SHA256 = ACTIVE_BODY.require_addrs()["binaries"]["appFw.so"]["sha256"]
RECON_PIN = "2ff3ae775a3c17eb6921933dd707d195c63e5bfa3eb2796a0f1734c7a4f39ded"   # hui_recon v2 (a1m2_400)
RECON_LEVEL = 1301              # outside every level the CT6 runner knows: none of its level-specific code runs
FIRMWARE, MODEL = ACTIVE_BODY.firmware, ACTIVE_BODY.model
BODY_TAG = ACTIVE_BODY.tag
HOOK_VA = REG.parse_int(ACTIVE_BODY.hook_info("process_input_event")["va"])
ISO_VA = REG.parse_int(ACTIVE_BODY.require_addrs()["anchors"]["get_iso_sensitivity"]["va"])
DLSYM_VA = ACTIVE_BODY.dlsym_plt()
SYSMODE_VA = REG.parse_int(ACTIVE_BODY.require_addrs()["accessors"]["SYSTEM_MODE"]["va"])
CAVE_VA = ACTIVE_BODY.cave_start()
MAP_END = (ACTIVE_BODY.cave_end() + 0xFFF) & ~0xFFF

BODY_ALIASES = {
    "a1ii": "a1m2_400", "a1m2": "a1m2_400", "ilce-1m2": "a1m2_400",
    "a1": "a1_400", "ilce-1": "a1_400",
    "a7rv": "a7r5_400", "a7r5": "a7r5_400", "ilce-7rm5": "a7r5_400",
}


def resolve_body_id(query: str) -> str:
    q = query.strip().lower()
    return BODY_ALIASES.get(q, query.strip())


def select_body(body_id: str) -> REG.BodySpec:
    global ACTIVE_BODY, PROBE_SO, FW_APPFW, APPFW_SHA256, RECON_PIN, FIRMWARE, MODEL, BODY_TAG
    global HOOK_VA, ISO_VA, DLSYM_VA, SYSMODE_VA, CAVE_VA, MAP_END
    bid = resolve_body_id(body_id)
    body = REG.load_body(bid)
    addrs = body.require_addrs()
    pins = body.load_pins(verify_files=False)
    ACTIVE_BODY = body
    if bid == REG.DEFAULT_BODY_ID:
        PROBE_SO = REPO_ROOT / "x2d_menu" / "probe" / "libJit_a1m2_hui_recon.so"
    else:
        PROBE_SO = body.build_dir / pins["recon"]["file"]
    RECON_PIN = pins["recon"]["sha256"]
    FW_APPFW = body.appfw_path()
    APPFW_SHA256 = addrs["binaries"]["appFw.so"]["sha256"]
    FIRMWARE = body.firmware
    MODEL = body.model
    BODY_TAG = body.tag
    HOOK_VA = REG.parse_int(addrs["hooks"]["process_input_event"]["va"])
    iso = addrs["anchors"].get("get_iso_sensitivity")
    ISO_VA = REG.parse_int(iso["va"]) if isinstance(iso, dict) and iso.get("va") else None
    DLSYM_VA = body.dlsym_plt()
    SYSMODE_VA = REG.parse_int(addrs["accessors"]["SYSTEM_MODE"]["va"])
    CAVE_VA = body.cave_start()
    MAP_END = (body.cave_end() + 0xFFF) & ~0xFFF
    return body


def audit_probe_elf(so_bytes: bytes) -> dict:
    assert len(so_bytes) < 51200, f"Probe exceeds 50 KB limit: {len(so_bytes)} bytes"
    for bad in FORBIDDEN_STRINGS:
        assert bad not in so_bytes, f"Forbidden string {bad!r} found in recon binary!"
    e = ELFFile(io.BytesIO(so_bytes))
    dynsym = e.get_section_by_name(".dynsym")
    undefs = []
    if dynsym:
        undefs = [s.name for s in dynsym.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
    assert not undefs, f"Recon binary must have zero external imports, found: {undefs}"
    init_arr = e.get_section_by_name(".init_array")
    assert init_arr is not None and init_arr["sh_size"] >= 8, "Missing .init_array constructor"
    return {
        "size": len(so_bytes),
        "sha256": hashlib.sha256(so_bytes).hexdigest(),
        "undefs": undefs,
        "init_array_entries": init_arr["sh_size"] // 8,
    }


def load_elf_into_unicorn(mu: U.Uc, so_bytes: bytes, base: int) -> int:
    e = ELFFile(io.BytesIO(so_bytes))
    max_end = 0
    for seg in e.iter_segments():
        if seg["p_type"] == "PT_LOAD":
            end = (seg["p_vaddr"] + seg["p_memsz"] + 0xFFF) & ~0xFFF
            if end > max_end:
                max_end = end
    mu.mem_map(base, max_end)
    for seg in e.iter_segments():
        if seg["p_type"] == "PT_LOAD":
            mu.mem_write(base + seg["p_vaddr"], seg.data())
    rela = e.get_section_by_name(".rela.dyn")
    if rela:
        for r in rela.iter_relocations():
            if r["r_info_type"] == 1027:  # R_AARCH64_RELATIVE
                mu.mem_write(base + r["r_offset"], struct.pack("<Q", base + r["r_addend"]))
    init_arr = e.get_section_by_name(".init_array")
    ctor_ptr = struct.unpack("<Q", bytes(mu.mem_read(base + init_arr["sh_addr"], 8)))[0]
    return ctor_ptr


def run_probe_in_unicorn(so_bytes: bytes, tamper_guard: bool = False, preexist_result: bool = False,
                         rect_inline: bool = False, wide_stores: bool = False):
    mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
    SO_BASE = 0x40000000
    APP_BASE = 0x50000000
    STUB_BASE = 0x60000000
    STACK_TOP = 0x70080000
    SENTINEL_LR = 0x7FFFF000

    ctor = load_elf_into_unicorn(mu, so_bytes, SO_BASE)
    mu.mem_map(0x70000000, 0x100000)
    mu.mem_map(SENTINEL_LR, 0x1000)
    mu.mem_map(STUB_BASE, 0x10000)

    addrs = ACTIVE_BODY.require_addrs()
    anchors = addrs["anchors"]
    appfw_bytes = FW_APPFW.read_bytes() if FW_APPFW.exists() else None

    page_vas = [DLSYM_VA, HOOK_VA, SYSMODE_VA, CAVE_VA]
    for k in ("get_wb_temp", "get_file_format", "get_shoot_mode_switch"):
        if anchors.get(k):
            page_vas.append(REG.parse_int(anchors[k]))
    if ISO_VA is not None:
        page_vas.append(ISO_VA)

    for pg in sorted({va & ~0xFFF for va in page_vas}):
        mu.mem_map(APP_BASE + pg, 0x1000)
        if appfw_bytes:
            mu.mem_write(APP_BASE + pg, appfw_bytes[pg:pg + 0x1000])
        else:
            if pg == (HOOK_VA & ~0xFFF):
                gw = [REG.parse_int(w) for w in addrs["hooks"]["process_input_event"]["guard_words"]]
                mu.mem_write(APP_BASE + HOOK_VA, struct.pack("<4I", *gw[:4]))
            elif ISO_VA is not None and pg == (ISO_VA & ~0xFFF):
                gw = [REG.parse_int(w) for w in anchors["get_iso_sensitivity"]["guard_words"]]
                mu.mem_write(APP_BASE + ISO_VA, struct.pack("<4I", *gw[:4]))

    if tamper_guard:
        mu.mem_write(APP_BASE + HOOK_VA, struct.pack("<I", 0xDEADBEEF))

    DATA_VA = STUB_BASE + 0x8000
    BMP_VA = DATA_VA + 0x100
    mu.mem_write(DATA_VA + 0x00, struct.pack("<I", HW["system_mode"]))
    mu.mem_write(BMP_VA + HW["rect_offset"], struct.pack("<4h", 0, 0, HW["w"], HW["h"]))

    map_end = MAP_END
    maps_text = (
        f"{APP_BASE:x}-{APP_BASE + map_end:x} r-xp 00000000 08:01 100 /usr/lib/appFw.so\n"
        f"58000000-582c0000 r-xp 00000000 08:01 101 /usr/lib/libObj.so\n"
        f"59000000-59020000 r-xp 00000000 08:01 102 /usr/lib/libgpe.so\n"
        f"5a000000-5a060000 r-xp 00000000 08:01 103 /usr/lib/libsencore.so\n"
    ).encode()

    def make_dirents(names):
        out = bytearray()
        for idx, nm in enumerate(names, 1):
            nb = nm.encode() + b"\0"
            reclen = (19 + len(nb) + 7) & ~7
            rec = struct.pack("<QqHB", idx, idx * 32, reclen, 2) + nb
            out += rec.ljust(reclen, b"\0")
        return bytes(out)

    dev_dirents = make_dirents([".", "..", "fb0", "gpe0", "input", "null", "mem"])

    dlsym_stubs = {
        "GRM_screenGetOnBitmap": STUB_BASE + 0x100,
        "GRM_bitmapGetFormat": STUB_BASE + 0x110,
        "GRM_bitmapGetSize": STUB_BASE + 0x120,
        "GRM_bitmapGetRowPixelCount": STUB_BASE + 0x130,
        "GRM_bitmapGetRectangle": STUB_BASE + 0x140,
        "GRM_bitmapGetPhysicalAddress": STUB_BASE + 0x150,
        "GRM_bitmapWriteLockBits": STUB_BASE + 0x160,
        "GRM_bitmapWriteUnlockBits": STUB_BASE + 0x170,
        "GRM_fbrmLockSwap": STUB_BASE + 0x180,
        "GRM_fbrmUnlockSwap": STUB_BASE + 0x190,
        "_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv": STUB_BASE + 0x1A0,
        "_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv": STUB_BASE + 0x1B0,
        "_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv": STUB_BASE + 0x1C0,
        "_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv": STUB_BASE + 0x1D0,
    }
    for off in range(0, 0x400, 4):
        mu.mem_write(STUB_BASE + off, struct.pack("<I", 0xD65F03C0))

    written_files = {}
    calls = []
    open_fds = {}
    next_fd = [10]

    def read_cstr(addr):
        buf = bytes(mu.mem_read(addr, 128))
        return buf[:buf.index(0)].decode("utf8", "replace")

    def ret(val=None):
        if val is not None:
            mu.reg_write(A.UC_ARM64_REG_X0, val & 0xFFFFFFFFFFFFFFFF)
        mu.reg_write(A.UC_ARM64_REG_PC, mu.reg_read(A.UC_ARM64_REG_X30))

    def on_svc(mu_, intno, _):
        nr = mu_.reg_read(A.UC_ARM64_REG_X8)
        x0 = mu_.reg_read(A.UC_ARM64_REG_X0)
        x1 = mu_.reg_read(A.UC_ARM64_REG_X1)
        x2 = mu_.reg_read(A.UC_ARM64_REG_X2)
        if nr == 56:  # openat
            path = read_cstr(x1)
            flags = x2
            calls.append(("openat", path, flags))
            if path == "/tmp_wbshd/readcheck_result.txt":
                if preexist_result:
                    mu_.reg_write(A.UC_ARM64_REG_X0, (-17) & 0xFFFFFFFFFFFFFFFF)
                    return
                fd = next_fd[0]; next_fd[0] += 1
                open_fds[fd] = ("write", path, bytearray())
                mu_.reg_write(A.UC_ARM64_REG_X0, fd)
            elif path == "/proc/self/maps":
                assert flags == 0, "maps must be opened O_RDONLY"
                fd = next_fd[0]; next_fd[0] += 1
                open_fds[fd] = ("read", maps_text, 0)
                mu_.reg_write(A.UC_ARM64_REG_X0, fd)
            elif path == "/dev":
                assert (flags & 3) == 0, "/dev must be opened O_RDONLY"
                fd = next_fd[0]; next_fd[0] += 1
                open_fds[fd] = ("dir", dev_dirents, 0)
                mu_.reg_write(A.UC_ARM64_REG_X0, fd)
            else:
                raise AssertionError(f"Unexpected openat({path!r}, flags={flags:#x})")
        elif nr == 63:  # read
            kind, data, pos = open_fds[x0]
            chunk = data[pos:pos + x2]
            mu_.mem_write(x1, chunk)
            open_fds[x0] = (kind, data, pos + len(chunk))
            mu_.reg_write(A.UC_ARM64_REG_X0, len(chunk))
        elif nr == 61:  # getdents64
            kind, data, pos = open_fds[x0]
            if pos >= len(data):
                mu_.reg_write(A.UC_ARM64_REG_X0, 0)
            else:
                chunk = data[pos:pos + x2]
                mu_.mem_write(x1, chunk)
                open_fds[x0] = (kind, data, pos + len(chunk))
                mu_.reg_write(A.UC_ARM64_REG_X0, len(chunk))
        elif nr == 64:  # write
            kind, path, buf = open_fds[x0]
            assert kind == "write" and path == "/tmp_wbshd/readcheck_result.txt"
            buf.extend(bytes(mu_.mem_read(x1, x2)))
            mu_.reg_write(A.UC_ARM64_REG_X0, x2)
        elif nr == 57:  # close
            entry = open_fds.pop(x0, None)
            if entry and entry[0] == "write":
                written_files[entry[1]] = bytes(entry[2])
            mu_.reg_write(A.UC_ARM64_REG_X0, 0)
        else:
            raise AssertionError(f"Forbidden syscall {nr} in strictly read-only recon probe!")

    def on_code(mu_, addr, size, _):
        if addr == APP_BASE + DLSYM_VA:  # dlsym
            sym = read_cstr(mu_.reg_read(A.UC_ARM64_REG_X1))
            calls.append(("dlsym", sym))
            ret(dlsym_stubs.get(sym, 0))
        elif addr == APP_BASE + SYSMODE_VA:  # system_mode_acc
            calls.append(("system_mode_acc",))
            ret(DATA_VA + 0x00)
        elif APP_BASE <= addr < APP_BASE + map_end:
            # Allowlist: the probe may enter appFw.so ONLY at dlsym's PLT and system_mode_acc (both handled above).
            calls.append(("FORBIDDEN_GETTER", hex(addr - APP_BASE)))
            raise AssertionError(f"probe executed appFw.so code outside the allowlist at {addr - APP_BASE:#x}")
        elif addr == STUB_BASE + 0x100:  # GRM_screenGetOnBitmap
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X0), struct.pack("<Q", BMP_VA))
            ret(0)
        elif addr == STUB_BASE + 0x110:  # GRM_bitmapGetFormat
            assert mu_.reg_read(A.UC_ARM64_REG_X0) == BMP_VA, "GRM call without the on-screen bitmap in x0"
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", HW["fmt"] | (0xA5A5A5A5 << 32)) if wide_stores else struct.pack("<i", HW["fmt"]))
            ret(0)
        elif addr == STUB_BASE + 0x120:  # GRM_bitmapGetSize
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", HW["bytes"]))
            ret(0)
        elif addr == STUB_BASE + 0x130:  # GRM_bitmapGetRowPixelCount
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), struct.pack("<h", HW["w"]))
            ret(0)
        elif addr == STUB_BASE + 0x140:  # GRM_bitmapGetRectangle
            out = struct.pack("<4h", 0, 0, 640, 480) if rect_inline else struct.pack("<Q", BMP_VA + HW["rect_offset"])
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), out + (b"\xa5" * 8 if wide_stores else b""))
            ret(0)
        elif addr == STUB_BASE + 0x150:  # GRM_bitmapGetPhysicalAddress
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", 0x488000000))
            ret(0)
        elif addr == STUB_BASE + 0x1A0:  # GraphicsEngine::sys_getInstance
            ret(DATA_VA + 0x200)
        elif addr == STUB_BASE + 0x1B0:  # getFramebufferWidth
            ret(HW["w"])
        elif addr == STUB_BASE + 0x1C0:  # getFramebufferHeight
            ret(HW["h"])

    mu.hook_add(U.UC_HOOK_INTR, on_svc)
    mu.hook_add(U.UC_HOOK_CODE, on_code)
    mu.reg_write(A.UC_ARM64_REG_SP, STACK_TOP)
    mu.reg_write(A.UC_ARM64_REG_X30, SENTINEL_LR)
    mu.emu_start(ctor, SENTINEL_LR, count=200000)
    assert mu.reg_read(A.UC_ARM64_REG_PC) == SENTINEL_LR, "Constructor did not return cleanly"
    assert not open_fds, f"Leaked open fds: {open_fds}"
    return written_files, calls


RESULT = "/tmp_wbshd/readcheck_result.txt"
# What the physical ILCE-1M2 4.00 reported to hui_recon v2 on 2026-12-09 (x2d_menu/tests/fixtures/a1m2_400_hui_recon_v2_20261209.txt).
HW = {"w": 640, "h": 480, "fmt": 1, "bytes": 614400, "system_mode": 4, "rect_offset": 0xD4}
FORBIDDEN_GETTERS = ("FORBIDDEN_GETTER",)


def probe_unit_tests(so: bytes) -> list:
    """The probe on its own, in Unicorn on the real appFw.so pages. Returns PASS lines; raises on failure."""
    done = []
    info = audit_probe_elf(so)
    done.append(f"[audit] {ACTIVE_BODY.id} size={info['size']} bytes sha256={info['sha256'][:16]}... undefs=0, no forbidden strings")

    files, calls = run_probe_in_unicorn(so)
    assert list(files.keys()) == [RESULT]
    txt = files[RESULT].decode()
    assert txt.startswith(f"hui_recon 2 {BODY_TAG} READ-ONLY\n"), txt[:60]
    assert "== verdict: READY" in txt and "== done" in txt, txt
    assert "gfx_fb_dims = 640x480" in txt
    assert "bmp_format rc=0 fmt=1 " in txt and "bmp_size rc=0 bytes=614400" in txt
    assert "bmp_row_pixels rc=0 px=640" in txt
    assert "system_mode ptr=" in txt and " val=4 " in txt
    assert "/dev/fb0" in txt and "/dev/gpe0" in txt
    assert not any(c[0] in FORBIDDEN_GETTERS for c in calls), calls
    assert "get_iso_sensitivity()" not in txt and "get_file_format" not in txt
    done.append(f"[emu-1] stock {BODY_TAG} -> VERDICT READY, OSD dims/format/stride read, system_mode read, ZERO setting getters called")

    files, calls = run_probe_in_unicorn(so, rect_inline=True, wide_stores=True)
    txt = files[RESULT].decode()
    assert "== verdict: READY" in txt and "bmp_rect rc=0 raw0=0x1e0028000000000 raw1=0xa5a5a5a5a5a5a5a5" in txt, txt
    assert "fmt=1 raw=0xa5a5a5a500000001" in txt, txt
    done.append("[emu-2] rectangle stored inline + 16-byte-wide stores -> no dereference, no stack damage, READY")

    files, calls = run_probe_in_unicorn(so, tamper_guard=True)
    txt = files[RESULT].decode()
    assert "== verdict: NOT READY" in txt
    assert not any(c[0] in ("dlsym", "system_mode_acc") + FORBIDDEN_GETTERS for c in calls), calls
    done.append("[emu-3] guard mismatch -> VERDICT NOT READY, zero appFw/dlsym calls")

    files, calls = run_probe_in_unicorn(so, preexist_result=True)
    assert not files
    assert len(calls) == 1 and calls[0][0] == "openat"
    done.append("[emu-4] existing result file -> refused overwrite, zero extra syscalls")
    return done


def selftest() -> int:
    require_real_firmware()
    for line in probe_unit_tests(PROBE_SO.read_bytes()):
        print("PASS  " + line)
    lib = use_ct6()
    for line in session_selftest(lib):
        print("PASS  [session] " + line)
    print(f"all checks passed for {ACTIVE_BODY.id}; nothing was sent to any device")
    return 0


# ------------------------------------------------------------ USB service session (the kit's CT6 runner)

CT6_DIR = REPO_ROOT / "windows" / "tools" / "camera_tests" / "CT6_memory_read_check"
_R = None


def _ct6():
    global _R
    if _R is None:
        for p in (CT6_DIR.parent / "CT1_usb_first_contact", CT6_DIR, CT6_DIR / "helper", CT6_DIR / "helper_a1m2"):
            if str(p) not in sys.path:
                sys.path.insert(0, str(p))
        import ct6_level1_run as R  # type: ignore
        import a1m2_run as M  # type: ignore
        _R = (R, M)
    return _R


def check_result(data: bytes) -> dict:
    """The facts of a hui_recon v2 result, in the keys the CT6 runner prints."""
    text = data.decode("utf8", "replace")
    lines = text.split("\n")
    pick = lambda start: next((ln.strip() for ln in lines if ln.strip().startswith(start)), None)
    verdict = next((ln for ln in lines if ln.startswith("== verdict: ")), "no verdict line")
    hook = pick(f"hook@{HOOK_VA:#x}:") or pick("hook@") or ""
    iso_line = pick(f"iso_getter@{ISO_VA:#x}:") if ISO_VA is not None else pick("iso_getter@")
    s3 = {"header": lines[0] if lines else "", "verdict": verdict, "ready": verdict == "== verdict: READY",
          "hook": "STOCK" if hook.endswith("STOCK") else "PATCHED" if hook.endswith("PATCHED") else "MISMATCH" if hook else "not read",
          "iso_guard": iso_line, "cave_nonzero_bytes": pick("cave_nonzero_bytes:"),
          "libraries": [ln.strip() for ln in lines if ln.startswith("  /") and ".so" in ln],
          "dev_nodes": [ln.strip() for ln in lines if ln.startswith("  /dev/")],
          "gfx_fb_dims": pick("gfx_fb_dims"), "on_bitmap": pick("on_bitmap"), "bmp_format": pick("bmp_format"),
          "bmp_size": pick("bmp_size"), "bmp_row_pixels": pick("bmp_row_pixels"), "bmp_rect": pick("bmp_rect"),
          "bmp_phys": pick("bmp_phys"), "system_mode": pick("system_mode"),
          "problem_lines": [ln for ln in lines if ln.startswith("!!")]}
    return {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
            "header_ok": s3["header"] == f"hui_recon 2 {BODY_TAG} READ-ONLY", "euid": "not read",
            "sections": [ln for ln in lines if ln.startswith("== ")], "problems": len(s3["problem_lines"]),
            "complete": "== done" in lines[-3:], "s3": s3}


def run_helper(data: bytes):
    """What loading the uploaded bytes gives on the simulated camera: the real AArch64 probe in Unicorn."""
    files, calls = run_probe_in_unicorn(bytes(data))
    if any(c[0] in FORBIDDEN_GETTERS for c in calls):
        raise AssertionError("the emulated probe called a setting getter")
    return files.get(RESULT, b""), "emulated"


class Probe:
    """One pinned read-only probe and how to check, emulate and report it. Callables are late-bound (lambdas over module
    globals) so tests can patch the module's functions and paths."""

    def __init__(self, name, so, pin, level, check_result, run_helper, unit_tests, report, normal_ok, normal_what):
        self.name, self.so, self.pin, self.level = name, so, pin, level
        self.check_result, self.run_helper, self.unit_tests, self.report = check_result, run_helper, unit_tests, report
        self.normal_ok, self.normal_what = normal_ok, normal_what


def use_ct6(probe=None) -> bytes:
    """Point the CT6 runner at a pinned probe (default: the recon). Returns the library bytes (checked against the pin)."""
    probe = probe or RECON
    R, M = _ct6()
    so, pin = probe.so(), probe.pin()
    R.LEVEL, R.DESIGN, R.LIB, R.LIB_SHA256 = probe.level, "og4k_data_v1", so, pin
    R.check_result, R.known_answer, R.run_helper, R.make_sim = probe.check_result, M.known_answer, probe.run_helper, M.make_sim
    R.KNOWN_LIBS = {pin: so.name}
    R.c.EXPECTED_FIRMWARE = FIRMWARE
    lib = R.library()
    audit_probe_elf(lib)
    return lib


def session_selftest(lib: bytes, probe=None) -> list:
    """The whole USB session against the kit's simulated camera, with the probe itself emulated at load time."""
    probe = probe or RECON
    R, _ = _ct6()
    done = []

    def check(cond, what):
        if not cond:
            raise AssertionError("session self-test failed: " + what)
        done.append(what)

    W, D = "SET_FILE2", "FILE_DELETE2"
    s, sim, stopped = R.simulate(lib, R.body_run)
    r = s.results.get("ct6", {})
    check(not stopped and not sim.unexpected and R.sent(s).count(W) == 1 and R.sent(s).count(D) == 1,
          "normal run: one write (the pinned probe), one delete, nothing off the list")
    check(R.sent(s)[-1] == "GET_FILE2" and R.sent(s).index(D) < len(R.sent(s)) - 1, "normal run: the probe is deleted before the result is read")
    check(R.LIB_PATH.decode() not in sim.fs and sim.loads == 1 and sim.how == "emulated",
          "normal run: loaded once (emulated AArch64), gone from the service partition afterwards")
    f = r.get("result", {})
    check(bool(f) and probe.normal_ok(f), "normal run: " + probe.normal_what)
    s, sim, stopped = R.simulate(lib, R.body_run, files={R.LIB_PATH.decode(): b"someone else's"})
    check(stopped and W not in R.sent(s) and D not in R.sent(s), "a foreign libJit.so on the camera: stops, nothing written, nothing deleted")
    s, sim, stopped = R.simulate(lib, R.body_run, files={R.LIB_PATH.decode(): bytes(lib)})
    check(not stopped and R.sent(s).count(W) == 1 and R.LIB_PATH.decode() not in sim.fs,
          "a copy of this probe left by a cut-off session: deleted first, then the normal run")
    s, sim, stopped = R.simulate(lib, R.body_run, files={RESULT: b"old"})
    check(stopped and W not in R.sent(s), "a result already on the RAM disk (e.g. from the open-gate check): stops, nothing written")
    s, sim, stopped = R.simulate(lib, R.body_run, files={"/tmp/jbusy": b""})
    check(stopped and W not in R.sent(s), "/tmp/jbusy present: stops, nothing written")
    s, sim, stopped = R.simulate(lib, R.body_run, files={"/usr/share/pmbp/DeviceInfo.xml": b"<other camera/>"})
    check(stopped and W not in R.sent(s), "another DeviceInfo.xml: stops after the known-answer read, nothing written")
    s, sim, stopped = R.simulate(lib, R.body_run, fault="load")
    check(stopped and R.sent(s).count(D) == 1 and R.LIB_PATH.decode() not in sim.fs, "a camera that cannot load the probe: it is still deleted")
    check(len(R.refusals(lib)) == 15, "the guard refuses the 15 listed packets (changed library, other paths, backup, flash, firmware ...)")
    return done


def report(session, facts) -> None:
    f = facts["s3"]
    lines = [f"{ACTIVE_BODY.name} ({MODEL} {FIRMWARE}) HUI recon (read-only), %s" % time.strftime("%Y-%m-%d %H:%M:%S"),
             f["header"], f["verdict"],
             f"hook {HOOK_VA:#x}: %s; %s; cave %s" % (f["hook"], f["iso_guard"], f["cave_nonzero_bytes"])]
    lines += ["libraries: " + "; ".join(f["libraries"]), "dev nodes: " + ", ".join(f["dev_nodes"])]
    for k in ("gfx_fb_dims", "on_bitmap", "bmp_format", "bmp_size", "bmp_row_pixels", "bmp_rect", "bmp_phys", "system_mode"):
        lines.append("%-15s %s" % (k, f[k]))
    lines += ["problem lines:"] + ["  " + ln for ln in f["problem_lines"]] if f["problem_lines"] else ["no problem lines"]
    session.save_bytes("hui_recon_report.txt", ("\n".join(lines) + "\n").encode())
    for ln in lines:
        session.say(ln)


def require_real_firmware() -> None:
    """Refuse unless the extracted appFw.so is present and matches the pinned SHA-256."""
    if not FW_APPFW.is_file():
        raise SystemExit(f"Refused: the extracted appFw.so for {ACTIVE_BODY.id} is not at {FW_APPFW}; the emulation gate needs its real bytes. Nothing was sent.")
    h = hashlib.sha256(FW_APPFW.read_bytes()).hexdigest()
    if h != APPFW_SHA256:
        raise SystemExit(f"Refused: {FW_APPFW} has SHA-256 {h}, not {APPFW_SHA256}. Nothing was sent.")


def run_usb(firmware_shown: str, clear_result: str | None, remove_only: bool = False, probe=None) -> int:
    probe = probe or RECON
    if firmware_shown != FIRMWARE:
        raise SystemExit("Refused: --firmware-shown must be %s (the version the camera's menu shows). Nothing was sent." % FIRMWARE)
    lib = use_ct6(probe)
    R, M = _ct6()
    require_real_firmware()            # the emulation gate must run on the real appFw.so pages, never on the fallback stand-ins
    for line in probe.unit_tests(lib):  # on the day, before the real camera: the probe, then the whole session, emulated
        print("PASS  " + line)
    for line in session_selftest(lib, probe):
        print("PASS  [session] " + line)
    R.refusals(lib)
    c = R.c
    import ct1_stage2_service as service  # type: ignore
    R.CLEAR_SHA = clear_result
    body = R.body_remove_only if remove_only else R.body_run
    print("Sending the strictly READ-ONLY %s probe (%d B, SHA-256 %s) to the %s %s"
          % (probe.name, len(lib), probe.pin(), MODEL, FIRMWARE))
    with c.Session("remove_only" if remove_only else probe.name, test="CT6") as session:
        session.results.update(firmware_shown_on_camera=firmware_shown, model=MODEL, which=probe.name, library_sha256=probe.pin(),
                               pc={"platform": platform.platform(), "python": sys.version.split()[0]})
        inner = service.connect(session)
        try:
            R.service_session(session, inner, lambda cam: body(session, cam, lib), lib)
            facts = session.results.get("ct6", {}).get("result")
            if facts and not remove_only:
                probe.report(session, facts)
        finally:
            time.sleep(3)
            c.print_pnp(session, "after the stop request")
            out = session.results.get("ct6", {})
            print("Library sent: %s. On the camera now: %s." % (
                "yes" if out.get("library_sent") else "no",
                {False: "no (confirmed)", True: "YES", None: "not sent" if not out.get("library_sent") and not remove_only else "UNKNOWN"}[out.get("library_on_camera_after")]))
            print("Nothing in the camera's memory or settings was changed. A cold boot (battery out for 10 seconds) clears the result file "
                  "from the RAM disk; do that before the next read-only run, or pass --clear-result with the saved result's SHA-256.")
    return 0


RECON = Probe("hui_recon_v2", lambda: PROBE_SO, lambda: RECON_PIN, RECON_LEVEL,
              lambda d: check_result(d), lambda d: run_helper(d), lambda lib: probe_unit_tests(lib), lambda s, f: report(s, f),
              lambda f: f.get("header_ok") and f.get("complete") and f["s3"]["ready"] and f["s3"]["hook"] == "STOCK",
              "the result reads as hui_recon v2, complete, VERDICT READY, hook STOCK")


def main() -> int:
    ap = argparse.ArgumentParser(description="Multi-Body Sony BIONZ XR Read-Only HUI Recon Runner")
    ap.add_argument("--body", default=REG.DEFAULT_BODY_ID, help=f"Camera body ID or alias (default: {REG.DEFAULT_BODY_ID})")
    ap.add_argument("--all", action="store_true", help="With --selftest or --dry-run: run across all mapped bodies")
    ap.add_argument("--selftest", action="store_true", help="Probe in Unicorn on real appFw.so pages + the whole USB session on the simulated camera")
    ap.add_argument("--dry-run", action="store_true", help="Pin check, safety audit, and the exact packets a live run would send")
    ap.add_argument("--go", action="store_true", help="Execute the read-only recon probe on a physical camera via USB service mode")
    ap.add_argument("--remove-only", action="store_true", help="With --go: only delete a copy of this probe left on the camera by a cut-off session")
    ap.add_argument("--firmware-shown", default="", help="Camera firmware version shown in Setup -> Version (e.g. 4.00)")
    ap.add_argument("--clear-result", default=None, help="SHA-256 of a result already saved here, to delete from the RAM disk before the run")
    args = ap.parse_args()

    targets = [b.id for b in REG.list_bodies(ready_only=True)] if args.all else [args.body]
    if args.selftest:
        for bid in targets:
            select_body(bid)
            selftest()
        return 0
    if args.dry_run:
        R, _ = _ct6()
        for bid in targets:
            select_body(bid)
            lib = use_ct6()
            print(f"DRY-RUN PASS ({ACTIVE_BODY.id}): {PROBE_SO.name} {len(lib)} bytes, SHA-256 {RECON_PIN} (pinned)")
            if len(targets) == 1:
                print("\n".join(R.dry_run_lines(lib)))
        return 0
    if args.go:
        if args.all:
            raise SystemExit("Refused: --all cannot be used with --go.")
        select_body(args.body)
        return run_usb(args.firmware_shown, args.clear_result, args.remove_only)
    ap.print_help()
    return 1


if __name__ == "__main__":
    sys.exit(main())
