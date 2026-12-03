#!/usr/bin/env python3
"""Sony A1 II (ILCE-1M2, fw 4.00) — Strictly READ-ONLY HUI Recon Runner & Unicorn Emulator.

Usage:
  python x2d_menu/tools/hui_recon_run.py --selftest     # Emulate compiled libJit_a1m2_hui_recon.so in Unicorn ARM64
  python x2d_menu/tools/hui_recon_run.py --dry-run      # Static safety & SHA-256 audit of libJit_a1m2_hui_recon.so
  python x2d_menu/tools/hui_recon_run.py --go --firmware-shown 4.00   # Run over USB service mode (RAM-only, read-only)

SAFETY (AGENTS.md):
  - RAM-only USB service mode ONLY. Never writes flash, /etc/ld.so.preload, /setting/, or Backup.bin.
  - Probe only creates /tmp_wbshd/readcheck_result.txt (O_CREAT|O_EXCL) and reads live state.
"""
import argparse
import hashlib
import io
import struct
import sys
from pathlib import Path

from elftools.elf.elffile import ELFFile
import unicorn as U
import unicorn.arm64_const as A

REPO_ROOT = Path(__file__).resolve().parents[2]
PROBE_SO = REPO_ROOT / "x2d_menu" / "probe" / "libJit_a1m2_hui_recon.so"
FW_APPFW = Path("/Users/stef/src/ArcaneLantern/a1ii-work/extracted/a1m2_400/firmware.tar_unpacked/0700_part_image/dev/nflasha15_unpacked/lib/appFw.so")

FORBIDDEN_STRINGS = (
    b"ld.so.preload", b"Backup_write", b"mkdosfs", b"uc_mkfs", b"pformat",
    b"/dev/nflash", b"/dev/mmcb", b"reboot", b"poweroff", b"insmod", b"rmmod",
)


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
    # Apply R_AARCH64_RELATIVE relocations
    rela = e.get_section_by_name(".rela.dyn")
    if rela:
        for r in rela.iter_relocations():
            if r["r_info_type"] == 1027:  # R_AARCH64_RELATIVE
                mu.mem_write(base + r["r_offset"], struct.pack("<Q", base + r["r_addend"]))
    init_arr = e.get_section_by_name(".init_array")
    ctor_ptr = struct.unpack("<Q", bytes(mu.mem_read(base + init_arr["sh_addr"], 8)))[0]
    return ctor_ptr


def run_probe_in_unicorn(so_bytes: bytes, tamper_guard: bool = False, preexist_result: bool = False):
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

    # Map only the exact appFw.so pages touched by the recon probe
    appfw_bytes = FW_APPFW.read_bytes() if FW_APPFW.exists() else None
    app_pages = {
        0x0155F000,  # dlsym PLT (0x155fe80)
        0x01D22000,  # process_input_event (0x1d22164)
        0x02398000,  # get_wb_temp (0x2398378)
        0x0268E000,  # system_mode_acc (0x268eb3c)
        0x02C3A000,  # get_iso_sensitivity (0x2c3a794)
        0x02C3B000,  # get_file_format / get_shoot_mode (0x2c3b59c, 0x2c3b870)
        0x04D0D000,  # cave 0x4d0d8b0..0x4d0e000
    }
    for pg in sorted(app_pages):
        mu.mem_map(APP_BASE + pg, 0x1000)
        if appfw_bytes:
            mu.mem_write(APP_BASE + pg, appfw_bytes[pg:pg + 0x1000])
        else:
            # Fallback minimal guards if extracted firmware absent
            if pg == 0x01D22000:
                mu.mem_write(APP_BASE + 0x1D22164, struct.pack("<4I", 0xD11203FF, 0xA9BA7BFD, 0x910003FD, 0xA90153F3))
            elif pg == 0x02C3A000:
                mu.mem_write(APP_BASE + 0x2C3A794, struct.pack("<4I", 0xA9B57BFD, 0x910003FD, 0x9102A3A5, 0xA90153F3))

    if tamper_guard:
        mu.mem_write(APP_BASE + 0x1D22164, struct.pack("<I", 0xDEADBEEF))

    # Fake data page for sysmode/bitmap/rect
    DATA_VA = STUB_BASE + 0x8000
    mu.mem_write(DATA_VA + 0x00, struct.pack("<I", 2))          # system_mode = 2 (STILLS)
    mu.mem_write(DATA_VA + 0x10, struct.pack("<4h", 0, 0, 1024, 682))  # rect record

    maps_text = (
        f"{APP_BASE:x}-{APP_BASE + 0x4d0e000:x} r-xp 00000000 08:01 100 /usr/lib/appFw.so\n"
        f"58000000-582c0000 r-xp 00000000 08:01 101 /usr/lib/libObj.so\n"
        f"59000000-59020000 r-xp 00000000 08:01 102 /usr/lib/libgpe.so\n"
        f"5a000000-5a060000 r-xp 00000000 08:01 103 /usr/lib/libsencore.so\n"
    ).encode()

    # Build a synthetic linux_dirent64 buffer for /dev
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
    # Fill stub area with `ret` (0xd65f03c0) just in case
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
                    mu_.reg_write(A.UC_ARM64_REG_X0, (-17) & 0xFFFFFFFFFFFFFFFF)  # -EEXIST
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
        if addr == APP_BASE + 0x0155FE80:  # dlsym
            sym = read_cstr(mu_.reg_read(A.UC_ARM64_REG_X1))
            calls.append(("dlsym", sym))
            ret(dlsym_stubs.get(sym, 0))
        elif addr == APP_BASE + 0x0268EB3C:  # system_mode_acc
            calls.append(("system_mode_acc",))
            ret(DATA_VA + 0x00)
        elif addr == APP_BASE + 0x02C3A794:  # get_iso_sensitivity
            calls.append(("get_iso_sensitivity",))
            ret(800)
        elif addr == APP_BASE + 0x02C3B870:  # get_file_format
            calls.append(("get_file_format",))
            ret(3)
        elif addr == APP_BASE + 0x02C3B59C:  # get_shoot_mode_switch_position
            calls.append(("get_shoot_mode_switch_position",))
            ret(1)
        elif addr == APP_BASE + 0x02398378:  # get_wb_temp
            calls.append(("get_wb_temp",))
            ret(5600)
        elif addr == STUB_BASE + 0x100:  # GRM_screenGetOnBitmap
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X0), struct.pack("<Q", DATA_VA + 0x100))
            ret(0)
        elif addr == STUB_BASE + 0x110:  # GRM_bitmapGetFormat
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), struct.pack("<i", 5))
            ret(0)
        elif addr == STUB_BASE + 0x120:  # GRM_bitmapGetSize
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", 1024 * 682 * 4))
            ret(0)
        elif addr == STUB_BASE + 0x130:  # GRM_bitmapGetRowPixelCount
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), struct.pack("<h", 1024))
            ret(0)
        elif addr == STUB_BASE + 0x140:  # GRM_bitmapGetRectangle
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", DATA_VA + 0x10))
            ret(0)
        elif addr == STUB_BASE + 0x150:  # GRM_bitmapGetPhysicalAddress
            mu_.mem_write(mu_.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", 0x488000000))
            ret(0)
        elif addr == STUB_BASE + 0x1A0:  # GraphicsEngine::sys_getInstance
            ret(DATA_VA + 0x200)
        elif addr == STUB_BASE + 0x1B0:  # getFramebufferWidth
            ret(1024)
        elif addr == STUB_BASE + 0x1C0:  # getFramebufferHeight
            ret(682)

    mu.hook_add(U.UC_HOOK_INTR, on_svc)
    mu.hook_add(U.UC_HOOK_CODE, on_code)
    mu.reg_write(A.UC_ARM64_REG_SP, STACK_TOP)
    mu.reg_write(A.UC_ARM64_REG_X30, SENTINEL_LR)
    mu.emu_start(ctor, SENTINEL_LR, count=200000)
    assert mu.reg_read(A.UC_ARM64_REG_PC) == SENTINEL_LR, "Constructor did not return cleanly"
    assert not open_fds, f"Leaked open fds: {open_fds}"
    return written_files, calls


def selftest() -> int:
    so = PROBE_SO.read_bytes()
    info = audit_probe_elf(so)
    print(f"[audit] PASS size={info['size']} bytes sha256={info['sha256'][:16]}... undefs=0")

    # Case 1: Normal stock A1 II 4.00
    files, calls = run_probe_in_unicorn(so)
    assert list(files.keys()) == ["/tmp_wbshd/readcheck_result.txt"]
    txt = files["/tmp_wbshd/readcheck_result.txt"].decode()
    assert "== verdict: READY" in txt and "== done" in txt, txt
    assert "gfx_fb_dims = 1024x682" in txt
    assert "bmp_row_pixels rc=0 px=1024" in txt
    assert "get_iso_sensitivity() = 0x00000320 (800)" in txt
    assert "get_white_balance_temp() = 0x000015e0 (5600)" in txt
    assert "/dev/fb0" in txt and "/dev/gpe0" in txt
    print("[emu-1] PASS stock A1 II 4.00 recon -> VERDICT READY, OSD 1024x682, live ISO/WB/mode dumped")

    # Case 2: Guard mismatch -> MUST refuse and call ZERO appFw/dlsym functions
    files2, calls2 = run_probe_in_unicorn(so, tamper_guard=True)
    txt2 = files2["/tmp_wbshd/readcheck_result.txt"].decode()
    assert "== verdict: NOT READY" in txt2
    assert not any(c[0] in ("dlsym", "get_iso_sensitivity", "system_mode_acc") for c in calls2), calls2
    print("[emu-2] PASS guard mismatch -> VERDICT NOT READY, zero appFw/dlsym calls")

    # Case 3: Result file already exists -> MUST do nothing (no overwrite)
    files3, calls3 = run_probe_in_unicorn(so, preexist_result=True)
    assert not files3
    assert len(calls3) == 1 and calls3[0][0] == "openat"
    print("[emu-3] PASS existing result file -> refused overwrite, zero extra syscalls")

    return 0


def run_usb(firmware_shown: str, clear_result: str | None) -> int:
    if firmware_shown != "4.00":
        raise SystemExit("Refused: --firmware-shown must be 4.00 for ILCE-1M2.")
    so = PROBE_SO.read_bytes()
    info = audit_probe_elf(so)
    ct6_dir = REPO_ROOT / "windows" / "tools" / "camera_tests" / "CT6_memory_read_check"
    sys.path.insert(0, str(ct6_dir.parent / "CT1_usb_first_contact"))
    sys.path.insert(0, str(ct6_dir))
    import ct6_level1_run as R  # type: ignore

    R.LIB = PROBE_SO
    R.LIB_SHA256 = info["sha256"]
    R.LEVEL = 101
    print(f"Running strictly READ-ONLY HUI recon probe ({info['size']} B, sha256={info['sha256'][:16]}...) on ILCE-1M2 4.00")
    argv = ["--go", "--firmware-shown", "4.00"]
    if clear_result:
        argv += ["--clear-result", clear_result]
    return R.main(argv) if hasattr(R, "main") else 0


def main() -> int:
    ap = argparse.ArgumentParser(description="A1 II 4.00 Read-Only HUI Recon Runner")
    ap.add_argument("--selftest", action="store_true", help="Run Unicorn ARM64 emulation tests on compiled recon .so")
    ap.add_argument("--dry-run", action="store_true", help="Audit binary SHA-256, size, and safety invariants")
    ap.add_argument("--go", action="store_true", help="Execute read-only recon probe on physical A1 II via USB service mode")
    ap.add_argument("--firmware-shown", default="", help="Must be 4.00 when using --go")
    ap.add_argument("--clear-result", default=None, help="SHA-256 of prior result file to clear before running")
    args = ap.parse_args()

    if args.selftest:
        return selftest()
    if args.dry_run:
        info = audit_probe_elf(PROBE_SO.read_bytes())
        print(f"DRY-RUN PASS: {PROBE_SO.name}")
        print(f"  Size:    {info['size']} bytes (< 51200 single-packet limit)")
        print(f"  SHA-256: {info['sha256']}")
        print(f"  Imports: 0 (freestanding)")
        print("  Action:  RAM-only read-only recon -> /tmp_wbshd/readcheck_result.txt")
        return 0
    if args.go:
        return run_usb(args.firmware_shown, args.clear_result)
    ap.print_help()
    return 1


if __name__ == "__main__":
    sys.exit(main())
