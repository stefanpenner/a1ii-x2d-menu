#!/usr/bin/env python3
"""Verify every A1 II (ILCE-1M2) 4.00 address, event record, symbol, and guard byte
in x2d_menu/include/a1m2_400_hui_addrs.h directly against the extracted 4.00 binaries.

Usage:
  /Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python x2d_menu/tools/re_verify_a1m2_addrs.py
"""
import hashlib
import os
import struct
import sys
from pathlib import Path
from elftools.elf.elffile import ELFFile

APPFW_P = Path(os.environ.get("A1M2_FW_APPFW", "/Users/stef/src/ArcaneLantern/a1ii-work/extracted/a1m2_400/firmware.tar_unpacked/0700_part_image/dev/nflasha15_unpacked/lib/appFw.so"))
FW_BASE = APPFW_P.parent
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

    # Pure 5-instruction model_data accessors in appFw.so 4.00 (4 insns + ret 0xD65F03C0)
    appfw_accessors = [
        ("SYSTEM_MODE_ACC",    0x0268EB3C, (0xD0029460, 0xD29AA101, 0x91122000, 0x8B010000, 0xD65F03C0)),
        ("ACC_BATTERY",        0x0268E22C, (0xD0029460, 0xD2983A01, 0x91122000, 0x8B010000, 0xD65F03C0)),
        ("ACC_F_NUMBER",       0x02693E28, (0xB0029440, 0x91122000, 0x91406400, 0x913A4000, 0xD65F03C0)),
        ("ACC_F_NUM_MIN",      0x02693E50, (0xB0029440, 0x91122000, 0x91406400, 0x913AA000, 0xD65F03C0)),
        ("ACC_F_NUM_MAX",      0x02693E78, (0xB0029440, 0x91122000, 0x91406400, 0x913B0000, 0xD65F03C0)),
        ("ACC_SHUTTER_SPD",    0x026931AC, (0xB0029440, 0x91122000, 0x91406000, 0x911B4000, 0xD65F03C0)),
        ("ACC_EV_COMP",        0x02698ADC, (0x90029420, 0xB27927E1, 0x91122000, 0x8B010000, 0xD65F03C0)),
        ("ACC_WB_MODE",        0x02698F14, (0x90029420, 0x91122000, 0x91408000, 0x910E2000, 0xD65F03C0)),
        ("ACC_WB_TEMP_IDX",    0x0269DDA4, (0xF00293E0, 0x91122000, 0x91409400, 0x910E8000, 0xD65F03C0)),
        ("ACC_WB_BASE",        0x026A8624, (0x900293A0, 0x91122000, 0x9140C000, 0x912FE000, 0xD65F03C0)),
        ("ACC_ISO_PRIMARY",    0x0269FAB0, (0xB00293E0, 0x91122000, 0x91409C00, 0x9109A000, 0xD65F03C0)),
        ("ACC_ISO_ALT1",       0x0269FAD8, (0xB00293E0, 0x91122000, 0x91409C00, 0x910A4000, 0xD65F03C0)),
        ("ACC_ISO_MOVIE",      0x026A0280, (0x900293E0, 0x91122000, 0x91409C00, 0x91354000, 0xD65F03C0)),
        ("ACC_FOCUS_MODE",     0x0269911C, (0xF0029400, 0x91122000, 0x91408000, 0x91162000, 0xD65F03C0)),
        ("ACC_DRIVE_MODE",     0x0269D9E4, (0xF00293E0, 0x91122000, 0x91409000, 0x913C8000, 0xD65F03C0)),
        ("ACC_SHUTTER_TYPE",   0x0269790C, (0xB0029420, 0x91122000, 0x91407800, 0x913B4000, 0xD65F03C0)),
        ("ACC_SILENT_MODE",    0x02697A74, (0xB0029420, 0x91122000, 0x91407C00, 0x91002000, 0xD65F03C0)),
        ("ACC_METERING_MODE",  0x02698C44, (0x90029420, 0x91122000, 0x91408000, 0x91046000, 0xD65F03C0)),
        ("ACC_STEADYSHOT_ST",  0x02697F4C, (0xB0029420, 0x91122000, 0x91407C00, 0x9110A000, 0xD65F03C0)),
        ("ACC_CREATIVE_LOOK",  0x02699004, (0xF0029400, 0x91122000, 0x91408000, 0x91118000, 0xD65F03C0)),
        ("ACC_LCD_BRIGHT",     0x0269DFD4, (0xF00293E0, 0x91122000, 0x91409400, 0x91176000, 0xD65F03C0)),
        ("ACC_GRID_LINES",     0x026982BC, (0x90029420, 0x91122000, 0x91407C00, 0x911DA000, 0xD65F03C0)),
        ("ACC_PEAKING_LEVEL",  0x026997D4, (0xF0029400, 0x91122000, 0x91408000, 0x912C8000, 0xD65F03C0)),
        ("ACC_AIRPLANE_MODE",  0x0269AE00, (0xD0029400, 0x91122000, 0x91408400, 0x91388000, 0xD65F03C0)),
        ("ACC_MR_MODE",        0x026A7B84, (0xB00293A0, 0x91122000, 0x9140C000, 0x91096000, 0xD65F03C0)),
        ("ACC_MOVIE_FMT",      0x02695ABC, (0xF0029420, 0x91122000, 0x91407000, 0x912BE000, 0xD65F03C0)),
        ("ACC_HISTOGRAM_YRGB", 0x026C8464, (0x900292A0, 0x91122000, 0x91440000, 0x91192000, 0xD65F03C0)),
        ("ACC_NORM_FOCUS_POS", 0x026C3B98, (0xB00292C0, 0x91122000, 0x9142B000, 0x913BA000, 0xD65F03C0)),
        ("ACC_PX_SHIFT",       0x02697984, (0xB0029420, 0x91122000, 0x91407800, 0x913CC000, 0xD65F03C0)),
        ("ACC_COMPRAW_NR",     0x026979AC, (0xB0029420, 0x91122000, 0x91407800, 0x913D4000, 0xD65F03C0)),
        ("ACC_COMPRAW_HDR",    0x02697A24, (0xB0029420, 0x91122000, 0x91407800, 0x913F0000, 0xD65F03C0)),
    ]
    for name, va, want in appfw_accessors:
        got = struct.unpack_from("<5I", appfw, va)
        assert got == want, f"appFw {name}@{va:#x}: got {[hex(x) for x in got]} want {[hex(x) for x in want]}"

    # Zero-Backup_write live RAM setter prologues in appFw.so 4.00 (all 6-hop BFS audited)
    api1 = (0xA9BA7BFD, 0xD2800022, 0x910003FD, 0xF90013F5)
    api0 = (0xA9BC7BFD, 0xD2800002, 0xD2800001, 0x910003FD)
    appfw_setters = [
        ("API_SET_SHUT_DRIVE",       0x025949B8, (0xA9B97BFD, 0x910003FD, 0xF90013F5, 0xAA0003F5)),
        ("API_SET_IRIS_DRIVE",       0x024B2E44, api1),
        ("API_ISO_NEXT",             0x0246F7F0, api1),
        ("API_ISO_PREV",             0x0246F8B4, api1),
        ("API_EV_NEXT",              0x0239F548, api1),
        ("API_EV_PREV",              0x0239F60C, api1),
        ("API_WB_NEXT",              0x0239F6D4, api1),
        ("API_WB_PREV",              0x0239F798, api1),
        ("API_SET_WB_TEMP",          0x0247E93C, api1),
        ("API_SET_WB_AB",            0x0247D124, api1),
        ("API_SET_WB_GM",            0x0247DCCC, api1),
        ("API_AF_AREA_NEXT",         0x024C7A28, api1),
        ("API_AF_AREA_PREV",         0x024C7CD8, api1),
        ("API_CREATIVE_LOOK_NEXT",   0x0239F860, api1),
        ("API_CREATIVE_LOOK_PREV",   0x0239F924, api1),
        ("API_TOGGLE_SILENT",        0x0239EA84, api0),
        ("API_TOGGLE_STEADY_STILL",  0x0239EC70, api0),
        ("API_TOGGLE_STEADY_MOVIE",  0x02397908, api0),
        ("API_TOGGLE_PEAKING",       0x02394258, api0),
        ("INC_LCD_BRIGHT",           0x024CFD70, (0xA9B87BFD, 0x910003FD, 0xA90363F7, 0x910123B7)),
        ("DEC_LCD_BRIGHT",           0x024CFF7C, (0xA9B87BFD, 0x910003FD, 0xA90363F7, 0x910123B7)),
        ("API_SET_NORM_ABS_FOCUS",   0x0241E218, api1),
        ("API_SET_NORM_REL_FOCUS",   0x0241E540, api1),
        ("API_SET_PRESET_FOCUS",     0x0239E898, api1),
        ("API_LOAD_PRESET_FOCUS",    0x024CC8F8, api1),
        ("API_FOCUS_MAG_X3X6",       0x023B1A34, api0),
        ("API_FOCUS_MAG_OFF",        0x024DB8D8, api0),
        ("API_SET_COMPRAW_NR_MODE",  0x023D22C4, api1),
        ("API_SET_COMPRAW_NR_NUM",   0x023D256C, api1),
        ("API_SET_COMPRAW_HDR_MODE", 0x023D26B8, api1),
        ("API_SET_PX_SHIFT",         0x02402810, api1),
        ("API_START_FOCUS_BRACKET",  0x024E8F88, api1),
        ("API_CANCEL_FOCUS_BRACKET", 0x02490B84, api0),
        ("API_HOLD_SPOT_BOOST",      0x024FCA9C, api1),
        ("VDF_SET_OSD_ALPHA",        0x0319BE3C, (0xA9BD7BFD, 0x910003FD, 0xF9000BF3, 0xAA0103F3)),
        ("VDF_SET_PANEL_COLOR",      0x0319CC68, (0xA9BD7BFD, 0x528401A2, 0x910003FD, 0xF9000BF3)),
        ("VDF_SET_PANEL_COLOR_TEMP", 0x0319BF2C, (0xB9400002, 0x7100145F, 0x54000061, 0xB900003F)),
        ("OSD_SENDER_GET_INST",      0x0167E1B0, (0xA9BD7BFD, 0x910003FD, 0xA90153F3, 0xB0021ED3)),
        ("OSD_SENDER_HIDE_CP",       0x0167E564, (0xA9BE7BFD, 0x910003FD, 0xF9000BF3, 0xAA0003F3)),
    ]
    for name, va, want in appfw_setters:
        got = struct.unpack_from("<4I", appfw, va)
        assert got == want, f"appFw {name}@{va:#x}: got {[hex(x) for x in got]} want {[hex(x) for x in want]}"

    print(f"PASS: verified appFw.so (SHA256 d04cc70b...), libObj.so (SHA256 9e5dd247...), "
          f"{len(EVENT_CHECKS)} event records, {len(LIBOBJ_SYMS)} GRM/GraphicsEngine symbols, "
          f"{len(appfw_accessors)} pure accessors, {len(appfw_setters)} live setters, "
          f"hook guards, and 1872-byte zero cave.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
