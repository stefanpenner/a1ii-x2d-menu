#!/usr/bin/env python3
"""Verify every A1 II (ILCE-1M2) 4.00 address, event record, symbol, and guard byte
in x2d_menu/include/a1m2_400_hui_addrs.h directly against the extracted 4.00 binaries.

Usage:
  /Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python x2d_menu/tools/re_verify_a1m2_addrs.py
"""
import hashlib
import struct
import sys
from pathlib import Path
from elftools.elf.elffile import ELFFile

FW_BASE = Path("/Users/stef/src/ArcaneLantern/a1ii-work/extracted/a1m2_400/firmware.tar_unpacked/0700_part_image/dev/nflasha15_unpacked/lib")
APPFW_P = FW_BASE / "appFw.so"
LIBOBJ_P = FW_BASE / "libObj.so"

SEG1_DELTA = 0x10000

EVENT_CHECKS = [
    (0x03010000, 0x5390638, "EVENT_TOUCH_PRESS"),
    (0x03010001, 0x5390648, "EVENT_TOUCH_MOVE"),
    (0x03010002, 0x5390658, "EVENT_TOUCH_RELEASE"),
    (0x03010003, 0x5390668, "EVENT_TOUCH_FLICK"),
    (0x03010004, 0x5390678, "EVENT_TOUCH_LONG_PRESS"),
    (0x03010006, 0x5390698, "EVENT_TOUCH_DOUBLE_TAP"),
    (0x02010000, 0x5389358, "EVENT_INPUT_TACT_UP_ON"),
    (0x02010003, 0x5389388, "EVENT_INPUT_TACT_DOWN_ON"),
    (0x02010006, 0x53893b8, "EVENT_INPUT_TACT_LEFT_ON"),
    (0x02010009, 0x53893e8, "EVENT_INPUT_TACT_RIGHT_ON"),
    (0x0201000C, 0x5389418, "EVENT_INPUT_TACT_ENTER_ON"),
    (0x0201000F, 0x5389448, "EVENT_INPUT_TACT_MENU_ON"),
    (0x02020000, 0x5389618, "EVENT_INPUT_TACT_FN_ON"),
    (0x02020003, 0x5389648, "EVENT_INPUT_TACT_PLAY_ON"),
    (0x02030000, 0x5389668, "EVENT_INPUT_TACT_DELETE_ON"),
    (0x02050000, 0x53896b8, "EVENT_INPUT_OTHER_WHEEL_RIGHT"),
    (0x02050001, 0x53896c8, "EVENT_INPUT_OTHER_WHEEL_LEFT"),
    (0x02050002, 0x53896d8, "EVENT_INPUT_OTHER_WHEEL2_RIGHT"),
    (0x02050003, 0x53896e8, "EVENT_INPUT_OTHER_WHEEL2_LEFT"),
    (0x02050004, 0x53896f8, "EVENT_INPUT_OTHER_WHEEL3_RIGHT"),
    (0x02050005, 0x5389708, "EVENT_INPUT_OTHER_WHEEL3_LEFT"),
    (0x020F00BC, 0x538a588, "EVENT_FUNC_CUSTOM_NOT_SET_ON"),
    (0x02150000, 0x538af28, "EVENT_INPUT_KEY_TACT_CUSTOM_ON"),
    (0x02150003, 0x538af58, "EVENT_INPUT_KEY_TACT_CUSTOM2_ON"),
    (0x02150006, 0x538af88, "EVENT_INPUT_KEY_TACT_CUSTOM3_ON"),
    (0x02150009, 0x538afb8, "EVENT_INPUT_KEY_TACT_CUSTOM5_ON"),
]

LIBOBJ_SYMS = {
    "GRM_screenGetOnBitmap": 0x0F5314,
    "GRM_screenIsDirty": 0x0F52B0,
    "GRM_fbrmLockSwap": 0x0F53B8,
    "GRM_fbrmUnlockSwap": 0x0F53D4,
    "GRM_bitmapGetFormat": 0x0FD0D0,
    "GRM_bitmapGetSize": 0x0FD0BC,
    "GRM_bitmapGetRowPixelCount": 0x0FD32C,
    "GRM_bitmapGetRectangle": 0x0FD018,
    "GRM_bitmapGetPhysicalAddress": 0x0FD130,
    "GRM_bitmapReadLockBits": 0x0FD158,
    "GRM_bitmapReadUnlockBits": 0x0FD16C,
    "GRM_bitmapWriteLockBits": 0x0FD180,
    "GRM_bitmapWriteUnlockBits": 0x0FD194,
    "_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv": 0x1701B0,
    "_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv": 0x1701C0,
    "_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv": 0x1701C4,
    "_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv": 0x17151C,
}


def main() -> int:
    appfw = APPFW_P.read_bytes()
    libobj = LIBOBJ_P.read_bytes()

    assert len(appfw) == 94665016
    assert hashlib.sha256(appfw).hexdigest().startswith("d04cc70b41382a14")
    assert len(libobj) == 2893088
    assert hashlib.sha256(libobj).hexdigest().startswith("9e5dd2479083304f")

    # Hook guard words at 0x1d22164
    w0, w1, w2, w3 = struct.unpack_from("<4I", appfw, 0x1D22164)
    assert (w0, w1, w2, w3) == (0xD11203FF, 0xA9BA7BFD, 0x910003FD, 0xA90153F3)

    # Zero-tail cave 0x4d0d8b0..0x4d0e000
    assert not any(appfw[0x4D0D8B0:0x4D0E000]), "cave is not all zeros!"

    # Branch encoding verification: b 0x4d0d8b0 from 0x1d22164
    delta_words = (0x4D0D8B0 - 0x1D22164) >> 2
    assert (0x14000000 | (delta_words & 0x03FFFFFF)) == 0x14BFADD3

    # get_iso_sensitivity guard words
    gw = struct.unpack_from("<4I", appfw, 0x2C3A794)
    assert gw == (0xA9B57BFD, 0x910003FD, 0x9102A3A5, 0xA90153F3)

    # Event table records
    for ev_id, va, name in EVENT_CHECKS:
        i, n, s = struct.unpack_from("<IIQ", appfw, va - SEG1_DELTA)
        assert i == ev_id and n == len(name) + 1 and appfw[s:s + n] == name.encode() + b"\0", name

    # libObj.so dynamic symbols
    with open(LIBOBJ_P, "rb") as f:
        e = ELFFile(f)
        dynsym = {s.name: s["st_value"] for s in e.get_section_by_name(".dynsym").iter_symbols() if s["st_shndx"] != "SHN_UNDEF"}
    for sym, want_va in LIBOBJ_SYMS.items():
        assert dynsym.get(sym) == want_va, f"{sym}: got {dynsym.get(sym)} want {want_va:#x}"

    # All 4 internal libObj.so 4.00 prologues guarded by hui_a1m2_overlay.c
    libobj_internal = [
        ("grm_singleton",   0x0F44C0, (0xA9BE7BFD, 0x910003FD)),
        ("grm_set_freeze",  0x0F4880, (0xF9400400, 0x14000175)),
        ("grm_set_visible", 0x0F48BC, (0xA9BE7BFD, 0x910003FD)),
        ("grm_present",     0x0F4A20, (0xA9BA7BFD, 0x53001C21)),
    ]
    for name, va, want in libobj_internal:
        got = struct.unpack_from("<2I", libobj, va)
        assert got == want, f"libObj {name}@{va:#x}: got {[hex(x) for x in got]} want {[hex(x) for x in want]}"

    print(f"PASS: verified appFw.so (SHA256 d04cc70b...), libObj.so (SHA256 9e5dd247...), "
          f"{len(EVENT_CHECKS)} event records, {len(LIBOBJ_SYMS)} GRM/GraphicsEngine symbols, "
          f"hook guards, and 1872-byte zero cave.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
