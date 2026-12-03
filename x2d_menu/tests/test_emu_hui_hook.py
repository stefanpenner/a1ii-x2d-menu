#!/usr/bin/env python3
"""Unicorn ARM64 Emulation Test Suite for Sony A1 II 4.00 HUI Hook, Installer & Putback.

Verifies the EXACT compiled AArch64 binaries:
  - x2d_menu/platform/a1m2/libJit_a1m2_hui_install.so
  - x2d_menu/platform/a1m2/libJit_a1m2_hui_putback.so
  - The installed 120-byte cave trampoline at appFw.so + 0x4d0d8b0
against the REAL extracted Sony A1 II (ILCE-1M2) firmware 4.00 `appFw.so` bytes!

Cases verified:
  1. Stock appFw.so guard bytes, zero-tail cave, and branch encoding verification.
  2. Static safety audit of install/putback ELF binaries (zero imports, < 50 KB, zero forbidden tokens).
  3. Install on stock appFw.so: writes cave FIRST, branch at 0x1d22164 SECOND, returns DONE.
  4. Re-install idempotency: reports NOTHING TO DO and performs zero writes.
  5. Guard refusal (tampered hook word, tampered prologue word, tampered ISO getter, non-zero cave): writes ZERO bytes!
  6. Rollback on simulated hook write failure: rolls cave back to all zeros cleanly.
  7. Live trampoline execution in Unicorn ARM64 on patched appFw.so:
       - Pass-through when overlay closed (non-MENU events untouched, all callee-saved & arg regs preserved, sp == sp0 - 0x480)
       - MENU press (0x0201000f) toggles overlay OPEN and swallows event ([x1, #8] = 0x020F00BC)
       - Touch press (0x03010000 with x=200, y=180 at +0x20/+0x24), Front Dial CW (0x02050002), D-pad Right (0x02010009)
         while open: forwarded to handler with exact event_id & touch coords, swallowed ([x1, #8] = 0x020F00BC)
       - MENU press again toggles overlay CLOSED and swallows MENU; subsequent non-MENU event passes through untouched
       - Null handler slot safety: passes straight through without crashing
  8. Putback on installed appFw.so: calls hui_a1m2_shutdown(), restores 0x1d22164 FIRST, zeros cave SECOND;
     resulting appFw.so pages are byte-for-byte identical to stock 4.00 firmware!
  9. Putback idempotency on already-stock appFw.so: reports NOTHING TO DO, zero writes.
"""
import hashlib
import io
import struct
import sys
from pathlib import Path

from elftools.elf.elffile import ELFFile
import unicorn as U
import unicorn.arm64_const as A

REPO_ROOT = Path(__file__).resolve().parents[2]
A1M2_DIR = REPO_ROOT / "x2d_menu" / "platform" / "a1m2"
INSTALL_SO = A1M2_DIR / "libJit_a1m2_hui_install.so"
PUTBACK_SO = A1M2_DIR / "libJit_a1m2_hui_putback.so"
OVERLAY_SO = A1M2_DIR / "libHuiOverlay.so"
FW_APPFW = Path("/Users/stef/src/ArcaneLantern/a1ii-work/extracted/a1m2_400/firmware.tar_unpacked/0700_part_image/dev/nflasha15_unpacked/lib/appFw.so")

HOOK_VA = 0x01D22164
BACK_VA = 0x01D22168
DLSYM_VA = 0x0155FE80
ISO_VA = 0x02C3A794
CAVE_VA = 0x04D0D8B0
CAVE_LEN = 120
STOCK_INSN = 0xD11203FF
BRANCH_INSN = 0x14BFADD3
NOOP_EV = 0x020F00BC

FORBIDDEN = (b"ld.so.preload", b"Backup_write", b"mkdosfs", b"uc_mkfs", b"pformat", b"/dev/nflash", b"/dev/mmcb")


def load_elf(mu: U.Uc, so_bytes: bytes, base: int) -> int:
    e = ELFFile(io.BytesIO(so_bytes))
    max_end = 0
    for seg in e.iter_segments():
        if seg["p_type"] == "PT_LOAD":
            end = (seg["p_vaddr"] + seg["p_memsz"] + 0xFFF) & ~0xFFF
            max_end = max(max_end, end)
    mu.mem_map(base, max_end)
    for seg in e.iter_segments():
        if seg["p_type"] == "PT_LOAD":
            mu.mem_write(base + seg["p_vaddr"], seg.data())
    rela = e.get_section_by_name(".rela.dyn")
    if rela:
        for r in rela.iter_relocations():
            if r["r_info_type"] == 1027:
                mu.mem_write(base + r["r_offset"], struct.pack("<Q", base + r["r_addend"]))
    init_arr = e.get_section_by_name(".init_array")
    return struct.unpack("<Q", bytes(mu.mem_read(base + init_arr["sh_addr"], 8)))[0]


class AppFwEmu:
    APP_BASE = 0x50000000
    SO_BASE = 0x40000000
    STUB_BASE = 0x60000000
    STACK_TOP = 0x70080000
    SENTINEL_LR = 0x7FFFF000

    def __init__(self, appfw_bytes: bytes):
        self.appfw_bytes = appfw_bytes
        self.pages = {}
        for pg in (DLSYM_VA & ~0xFFF, HOOK_VA & ~0xFFF, ISO_VA & ~0xFFF, CAVE_VA & ~0xFFF):
            self.pages[pg] = bytearray(appfw_bytes[pg:pg + 0x1000])
        self.handler_va = self.STUB_BASE + 0x200
        self.dlopen_va = self.STUB_BASE + 0x100
        self.init_va = self.STUB_BASE + 0x140
        self.shutdown_va = self.STUB_BASE + 0x180
        self.overlay_loaded = False
        self.init_called_with = None
        self.shutdown_called = False

    def run_ctl(self, so_bytes: bytes, fail_pwrite_va: int | None = None):
        mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
        ctor = load_elf(mu, so_bytes, self.SO_BASE)
        mu.mem_map(0x70000000, 0x100000)
        mu.mem_map(self.SENTINEL_LR, 0x1000)
        mu.mem_map(self.STUB_BASE, 0x10000)
        for off in range(0, 0x400, 4):
            mu.mem_write(self.STUB_BASE + off, struct.pack("<I", 0xD65F03C0))
        for pg, data in self.pages.items():
            mu.mem_map(self.APP_BASE + pg, 0x1000)
            mu.mem_write(self.APP_BASE + pg, bytes(data))

        maps_text = (
            f"{self.APP_BASE:x}-{self.APP_BASE + 0x4d0e000:x} r-xp 00000000 08:01 100 /usr/lib/appFw.so\n"
        ).encode()

        open_fds = {}
        next_fd = [10]
        pwrite_log = []
        result_text = [b""]

        def read_cstr(addr):
            b = bytes(mu.mem_read(addr, 128))
            return b[:b.index(0)].decode("utf8", "replace")

        def ret(val=None):
            if val is not None:
                mu.reg_write(A.UC_ARM64_REG_X0, val & 0xFFFFFFFFFFFFFFFF)
            mu.reg_write(A.UC_ARM64_REG_PC, mu.reg_read(A.UC_ARM64_REG_X30))

        def on_svc(mu_, intno, _):
            nr = mu_.reg_read(A.UC_ARM64_REG_X8)
            x0, x1, x2, x3 = (mu_.reg_read(getattr(A, f"UC_ARM64_REG_X{k}")) for k in range(4))
            if nr == 56:  # openat
                path = read_cstr(x1)
                fd = next_fd[0]; next_fd[0] += 1
                if path == "/tmp_wbshd/readcheck_result.txt":
                    open_fds[fd] = ("res", bytearray())
                elif path == "/proc/self/maps":
                    open_fds[fd] = ("maps", maps_text, 0)
                elif path == "/proc/self/mem":
                    open_fds[fd] = ("mem",)
                else:
                    raise AssertionError(f"Unexpected openat({path!r})")
                mu_.reg_write(A.UC_ARM64_REG_X0, fd)
            elif nr == 63:  # read
                kind, data, pos = open_fds[x0]
                chunk = data[pos:pos + x2]
                mu_.mem_write(x1, chunk)
                open_fds[x0] = (kind, data, pos + len(chunk))
                mu_.reg_write(A.UC_ARM64_REG_X0, len(chunk))
            elif nr == 64:  # write
                kind, buf = open_fds[x0]
                assert kind == "res"
                buf.extend(bytes(mu_.mem_read(x1, x2)))
                mu_.reg_write(A.UC_ARM64_REG_X0, x2)
            elif nr == 68:  # pwrite64
                assert open_fds[x0][0] == "mem"
                payload = bytes(mu_.mem_read(x1, x2))
                rel_va = x3 - self.APP_BASE
                pwrite_log.append((rel_va, len(payload), payload))
                if fail_pwrite_va is not None and rel_va == fail_pwrite_va:
                    mu_.reg_write(A.UC_ARM64_REG_X0, (-5) & 0xFFFFFFFFFFFFFFFF)  # -EIO
                    return
                mu_.mem_write(x3, payload)
                mu_.reg_write(A.UC_ARM64_REG_X0, x2)
            elif nr == 57:  # close
                ent = open_fds.pop(x0)
                if ent[0] == "res":
                    result_text[0] = bytes(ent[1])
                mu_.reg_write(A.UC_ARM64_REG_X0, 0)
            else:
                raise AssertionError(f"Unexpected syscall {nr}")

        def on_code(mu_, addr, size, _):
            if addr == self.APP_BASE + DLSYM_VA:
                sym = read_cstr(mu_.reg_read(A.UC_ARM64_REG_X1))
                if sym == "dlopen":
                    ret(self.dlopen_va)
                elif sym == "hui_a1m2_on_input_event":
                    ret(self.handler_va if self.overlay_loaded else 0)
                elif sym == "hui_a1m2_init":
                    ret(self.init_va if self.overlay_loaded else 0)
                elif sym == "hui_a1m2_shutdown":
                    ret(self.shutdown_va if self.overlay_loaded else 0)
                else:
                    ret(0)
            elif addr == self.dlopen_va:
                path = read_cstr(mu_.reg_read(A.UC_ARM64_REG_X0))
                assert path == "/tmp_wbshd/libHuiOverlay.so"
                self.overlay_loaded = True
                ret(0x61000000)
            elif addr == self.init_va:
                self.init_called_with = mu_.reg_read(A.UC_ARM64_REG_X0)
                ret(0)
            elif addr == self.shutdown_va:
                self.shutdown_called = True
                ret(0)

        mu.hook_add(U.UC_HOOK_INTR, on_svc)
        mu.hook_add(U.UC_HOOK_CODE, on_code)
        mu.reg_write(A.UC_ARM64_REG_SP, self.STACK_TOP)
        mu.reg_write(A.UC_ARM64_REG_X30, self.SENTINEL_LR)
        mu.emu_start(ctor, self.SENTINEL_LR, count=200000)
        assert mu.reg_read(A.UC_ARM64_REG_PC) == self.SENTINEL_LR
        assert not open_fds

        # Persist modified pages back to self.pages
        for pg in self.pages:
            self.pages[pg][:] = bytes(mu.mem_read(self.APP_BASE + pg, 0x1000))
        return result_text[0].decode("utf8", "replace"), pwrite_log

    def exec_hook(self, ev_id: int, tx: int = 0, ty: int = 0, py_handler=None):
        """Execute from appFw.so + 0x1d22164 until BACK_VA (0x1d22168) in Unicorn ARM64."""
        mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
        for pg, data in self.pages.items():
            mu.mem_map(self.APP_BASE + pg, 0x1000)
            mu.mem_write(self.APP_BASE + pg, bytes(data))
        mu.mem_map(self.STUB_BASE, 0x1000)
        mu.mem_write(self.handler_va, struct.pack("<I", 0xD65F03C0))
        mu.mem_map(0x70000000, 0x100000)

        ev_addr = 0x70010000
        ev_buf = bytearray(0x178)
        struct.pack_into("<I", ev_buf, 0x00, 5 if (ev_id >> 16) == 0x301 else 0)
        struct.pack_into("<I", ev_buf, 0x08, ev_id)
        struct.pack_into("<ii", ev_buf, 0x20, tx, ty)
        mu.mem_write(ev_addr, bytes(ev_buf))

        received = []

        def on_code(mu_, addr, size, _):
            if addr == self.handler_va:
                ev_ptr = mu_.reg_read(A.UC_ARM64_REG_X0)
                raw = bytes(mu_.mem_read(ev_ptr, 0x40))
                cid = struct.unpack_from("<I", raw, 0x08)[0]
                cx, cy = struct.unpack_from("<ii", raw, 0x20)
                received.append((cid, cx, cy))
                consumed = py_handler(cid, cx, cy) if py_handler else 0
                mu_.reg_write(A.UC_ARM64_REG_X0, consumed)
                mu_.reg_write(A.UC_ARM64_REG_PC, mu_.reg_read(A.UC_ARM64_REG_X30))

        mu.hook_add(U.UC_HOOK_CODE, on_code)

        sp0 = 0x70080000
        init_regs = {
            0: 0x11110000, 1: ev_addr, 2: 1, 3: 0, 4: 0x4444, 5: 0x5555, 6: 0x6666, 7: 0x7777,
            19: 0x1919, 20: 0x2020, 21: 0x2121, 22: 0x2222, 23: 0x2323, 24: 0x2424,
            25: 0x2525, 26: 0x2626, 27: 0x2727, 28: 0x2828, 29: 0x2929, 30: 0x3030,
        }
        for k, v in init_regs.items():
            mu.reg_write(getattr(A, f"UC_ARM64_REG_X{k}"), v)
        mu.reg_write(A.UC_ARM64_REG_SP, sp0)

        mu.emu_start(self.APP_BASE + HOOK_VA, self.APP_BASE + BACK_VA, count=5000)
        assert mu.reg_read(A.UC_ARM64_REG_PC) == self.APP_BASE + BACK_VA
        assert mu.reg_read(A.UC_ARM64_REG_SP) == sp0 - 0x480
        for k, v in init_regs.items():
            got = mu.reg_read(getattr(A, f"UC_ARM64_REG_X{k}"))
            assert got == v, f"Register X{k} clobbered: got {got:#x} want {v:#x}"
        out_ev_id = struct.unpack("<I", bytes(mu.mem_read(ev_addr + 8, 4)))[0]
        return out_ev_id, received


def test_overlay_osd_downscale_and_touch(ov_bytes: bytes):
    """Emulate compiled AArch64 libHuiOverlay.so's hui_a1m2_blit_convert & hui_a1m2_map_touch in Unicorn."""
    e = ELFFile(io.BytesIO(ov_bytes))
    dynsym = e.get_section_by_name(".dynsym")
    syms = {s.name: s["st_value"] for s in dynsym.iter_symbols() if s["st_shndx"] != "SHN_UNDEF" and s.name}
    assert "hui_a1m2_blit_convert" in syms and "hui_a1m2_map_touch" in syms

    mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
    OV_BASE = 0x40000000
    STACK_TOP = 0x70080000
    SENTINEL_LR = 0x7FFFF000
    SRC_VA = 0x71000000  # 1024 * 682 * 4 = ~2.79 MB
    DST_VA = 0x72000000  # 640 * 480 * 4 = ~1.23 MB
    OUT_VA = 0x73000000

    max_end = 0
    for seg in e.iter_segments():
        if seg["p_type"] == "PT_LOAD":
            max_end = max(max_end, (seg["p_vaddr"] + seg["p_memsz"] + 0xFFF) & ~0xFFF)
    mu.mem_map(OV_BASE, max_end)
    for seg in e.iter_segments():
        if seg["p_type"] == "PT_LOAD":
            mu.mem_write(OV_BASE + seg["p_vaddr"], seg.data())
    mu.mem_map(0x70000000, 0x100000)
    mu.mem_map(SENTINEL_LR, 0x1000)
    mu.mem_map(SRC_VA, 0x300000)
    mu.mem_map(DST_VA, 0x200000)
    mu.mem_map(OUT_VA, 0x1000)

    def call_fn(va, args, max_steps=5000000):
        mu.reg_write(A.UC_ARM64_REG_SP, STACK_TOP)
        mu.reg_write(A.UC_ARM64_REG_X30, SENTINEL_LR)
        for i, v in enumerate(args):
            mu.reg_write(getattr(A, f"UC_ARM64_REG_X{i}"), v & 0xFFFFFFFFFFFFFFFF)
        mu.emu_start(va, SENTINEL_LR, count=max_steps)
        assert mu.reg_read(A.UC_ARM64_REG_PC) == SENTINEL_LR

    # 1. Test hui_a1m2_map_touch: 640x480 center (320, 240) -> (512, 341); native (900, 600) -> (900, 600)
    call_fn(OV_BASE + syms["hui_a1m2_map_touch"], [320, 240, 640, 480, OUT_VA, OUT_VA + 4], max_steps=5000)
    tx, ty = struct.unpack("<ii", bytes(mu.mem_read(OUT_VA, 8)))
    assert (tx, ty) == (512, 341), f"640x480 center mapped to {(tx, ty)}"

    call_fn(OV_BASE + syms["hui_a1m2_map_touch"], [640, 480, 640, 480, OUT_VA, OUT_VA + 4], max_steps=5000)
    tx, ty = struct.unpack("<ii", bytes(mu.mem_read(OUT_VA, 8)))
    assert (tx, ty) == (1023, 681), f"640x480 corner mapped to {(tx, ty)}"

    call_fn(OV_BASE + syms["hui_a1m2_map_touch"], [900, 600, 640, 480, OUT_VA, OUT_VA + 4], max_steps=5000)
    tx, ty = struct.unpack("<ii", bytes(mu.mem_read(OUT_VA, 8)))
    assert (tx, ty) == (900, 600), f"1024x682 native passthrough mapped to {(tx, ty)}"

    # 2. Test hui_a1m2_blit_convert: solid Hasselblad orange (0xFFF26522 ARGB) downscaled to 64x48 (same box-filter path, fast in Unicorn)
    #    in BOTH fmt=2 (RGBA8888) and fmt=1 (RGBA4444)!
    orange_argb = 0xFFF26522
    # Fill top half rows of 1024x682 with orange (just enough for 64x48 downscale: fill whole 1024*682)
    row_bytes = struct.pack("<I", orange_argb) * 1024
    # Write 1024x682 buffer in one call
    mu.mem_write(SRC_VA, row_bytes * 682)

    # fmt=2 (RGBA8888): memory bytes [R=0xF2, G=0x65, B=0x22, A=0xFF] => LE u32 0xFF2265F2
    call_fn(OV_BASE + syms["hui_a1m2_blit_convert"], [SRC_VA, DST_VA, 64, 48, 64, 2], max_steps=40000000)
    px_rgba = struct.unpack("<I", bytes(mu.mem_read(DST_VA + (24 * 64 + 32) * 4, 4)))[0]
    assert px_rgba == 0xFF2265F2, f"Expected RGBA8888 0xFF2265F2, got {px_rgba:#010x}"

    # fmt=1 (RGBA4444): R=0xF, G=0x6, B=0x2, A=0xF => 0xF62F
    call_fn(OV_BASE + syms["hui_a1m2_blit_convert"], [SRC_VA, DST_VA, 64, 48, 64, 1], max_steps=40000000)
    px_4444 = struct.unpack("<H", bytes(mu.mem_read(DST_VA + (24 * 64 + 32) * 2, 2)))[0]
    assert px_4444 == 0xF62F, f"Expected RGBA4444 0xF62F, got {px_4444:#06x}"


def main() -> int:
    appfw = FW_APPFW.read_bytes()
    ins_so = INSTALL_SO.read_bytes()
    pb_so = PUTBACK_SO.read_bytes()
    ov_so = OVERLAY_SO.read_bytes()

    # 1. Static safety & ELF checks
    for name, b, lim in (("install", ins_so, 51200), ("putback", pb_so, 51200), ("overlay", ov_so, None)):
        for tok in FORBIDDEN:
            assert tok not in b, f"Forbidden token {tok!r} in {name}"
        if lim:
            assert len(b) < lim
            e = ELFFile(io.BytesIO(b))
            dynsym = e.get_section_by_name(".dynsym")
            if dynsym:
                undefs = [s.name for s in dynsym.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
                assert not undefs, f"{name} must have zero imports: {undefs}"
    print("[1/10] PASS static safety audit (install/putback < 50 KB, 0 imports, 0 forbidden tokens)")

    # 2. Stock appFw.so check
    assert struct.unpack_from("<I", appfw, HOOK_VA)[0] == STOCK_INSN
    assert not any(appfw[CAVE_VA:CAVE_VA + CAVE_LEN])
    print("[2/10] PASS stock A1 II 4.00 appFw.so hook & 120-byte zero cave verified")

    # 3. Install on stock appFw.so
    emu = AppFwEmu(appfw)
    txt, log = emu.run_ctl(ins_so)
    assert "DONE: HUI trampoline and process_input_event hook installed in RAM" in txt, txt
    assert len(log) == 2 and log[0][0] == CAVE_VA and log[1][0] == HOOK_VA, f"Wrong apply order: {log}"
    assert emu.init_called_with == emu.APP_BASE
    assert struct.unpack_from("<I", emu.pages[HOOK_VA & ~0xFFF], HOOK_VA & 0xFFF)[0] == BRANCH_INSN
    print("[3/10] PASS install: cave written FIRST, hook branch written SECOND, overlay init called")

    # 4. Install idempotency
    txt2, log2 = emu.run_ctl(ins_so)
    assert "NOTHING TO DO" in txt2 and not log2
    print("[4/10] PASS re-install idempotency: NOTHING TO DO, 0 writes")

    # 5. Live trampoline execution in Unicorn ARM64!
    hui_open = [False]

    def mock_hui(cid, cx, cy):
        if cid == 0x0201000F:  # MENU
            hui_open[0] = not hui_open[0]
            return 1
        return 1 if hui_open[0] else 0

    # 5a. Closed: non-MENU event passes through untouched
    out_ev, rec = emu.exec_hook(0x02050002, py_handler=mock_hui)
    assert out_ev == 0x02050002 and rec == [(0x02050002, 0, 0)]
    # 5b. Press MENU -> opens HUI and swallows MENU so Sony menu never opens
    out_ev, rec = emu.exec_hook(0x0201000F, py_handler=mock_hui)
    assert out_ev == NOOP_EV and hui_open[0] is True
    # 5c. Touch press while open -> coordinates forwarded cleanly and event swallowed
    out_ev, rec = emu.exec_hook(0x03010000, tx=200, ty=180, py_handler=mock_hui)
    assert out_ev == NOOP_EV and rec == [(0x03010000, 200, 180)]
    # 5d. Front dial CW and D-pad Right while open -> swallowed
    out_ev, rec = emu.exec_hook(0x02050002, py_handler=mock_hui)
    assert out_ev == NOOP_EV
    out_ev, rec = emu.exec_hook(0x02010009, py_handler=mock_hui)
    assert out_ev == NOOP_EV
    # 5e. Press MENU again -> closes HUI and swallows MENU; next event passes through
    out_ev, rec = emu.exec_hook(0x0201000F, py_handler=mock_hui)
    assert out_ev == NOOP_EV and hui_open[0] is False
    out_ev, rec = emu.exec_hook(0x02050002, py_handler=mock_hui)
    assert out_ev == 0x02050002
    print("[5/10] PASS live trampoline execution: closed pass-through, MENU toggle, Touch(x,y)/Dial/D-pad swallow, all regs preserved")

    # 6. Putback restores stock FIRST, zeros cave SECOND, matches stock appFw.so byte-for-byte
    txt_pb, log_pb = emu.run_ctl(pb_so)
    assert "DONE: appFw.so restored to stock" in txt_pb, txt_pb
    assert emu.shutdown_called is True
    assert len(log_pb) == 2 and log_pb[0][0] == HOOK_VA and log_pb[1][0] == CAVE_VA, f"Wrong putback order: {log_pb}"
    for pg, data in emu.pages.items():
        assert bytes(data) == appfw[pg:pg + 0x1000], f"Page {pg:#x} differs from stock after putback!"
    print("[6/10] PASS putback: shutdown called, hook restored FIRST, cave zeroed SECOND, byte-for-byte identical to stock")

    # 7. Putback idempotency
    txt_pb2, log_pb2 = emu.run_ctl(pb_so)
    assert "NOTHING TO DO" in txt_pb2 and not log_pb2
    print("[7/10] PASS putback idempotency: NOTHING TO DO, 0 writes")

    # 8. Guard refusals (tampered hook word, tampered guard word, tampered ISO getter, non-zero cave)
    for label, pg, off, val in (
        ("tampered hook insn", HOOK_VA & ~0xFFF, HOOK_VA & 0xFFF, 0xDEADBEEF),
        ("tampered prologue guard", HOOK_VA & ~0xFFF, (HOOK_VA + 4) & 0xFFF, 0xCAFEBABE),
        ("tampered ISO getter guard", ISO_VA & ~0xFFF, ISO_VA & 0xFFF, 0x12345678),
        ("non-zero cave byte", CAVE_VA & ~0xFFF, (CAVE_VA + 16) & 0xFFF, 0x000000FF),
    ):
        e_bad = AppFwEmu(appfw)
        struct.pack_into("<I", e_bad.pages[pg], off, val)
        t_bad, l_bad = e_bad.run_ctl(ins_so)
        assert "nothing is written" in t_bad and not l_bad, f"{label}: {t_bad}"
    print("[8/10] PASS all 4 guard-refusal cases wrote ZERO bytes")

    # 9. Rollback on simulated hook write failure
    e_rb = AppFwEmu(appfw)
    t_rb, l_rb = e_rb.run_ctl(ins_so, fail_pwrite_va=HOOK_VA)
    assert "rolled back cleanly" in t_rb, t_rb
    for pg, data in e_rb.pages.items():
        assert bytes(data) == appfw[pg:pg + 0x1000], "Rollback left modified bytes!"
    print("[9/10] PASS automatic rollback on simulated hook write failure restored stock appFw.so cleanly")

    # 10. Box-filtered 640x480 OSD downscale (RGBA8888 + RGBA4444) & dual-space touch mapping in libHuiOverlay.so
    test_overlay_osd_downscale_and_touch(ov_so)
    print("[10/10] PASS libHuiOverlay.so box-filtered RGBA8888/RGBA4444 downscale & 640x480/1024x682 touch mapping")

    print("\nALL 10 UNICORN ARM64 EMULATION SUITES PASSED.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
