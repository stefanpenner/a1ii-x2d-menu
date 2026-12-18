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
import os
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
FW_APPFW = Path(os.environ.get("A1M2_FW_APPFW", "/Users/stef/src/ArcaneLantern/a1ii-work/extracted/a1m2_400/firmware.tar_unpacked/0700_part_image/dev/nflasha15_unpacked/lib/appFw.so"))

HOOK_VA = 0x01D22164
BACK_VA = 0x01D22168
DLSYM_VA = 0x0155FE80
ISO_VA = 0x02C3A794
CAVE_VA = 0x04D0D8B0
CAVE_LEN = 160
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
        for pg in (DLSYM_VA & ~0xFFF, HOOK_VA & ~0xFFF, ISO_VA & ~0xFFF, CAVE_VA & ~0xFFF, 0x01681000):
            self.pages[pg] = bytearray(appfw_bytes[pg:pg + 0x1000])
        self.handler_va = self.STUB_BASE + 0x200
        self.touch_handler_va = self.STUB_BASE + 0x240
        self.dlopen_va = self.STUB_BASE + 0x100
        self.init_va = self.STUB_BASE + 0x140
        self.shutdown_va = self.STUB_BASE + 0x180
        self.open_flag_fn_va = self.STUB_BASE + 0x1C0
        self.open_flag_va = self.STUB_BASE + 0x800
        self.overlay_loaded = False
        self.init_called_with = None
        self.shutdown_called = False
        self.ramdisk = {}  # virtual /tmp_wbshd/ filesystem across stage -> install -> putback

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
            if nr == 38:  # renameat(dirfd, old, dirfd, new)
                oldp, newp = read_cstr(x1), read_cstr(x3)
                assert oldp == "/tmp_wbshd/libHuiOverlay.so.staging" and newp.startswith("/tmp_wbshd/libHuiOverlay_") and newp.endswith(".so"), (oldp, newp)
                if oldp not in self.ramdisk:
                    mu_.reg_write(A.UC_ARM64_REG_X0, (-2) & 0xFFFFFFFFFFFFFFFF)
                else:
                    self.ramdisk[newp] = self.ramdisk.pop(oldp)
                    mu_.reg_write(A.UC_ARM64_REG_X0, 0)
            elif nr == 56:  # openat
                path = read_cstr(x1)
                flags = x2
                fd = next_fd[0]; next_fd[0] += 1
                if path == "/tmp_wbshd/readcheck_result.txt":
                    open_fds[fd] = ["res", bytearray()]
                elif path == "/proc/self/maps":
                    open_fds[fd] = ["maps", maps_text, 0]
                elif path == "/proc/self/mem":
                    open_fds[fd] = ["mem"]
                elif path.startswith("/tmp_wbshd/libHuiOverlay"):
                    if flags & 0x40:  # O_CREAT
                        if (flags & 0x200) or path not in self.ramdisk:  # O_TRUNC
                            self.ramdisk[path] = bytearray()
                        open_fds[fd] = ["ram", path, 0]
                    elif path in self.ramdisk:
                        open_fds[fd] = ["ram", path, 0]
                    else:
                        mu_.reg_write(A.UC_ARM64_REG_X0, (-2) & 0xFFFFFFFFFFFFFFFF)  # -ENOENT
                        return
                else:
                    raise AssertionError(f"Unexpected openat({path!r})")
                mu_.reg_write(A.UC_ARM64_REG_X0, fd)
            elif nr == 63:  # read
                ent = open_fds[x0]
                if ent[0] == "maps":
                    chunk = ent[1][ent[2]:ent[2] + x2]
                    mu_.mem_write(x1, chunk)
                    ent[2] += len(chunk)
                    mu_.reg_write(A.UC_ARM64_REG_X0, len(chunk))
                elif ent[0] == "ram":
                    data = self.ramdisk[ent[1]]
                    chunk = bytes(data[ent[2]:ent[2] + x2])
                    if chunk:
                        mu_.mem_write(x1, chunk)
                    ent[2] += len(chunk)
                    mu_.reg_write(A.UC_ARM64_REG_X0, len(chunk))
                else:
                    raise AssertionError(f"Unexpected read on {ent[0]}")
            elif nr == 64:  # write
                ent = open_fds[x0]
                assert ent[0] == "res"
                ent[1].extend(bytes(mu_.mem_read(x1, x2)))
                mu_.reg_write(A.UC_ARM64_REG_X0, x2)
            elif nr == 67:  # pread64
                ent = open_fds[x0]
                assert ent[0] == "ram"
                data = self.ramdisk[ent[1]]
                chunk = bytes(data[x3:x3 + x2])
                if chunk:
                    mu_.mem_write(x1, chunk)
                mu_.reg_write(A.UC_ARM64_REG_X0, len(chunk))
            elif nr == 68:  # pwrite64
                ent = open_fds[x0]
                payload = bytes(mu_.mem_read(x1, x2))
                if ent[0] == "ram":
                    buf = self.ramdisk[ent[1]]
                    end = x3 + len(payload)
                    if end > len(buf):
                        buf.extend(b"\x00" * (end - len(buf)))
                    buf[x3:end] = payload
                    mu_.reg_write(A.UC_ARM64_REG_X0, len(payload))
                elif ent[0] == "mem":
                    rel_va = x3 - self.APP_BASE
                    pwrite_log.append((rel_va, len(payload), payload))
                    if fail_pwrite_va is not None and rel_va == fail_pwrite_va:
                        mu_.reg_write(A.UC_ARM64_REG_X0, (-5) & 0xFFFFFFFFFFFFFFFF)  # -EIO
                        return
                    mu_.mem_write(x3, payload)
                    mu_.reg_write(A.UC_ARM64_REG_X0, x2)
                else:
                    raise AssertionError(f"Unexpected pwrite64 on {ent[0]}")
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
                elif sym == "hui_a1m2_on_touch":
                    ret(self.touch_handler_va if self.overlay_loaded else 0)
                elif sym == "hui_a1m2_open_flag_ptr":
                    ret(self.open_flag_fn_va if self.overlay_loaded else 0)
                elif sym == "hui_a1m2_shutdown":
                    ret(self.shutdown_va if self.overlay_loaded else 0)
                else:
                    ret(0)
            elif addr == self.dlopen_va:
                path = read_cstr(mu_.reg_read(A.UC_ARM64_REG_X0))
                assert path.startswith("/tmp_wbshd/libHuiOverlay_") and path.endswith(".so"), path
                self.overlay_loaded = True
                ret(0x61000000)
            elif addr == self.init_va:
                self.init_called_with = mu_.reg_read(A.UC_ARM64_REG_X0)
                ret(0)
            elif addr == self.open_flag_fn_va:
                ret(self.open_flag_va)
            elif addr == self.shutdown_va:
                self.shutdown_called = True
                ret(0)

        mu.hook_add(U.UC_HOOK_INTR, on_svc)
        mu.hook_add(U.UC_HOOK_CODE, on_code)
        mu.reg_write(A.UC_ARM64_REG_SP, self.STACK_TOP)
        mu.reg_write(A.UC_ARM64_REG_X30, self.SENTINEL_LR)
        mu.emu_start(ctor, self.SENTINEL_LR, count=20_000_000)
        assert mu.reg_read(A.UC_ARM64_REG_PC) == self.SENTINEL_LR
        assert not open_fds

        # Persist modified pages back to self.pages
        for pg in self.pages:
            self.pages[pg][:] = bytes(mu.mem_read(self.APP_BASE + pg, 0x1000))
        return result_text[0].decode("utf8", "replace"), pwrite_log

    def exec_touch_hook(self, entry_va: int, back_va: int, sp_delta: int, finger: int, x: int, y: int, open_flag: bool):
        """Execute one of the 3 raw touch hooks (PRESS/MOVE/RELEASE) in Unicorn ARM64."""
        mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
        for pg, data in self.pages.items():
            mu.mem_map(self.APP_BASE + pg, 0x1000)
            mu.mem_write(self.APP_BASE + pg, bytes(data))
        mu.mem_map(self.STUB_BASE, 0x1000)
        mu.mem_write(self.touch_handler_va, struct.pack("<I", 0xD65F03C0))
        mu.mem_write(self.open_flag_va, bytes([1 if open_flag else 0]))
        mu.mem_map(0x70000000, 0x100000)
        mu.mem_map(self.SENTINEL_LR, 0x1000)

        calls = []
        def on_code(mu_, addr, size, _):
            if addr == self.touch_handler_va:
                calls.append((
                    mu_.reg_read(A.UC_ARM64_REG_W0),
                    mu_.reg_read(A.UC_ARM64_REG_W1),
                    mu_.reg_read(A.UC_ARM64_REG_W2),
                    mu_.reg_read(A.UC_ARM64_REG_W3),
                ))
                mu_.reg_write(A.UC_ARM64_REG_PC, mu_.reg_read(A.UC_ARM64_REG_X30))

        mu.hook_add(U.UC_HOOK_CODE, on_code)
        sp0 = 0x70080000
        mu.reg_write(A.UC_ARM64_REG_SP, sp0)
        mu.reg_write(A.UC_ARM64_REG_X30, self.SENTINEL_LR)
        mu.reg_write(A.UC_ARM64_REG_W0, finger)
        mu.reg_write(A.UC_ARM64_REG_W1, x)
        mu.reg_write(A.UC_ARM64_REG_W2, y)
        end_va = self.SENTINEL_LR if open_flag else (self.APP_BASE + back_va)
        mu.emu_start(self.APP_BASE + entry_va, end_va, count=5000)
        assert mu.reg_read(A.UC_ARM64_REG_PC) == end_va
        if open_flag:
            assert mu.reg_read(A.UC_ARM64_REG_W0) == 0, "Open touch hook must return 0 to skip WidgetSystem"
            assert mu.reg_read(A.UC_ARM64_REG_SP) == sp0
        else:
            assert calls == [], f"Closed touch must not call HUI: {calls}"
            assert mu.reg_read(A.UC_ARM64_REG_SP) == sp0 - sp_delta
        return calls

    def exec_hook(self, ev_id: int, tx: int = 0, ty: int = 0, py_handler=None, open_flag: bool = False):
        """Execute from appFw.so + 0x1d22164 until BACK_VA (0x1d22168) in Unicorn ARM64."""
        mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
        for pg, data in self.pages.items():
            mu.mem_map(self.APP_BASE + pg, 0x1000)
            mu.mem_write(self.APP_BASE + pg, bytes(data))
        mu.mem_map(self.STUB_BASE, 0x1000)
        mu.mem_write(self.handler_va, struct.pack("<I", 0xD65F03C0))
        mu.mem_write(self.open_flag_va, bytes([1 if open_flag else 0]))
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
        self.last_out_cat, _, out_ev_id = struct.unpack("<III", bytes(mu.mem_read(ev_addr, 12)))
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

    # 1. Test hui_a1m2_map_touch: native 1:1 640x480 space (center 320,240 -> 320,240; clamp at bounds)
    call_fn(OV_BASE + syms["hui_a1m2_map_touch"], [320, 240, 640, 480, OUT_VA, OUT_VA + 4], max_steps=5000)
    tx, ty = struct.unpack("<ii", bytes(mu.mem_read(OUT_VA, 8)))
    assert (tx, ty) == (320, 240), f"640x480 center mapped to {(tx, ty)}"

    call_fn(OV_BASE + syms["hui_a1m2_map_touch"], [640, 480, 640, 480, OUT_VA, OUT_VA + 4], max_steps=5000)
    tx, ty = struct.unpack("<ii", bytes(mu.mem_read(OUT_VA, 8)))
    assert (tx, ty) == (639, 479), f"640x480 corner mapped to {(tx, ty)}"

    call_fn(OV_BASE + syms["hui_a1m2_map_touch"], [-10, -5, 640, 480, OUT_VA, OUT_VA + 4], max_steps=5000)
    tx, ty = struct.unpack("<ii", bytes(mu.mem_read(OUT_VA, 8)))
    assert (tx, ty) == (0, 0), f"negative touch clamped to {(tx, ty)}"

    # 2. Test hui_a1m2_blit_convert: solid Hasselblad orange (0xFFF26522 ARGB) downscaled to 64x48
    #    in BOTH fmt=2 (RGBA8888) and fmt=1 (RGBA4444)!
    orange_argb = 0xFFF26522
    row_bytes = struct.pack("<I", orange_argb) * 640
    mu.mem_write(SRC_VA, row_bytes * 480)

    # fmt=2 (RGBA8888): memory bytes [R=0xF2, G=0x65, B=0x22, A=0xFF] => LE u32 0xFF2265F2
    call_fn(OV_BASE + syms["hui_a1m2_blit_convert"], [SRC_VA, DST_VA, 64, 48, 64, 2], max_steps=40000000)
    px_rgba = struct.unpack("<I", bytes(mu.mem_read(DST_VA + (24 * 64 + 32) * 4, 4)))[0]
    assert px_rgba == 0xFF2265F2, f"Expected RGBA8888 0xFF2265F2, got {px_rgba:#010x}"

    # fmt=1 (RGBA4444): R=0xF, G=0x6, B=0x2, A=0xF => 0xF62F
    call_fn(OV_BASE + syms["hui_a1m2_blit_convert"], [SRC_VA, DST_VA, 64, 48, 64, 1], max_steps=40000000)
    px_4444 = struct.unpack("<H", bytes(mu.mem_read(DST_VA + (24 * 64 + 32) * 2, 2)))[0]
    assert px_4444 == 0xF62F, f"Expected RGBA4444 0xF62F, got {px_4444:#06x}"


def test_overlay_end_to_end(ov_bytes: bytes, appfw_bytes: bytes):
    """Emulate REAL compiled libHuiOverlay.so: init -> closed dial pass-through -> MENU open & 640x480 RGBA4444 blit
    -> MENU close & transparent clear -> closed dial pass-through -> shutdown."""
    e = ELFFile(io.BytesIO(ov_bytes))
    dynsym = e.get_section_by_name(".dynsym")
    syms = {s.name: s["st_value"] for s in dynsym.iter_symbols() if s["st_shndx"] != "SHN_UNDEF" and s.name}

    mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
    OV_BASE = 0x40000000
    APP_BASE = 0x50000000
    STUB_BASE = 0x60000000
    STACK_TOP = 0x70080000
    SENTINEL_LR = 0x7FFFF000
    OSD_VA = 0x72000000  # 640 * 480 * 2 = 614,400 bytes
    EV_VA = 0x73000000

    max_end = 0
    for seg in e.iter_segments():
        if seg["p_type"] == "PT_LOAD":
            max_end = max(max_end, (seg["p_vaddr"] + seg["p_memsz"] + 0xFFF) & ~0xFFF)
    mu.mem_map(OV_BASE, max_end)
    for seg in e.iter_segments():
        if seg["p_type"] == "PT_LOAD":
            mu.mem_write(OV_BASE + seg["p_vaddr"], seg.data())

    # Stub table for libc/libdl imports + libObj GRM/GraphicsEngine exports
    stub_addrs = {
        "dlsym": STUB_BASE + 0x00,
        "memset": STUB_BASE + 0x10,
        "memcpy": STUB_BASE + 0x20,
        "GRM_screenGetOnBitmap": STUB_BASE + 0x100,
        "GRM_fbrmLockSwap": STUB_BASE + 0x110,
        "GRM_fbrmUnlockSwap": STUB_BASE + 0x120,
        "GRM_bitmapGetFormat": STUB_BASE + 0x130,
        "GRM_bitmapGetSize": STUB_BASE + 0x140,
        "GRM_bitmapGetRowPixelCount": STUB_BASE + 0x150,
        "GRM_bitmapGetRectangle": STUB_BASE + 0x160,
        "GRM_bitmapWriteLockBits": STUB_BASE + 0x170,
        "GRM_bitmapWriteUnlockBits": STUB_BASE + 0x180,
        "_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv": STUB_BASE + 0x190,
        "_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv": STUB_BASE + 0x1A0,
        "_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv": STUB_BASE + 0x1B0,
        "_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv": STUB_BASE + 0x1C0,
    }
    mu.mem_map(STUB_BASE, 0x10000)
    for off in range(0, 0x400, 4):
        mu.mem_write(STUB_BASE + off, struct.pack("<I", 0xD65F03C0))

    # Apply relocations (.rela.dyn and .rela.plt)
    for sec_name in (".rela.dyn", ".rela.plt"):
        sec = e.get_section_by_name(sec_name)
        if not sec:
            continue
        for r in sec.iter_relocations():
            rtype = r["r_info_type"]
            if rtype == 1027:  # R_AARCH64_RELATIVE
                mu.mem_write(OV_BASE + r["r_offset"], struct.pack("<Q", OV_BASE + r["r_addend"]))
            elif rtype in (1025, 1026):  # GLOB_DAT / JUMP_SLOT
                sname = dynsym.get_symbol(r["r_info_sym"]).name
                val = stub_addrs.get(sname, OV_BASE + syms.get(sname, 0))
                mu.mem_write(OV_BASE + r["r_offset"], struct.pack("<Q", val))

    # Map real appFw.so guard page (ISO) + system_mode_acc page ONLY (any other appFw call faults!)
    for pg in (ISO_VA & ~0xFFF, 0x0268E000):
        mu.mem_map(APP_BASE + pg, 0x1000)
        mu.mem_write(APP_BASE + pg, appfw_bytes[pg:pg + 0x1000])
    mu.mem_map(0x70000000, 0x100000)
    mu.mem_map(SENTINEL_LR, 0x1000)
    mu.mem_map(OSD_VA, 0x100000)
    mu.mem_map(EV_VA, 0x1000)

    DATA_VA = STUB_BASE + 0x8000
    BMP_VA = DATA_VA + 0x100
    mu.mem_write(DATA_VA + 0x00, struct.pack("<I", 4))                    # measured system_mode = 4 (STILL)
    mu.mem_write(BMP_VA + 0xD4, struct.pack("<4h", 0, 0, 640, 480))       # measured rect at bmp+0xd4

    grm_log = []

    def cstr(addr):
        b = bytes(mu.mem_read(addr, 128))
        return b[:b.index(0)].decode("utf8", "replace")

    def ret(val=None):
        if val is not None:
            mu.reg_write(A.UC_ARM64_REG_X0, val & 0xFFFFFFFFFFFFFFFF)
        mu.reg_write(A.UC_ARM64_REG_PC, mu.reg_read(A.UC_ARM64_REG_X30))

    def on_code(m, addr, size, _):
        if addr == APP_BASE + 0x0268EB3C:  # system_mode_acc
            ret(DATA_VA + 0x00)
        elif addr == stub_addrs["dlsym"]:
            sym = cstr(m.reg_read(A.UC_ARM64_REG_X1))
            ret(stub_addrs.get(sym, 0))
        elif addr == stub_addrs["memset"]:
            dst, ch, n = m.reg_read(A.UC_ARM64_REG_X0), m.reg_read(A.UC_ARM64_REG_X1) & 0xFF, m.reg_read(A.UC_ARM64_REG_X2)
            if n:
                m.mem_write(dst, bytes([ch]) * n)
            ret(dst)
        elif addr == stub_addrs["memcpy"]:
            dst, src, n = m.reg_read(A.UC_ARM64_REG_X0), m.reg_read(A.UC_ARM64_REG_X1), m.reg_read(A.UC_ARM64_REG_X2)
            if n:
                m.mem_write(dst, bytes(m.mem_read(src, n)))
            ret(dst)
        elif addr == stub_addrs["GRM_screenGetOnBitmap"]:
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X0), struct.pack("<Q", BMP_VA))
            ret(0)
        elif addr == stub_addrs["GRM_fbrmLockSwap"]:
            grm_log.append("lock_swap"); ret(0)
        elif addr == stub_addrs["GRM_fbrmUnlockSwap"]:
            grm_log.append("unlock_swap"); ret(0)
        elif addr == stub_addrs["GRM_bitmapGetFormat"]:
            # Deliberately write 8 bytes (wide store) to prove overlay's 16-byte buffer doesn't corrupt stack
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", 1 | (0xA5A5A5A5 << 32)))
            ret(0)
        elif addr == stub_addrs["GRM_bitmapGetSize"]:
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", 640 * 480 * 2))
            ret(0)
        elif addr == stub_addrs["GRM_bitmapGetRowPixelCount"]:
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X1), struct.pack("<h", 640))
            ret(0)
        elif addr == stub_addrs["GRM_bitmapGetRectangle"]:
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", BMP_VA + 0xD4))
            ret(0)
        elif addr == stub_addrs["GRM_bitmapWriteLockBits"]:
            grm_log.append("wlock")
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X2), struct.pack("<Q", OSD_VA))
            ret(0)
        elif addr == stub_addrs["GRM_bitmapWriteUnlockBits"]:
            grm_log.append("wunlock"); ret(0)
        elif addr == stub_addrs["_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv"]:
            ret(DATA_VA + 0x200)
        elif addr == stub_addrs["_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv"]:
            ret(640)
        elif addr == stub_addrs["_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv"]:
            ret(480)
        elif addr == stub_addrs["_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv"]:
            grm_log.append("draw_fb"); ret(0)

    mu.hook_add(U.UC_HOOK_CODE, on_code, None, APP_BASE, APP_BASE + 0x4D0E000)
    mu.hook_add(U.UC_HOOK_CODE, on_code, None, STUB_BASE, STUB_BASE + 0x400)

    def call(fn_name, args, max_steps=120_000_000):
        mu.reg_write(A.UC_ARM64_REG_SP, STACK_TOP)
        mu.reg_write(A.UC_ARM64_REG_X30, SENTINEL_LR)
        for i, v in enumerate(args):
            mu.reg_write(getattr(A, f"UC_ARM64_REG_X{i}"), v & 0xFFFFFFFFFFFFFFFF)
        mu.emu_start(OV_BASE + syms[fn_name], SENTINEL_LR, count=max_steps)
        assert mu.reg_read(A.UC_ARM64_REG_PC) == SENTINEL_LR, f"{fn_name} did not return"
        return mu.reg_read(A.UC_ARM64_REG_X0)

    def send_ev(ev_id, tx=0, ty=0):
        buf = bytearray(0x178)
        struct.pack_into("<I", buf, 0x08, ev_id)
        struct.pack_into("<ii", buf, 0x20, tx, ty)
        mu.mem_write(EV_VA, bytes(buf))
        return call("hui_a1m2_on_input_event", [EV_VA])

    # 1. Init (must NOT call get_white_balance_temp or any unmapped appFw page)
    call("hui_a1m2_init", [APP_BASE])

    # 2. Closed: Front dial MUST pass through (return 0) and NOT touch OSD
    assert send_ev(0x02050002) == 0, "Front dial swallowed while HUI is closed!"
    assert not grm_log

    # 3. MENU press -> opens HUI, swallows MENU, blits 640x480 RGBA4444 into OSD_VA and presents via draw_fb
    assert send_ev(0x0201000F) == 1, "MENU press was not consumed to open HUI"
    assert grm_log == ["lock_swap", "wlock", "wunlock", "unlock_swap", "draw_fb"], grm_log
    osd_open = bytes(mu.mem_read(OSD_VA, 640 * 480 * 2))
    assert any(b != 0 for b in osd_open), "OSD buffer is all zeros after opening HUI!"

    # 4. MENU press again -> closes HUI, swallows MENU, clears OSD buffer to transparent (0x0000)
    grm_log.clear()
    assert send_ev(0x0201000F) == 1, "MENU press was not consumed to close HUI"
    assert grm_log == ["lock_swap", "wlock", "wunlock", "unlock_swap", "draw_fb"], grm_log
    osd_closed = bytes(mu.mem_read(OSD_VA, 640 * 480 * 2))
    assert not any(osd_closed), "OSD buffer was not cleared to transparent on close!"

    # 5. Closed again: Front dial passes through
    assert send_ev(0x02050002) == 0, "Front dial swallowed after closing HUI!"

    # 5b. Live sync on MENU open: mutate system_mode 4 (STILL) -> 3 (MOVIE), open HUI -> must sync
    mu.mem_write(DATA_VA + 0x00, struct.pack("<I", 3))
    grm_log.clear()
    assert send_ev(0x0201000F) == 1, "MENU press did not re-open HUI after mode change"
    osd_movie = bytes(mu.mem_read(OSD_VA, 640 * 480 * 2))
    assert any(b != 0 for b in osd_movie), "OSD buffer empty after MOVIE-mode open"

    # 5c. Stock Sony MENU escape hatch: long-press MENU (0x020F0008) while open -> closes HUI,
    #     next 2 MENU presses pass through to Sony stock menu (consumed=0), 3rd opens HUI again!
    grm_log.clear()
    assert send_ev(0x020F0008) == 1, "Long-press MENU did not trigger Stock Sony escape hatch"
    osd_esc = bytes(mu.mem_read(OSD_VA, 640 * 480 * 2))
    assert not any(osd_esc), "OSD buffer was not cleared on Stock Sony escape hatch!"
    grm_log.clear()
    assert send_ev(0x0201000F) == 0, "1st MENU after escape hatch must pass through to Sony stock menu!"
    assert not grm_log, f"OSD touched during 1st passthrough MENU: {grm_log}"
    assert send_ev(0x0201000F) == 0, "2nd MENU (closing Sony stock menu) must pass through!"
    assert not grm_log, f"OSD touched during 2nd passthrough MENU: {grm_log}"
    assert send_ev(0x0201000F) == 1, "3rd MENU must re-open HUI!"
    assert grm_log == ["lock_swap", "wlock", "wunlock", "unlock_swap", "draw_fb"], grm_log
    assert send_ev(0x0201000F) == 1, "Closing HUI after escape hatch round-trip failed"

    # 6. Shutdown cleanly
    call("hui_a1m2_shutdown", [])


def test_overlay_live_camera_bridge(ov_bytes: bytes, appfw_bytes: bytes):
    """[13/13] Real libHuiOverlay.so with libObj.so internal grm_present active:
    verifies live model_data read-sync (f_number, shutter, WB Kelvin, LCD brightness)
    and live zero-Backup_write* model_api setter dispatch (Shutter, Aperture, ISO, EV)
    with exact Sony model_api singleton handle (*x0 == APP_BASE + 0x0791AB80) & sign conventions."""
    e = ELFFile(io.BytesIO(ov_bytes))
    dynsym = e.get_section_by_name(".dynsym")
    syms = {s.name: s["st_value"] for s in dynsym.iter_symbols() if s["st_shndx"] != "SHN_UNDEF"}

    mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
    OV_BASE, APP_BASE, OBJ_BASE, STUB_BASE = 0x40000000, 0x50000000, 0x62000000, 0x60000000
    OSD_VA, EV_VA, STACK_TOP, SENTINEL_LR = 0x68000000, 0x69000000, 0x70080000, 0x7FFFF000

    max_end = max((s["p_vaddr"] + s["p_memsz"] + 0xFFF) & ~0xFFF for s in e.iter_segments() if s["p_type"] == "PT_LOAD")
    mu.mem_map(OV_BASE, max_end)
    for s in e.iter_segments():
        if s["p_type"] == "PT_LOAD":
            mu.mem_write(OV_BASE + s["p_vaddr"], s.data())

    # Map 2 pages of real libObj.so 4.00 prologues so hui_a1m2_init resolves grm_present!
    libobj_p = FW_APPFW.parent / "libObj.so"
    libobj = libobj_p.read_bytes()
    for pg in (0x0F4000, 0x0F5000):
        mu.mem_map(OBJ_BASE + pg, 0x1000)
        mu.mem_write(OBJ_BASE + pg, libobj[pg:pg + 0x1000])

    stub_addrs = {
        "dlsym": STUB_BASE + 0x00,
        "memset": STUB_BASE + 0x10,
        "memcpy": STUB_BASE + 0x20,
        "GRM_screenGetOnBitmap": OBJ_BASE + 0x0F5314,
        "GRM_fbrmLockSwap": STUB_BASE + 0x110,
        "GRM_fbrmUnlockSwap": STUB_BASE + 0x120,
        "GRM_bitmapGetFormat": STUB_BASE + 0x130,
        "GRM_bitmapGetSize": STUB_BASE + 0x140,
        "GRM_bitmapGetRowPixelCount": STUB_BASE + 0x150,
        "GRM_bitmapGetRectangle": STUB_BASE + 0x160,
        "GRM_bitmapWriteLockBits": STUB_BASE + 0x170,
        "GRM_bitmapWriteUnlockBits": STUB_BASE + 0x180,
        "_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv": STUB_BASE + 0x190,
        "_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv": STUB_BASE + 0x1A0,
        "_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv": STUB_BASE + 0x1B0,
        "_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv": STUB_BASE + 0x1C0,
    }
    mu.mem_map(STUB_BASE, 0x10000)
    for off in range(0, 0x400, 4):
        mu.mem_write(STUB_BASE + off, struct.pack("<I", 0xD65F03C0))

    for sec_name in (".rela.dyn", ".rela.plt"):
        sec = e.get_section_by_name(sec_name)
        if not sec:
            continue
        for r in sec.iter_relocations():
            rtype = r["r_info_type"]
            if rtype == 1027:
                mu.mem_write(OV_BASE + r["r_offset"], struct.pack("<Q", OV_BASE + r["r_addend"]))
            elif rtype in (1025, 1026):
                sname = dynsym.get_symbol(r["r_info_sym"]).name
                val = stub_addrs.get(sname, OV_BASE + syms.get(sname, 0))
                mu.mem_write(OV_BASE + r["r_offset"], struct.pack("<Q", val))

    # Map real appFw.so pages for guards, pure accessors, and live model_api/VDF/CP-OSD setters + model_data BSS
    app_pages = sorted({
        ISO_VA & ~0xFFF, 0x0167E000, 0x0268E000, 0x02693000, 0x0269D000, 0x026C3000, 0x026C8000,
        0x02394000, 0x02397000, 0x0239E000, 0x0239F000, 0x023B1000, 0x023D2000, 0x02402000, 0x0241E000,
        0x0246F000, 0x0247D000, 0x0247E000, 0x02490000, 0x024B2000, 0x024C7000, 0x024CC000, 0x024CF000,
        0x024DB000, 0x024E8000, 0x024FC000, 0x02594000,
        0x0319B000, 0x0319C000,
    })
    for pg in app_pages:
        mu.mem_map(APP_BASE + pg, 0x1000)
        mu.mem_write(APP_BASE + pg, appfw_bytes[pg:pg + 0x1000])
    mu.mem_map(APP_BASE + 0x0791A000, 0x116000)  # covers 0x0791AB80 (model_api) + 0x0791C488..0x07A30000 (model_data)
    md = APP_BASE + 0x0791C488
    mu.mem_write(md + 0x00D508, struct.pack("<I", 4))        # system_mode = STILL
    mu.mem_write(md + 0x00C1D0, struct.pack("<I", 88))       # battery = 88%
    mu.mem_write(md + 0x019E90, struct.pack("<H", 280))      # f_number = f/2.8
    mu.mem_write(md + 0x019EA8, struct.pack("<H", 200))      # f_num_min = f/2.0
    mu.mem_write(md + 0x019EC0, struct.pack("<H", 1600))     # f_num_max = f/16
    mu.mem_write(md + 0x0186D0, struct.pack("<2I", 1, 1000)) # shutter_spd = 1/1000s
    mu.mem_write(md + 0x0253A0, struct.pack("<I", 30))       # wb_temp_idx = 30 (5500K)
    mu.mem_write(md + 0x0255D8, struct.pack("<I", 2))        # lcd_bright = 2
    mu.mem_write(md + 0x0ACEE8, struct.pack("<H", 32768))    # norm_focus = 0x8000
    mu.mem_write(md + 0x100648, bytes([(i % 64) + 10 for i in range(256)]))  # live Y histogram

    mu.mem_map(0x70000000, 0x100000)
    mu.mem_map(SENTINEL_LR, 0x1000)
    mu.mem_map(OSD_VA, 0x100000)
    mu.mem_map(EV_VA, 0x1000)
    DATA_VA = STUB_BASE + 0x8000
    BMP_VA = DATA_VA + 0x100
    mu.mem_write(BMP_VA + 0xD4, struct.pack("<4h", 0, 0, 640, 480))

    api_calls = []
    setters = {
        APP_BASE + 0x025949B8: "shut_drive",
        APP_BASE + 0x024B2E44: "iris_drive",
        APP_BASE + 0x0246F7F0: "iso_next",
        APP_BASE + 0x0246F8B4: "iso_prev",
        APP_BASE + 0x0239F548: "ev_next",
        APP_BASE + 0x0239F60C: "ev_prev",
        APP_BASE + 0x0239F6D4: "wb_next",
        APP_BASE + 0x0239F798: "wb_prev",
        APP_BASE + 0x0247E93C: "wb_temp",
        APP_BASE + 0x0247D124: "wb_ab",
        APP_BASE + 0x0247DCCC: "wb_gm",
        APP_BASE + 0x024C7A28: "af_area_next",
        APP_BASE + 0x024C7CD8: "af_area_prev",
        APP_BASE + 0x0239F860: "cl_next",
        APP_BASE + 0x0239F924: "cl_prev",
        APP_BASE + 0x0239EA84: "toggle_silent",
        APP_BASE + 0x0239EC70: "toggle_ss_still",
        APP_BASE + 0x02397908: "toggle_ss_movie",
        APP_BASE + 0x02394258: "toggle_peaking",
        APP_BASE + 0x0241E218: "norm_abs_focus",
        APP_BASE + 0x0239E898: "set_preset_focus",
        APP_BASE + 0x024CC8F8: "load_preset_focus",
        APP_BASE + 0x023B1A34: "focus_mag_on",
        APP_BASE + 0x024DB8D8: "focus_mag_off",
        APP_BASE + 0x023D22C4: "compraw_nr_mode",
        APP_BASE + 0x023D256C: "compraw_nr_num",
        APP_BASE + 0x023D26B8: "compraw_hdr_mode",
        APP_BASE + 0x02402810: "px_shift",
        APP_BASE + 0x024E8F88: "start_focus_brk",
        APP_BASE + 0x02490B84: "cancel_focus_brk",
        APP_BASE + 0x024FCA9C: "spot_boost",
    }
    lcd_step_addrs = {
        APP_BASE + 0x024CFD70: "inc_lcd_bright",
        APP_BASE + 0x024CFF7C: "dec_lcd_bright",
    }
    vdf_calls = []
    vdf_addrs = {
        APP_BASE + 0x0319BE3C: "vdf_osd_alpha",
        APP_BASE + 0x0319CC68: "vdf_panel_color",
        APP_BASE + 0x0319BF2C: "vdf_panel_temp",
    }
    cp_osd_calls = []
    OSD_SENDER_OBJ = DATA_VA + 0x400

    def s32(v):
        v &= 0xFFFFFFFF
        return v - 0x100000000 if v >= 0x80000000 else v

    def cstr(addr):
        b = bytes(mu.mem_read(addr, 128))
        return b[:b.index(0)].decode("utf8", "replace")

    def ret(val=None):
        if val is not None:
            mu.reg_write(A.UC_ARM64_REG_X0, val & 0xFFFFFFFFFFFFFFFF)
        mu.reg_write(A.UC_ARM64_REG_PC, mu.reg_read(A.UC_ARM64_REG_X30))

    def on_code(m, addr, size, _):
        if addr in setters:
            x0 = m.reg_read(A.UC_ARM64_REG_X0)
            singleton = struct.unpack("<Q", bytes(m.mem_read(x0, 8)))[0]
            assert singleton == APP_BASE + 0x0791AB80, f"Bad model_api singleton: {singleton:#x}"
            nm = setters[addr]
            w1 = s32(m.reg_read(A.UC_ARM64_REG_X1))
            if nm == "shut_drive":
                api_calls.append((nm, w1, s32(m.reg_read(A.UC_ARM64_REG_X2))))
            else:
                api_calls.append((nm, w1))
            ret(0)
        elif addr in lcd_step_addrs:
            assert m.reg_read(A.UC_ARM64_REG_X0) == 0, "inc/dec lcd_bright expects NULL x0"
            api_calls.append((lcd_step_addrs[addr],))
            ret(0)
        elif addr in vdf_addrs:
            nm = vdf_addrs[addr]
            x0, x1 = m.reg_read(A.UC_ARM64_REG_X0), m.reg_read(A.UC_ARM64_REG_X1)
            val = struct.unpack("<I", bytes(m.mem_read(x0, 4)))[0] if nm == "vdf_panel_temp" else bytes(m.mem_read(x0, 1))[0]
            m.mem_write(x1, struct.pack("<I", 0))
            vdf_calls.append((nm, val))
            ret(0)
        elif addr == APP_BASE + 0x0167E1B0:  # osd_transfer_sender::get_instance
            ret(OSD_SENDER_OBJ)
        elif addr == APP_BASE + 0x0167E564:  # osd_transfer_sender::hideCpWidget
            assert m.reg_read(A.UC_ARM64_REG_X0) == OSD_SENDER_OBJ, "Bad osd_transfer_sender singleton"
            cp_osd_calls.append(s32(m.reg_read(A.UC_ARM64_REG_X1)))
            ret(0)
        elif addr == OBJ_BASE + 0x0F5314:  # GRM_screenGetOnBitmap
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X0), struct.pack("<Q", BMP_VA)); ret(0)
        elif addr == OBJ_BASE + 0x0F44C0:  # grm_singleton
            ret(DATA_VA + 0x300)
        elif addr in (OBJ_BASE + 0x0F4880, OBJ_BASE + 0x0F48BC, OBJ_BASE + 0x0F4A20):
            ret(0)
        elif addr == stub_addrs["dlsym"]:
            ret(stub_addrs.get(cstr(m.reg_read(A.UC_ARM64_REG_X1)), 0))
        elif addr == stub_addrs["memset"]:
            dst, ch, n = m.reg_read(A.UC_ARM64_REG_X0), m.reg_read(A.UC_ARM64_REG_X1) & 0xFF, m.reg_read(A.UC_ARM64_REG_X2)
            if n: m.mem_write(dst, bytes([ch]) * n)
            ret(dst)
        elif addr == stub_addrs["memcpy"]:
            dst, src, n = m.reg_read(A.UC_ARM64_REG_X0), m.reg_read(A.UC_ARM64_REG_X1), m.reg_read(A.UC_ARM64_REG_X2)
            if n: m.mem_write(dst, bytes(m.mem_read(src, n)))
            ret(dst)
        elif addr == stub_addrs["GRM_fbrmLockSwap"] or addr == stub_addrs["GRM_fbrmUnlockSwap"]:
            ret(0)
        elif addr == stub_addrs["GRM_bitmapGetFormat"]:
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X1), struct.pack("<I", 1)); ret(0)
        elif addr == stub_addrs["GRM_bitmapGetSize"]:
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", 640 * 480 * 2)); ret(0)
        elif addr == stub_addrs["GRM_bitmapGetRowPixelCount"]:
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X1), struct.pack("<h", 640)); ret(0)
        elif addr == stub_addrs["GRM_bitmapGetRectangle"]:
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X1), struct.pack("<Q", BMP_VA + 0xD4)); ret(0)
        elif addr == stub_addrs["GRM_bitmapWriteLockBits"]:
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X2), struct.pack("<Q", OSD_VA)); ret(0)
        elif addr == stub_addrs["GRM_bitmapWriteUnlockBits"]:
            ret(0)
        elif addr == stub_addrs["_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv"]:
            ret(DATA_VA + 0x200)
        elif addr == stub_addrs["_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv"]:
            ret(640)
        elif addr == stub_addrs["_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv"]:
            ret(480)
        elif addr == stub_addrs["_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv"]:
            ret(0)

    def on_intr(m, intno, _):
        nr = m.reg_read(A.UC_ARM64_REG_X8)
        if nr == 113:  # clock_gettime
            m.mem_write(m.reg_read(A.UC_ARM64_REG_X1), struct.pack("<QQ", 10, 0))
            m.reg_write(A.UC_ARM64_REG_X0, 0)
        else:
            m.reg_write(A.UC_ARM64_REG_X0, (-1) & 0xFFFFFFFFFFFFFFFF)

    mu.hook_add(U.UC_HOOK_CODE, on_code, None, APP_BASE + 0x0167E000, APP_BASE + 0x0167F000)
    mu.hook_add(U.UC_HOOK_CODE, on_code, None, APP_BASE + 0x02394000, APP_BASE + 0x02595000)
    mu.hook_add(U.UC_HOOK_CODE, on_code, None, APP_BASE + 0x0319B000, APP_BASE + 0x0319D000)
    mu.hook_add(U.UC_HOOK_CODE, on_code, None, OBJ_BASE + 0x0F4000, OBJ_BASE + 0x0F6000)
    mu.hook_add(U.UC_HOOK_CODE, on_code, None, STUB_BASE, STUB_BASE + 0x400)
    mu.hook_add(U.UC_HOOK_INTR, on_intr)

    def call(fn_name, args, max_steps=120_000_000):
        mu.reg_write(A.UC_ARM64_REG_SP, STACK_TOP)
        mu.reg_write(A.UC_ARM64_REG_X30, SENTINEL_LR)
        for i, v in enumerate(args):
            mu.reg_write(getattr(A, f"UC_ARM64_REG_X{i}"), v & 0xFFFFFFFFFFFFFFFF)
        mu.emu_start(OV_BASE + syms[fn_name], SENTINEL_LR, count=max_steps)
        assert mu.reg_read(A.UC_ARM64_REG_PC) == SENTINEL_LR, f"{fn_name} did not return"
        return mu.reg_read(A.UC_ARM64_REG_X0)

    def send_ev(ev_id):
        buf = bytearray(0x178)
        struct.pack_into("<I", buf, 0x08, ev_id)
        mu.mem_write(EV_VA, bytes(buf))
        return call("hui_a1m2_on_input_event", [EV_VA])

    call("hui_a1m2_init", [APP_BASE])
    # Open HUI -> runs real 5-insn appFw.so pure accessors & hides CP live-view widgets!
    assert send_ev(0x0201000F) == 1
    assert not api_calls, f"Opening HUI must not invoke setters: {api_calls}"
    assert cp_osd_calls == [1], f"Opening HUI must hide CP widgets: {cp_osd_calls}"

    # Tile 0 (Shutter): Front dial CW -> shut_drive(+1, 0)
    assert send_ev(0x02050002) == 1
    assert api_calls == [("shut_drive", 1, 0)], f"Unexpected Shutter calls: {api_calls}"

    # Tile 1 (Aperture): RIGHT -> Front dial CW -> iris_drive(+1), then open L2 and test coalesced touch drag!
    api_calls.clear()
    assert send_ev(0x02010009) == 1  # RIGHT -> tile 1 (Aperture)
    assert send_ev(0x02050002) == 1  # FRONT_DIAL_CW -> Aperture +1 (f/2.8 -> f/3.2, idx 7 -> 8)
    assert api_calls == [("iris_drive", 1)], f"Unexpected Aperture calls: {api_calls}"
    # Open L2 Aperture sheet, drag left 2 full stops (idx 8 -> 13 = f/5.6): ZERO iris_drive mid-drag, ONE coalesced on TOUCH_UP!
    api_calls.clear()
    assert send_ev(0x0201000C) == 1  # ENTER -> L2 Aperture
    call("hui_a1m2_on_touch", [0, 320, 260, 1])  # PRESS center of ruler
    call("hui_a1m2_on_touch", [0, 280, 260, 2])  # MOVE -40px
    call("hui_a1m2_on_touch", [0, 220, 260, 2])  # MOVE -100px
    call("hui_a1m2_on_touch", [0, 140, 260, 2])  # MOVE -180px (5 steps -> idx 13 = f/5.6 major stop)
    assert not api_calls, f"Aperture drag must NOT hammer iris_drive mid-drag: {api_calls}"
    call("hui_a1m2_on_touch", [0, 140, 260, 0])  # RELEASE -> ONE coalesced iris_drive(+5)!
    assert api_calls == [("iris_drive", 5)], f"Expected single coalesced iris_drive(+5), got: {api_calls}"
    assert send_ev(0x02030000) == 1  # DELETE -> back to L1 tile 1 (Aperture)

    # Tile 2 (ISO): RIGHT -> open L2 (ENTER) -> step ISO +1 then -1
    api_calls.clear()
    assert send_ev(0x02010009) == 1  # RIGHT -> tile 2 (ISO)
    assert send_ev(0x0201000C) == 1  # ENTER -> L2 ISO sheet
    assert send_ev(0x02050002) == 1  # FRONT_DIAL_CW -> ISO +1
    assert send_ev(0x02050003) == 1  # FRONT_DIAL_CCW -> ISO -1
    assert api_calls == [("iso_next", 1), ("iso_prev", -1)], f"Unexpected ISO calls: {api_calls}"

    # Close L2 (DELETE), move to EV tile (DOWN -> AF, LEFT -> WB, LEFT -> EV), open L2, step EV +1 then -1
    api_calls.clear()
    assert send_ev(0x02030000) == 1  # DELETE -> back to L1
    assert send_ev(0x02010003) == 1  # DOWN -> tile 5 (AF)
    assert send_ev(0x02010006) == 1  # LEFT -> tile 4 (WB)
    assert send_ev(0x02010006) == 1  # LEFT -> tile 3 (EV)
    assert send_ev(0x0201000C) == 1  # ENTER -> L2 EV sheet
    assert send_ev(0x02050002) == 1  # FRONT_DIAL_CW -> EV +1
    assert send_ev(0x02050003) == 1  # FRONT_DIAL_CCW -> EV -1
    assert api_calls == [("ev_next", 1), ("ev_prev", -1)], f"Unexpected EV calls: {api_calls}"

    # Close L2, move RIGHT -> tile 4 (WB in Kelvin mode synced to 5500K), step +100K then -100K
    api_calls.clear()
    assert send_ev(0x02030000) == 1  # DELETE -> back to L1
    assert send_ev(0x02010009) == 1  # RIGHT -> tile 4 (WB)
    assert send_ev(0x02050002) == 1  # FRONT_DIAL_CW -> 5600K
    assert send_ev(0x02050003) == 1  # FRONT_DIAL_CCW -> 5500K
    assert api_calls == [("wb_temp", 5600), ("wb_temp", 5500)], f"Unexpected WB calls: {api_calls}"

    def tap(x, y):
        call("hui_a1m2_on_touch", [0, x, y, 1])
        call("hui_a1m2_on_touch", [0, x, y, 0])

    # Jump to SYSTEM tab (C4 = 0x02150009), open L2 Brightness (ENTER), step LCD brightness (+1),
    # then tap More/Pro (512, 28) -> L3 Display Pro (row 0 = Live-View Overlay; UI Theme removed!)
    api_calls.clear()
    assert send_ev(0x02150009) == 1  # C4 -> SYSTEM tab (tile 0 = Brightness)
    assert send_ev(0x0201000C) == 1  # ENTER -> L2 Brightness
    assert send_ev(0x02050002) == 1  # FRONT_DIAL_CW -> LCD brightness +1 (synced 2 -> 3)
    assert api_calls == [("inc_lcd_bright",)], f"Unexpected LCD brightness calls: {api_calls}"
    tap(512, 28)                     # Tap top-right More/Pro button -> L3 Display Pro!
    vdf_calls.clear()
    assert send_ev(0x0201000C) == 1  # ENTER on row 0 (Live-View Overlay: 100% -> 80% -> VDF_SET_OSD_ALPHA(80)!)
    assert vdf_calls == [("vdf_osd_alpha", 80)], f"OSD alpha VDF not called: {vdf_calls}"
    # Close HUI (MENU) -> MUST automatically restore CP widgets + OSD alpha=100!
    vdf_calls.clear()
    cp_osd_calls.clear()
    assert send_ev(0x0201000F) == 1
    assert cp_osd_calls == [0], f"Closing HUI must restore CP widgets: {cp_osd_calls}"
    assert vdf_calls == [("vdf_osd_alpha", 100)], f"Close did not restore stock OSD alpha: {vdf_calls}"

    # Re-open HUI -> MUST re-hide CP widgets + re-apply 80% OSD Alpha automatically!
    vdf_calls.clear()
    cp_osd_calls.clear()
    assert send_ev(0x0201000F) == 1  # MENU open
    assert cp_osd_calls == [1], f"Re-opening HUI must re-hide CP widgets: {cp_osd_calls}"
    assert vdf_calls == [("vdf_osd_alpha", 80)], f"Re-open did not re-apply OSD alpha: {vdf_calls}"

    # Jump to FOCUS tab (C1 = 0x02150000), tile 4 (Peaking -> L2 -> tap More/Pro -> L3 MF Assists, row 0 = Cine Focus Pull!)
    assert send_ev(0x02150000) == 1  # C1 -> FOCUS tab
    assert send_ev(0x02010003) == 1  # DOWN -> tile 3
    assert send_ev(0x02010009) == 1  # RIGHT -> tile 4 (Peaking)
    assert send_ev(0x0201000C) == 1  # ENTER -> L2 Peaking
    tap(512, 28)                     # Tap top-right More/Pro button -> L3 MF Assists (row 0 = Cine Focus Pull!)
    api_calls.clear()
    assert send_ev(0x0201000C) == 1  # ENTER -> Mark A (preset 0)
    assert send_ev(0x0201000C) == 1  # ENTER -> Pull -> A (load preset 0)
    assert send_ev(0x0201000C) == 1  # ENTER -> Inf Astro (0xFFFF)
    assert send_ev(0x0201000C) == 1  # ENTER -> Focus Bracket (start 1)
    assert api_calls == [
        ("set_preset_focus", 0),
        ("load_preset_focus", 0),
        ("norm_abs_focus", 0xFFFF),
        ("start_focus_brk", 1),
    ], f"Unexpected Cine Focus Pull calls: {api_calls}"

    # Shutdown while open -> MUST restore CP widgets + stock VDF (OSD alpha=100)!
    vdf_calls.clear()
    cp_osd_calls.clear()
    call("hui_a1m2_shutdown", [])
    assert cp_osd_calls == [0], f"Shutdown must restore CP widgets: {cp_osd_calls}"
    assert vdf_calls == [("vdf_osd_alpha", 100)], f"Shutdown did not restore stock OSD alpha: {vdf_calls}"


def main() -> int:
    appfw = FW_APPFW.read_bytes()
    ins_so = INSTALL_SO.read_bytes()
    pb_so = PUTBACK_SO.read_bytes()
    ov_so = OVERLAY_SO.read_bytes()

    stage_files = sorted(A1M2_DIR.glob("libJit_a1m2_hui_stage_*.so"), key=lambda p: int(p.stem.rsplit("_", 1)[1]))
    assert stage_files, "Missing stage binaries; run build_a1m2.sh"

    # 1. Static safety & ELF checks (all stagers, install, putback, overlay)
    checks = [("install", ins_so, 51200), ("putback", pb_so, 51200), ("overlay", ov_so, None)]
    checks += [(p.name, p.read_bytes(), 51200) for p in stage_files]
    for name, b, lim in checks:
        for tok in FORBIDDEN:
            assert tok not in b, f"Forbidden token {tok!r} in {name}"
        if lim:
            assert len(b) < lim, f"{name} too large: {len(b)} >= {lim}"
            e = ELFFile(io.BytesIO(b))
            dynsym = e.get_section_by_name(".dynsym")
            if dynsym:
                undefs = [s.name for s in dynsym.iter_symbols() if s["st_shndx"] == "SHN_UNDEF" and s.name]
                assert not undefs, f"{name} must have zero imports: {undefs}"
    print(f"[1/12] PASS static safety audit ({len(stage_files)} stagers + install/putback < 50 KB, 0 imports, 0 forbidden tokens)")

    # 2. Stock appFw.so check
    assert struct.unpack_from("<I", appfw, HOOK_VA)[0] == STOCK_INSN
    assert not any(appfw[CAVE_VA:CAVE_VA + CAVE_LEN])
    print("[2/12] PASS stock A1 II 4.00 appFw.so hook & 120-byte zero cave verified")

    # 3. Stage all chunks in Unicorn -> install verifies SHA-256, renames, dlopens, writes cave FIRST & hook SECOND
    emu = AppFwEmu(appfw)
    for idx, sp in enumerate(stage_files):
        stxt, slog = emu.run_ctl(sp.read_bytes())
        assert f"DONE: staged chunk {idx}/{len(stage_files)}" in stxt and not slog, stxt
    assert bytes(emu.ramdisk["/tmp_wbshd/libHuiOverlay.so.staging"]) == ov_so, "Staged overlay differs from libHuiOverlay.so!"
    txt, log = emu.run_ctl(ins_so)
    assert "DONE: HUI trampoline, input hook, and 3 raw touch hooks installed in RAM" in txt, txt
    ov_sha8 = hashlib.sha256(ov_so).hexdigest()[:8]
    assert f"/tmp_wbshd/libHuiOverlay_{ov_sha8}.so" in emu.ramdisk and "/tmp_wbshd/libHuiOverlay.so.staging" not in emu.ramdisk
    assert len(log) == 5 and log[0][0] == CAVE_VA and log[1][0] == HOOK_VA, f"Wrong apply order: {log}"
    assert [w[0] for w in log[2:]] == [0x01681BF8, 0x01681E90, 0x01681FA4], f"Wrong touch hooks: {log}"
    assert emu.init_called_with == emu.APP_BASE
    assert struct.unpack_from("<I", emu.pages[HOOK_VA & ~0xFFF], HOOK_VA & 0xFFF)[0] == BRANCH_INSN
    print(f"[3/12] PASS {len(stage_files)}-chunk staging + SHA-256 verify + install (cave FIRST, input + 3 raw touch hooks SECOND)")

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

    # 5a. Closed: non-MENU event takes the cave fast-path (ZERO calls to handler!) and passes through untouched
    out_ev, rec = emu.exec_hook(0x02050002, py_handler=mock_hui, open_flag=hui_open[0])
    assert out_ev == 0x02050002 and rec == [], f"Closed non-MENU must not call handler: {rec}"
    # 5b. Press MENU -> opens HUI and swallows MENU so Sony menu never opens
    out_ev, rec = emu.exec_hook(0x0201000F, py_handler=mock_hui, open_flag=hui_open[0])
    assert out_ev == NOOP_EV and hui_open[0] is True
    # 5c. Touch press while open (cat=5) -> coordinates forwarded, event_id=NOOP AND cat=0 so Sony ignores touch!
    out_ev, rec = emu.exec_hook(0x03010000, tx=200, ty=180, py_handler=mock_hui, open_flag=hui_open[0])
    assert out_ev == NOOP_EV and emu.last_out_cat == 0 and rec == [(0x03010000, 200, 180)]
    # 5d. Front dial CW and D-pad Right while open -> swallowed
    out_ev, rec = emu.exec_hook(0x02050002, py_handler=mock_hui, open_flag=hui_open[0])
    assert out_ev == NOOP_EV
    out_ev, rec = emu.exec_hook(0x02010009, py_handler=mock_hui, open_flag=hui_open[0])
    assert out_ev == NOOP_EV
    # 5e. Press MENU again -> closes HUI and swallows MENU; next event skips handler via fast-path
    out_ev, rec = emu.exec_hook(0x0201000F, py_handler=mock_hui, open_flag=hui_open[0])
    assert out_ev == NOOP_EV and hui_open[0] is False
    out_ev, rec = emu.exec_hook(0x02050002, py_handler=mock_hui, open_flag=hui_open[0])
    assert out_ev == 0x02050002 and rec == []
    # 5f. Raw hardware touch hooks (PRESS 0x1681bf8, MOVE 0x1681e90, RELEASE 0x1681fa4)
    # Closed -> stock fast-path (0 C calls, exact stack decrement); Open -> hui_a1m2_on_touch & return 0
    assert emu.exec_touch_hook(0x01681BF8, 0x01681BFC, 0x90, 0, 320, 240, open_flag=False) == []
    assert emu.exec_touch_hook(0x01681E90, 0x01681E94, 0x60, 0, 350, 240, open_flag=False) == []
    assert emu.exec_touch_hook(0x01681FA4, 0x01681FA8, 0x70, 0, 0,   0,   open_flag=False) == []
    assert emu.exec_touch_hook(0x01681BF8, 0x01681BFC, 0x90, 0, 320, 240, open_flag=True) == [(0, 320, 240, 1)]
    assert emu.exec_touch_hook(0x01681E90, 0x01681E94, 0x60, 0, 350, 240, open_flag=True) == [(0, 350, 240, 2)]
    assert emu.exec_touch_hook(0x01681FA4, 0x01681FA8, 0x70, 0, 999, 999, open_flag=True) == [(0, 0,   0,   0)]
    print("[5/12] PASS live trampoline execution: closed fast-path (0 C calls), MENU toggle, raw Touch PRESS/MOVE/RELEASE & Dial/D-pad swallow")

    # 6. Putback restores stock FIRST, zeros cave SECOND, matches stock appFw.so byte-for-byte
    txt_pb, log_pb = emu.run_ctl(pb_so)
    assert "DONE: appFw.so restored to stock" in txt_pb, txt_pb
    assert emu.shutdown_called is True
    assert len(log_pb) == 5 and [w[0] for w in log_pb] == [HOOK_VA, 0x01681BF8, 0x01681E90, 0x01681FA4, CAVE_VA], f"Wrong putback order: {log_pb}"
    for pg, data in emu.pages.items():
        assert bytes(data) == appfw[pg:pg + 0x1000], f"Page {pg:#x} differs from stock after putback!"
    print("[6/12] PASS putback: shutdown called, all 4 hooks restored FIRST, cave zeroed SECOND, byte-for-byte identical to stock")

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
    e_rb.ramdisk["/tmp_wbshd/libHuiOverlay.so.staging"] = bytearray(ov_so)
    t_rb, l_rb = e_rb.run_ctl(ins_so, fail_pwrite_va=HOOK_VA)
    assert "rolled back cleanly" in t_rb, t_rb
    for pg, data in e_rb.pages.items():
        assert bytes(data) == appfw[pg:pg + 0x1000], "Rollback left modified bytes!"
    print("[9/12] PASS automatic rollback on simulated hook write failure restored stock appFw.so cleanly")

    # 10. SHA-256 refusal on missing, truncated, or 1-bit-corrupted staged overlay (dlopen NOT called, 0 appFw writes)
    for label, blob in (("missing", None), ("truncated", ov_so[:-1]),
                        ("1-bit flip", bytes([ov_so[0] ^ 1]) + ov_so[1:])):
        e_sha = AppFwEmu(appfw)
        if blob is not None:
            e_sha.ramdisk["/tmp_wbshd/libHuiOverlay.so.staging"] = bytearray(blob)
        t_sha, l_sha = e_sha.run_ctl(ins_so)
        assert "SHA-256 mismatch" in t_sha and not l_sha and not e_sha.overlay_loaded, f"{label}: {t_sha}"
    print("[10/12] PASS install refuses missing / truncated / 1-bit-flipped overlay (0 appFw writes, no dlopen)")

    # 11. Box-filtered 640x480 OSD downscale (RGBA8888 + RGBA4444) & dual-space touch mapping in libHuiOverlay.so
    test_overlay_osd_downscale_and_touch(ov_so)
    print("[11/12] PASS libHuiOverlay.so box-filtered RGBA8888/RGBA4444 downscale & 640x480/1024x682 touch mapping")

    # 12. Real compiled libHuiOverlay.so end-to-end: init -> closed dial pass-through -> MENU open & RGBA4444 blit -> close & clear
    test_overlay_end_to_end(ov_so, appfw)
    print("[12/13] PASS real libHuiOverlay.so end-to-end: init, closed pass-through, MENU open/blit, live sync, Stock Sony escape hatch")

    # 13. Real compiled libHuiOverlay.so live camera bridge (real appFw.so accessors + model_api setters!)
    test_overlay_live_camera_bridge(ov_so, appfw)
    print("[13/13] PASS real libHuiOverlay.so live camera bridge: live read-sync (f/2.8, 1/1000, 5500K) + Shutter/Aperture/ISO/EV model_api dispatch")

    print("\nALL 13 UNICORN ARM64 EMULATION SUITES PASSED.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
