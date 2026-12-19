#!/usr/bin/env python3
"""Automated Sony BIONZ XR firmware address & safety mapper for x2d_menu.

Given an extracted Sony BIONZ XR firmware directory (containing appFw.so and libObj.so),
discovers and audits every hook, event record, libObj GRM symbol/internal function,
pure 5-instruction model_data accessor, and 0-Backup_write* model_api/VDF setter,
then writes x2d_menu/bodies/<body_id>/addrs.json.

Usage:
  python x2d_menu/tools/discover_body.py --body a1m2_400 --check-only
  python x2d_menu/tools/discover_body.py --body a1_400 --write
  python x2d_menu/tools/discover_body.py --body a7r5_400 --write
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
from collections import deque
from pathlib import Path
from typing import Any

import capstone
from elftools.elf.elffile import ELFFile

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "bodies"))
import registry as R  # noqa: E402

MD = capstone.Cs(capstone.CS_ARCH_ARM64, capstone.CS_MODE_ARM)
ARM64_RET = 0xD65F03C0

WANT_LIBOBJ_SYMS = [
    "GRM_screenGetOnBitmap", "GRM_screenIsDirty", "GRM_fbrmLockSwap", "GRM_fbrmUnlockSwap",
    "GRM_bitmapGetFormat", "GRM_bitmapGetSize", "GRM_bitmapGetRowPixelCount", "GRM_bitmapGetRectangle",
    "GRM_bitmapGetPhysicalAddress", "GRM_bitmapReadLockBits", "GRM_bitmapReadUnlockBits",
    "GRM_bitmapWriteLockBits", "GRM_bitmapWriteUnlockBits",
    "_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv",
    "_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv",
    "_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv",
    "_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv",
]

EVENT_SYM_MAP = [
    ("EV_NOOP_NOT_SET", "EVENT_FUNC_CUSTOM_NOT_SET_ON"),
    ("EV_TOUCH_PRESS", "EVENT_TOUCH_PRESS"),
    ("EV_TOUCH_MOVE", "EVENT_TOUCH_MOVE"),
    ("EV_TOUCH_RELEASE", "EVENT_TOUCH_RELEASE"),
    ("EV_TOUCH_FLICK", "EVENT_TOUCH_FLICK"),
    ("EV_TOUCH_LONG_PRESS", "EVENT_TOUCH_LONG_PRESS"),
    ("EV_TOUCH_DOUBLE_TAP", "EVENT_TOUCH_DOUBLE_TAP"),
    ("EV_KEY_UP_ON", "EVENT_INPUT_TACT_UP_ON"),
    ("EV_KEY_UP_REPEAT", "EVENT_INPUT_TACT_UP_REPEAT"),
    ("EV_KEY_DOWN_ON", "EVENT_INPUT_TACT_DOWN_ON"),
    ("EV_KEY_DOWN_REPEAT", "EVENT_INPUT_TACT_DOWN_REPEAT"),
    ("EV_KEY_LEFT_ON", "EVENT_INPUT_TACT_LEFT_ON"),
    ("EV_KEY_LEFT_REPEAT", "EVENT_INPUT_TACT_LEFT_REPEAT"),
    ("EV_KEY_RIGHT_ON", "EVENT_INPUT_TACT_RIGHT_ON"),
    ("EV_KEY_RIGHT_REPEAT", "EVENT_INPUT_TACT_RIGHT_REPEAT"),
    ("EV_KEY_ENTER_ON", "EVENT_INPUT_TACT_ENTER_ON"),
    ("EV_KEY_MENU_ON", "EVENT_INPUT_TACT_MENU_ON"),
    ("EV_KEY_MENU_OFF", "EVENT_INPUT_TACT_MENU_OFF"),
    ("EV_KEY_MENU_LONG", "EVENT_INPUT_TACT_MENU_LONG_PRESS"),
    ("EV_JOY_UP_ON", "EVENT_INPUT_TACT_MULTI_SELECTOR_UP_ON"),
    ("EV_JOY_DOWN_ON", "EVENT_INPUT_TACT_MULTI_SELECTOR_DOWN_ON"),
    ("EV_JOY_LEFT_ON", "EVENT_INPUT_TACT_MULTI_SELECTOR_LEFT_ON"),
    ("EV_JOY_RIGHT_ON", "EVENT_INPUT_TACT_MULTI_SELECTOR_RIGHT_ON"),
    ("EV_JOY_ENTER_ON", "EVENT_INPUT_TACT_MULTI_SELECTOR_ENTER_ON"),
    ("EV_KEY_FN_ON", "EVENT_INPUT_TACT_FN_ON"),
    ("EV_KEY_PLAY_ON", "EVENT_INPUT_TACT_PLAY_ON"),
    ("EV_KEY_DELETE_ON", "EVENT_INPUT_TACT_DELETE_ON"),
    ("EV_KEY_C1_ON", "EVENT_INPUT_KEY_TACT_CUSTOM_ON"),
    ("EV_KEY_C2_ON", "EVENT_INPUT_KEY_TACT_CUSTOM2_ON"),
    ("EV_KEY_C3_ON", "EVENT_INPUT_KEY_TACT_CUSTOM3_ON"),
    ("EV_KEY_C4_ON", "EVENT_INPUT_KEY_TACT_CUSTOM5_ON"),
    ("EV_KEY_C5_ON", "EVENT_INPUT_KEY_TACT_CUSTOM6_ON"),
    ("EV_WHEEL_RIGHT", "EVENT_INPUT_OTHER_WHEEL_RIGHT"),
    ("EV_WHEEL_LEFT", "EVENT_INPUT_OTHER_WHEEL_LEFT"),
    ("EV_FRONT_DIAL_RIGHT", "EVENT_INPUT_OTHER_WHEEL2_RIGHT"),
    ("EV_FRONT_DIAL_LEFT", "EVENT_INPUT_OTHER_WHEEL2_LEFT"),
    ("EV_REAR_DIAL_RIGHT", "EVENT_INPUT_OTHER_WHEEL3_RIGHT"),
    ("EV_REAR_DIAL_LEFT", "EVENT_INPUT_OTHER_WHEEL3_LEFT"),
    ("EV_REAR_DIAL_L_RIGHT", "EVENT_INPUT_OTHER_WHEEL2_SUB_RIGHT"),
    ("EV_REAR_DIAL_L_LEFT", "EVENT_INPUT_OTHER_WHEEL2_SUB_LEFT"),
]

# Canonical model_api profiler names for our public RAM setters
API_SETTER_NAMES = [
    ("API_SET_SHUT_DRIVE", "api2", "set_shut_drive_seq"),
    ("API_SET_IRIS_DRIVE", "api1", "set_iris_drive_seq"),
    ("API_ISO_NEXT", "api1", "iso_sensitivity_next_seq"),
    ("API_ISO_PREV", "api1", "iso_sensitivity_prev_seq"),
    ("API_EV_NEXT", "api1", "exposure_compensation_next_seq"),
    ("API_EV_PREV", "api1", "exposure_compensation_prev_seq"),
    ("API_WB_NEXT", "api1", "white_balance_next_seq"),
    ("API_WB_PREV", "api1", "white_balance_prev_seq"),
    ("API_SET_WB_TEMP", "api1", "set_white_balance_adjust_each_value_temp"),
    ("API_SET_WB_AB", "api1", "set_white_balance_adjust_each_value_ab"),
    ("API_SET_WB_GM", "api1", "set_white_balance_adjust_each_value_gm"),
    ("API_AF_AREA_NEXT", "api1", "set_autofocus_area_contrast_detect_af_next_seq"),
    ("API_AF_AREA_PREV", "api1", "set_autofocus_area_contrast_detect_af_prev_seq"),
    ("API_CREATIVE_LOOK_NEXT", "api1", "set_creative_style_plus_next_seq"),
    ("API_CREATIVE_LOOK_PREV", "api1", "set_creative_style_plus_prev_seq"),
    ("API_TOGGLE_SILENT", "api0", "toggle_set_silent_mode_seq"),
    ("API_TOGGLE_STEADY_STILL", "api0", "toggle_set_still_steadyshot_seq"),
    ("API_TOGGLE_STEADY_MOVIE", "api0", "toggle_steadyshot_movie_seq"),
    ("API_TOGGLE_PEAKING", "api0", "toggle_peaking_display_seq"),
    ("API_SET_NORM_ABS_FOCUS", "api1", "set_normalized_absolute_focus_position"),
    ("API_SET_NORM_REL_FOCUS", "api1", "set_normalized_relative_focus_position"),
    ("API_SET_PRESET_FOCUS", "api1", "set_preset_focus_zoom_seq"),
    ("API_LOAD_PRESET_FOCUS", "api1", "load_preset_focus_zoom_seq"),
    ("API_FOCUS_MAG_X3X6", "api0", "focus_magnifier_x3x6"),
    ("API_FOCUS_MAG_OFF", "api0", "focus_magnifier_off"),
    ("API_SET_COMPRAW_NR_MODE", "api1", "set_compraw_nr_shoot_mode"),
    ("API_SET_COMPRAW_NR_NUM", "api1", "set_compraw_nr_shoot_shooting_number"),
    ("API_SET_COMPRAW_HDR_MODE", "api1", "set_compraw_hdr_shoot_mode"),
    ("API_SET_PX_SHIFT", "api1", "set_px_shift_multi_shoot"),
    ("API_START_FOCUS_BRACKET", "api1", "start_focus_bracket_seq"),
    ("API_CANCEL_FOCUS_BRACKET", "api0", "cancel_focus_bracket_seq"),
    ("API_HOLD_SPOT_BOOST", "api1", "hold_spot_boost_shooting"),
]

# Detail setters directly referenced by model_api wrappers
DETAIL_SETTER_NAMES = [
    ("SET_WB_TEMP", "set_white_balance_adjust_each_value_temp"),
    ("SET_WB_AB", "set_white_balance_adjust_each_value_ab"),
    ("SET_WB_GM", "set_white_balance_adjust_each_value_gm"),
    ("INC_LCD_BRIGHT", "increment_lcd_brightness"),
    ("DEC_LCD_BRIGHT", "decrement_lcd_brightness"),
]

# Pure 5-instruction model_data accessors mapped via the Nth pure-accessor BL inside a named model_api detail fn
ACCESSOR_VIA_API = [
    ("SYSTEM_MODE", "get_audio_level", 0),
    ("BATTERY", "get_battery_status_for_cleaning_mode", 0),
    ("WB_BASE", "get_white_balance_adjust_each_value_temp", 0),
    ("WB_MODE", "get_white_balance_adjust_each_value_temp", 1),
    ("WB_TEMP_IDX", "get_white_balance_adjust_each_value_temp", 2),
    ("F_NUMBER", "get_iris_steps_from_current", 0),
    ("F_NUM_MIN", "get_iris_steps_from_current", 1),
    ("F_NUM_MAX", "get_iris_steps_from_current", 2),
    ("LCD_BRIGHT", "increment_lcd_brightness", 0),
    ("SHUTTER_TYPE", "set_shutter_type_seq", 0),
    ("SILENT_MODE", "set_silent_mode", 0),
    ("METERING_MODE", "set_metering_mode_seq", 0),
    ("STEADYSHOT_STILL", "set_still_steadyshot_seq", 0),
    ("GRID_LINES", "set_grid_line_display_seq", 0),
    ("PEAKING_LEVEL", "peaking_level_seq", 0),
    ("CREATIVE_LOOK", "set_creative_style_plus", 0),
    ("EV_COMP", "exposure_compensation_seq", 0),
    ("FOCUS_MODE", "is_current_focus_mode_AF", 0),
    ("DRIVE_MODE", "set_drive_mode_seq", 0),
    ("MR_MODE", "is_auto_exposure_mode", 1),
    ("MOVIE_FMT", "set_movie_rec_frame_rate", 0),
    ("AIRPLANE_MODE", "bluetooth_network_reset_done", 0),
    ("NORM_FOCUS_POS", "set_normalized_absolute_focus_position", 0),
    ("PX_SHIFT", "set_px_shift_multi_shoot", 0),
    ("COMPRAW_NR", "set_compraw_nr_shoot_mode", 0),
    ("COMPRAW_HDR", "set_compraw_hdr_shoot_mode", 0),
    ("ISO_PRIMARY", "set_iso_gain_ei_abs", 0),
    ("ISO_ALT1", "set_target_display", 0),
    ("ISO_MOVIE", "set_select_lut_hdr", 0),
]

FORBIDDEN_PLT_SUBSTRINGS = (
    "Backup_write", "Backup_sync", "Backup_save", "mkdosfs", "pformat", "reboot", "poweroff",
)
FORBIDDEN_PLT_EXACT = {"system", "popen", "execve", "execvp"}


def h(v: int) -> str:
    return f"0x{v:08X}"


def u32s(buf: bytes, off: int, n: int) -> list[str]:
    return [f"0x{w:08X}" for w in struct.unpack_from(f"<{n}I", buf, off)]


def dis1(buf: bytes, off: int) -> str:
    i = next(MD.disasm(buf[off:off + 4], off))
    return f"{i.mnemonic} {i.op_str}".strip()


class AppFwIndex:
    def __init__(self, path: Path):
        self.path = path
        self.data = path.read_bytes()
        with open(path, "rb") as f:
            e = ELFFile(f)
            loads = [s for s in e.iter_segments() if s["p_type"] == "PT_LOAD"]
            self.s0, self.s1 = loads[0], loads[1]
            self.seg0_end = self.s0["p_filesz"]
            self.seg1_off = self.s1["p_offset"]
            self.seg1_va = self.s1["p_vaddr"]
            self.seg1_delta = self.seg1_va - self.seg1_off
            self.seg1_end_va = self.seg1_va + self.s1["p_memsz"]
            text = e.get_section_by_name(".text")
            ro = e.get_section_by_name(".rodata")
            self.tlo = text["sh_addr"]
            self.thi = self.tlo + text["sh_size"]
            self.rlo = ro["sh_addr"]
            self.rhi = self.rlo + ro["sh_size"]
            dynsym = e.get_section_by_name(".dynsym")
            plt = e.get_section_by_name(".plt")["sh_addr"]
            self.plt_by_name: dict[str, int] = {}
            self.plt_by_va: dict[int, str] = {}
            for idx, r in enumerate(e.get_section_by_name(".rela.plt").iter_relocations()):
                nm = dynsym.get_symbol(r["r_info_sym"]).name
                pva = plt + 0x20 + idx * 0x10
                self.plt_by_name[nm] = pva
                self.plt_by_va[pva] = nm
            self.relocs = {
                r["r_offset"]: r["r_addend"]
                for r in e.get_section_by_name(".rela.dyn").iter_relocations()
                if r["r_info_type"] == 1027
            }
        self.words = struct.unpack_from(f"<{(self.thi - self.tlo)//4}I", self.data, self.tlo)
        # Pre-index all BL calls (target -> [caller_pc]) in a single linear pass
        self.bls_to: dict[int, list[int]] = {}
        for idx, w in enumerate(self.words):
            if (w & 0xFC000000) == 0x94000000:
                imm = w & 0x03FFFFFF
                if imm & 0x02000000:
                    imm -= 0x04000000
                pc = self.tlo + idx * 4
                tgt = pc + imm * 4
                self.bls_to.setdefault(tgt, []).append(pc)

    def va_to_off(self, va: int) -> int:
        return va if va < self.seg0_end else va - self.seg1_delta

    def word_at(self, va: int) -> int:
        return struct.unpack_from("<I", self.data, va)[0]

    def find_string(self, s: bytes) -> int | None:
        idx = self.data.find(s + b"\x00", self.rlo, self.rhi)
        return idx if idx >= 0 else None

    def find_adrp_add_xrefs(self, target_va: int) -> list[int]:
        t_page = target_va & ~0xFFF
        t_off = target_va & 0xFFF
        hits = []
        for idx, w in enumerate(self.words):
            if (w & 0x9F000000) == 0x90000000:
                pc = self.tlo + idx * 4
                imm = (((w >> 5) & 0x7FFFF) << 2) | ((w >> 29) & 3)
                if imm & (1 << 20):
                    imm -= (1 << 21)
                if (pc & ~0xFFF) + (imm << 12) == t_page:
                    rd = w & 31
                    for k in range(1, min(8, len(self.words) - idx)):
                        w2 = self.words[idx + k]
                        if (w2 & 0xFFC00000) == 0x91000000 and ((w2 >> 5) & 31) == rd and ((w2 >> 10) & 0xFFF) == t_off:
                            hits.append(pc)
                            break
        return hits

    def find_func_start(self, pc: int, max_back: int = 0x800) -> int:
        """Walk backward to the enclosing function's entry (stp x29,x30,[sp,#-N]! + optional preceding sub sp)."""
        best = pc
        for back in range(0, min(max_back, pc - self.tlo), 4):
            va = pc - back
            w = self.word_at(va)
            if (w & 0xFFE07FFF) == 0xA9A07BFD:  # stp x29, x30, [sp, #-N]!
                if va >= self.tlo + 4:
                    prev = self.word_at(va - 4)
                    if (prev & 0xFF0003FF) == 0xD10003FF:  # sub sp, sp, #imm
                        return va - 4
                return va
        return best

    def is_pure_5insn_accessor(self, va: int) -> tuple[bool, int]:
        """Check if `va` is a pure 5-instruction model_data address-arithmetic accessor ending in RET.
        Returns (ok, target_va_or_0)."""
        if not (self.tlo <= va <= self.thi - 20):
            return False, 0
        ws = struct.unpack_from("<5I", self.data, va)
        if ws[4] != ARM64_RET:
            return False, 0
        # Must begin with ADRP x0, page
        if (ws[0] & 0x9F00001F) != 0x90000000:
            return False, 0
        # Emulate the 4 pure arithmetic insns on x0, x1
        ins = list(MD.disasm(self.data[va:va + 20], va))
        if len(ins) != 5 or ins[4].mnemonic != "ret":
            return False, 0
        regs = {"x0": 0, "x1": 0, "w0": 0, "w1": 0}
        for i in ins[:4]:
            if i.mnemonic == "adrp":
                r, imm = i.op_str.split(", ")
                regs[r] = int(imm.lstrip("#"), 16)
            elif i.mnemonic == "mov" and ", #" in i.op_str:
                r, imm = i.op_str.split(", ")
                v = int(imm.lstrip("#"), 0)
                regs[r] = v & 0xFFFFFFFF if r.startswith("w") else v
                if r == "w1":
                    regs["x1"] = regs["w1"]
            elif i.mnemonic == "add":
                parts = [x.strip() for x in i.op_str.split(",")]
                if len(parts) == 3 and parts[2].startswith("#"):
                    regs[parts[0]] = regs.get(parts[1], 0) + int(parts[2].lstrip("#"), 0)
                elif len(parts) == 4 and parts[3] == "lsl #12":
                    regs[parts[0]] = regs.get(parts[1], 0) + (int(parts[2].lstrip("#"), 0) << 12)
                elif len(parts) == 3 and parts[2] in regs:
                    regs[parts[0]] = regs.get(parts[1], 0) + regs[parts[2]]
                else:
                    return False, 0
            else:
                return False, 0
        out_va = regs["x0"]
        return (self.seg1_va <= out_va < self.seg1_end_va), out_va

    def func_bls(self, va: int, max_ins: int = 200) -> list[int]:
        """Return ordered BL targets inside a single function starting at va."""
        out = []
        base_idx = (va - self.tlo) // 4
        for k in range(min(max_ins, len(self.words) - base_idx)):
            w = self.words[base_idx + k]
            if k > 0 and (w & 0xFFE07FFF) == 0xA9A07BFD:
                break
            if (w & 0xFC000000) == 0x94000000:
                imm = w & 0x03FFFFFF
                if imm & 0x02000000:
                    imm -= 0x04000000
                out.append(va + k * 4 + imm * 4)
        return out

    def audit_zero_forbidden(self, start_va: int, max_hops: int = 6) -> list[str]:
        """6-hop BFS over BL/B targets checking for forbidden PLT symbols (Backup_write*, format, reboot)."""
        seen = {start_va}
        q = deque([(start_va, 0)])
        bad_hits = []
        while q:
            va, depth = q.popleft()
            if va in self.plt_by_va:
                sym = self.plt_by_va[va]
                if sym in FORBIDDEN_PLT_EXACT or any(tok in sym for tok in FORBIDDEN_PLT_SUBSTRINGS):
                    bad_hits.append(f"hop={depth}:{sym}")
                continue
            if depth >= max_hops or not (self.tlo <= va < self.thi):
                continue
            base_idx = (va - self.tlo) // 4
            for k in range(min(260, len(self.words) - base_idx)):
                w = self.words[base_idx + k]
                if k > 0 and (w & 0xFFE07FFF) == 0xA9A07BFD:
                    break
                if (w & 0xFC000000) in (0x94000000, 0x14000000):  # bl or b
                    imm = w & 0x03FFFFFF
                    if imm & 0x02000000:
                        imm -= 0x04000000
                    tgt = va + k * 4 + imm * 4
                    if tgt not in seen:
                        seen.add(tgt)
                        q.append((tgt, depth + 1))
        return bad_hits


def discover_libobj(path: Path) -> dict[str, Any]:
    data = path.read_bytes()
    with open(path, "rb") as f:
        e = ELFFile(f)
        dynsym = {
            s.name: s["st_value"]
            for s in e.get_section_by_name(".dynsym").iter_symbols()
            if s["st_shndx"] != "SHN_UNDEF"
        }
    for s in WANT_LIBOBJ_SYMS:
        assert s in dynsym, f"Missing libObj.so dynsym: {s}"

    on_bmp = dynsym["GRM_screenGetOnBitmap"]
    # First BL inside GRM_screenGetOnBitmap is grm_singleton()
    ins = list(MD.disasm(data[on_bmp:on_bmp + 32], on_bmp))
    grm_sing = next(int(i.op_str.lstrip("#"), 16) for i in ins if i.mnemonic == "bl")

    # Anchor grm_set_freeze from grm_singleton and grm_set_visible/grm_present from
    # exported GRM_fbrmRegisterDrawCompletionCb's internal callee (handles bodies whose
    # GRM class omits one 0x24-byte helper before grm_set_visible, e.g. a6700).
    grm_frz = grm_sing + 0x3C0
    reg_cb_va = dynsym["GRM_fbrmRegisterDrawCompletionCb"]
    reg_bls = [
        int(i.op_str.lstrip("#"), 16)
        for i in MD.disasm(data[reg_cb_va:reg_cb_va + 40], reg_cb_va)
        if i.mnemonic == "bl"
    ]
    assert len(reg_bls) >= 2 and reg_bls[0] == grm_sing, (
        f"GRM_fbrmRegisterDrawCompletionCb mismatch at {reg_cb_va:#x}: {reg_bls}"
    )
    reg_cb = reg_bls[1]
    grm_vis = reg_cb - 0x94
    grm_prs = reg_cb + 0xD0

    # Verify grm_set_freeze starts with `ldr x0, [x0, #8]; b ...` and grm_present starts with `stp x29, x30; uxtb w1, w1`
    frz_ins = list(MD.disasm(data[grm_frz:grm_frz + 8], grm_frz))
    vis_ins = list(MD.disasm(data[grm_vis:grm_vis + 8], grm_vis))
    prs_ins = list(MD.disasm(data[grm_prs:grm_prs + 8], grm_prs))
    assert frz_ins[0].mnemonic == "ldr" and frz_ins[1].mnemonic == "b", f"grm_set_freeze mismatch at {grm_frz:#x}: {frz_ins}"
    assert vis_ins[0].mnemonic == "stp" and vis_ins[1].mnemonic == "mov", f"grm_set_visible mismatch at {grm_vis:#x}"
    assert prs_ins[0].mnemonic == "stp" and prs_ins[1].mnemonic == "uxtb", f"grm_present mismatch at {grm_prs:#x}"

    # Trace GRM_bitmapGet* wrappers to their backend functions
    def first_bl(va: int) -> int:
        for i in MD.disasm(data[va:va + 32], va):
            if i.mnemonic == "bl":
                return int(i.op_str.lstrip("#"), 16)
        raise AssertionError(f"No BL in {va:#x}")

    def first_b_then_bl(va: int) -> int:
        for i in MD.disasm(data[va:va + 32], va):
            if i.mnemonic == "b":
                t = int(i.op_str.lstrip("#"), 16)
                for j in MD.disasm(data[t:t + 32], t):
                    if j.mnemonic == "bl":
                        return int(j.op_str.lstrip("#"), 16)
        return first_bl(va)

    backends = {
        "row_pixel_count": h(first_bl(dynsym["GRM_bitmapGetRowPixelCount"])),
        "size": h(first_bl(dynsym["GRM_bitmapGetSize"])),
        "format": h(first_b_then_bl(dynsym["GRM_bitmapGetFormat"])),
        "rectangle": h(first_b_then_bl(dynsym["GRM_bitmapGetRectangle"])),
        "physical_address": h(first_bl(dynsym["GRM_bitmapGetPhysicalAddress"])),
    }

    return {
        "size": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "dynsyms": {s: h(dynsym[s]) for s in WANT_LIBOBJ_SYMS},
        "internal": {
            "grm_singleton": {"va": h(grm_sing), "guard_words": u32s(data, grm_sing, 2)},
            "grm_set_freeze": {"va": h(grm_frz), "guard_words": u32s(data, grm_frz, 2)},
            "grm_set_visible": {"va": h(grm_vis), "guard_words": u32s(data, grm_vis, 2)},
            "grm_present": {"va": h(grm_prs), "guard_words": u32s(data, grm_prs, 2)},
        },
        "grm_backends": backends,
    }


def discover_body(body: R.BodySpec, fw_override: str | None = None) -> dict[str, Any]:
    appfw_p = body.appfw_path(fw_override)
    libobj_p = body.libobj_path(fw_override)
    if not appfw_p.is_file() or not libobj_p.is_file():
        raise SystemExit(f"Extracted firmware not found: {appfw_p} / {libobj_p}")

    idx = AppFwIndex(appfw_p)
    lo = discover_libobj(libobj_p)

    # 1. Zero-tail cave in seg0 (16-byte aligned, strictly before both seg1 file offset and page boundary)
    cave_start = (idx.seg0_end + 15) & ~15
    cave_end = min(idx.seg1_off, (idx.seg0_end + 0xFFF) & ~0xFFF)
    assert cave_end - cave_start >= 256, f"Zero tail too small: {cave_end - cave_start} B"
    assert not any(idx.data[cave_start:cave_end]), "Zero tail contains non-zero bytes!"

    # 2. process_input_event via __PRETTY_FUNCTION__
    pie_str = idx.find_string(b"bool presenter_controller_manager::process_input_event(const ds_event&, bool, bool)")
    assert pie_str is not None, "process_input_event string not found"
    pie_xrefs = idx.find_adrp_add_xrefs(pie_str)
    assert pie_xrefs, "process_input_event xref not found"
    pie_va = idx.find_func_start(pie_xrefs[0], max_back=0x600)

    # 3. Raw touch hooks via WidgetSystem::postMouse{Press,Move,Release} PLT calls
    p_press = idx.plt_by_name["_ZN2ux6wgtsys12WidgetSystem14postMousePressEhhNS_4core8MsecTimeE"]
    p_move = idx.plt_by_name["_ZN2ux6wgtsys12WidgetSystem13postMouseMoveEhssNS_4core8MsecTimeE"]
    p_rel = idx.plt_by_name["_ZN2ux6wgtsys12WidgetSystem16postMouseReleaseEhhNS_4core8MsecTimeE"]

    tp_fn = idx.find_func_start(idx.bls_to[p_press][0], max_back=0x400)
    tr_fn = idx.find_func_start(idx.bls_to[p_rel][0], max_back=0x400)
    # touch_move is the caller of postMouseMove whose function start is distinct from tp_fn and tr_fn
    tm_cands = sorted({idx.find_func_start(pc, max_back=0x400) for pc in idx.bls_to[p_move]} - {tp_fn, tr_fn})
    assert len(tm_cands) >= 1, f"touch_move not found (tp={tp_fn:#x}, tr={tr_fn:#x})"
    # Pick the candidate situated right between tp_fn and tr_fn (or closest to tp_fn)
    tm_fn = min(tm_cands, key=lambda v: abs(v - tp_fn))

    def mk_hook(va: int, n_guard: int) -> dict[str, Any]:
        return {
            "va": h(va),
            "stock_insn": u32s(idx.data, va, 1)[0],
            "stock_asm": dis1(idx.data, va),
            "guard_words": u32s(idx.data, va, n_guard),
        }

    # 4. osd_transfer_sender::hideCpWidget & get_instance
    hcp_str = idx.find_string(b"hideCpWidget %d")
    osd_get_inst = None
    osd_hide_cp = None
    if hcp_str is not None:
        xrefs = idx.find_adrp_add_xrefs(hcp_str)
        if xrefs:
            hide_va = idx.find_func_start(xrefs[0], max_back=0x200)
            osd_hide_cp = {"va": h(hide_va), "guard_words": u32s(idx.data, hide_va, 2)}
            # Any caller of hideCpWidget calls get_instance() immediately before it
            callers = idx.bls_to.get(hide_va, [])
            for c in callers:
                # look for the preceding BL within 6 instructions
                for back in range(1, 8):
                    w = idx.word_at(c - back * 4)
                    if (w & 0xFC000000) == 0x94000000:
                        imm = w & 0x03FFFFFF
                        if imm & 0x02000000:
                            imm -= 0x04000000
                        cand = (c - back * 4) + imm * 4
                        # singleton getter starts with stp x29,x30; mov x29,sp
                        if (idx.word_at(cand) & 0xFFE07FFF) == 0xA9A07BFD and idx.word_at(cand + 4) == 0x910003FD:
                            osd_get_inst = {"va": h(cand), "guard_words": u32s(idx.data, cand, 2)}
                            break
                if osd_get_inst:
                    break

    # 5. Event table scan in seg1
    ev_by_sym: dict[str, tuple[int, int]] = {}
    s1_filesz = idx.s1["p_filesz"]
    for off in range(idx.seg1_off, idx.seg1_off + s1_filesz - 16, 8):
        ev_id, nlen, sptr = struct.unpack_from("<IIQ", idx.data, off)
        if 7 <= nlen <= 80 and idx.rlo <= sptr < idx.rhi:
            raw = idx.data[sptr:sptr + nlen]
            if raw.endswith(b"\x00") and raw.startswith(b"EVENT_"):
                sym = raw[:-1].decode("ascii", "ignore")
                ev_by_sym[sym] = (ev_id, off + idx.seg1_delta)

    events: dict[str, Any] = {"EV_NONE": {"id": "0x20000001"}}
    for key, sym in EVENT_SYM_MAP:
        if sym in ev_by_sym:
            eid, tva = ev_by_sym[sym]
            events[key] = {"id": h(eid), "sym": sym, "table_va": h(tva)}

    # 6. model_api profiler & full ID -> name table
    prof_str = idx.find_string(b"[PROFILE][MODEL_API][START]: %s")
    assert prof_str is not None, "[PROFILE][MODEL_API][START]: %s not found"
    prof_va = idx.find_func_start(idx.find_adrp_add_xrefs(prof_str)[0], max_back=0x100)
    prof_ins = list(MD.disasm(idx.data[prof_va:prof_va + 0x40], prof_va))
    name_fn = next(int(i.op_str.lstrip("#"), 16) for i in prof_ins if i.mnemonic == "bl")
    nins = list(MD.disasm(idx.data[name_fn:name_fn + 0x48], name_fn))
    base_id = None
    got_addrs = []
    direct_addrs = []
    cmp_max = None
    stride = None
    pages: dict[str, int] = {}
    for i in nins:
        if i.mnemonic == "mov" and "#-" in i.op_str:
            base_id = int(i.op_str.split("#-")[1], 0)
        elif i.mnemonic == "cmp" and i.op_str.startswith("w0, #"):
            cmp_max = int(i.op_str.split("#")[1], 0)
        elif i.mnemonic == "mov" and i.op_str.startswith("x2, #"):
            stride = int(i.op_str.split("#")[1], 0)
        elif i.mnemonic == "adrp":
            r, imm = i.op_str.split(", ")
            pages[r] = int(imm.lstrip("#"), 16)
        elif i.mnemonic == "add" and ", #" in i.op_str:
            parts = [p.strip() for p in i.op_str.split(",")]
            if len(parts) == 3 and parts[1] in pages:
                direct_addrs.append(pages[parts[1]] + int(parts[2].lstrip("#"), 0))
        elif i.mnemonic == "ldr" and "[x" in i.op_str and ", #" in i.op_str:
            parts = i.op_str.split("[")[1].split("]")[0].split(",")
            reg, off_v = parts[0].strip(), int(parts[1].strip().lstrip("#"), 0)
            if reg in pages:
                got_addrs.append(pages[reg] + off_v)
        elif i.mnemonic == "ret":
            break
    assert base_id is not None and (len(got_addrs) >= 2 or (cmp_max is not None and direct_addrs))
    api_id_to_name: dict[int, str] = {}
    if len(got_addrs) >= 3:
        vals = [idx.relocs.get(ga, struct.unpack_from("<Q", idx.data, idx.va_to_off(ga))[0]) for ga in got_addrs[:3]]
        cnt_va, ent_va, str_va = vals
        cnt = struct.unpack_from("<Q", idx.data, idx.va_to_off(cnt_va))[0]
        ep_off = idx.va_to_off(ent_va)
        for k in range(cnt):
            soff = struct.unpack_from("<i", idx.data, ep_off + k * 16 + 12)[0]
            sva = str_va + soff
            if 0 <= sva < idx.seg0_end:
                end = idx.data.find(b"\x00", sva, sva + 120)
                if end > sva:
                    api_id_to_name[base_id + k] = idx.data[sva:end].decode("ascii", "ignore")
    elif len(got_addrs) >= 2:
        assert stride is not None and stride >= 16, f"Missing table stride in name_fn {name_fn:#x}"
        vals = [idx.relocs.get(ga, struct.unpack_from("<Q", idx.data, idx.va_to_off(ga))[0]) for ga in got_addrs[:2]]
        cnt_va, tbl_va = vals
        cnt = struct.unpack_from("<Q", idx.data, idx.va_to_off(cnt_va))[0]
        for k in range(cnt):
            ptr_va = tbl_va + k * stride + 8
            sva = idx.relocs.get(ptr_va, struct.unpack_from("<Q", idx.data, idx.va_to_off(ptr_va))[0])
            if 0 <= sva < idx.seg0_end:
                end = idx.data.find(b"\x00", sva, sva + 120)
                if end > sva:
                    api_id_to_name[base_id + k] = idx.data[sva:end].decode("ascii", "ignore")
    else:
        assert stride is not None and stride >= 16 and cmp_max is not None and direct_addrs
        tbl_va = direct_addrs[0]
        cnt = cmp_max + 1
        for k in range(cnt):
            ptr_va = tbl_va + k * stride + 8
            sva = idx.relocs.get(ptr_va, struct.unpack_from("<Q", idx.data, idx.va_to_off(ptr_va))[0])
            if 0 <= sva < idx.seg0_end:
                end = idx.data.find(b"\x00", sva, sva + 120)
                if end > sva:
                    api_id_to_name[base_id + k] = idx.data[sva:end].decode("ascii", "ignore")

    # Map every model_api wrapper & its detail function by canonical name
    wrapper_by_name: dict[str, int] = {}
    detail_by_name: dict[str, int] = {}
    for call_pc in idx.bls_to.get(prof_va, []):
        w_idx = (call_pc - idx.tlo) // 4
        api_id = None
        for back in range(1, 8):
            pw = idx.words[w_idx - back]
            if (pw & 0xFFE0001F) == 0x52800000:
                api_id = (pw >> 5) & 0xFFFF
                break
        if api_id not in api_id_to_name:
            continue
        aname = api_id_to_name[api_id]
        w_va = idx.find_func_start(call_pc, max_back=0x90)
        wrapper_by_name[aname] = w_va
        # Next BL after prof_va is detail_fn
        for fwd in range(1, 10):
            nw = idx.words[w_idx + fwd]
            if (nw & 0xFC000000) == 0x94000000:
                nimm = nw & 0x03FFFFFF
                if nimm & 0x02000000:
                    nimm -= 0x04000000
                detail_by_name[aname] = call_pc + fwd * 4 + nimm * 4
                break

    # 7. model_lock / ~model_lock and model_api_singleton
    lock_str = idx.find_string(b"model::model_lock::model_lock()")
    unlock_str = idx.find_string(b"model::model_lock::~model_lock()")
    lock_va = idx.find_func_start(idx.find_adrp_add_xrefs(lock_str)[0], max_back=0x200) if lock_str else 0
    unlock_va = idx.find_func_start(idx.find_adrp_add_xrefs(unlock_str)[0], max_back=0x200) if unlock_str else 0

    # Find model_api_singleton from first caller of set_iris_drive_seq calling 4-insn model_api::model_api()
    model_api_singleton = 0
    iris_va = wrapper_by_name.get("set_iris_drive_seq", 0)
    for c in idx.bls_to.get(iris_va, []):
        for back in range(1, 8):
            w = idx.word_at(c - back * 4)
            if (w & 0xFC000000) == 0x94000000:
                imm = w & 0x03FFFFFF
                if imm & 0x02000000:
                    imm -= 0x04000000
                ctor = (c - back * 4) + imm * 4
                cins = list(MD.disasm(idx.data[ctor:ctor + 16], ctor))
                if len(cins) == 4 and [x.mnemonic for x in cins] == ["adrp", "add", "str", "ret"]:
                    p0 = int(cins[0].op_str.split("#")[1], 16)
                    o0 = int(cins[1].op_str.split("#")[1], 0)
                    model_api_singleton = p0 + o0
                    break
        if model_api_singleton:
            break
    assert model_api_singleton, "model_api_singleton not found"

    # 8. Reference getters (for recon guard & F2/F3 regression tests)
    def find_by_pretty(sig: bytes) -> int | None:
        sv = idx.find_string(sig)
        if sv is None:
            return None
        xs = idx.find_adrp_add_xrefs(sv)
        return idx.find_func_start(xs[0], max_back=0x200) if xs else None

    get_iso_va = find_by_pretty(b"model::setting_iso_sensitivity_t model::model_setting_value::get_iso_sensitivity()")
    get_ff_va = find_by_pretty(b"model::setting_file_format_t model::model_setting_value::get_file_format(model::mr_mode_t)")
    get_sm_va = find_by_pretty(b"model::shoot_mode_switch_position_t model::model_setting_value::get_shoot_mode_switch_position(model::mr_mode_t)")
    get_wbt_va = detail_by_name.get("get_white_balance_adjust_each_value_temp")

    # 9. Discover pure 5-instruction model_data accessors
    accessors: dict[str, Any] = {}
    md_targets: list[int] = []

    def record_acc(key: str, acc_va: int):
        ok, tgt = idx.is_pure_5insn_accessor(acc_va)
        if ok:
            accessors[key] = {"va": h(acc_va), "target_va": h(tgt), "insns": u32s(idx.data, acc_va, 5)}
            md_targets.append(tgt)

    for key, api_name, nth in ACCESSOR_VIA_API:
        det = detail_by_name.get(api_name)
        if not det:
            continue
        pure_bls = []
        for tgt in idx.func_bls(det, max_ins=160):
            ok, _ = idx.is_pure_5insn_accessor(tgt)
            if ok and tgt not in pure_bls:
                pure_bls.append(tgt)
        if nth < len(pure_bls):
            record_acc(key, pure_bls[nth])

    # Fallback ISO_ALT1 via get_iso_sensitivity if not found via set_target_display
    if "ISO_ALT1" not in accessors and get_iso_va:
        pure_bls = [t for t in idx.func_bls(get_iso_va, 120) if idx.is_pure_5insn_accessor(t)[0]]
        if pure_bls:
            record_acc("ISO_ALT1", pure_bls[0])

    # SHUTTER_SPD via shoot_set_registration_import_current_setting (first pure accessor after F_NUMBER near F_NUMBER's VA)
    if "SHUTTER_SPD" not in accessors and "F_NUMBER" in accessors:
        fnum_va = R.parse_int(accessors["F_NUMBER"]["va"])
        imp_det = detail_by_name.get("shoot_set_registration_import_current_setting")
        if imp_det:
            pures = []
            for t in idx.func_bls(imp_det, 320):
                if idx.is_pure_5insn_accessor(t)[0] and t not in pures:
                    pures.append(t)
            if fnum_va in pures:
                fi = pures.index(fnum_va)
                for cand in pures[fi + 1:fi + 6]:
                    if abs(cand - fnum_va) < 0x4000:
                        record_acc("SHUTTER_SPD", cand)
                        break

    # HISTOGRAM_YRGB: unique pure 5-insn accessor called by `stp x29,x30,[sp,#-0x10]!; mov x29,sp; bl ACC; add x0,x0,#0x300; ldp x29,x30,[sp],#0x10; ret`
    for i_w in range(len(idx.words) - 6):
        if (idx.words[i_w] == 0xA9BF7BFD and idx.words[i_w + 1] == 0x910003FD and
                (idx.words[i_w + 2] & 0xFC000000) == 0x94000000 and
                idx.words[i_w + 3] == 0x910C0000 and  # add x0, x0, #0x300
                idx.words[i_w + 4] == 0xA8C17BFD and idx.words[i_w + 5] == ARM64_RET):
            pc = idx.tlo + (i_w + 2) * 4
            imm = idx.words[i_w + 2] & 0x03FFFFFF
            if imm & 0x02000000:
                imm -= 0x04000000
            cand = pc + imm * 4
            if idx.is_pure_5insn_accessor(cand)[0]:
                record_acc("HISTOGRAM_YRGB", cand)
                break

    # Compute model_data_base from minimum target_va (aligned down to 0x1000, or directly from BATTERY/SYSTEM_MODE)
    # On BIONZ XR, SYSTEM_MODE is at model_data_base + ~0xd508; round min target down slightly for range checks
    model_data_base = (min(md_targets) - 0xC1D0) & ~0x7 if md_targets else 0
    if "BATTERY" in accessors:
        # Check exact ADRP+ADD base inside SYSTEM_MODE_ACC (first 3 insns: adrp x0, page; mov w1, #off; add x0, x0, #lo)
        sm_va = R.parse_int(accessors["SYSTEM_MODE"]["va"])
        sm_ins = list(MD.disasm(idx.data[sm_va:sm_va + 16], sm_va))
        if sm_ins[0].mnemonic == "adrp" and sm_ins[2].mnemonic == "add" and ", #" in sm_ins[2].op_str:
            p0 = int(sm_ins[0].op_str.split("#")[1], 16)
            o0 = int(sm_ins[2].op_str.split("#")[1], 0)
            model_data_base = p0 + o0

    # 10. Discover & 6-hop safety-audit all setters
    setters: dict[str, Any] = {}
    safety_rejections: list[str] = []

    def try_add_setter(key: str, kind: str, va: int | None):
        if not va:
            return
        bad = idx.audit_zero_forbidden(va, max_hops=6)
        if bad:
            safety_rejections.append(f"{key}@{va:#x} -> {bad}")
            return
        setters[key] = {"va": h(va), "kind": kind, "guard_words": u32s(idx.data, va, 2)}

    for key, kind, api_name in API_SETTER_NAMES:
        try_add_setter(key, kind, wrapper_by_name.get(api_name))

    for key, api_name in DETAIL_SETTER_NAMES:
        try_add_setter(key, "detail", detail_by_name.get(api_name))

    # VDF setters by unique IPC message IDs (0x200d + 0x155, 0x200d + 0x11b) and __PRETTY_FUNCTION__
    for i_w, w in enumerate(idx.words):
        if (w & 0xFFFFFFE0) == 0x52802AA0:  # mov w?, #0x155
            win = idx.words[max(0, i_w - 12):min(len(idx.words), i_w + 16)]
            if any((x & 0xFFFFFFE0) == 0x528401A0 for x in win) and any((x & 0xFFFFFFE0) == 0x52800C80 for x in win):
                try_add_setter("VDF_SET_OSD_ALPHA", "vdf", idx.find_func_start(idx.tlo + i_w * 4, 0x60))
                break
    for i_w, w in enumerate(idx.words):
        if (w & 0xFFFFFFE0) == 0x52802360:  # mov w?, #0x11b
            win = idx.words[max(0, i_w - 10):min(len(idx.words), i_w + 14)]
            if any((x & 0xFFFFFFE0) == 0x528401A0 for x in win) and any((x & 0xFFFFFFE0) == 0x52800140 for x in win):
                try_add_setter("VDF_SET_PANEL_COLOR", "vdf", idx.find_func_start(idx.tlo + i_w * 4, 0x60))
                break
    vdf_tmp_va = find_by_pretty(
        b"void infra_wrapper_bb::detail::vdf_set_panel_color_temp(const infra_wrapper_bb::vdf_set_panel_color_temp_in_t&, infra_wrapper_bb::vdf_set_panel_color_temp_out_t&)"
    )
    if vdf_tmp_va:
        # vdf_set_panel_color_temp begins with an early-exit guard (`ldr w2, [x0]; cmp w2, #5; b.ne; str wzr, [x1]; ret`)
        # before the `stp x29, x30` frame setup; scan back up to 0x100 bytes for `ldr w2, [x0]` + `cmp w2, #5`.
        for back in range(1, 0x40):
            cand = vdf_tmp_va - back * 4
            if idx.word_at(cand) == 0xB9400002 and idx.word_at(cand + 4) == 0x7100145F:
                vdf_tmp_va = cand
                break
        try_add_setter("VDF_SET_PANEL_COLOR_TEMP", "vdf", vdf_tmp_va)

    anchors: dict[str, Any] = {
        "dlsym_plt": h(idx.plt_by_name["dlsym"]),
        "model_data_base": h(model_data_base),
        "model_api_singleton": h(model_api_singleton),
        "model_data_lock": h(lock_va),
        "model_data_unlock": h(unlock_va),
    }
    if osd_get_inst and osd_hide_cp:
        anchors["osd_sender_get_inst"] = osd_get_inst
        anchors["osd_sender_hide_cp"] = osd_hide_cp
    if get_iso_va:
        anchors["get_iso_sensitivity"] = {"va": h(get_iso_va), "guard_words": u32s(idx.data, get_iso_va, 4)}
    if get_ff_va:
        anchors["get_file_format"] = h(get_ff_va)
    if get_sm_va:
        anchors["get_shoot_mode_switch"] = h(get_sm_va)
    if get_wbt_va:
        anchors["get_wb_temp"] = h(get_wbt_va)

    result = {
        "schema_version": 1,
        "binaries": {
            "appFw.so": {"size": len(idx.data), "sha256": hashlib.sha256(idx.data).hexdigest()},
            "libObj.so": {"size": lo["size"], "sha256": lo["sha256"]},
        },
        "appfw_segments": {
            "seg0_end": h(idx.seg0_end),
            "cave_start": h(cave_start),
            "cave_end": h(cave_end),
            "seg1_delta": h(idx.seg1_delta),
        },
        "hooks": {
            "process_input_event": mk_hook(pie_va, 4),
            "touch_press": mk_hook(tp_fn, 2),
            "touch_move": mk_hook(tm_fn, 2),
            "touch_release": mk_hook(tr_fn, 2),
        },
        "anchors": anchors,
        "ds_event": {
            "size": "0x178",
            "off_category": 0,
            "off_event_id": 8,
            "off_widget_id": 12,
            "off_widget_name": 16,
            "off_param": 24,
            "off_touch_x": 32,
            "off_touch_y": 36,
            "off_raw_event_id": 52,
        },
        "events": events,
        "libobj": {
            "dynsyms": lo["dynsyms"],
            "internal": lo["internal"],
            "grm_backends": lo["grm_backends"],
        },
        "accessors": accessors,
        "setters": setters,
    }
    if safety_rejections:
        print(f"  [SAFETY] Skipped {len(safety_rejections)} setters with forbidden reachability: {safety_rejections}")
    return result


def compare_against_existing(body: R.BodySpec, discovered: dict[str, Any]) -> int:
    existing = body.require_addrs()
    mismatches = []
    for k in ("process_input_event", "touch_press", "touch_move", "touch_release"):
        if discovered["hooks"][k]["va"] != existing["hooks"][k]["va"]:
            mismatches.append(f"hook.{k}: disc={discovered['hooks'][k]['va']} != exist={existing['hooks'][k]['va']}")
    for k in ("dlsym_plt", "model_data_base", "model_api_singleton", "model_data_lock", "model_data_unlock"):
        if discovered["anchors"].get(k) != existing["anchors"].get(k):
            mismatches.append(f"anchor.{k}: disc={discovered['anchors'].get(k)} != exist={existing['anchors'].get(k)}")
    for k in ("osd_sender_get_inst", "osd_sender_hide_cp", "get_iso_sensitivity"):
        dv = (discovered["anchors"].get(k) or {}).get("va")
        ev = (existing["anchors"].get(k) or {}).get("va")
        if dv != ev:
            mismatches.append(f"anchor.{k}: disc={dv} != exist={ev}")
    for k, rec in existing["accessors"].items():
        dv = (discovered["accessors"].get(k) or {}).get("va")
        if dv != rec["va"]:
            mismatches.append(f"acc.{k}: disc={dv} != exist={rec['va']}")
    for k, rec in existing["setters"].items():
        dv = (discovered["setters"].get(k) or {}).get("va")
        if dv != rec["va"]:
            mismatches.append(f"set.{k}: disc={dv} != exist={rec['va']}")
    if mismatches:
        print(f"DIFFS vs existing {body.id}/addrs.json ({len(mismatches)}):")
        for m in mismatches:
            print("  -", m)
        return 1
    print(f"EXACT 100% MATCH against existing {body.id}/addrs.json! "
          f"(4/4 hooks, {len(discovered['events'])} events, {len(discovered['accessors'])} accessors, {len(discovered['setters'])} setters)")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Automated Sony BIONZ XR body address & safety mapper.")
    ap.add_argument("--body", required=True, help="Body ID (e.g. a1m2_400, a1_400, a7r5_400)")
    ap.add_argument("--fw-dir", default=None, help="Override path to extracted nflasha15_unpacked/lib directory")
    ap.add_argument("--write", action="store_true", help="Write bodies/<id>/addrs.json")
    ap.add_argument("--check-only", action="store_true", help="Compare against existing addrs.json without writing")
    args = ap.parse_args()

    body = R.load_body(args.body)
    disc = discover_body(body, args.fw_dir)
    cave_sz = R.parse_int(disc["appfw_segments"]["cave_end"]) - R.parse_int(disc["appfw_segments"]["cave_start"])
    print(
        f"Discovered {body.id} ({body.model} fw {body.firmware}): "
        f"cave={disc['appfw_segments']['cave_start']} ({cave_sz} B), "
        f"hook={disc['hooks']['process_input_event']['va']}, "
        f"events={len(disc['events'])}, accessors={len(disc['accessors'])}, setters={len(disc['setters'])}"
    )

    if args.check_only:
        return compare_against_existing(body, disc)
    if args.write:
        dst = body.root / "addrs.json"
        dst.write_text(json.dumps(disc, indent=2) + "\n", encoding="utf8")
        print(f"Wrote {dst}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
