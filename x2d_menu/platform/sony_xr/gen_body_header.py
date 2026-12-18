#!/usr/bin/env python3
"""Generate hui_body_addrs.h for a target body from bodies/<id>/{body.json,addrs.json}.

Usage:
  python x2d_menu/platform/sony_xr/gen_body_header.py --body a1m2_400 [--out PATH]
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "bodies"))
import registry as R  # noqa: E402

# Compact 256-byte cave trampoline layout (fits every BIONZ XR body, including a1_400's 256-byte tail).
CAVE_TP_OFF = 0x78
CAVE_TM_OFF = 0x98
CAVE_TR_OFF = 0xB8
CAVE_CTX_SLOT_OFF = 0xF8
CAVE_TOTAL_SIZE = 0x100

ALL_EVENT_KEYS = [
    "EV_NONE",
    "EV_NOOP_NOT_SET",
    "EV_TOUCH_PRESS",
    "EV_TOUCH_MOVE",
    "EV_TOUCH_RELEASE",
    "EV_TOUCH_FLICK",
    "EV_TOUCH_LONG_PRESS",
    "EV_TOUCH_DOUBLE_TAP",
    "EV_KEY_UP_ON",
    "EV_KEY_UP_REPEAT",
    "EV_KEY_DOWN_ON",
    "EV_KEY_DOWN_REPEAT",
    "EV_KEY_LEFT_ON",
    "EV_KEY_LEFT_REPEAT",
    "EV_KEY_RIGHT_ON",
    "EV_KEY_RIGHT_REPEAT",
    "EV_KEY_ENTER_ON",
    "EV_KEY_MENU_ON",
    "EV_KEY_MENU_OFF",
    "EV_KEY_MENU_LONG",
    "EV_JOY_UP_ON",
    "EV_JOY_DOWN_ON",
    "EV_JOY_LEFT_ON",
    "EV_JOY_RIGHT_ON",
    "EV_JOY_ENTER_ON",
    "EV_KEY_FN_ON",
    "EV_KEY_PLAY_ON",
    "EV_KEY_DELETE_ON",
    "EV_KEY_C1_ON",
    "EV_KEY_C2_ON",
    "EV_KEY_C3_ON",
    "EV_KEY_C4_ON",
    "EV_KEY_C5_ON",
    "EV_WHEEL_RIGHT",
    "EV_WHEEL_LEFT",
    "EV_FRONT_DIAL_RIGHT",
    "EV_FRONT_DIAL_LEFT",
    "EV_REAR_DIAL_RIGHT",
    "EV_REAR_DIAL_LEFT",
    "EV_REAR_DIAL_L_RIGHT",
    "EV_REAR_DIAL_L_LEFT",
]

ALL_ACCESSOR_KEYS = [
    "SYSTEM_MODE",
    "BATTERY",
    "WB_MODE",
    "WB_TEMP_IDX",
    "WB_BASE",
    "ISO_PRIMARY",
    "ISO_ALT1",
    "ISO_MOVIE",
    "CREATIVE_LOOK",
    "LCD_BRIGHT",
    "MR_MODE",
    "MOVIE_FMT",
    "F_NUMBER",
    "F_NUM_MIN",
    "F_NUM_MAX",
    "SHUTTER_SPD",
    "EV_COMP",
    "FOCUS_MODE",
    "DRIVE_MODE",
    "SHUTTER_TYPE",
    "SILENT_MODE",
    "METERING_MODE",
    "STEADYSHOT_STILL",
    "GRID_LINES",
    "PEAKING_LEVEL",
    "AIRPLANE_MODE",
    "HISTOGRAM_YRGB",
    "NORM_FOCUS_POS",
    "PX_SHIFT",
    "COMPRAW_NR",
    "COMPRAW_HDR",
]

ALL_SETTER_KEYS = [
    "API_SET_SHUT_DRIVE",
    "API_SET_IRIS_DRIVE",
    "API_ISO_NEXT",
    "API_ISO_PREV",
    "API_EV_NEXT",
    "API_EV_PREV",
    "API_WB_NEXT",
    "API_WB_PREV",
    "API_SET_WB_TEMP",
    "API_SET_WB_AB",
    "API_SET_WB_GM",
    "API_AF_AREA_NEXT",
    "API_AF_AREA_PREV",
    "API_CREATIVE_LOOK_NEXT",
    "API_CREATIVE_LOOK_PREV",
    "API_TOGGLE_SILENT",
    "API_TOGGLE_STEADY_STILL",
    "API_TOGGLE_STEADY_MOVIE",
    "API_TOGGLE_PEAKING",
    "API_SET_NORM_ABS_FOCUS",
    "API_SET_NORM_REL_FOCUS",
    "API_SET_PRESET_FOCUS",
    "API_LOAD_PRESET_FOCUS",
    "API_FOCUS_MAG_X3X6",
    "API_FOCUS_MAG_OFF",
    "API_SET_COMPRAW_NR_MODE",
    "API_SET_COMPRAW_NR_NUM",
    "API_SET_COMPRAW_HDR_MODE",
    "API_SET_PX_SHIFT",
    "API_START_FOCUS_BRACKET",
    "API_CANCEL_FOCUS_BRACKET",
    "API_HOLD_SPOT_BOOST",
    "SET_WB_TEMP",
    "SET_WB_AB",
    "SET_WB_GM",
    "INC_LCD_BRIGHT",
    "DEC_LCD_BRIGHT",
    "VDF_SET_OSD_ALPHA",
    "VDF_SET_PANEL_COLOR",
    "VDF_SET_PANEL_COLOR_TEMP",
]


def _p(v) -> int:
    return R.parse_int(v)


def render_header(body: R.BodySpec) -> str:
    a = body.require_addrs()
    caps = body.caps
    seg = a["appfw_segments"]
    cave_start = _p(seg["cave_start"])
    cave_end = _p(seg["cave_end"])
    assert cave_end - cave_start >= CAVE_TOTAL_SIZE, (
        f"{body.id}: cave {cave_start:#x}..{cave_end:#x} ({cave_end - cave_start} B) < {CAVE_TOTAL_SIZE} B"
    )

    hooks = a["hooks"]
    hk_in = hooks["process_input_event"]
    hk_tp = hooks["touch_press"]
    hk_tm = hooks["touch_move"]
    hk_tr = hooks["touch_release"]

    in_va = _p(hk_in["va"])
    tp_va = _p(hk_tp["va"])
    tm_va = _p(hk_tm["va"])
    tr_va = _p(hk_tr["va"])

    in_branch = R.encode_arm64_b(in_va, cave_start)
    tp_branch = R.encode_arm64_b(tp_va, cave_start + CAVE_TP_OFF)
    tm_branch = R.encode_arm64_b(tm_va, cave_start + CAVE_TM_OFF)
    tr_branch = R.encode_arm64_b(tr_va, cave_start + CAVE_TR_OFF)

    anc = a["anchors"]
    ds = a["ds_event"]
    lo = a["libobj"]
    lo_int = lo["internal"]
    evs = a["events"]
    accs = a["accessors"]
    sets = a["setters"]

    lines: list[str] = [
        f"/* Auto-generated from x2d_menu/bodies/{body.id}/{{body.json,addrs.json}} -- DO NOT EDIT */",
        "#ifndef HUI_BODY_ADDRS_H",
        "#define HUI_BODY_ADDRS_H",
        "",
        "#include <stdint.h>",
        "",
        "/* ---- 1. Body Identity & Capabilities ---- */",
        f'#define HUI_BODY_ID_STR               "{body.id}"',
        f'#define HUI_BODY_TAG_STR              "{body.tag}"',
        f'#define HUI_BODY_MODEL_STR            "{body.model}"',
        f'#define HUI_BODY_NAME_STR             "{body.name}"',
        f'#define HUI_BODY_FW_VERSION_STR       "{body.firmware}"',
        f'#define HUI_BODY_APPFW_SIZE           {a["binaries"]["appFw.so"]["size"]}UL',
        f'#define HUI_BODY_APPFW_SHA256_PREFIX  "{a["binaries"]["appFw.so"]["sha256"][:16]}"',
        f'#define HUI_BODY_LIBOBJ_SIZE          {a["binaries"]["libObj.so"]["size"]}UL',
        f'#define HUI_BODY_LIBOBJ_SHA256_PREFIX "{a["binaries"]["libObj.so"]["sha256"][:16]}"',
        "",
        f'#define HUI_CAP_MEGAPIXELS            {int(caps["megapixels"])}',
        f'#define HUI_CAP_MAX_FPS               {int(caps["max_fps"])}',
        f'#define HUI_CAP_HAS_8K30              {1 if caps["has_8k30"] else 0}',
        f'#define HUI_CAP_HAS_8K_422            {1 if caps["has_8k_422"] else 0}',
        f'#define HUI_CAP_HAS_PRE_CAPTURE       {1 if caps["has_pre_capture"] else 0}',
        f'#define HUI_CAP_HAS_C5_BUTTON         {1 if caps["has_c5_button"] else 0}',
        f'#define HUI_CAP_HAS_SPEED_BOOST       {1 if caps["has_speed_boost"] else 0}',
        f'#define HUI_CAP_HAS_AUTO_SUBJECT_REC  {1 if caps["has_auto_subject_rec"] else 0}',
        f'#define HUI_CAP_HAS_COMPRAW           {1 if caps["has_compraw"] else 0}',
        f'#define HUI_CAP_HAS_PIXEL_SHIFT       {1 if caps["has_pixel_shift"] else 0}',
        f'#define HUI_CAP_HAS_FOCUS_BRACKET     {1 if caps["has_focus_bracket"] else 0}',
        f'#define HUI_CAP_CUSTOM_BUTTON_COUNT   {int(caps["custom_button_count"])}',
        f'#define HUI_BODY_LCD_WIDTH            {int(caps["lcd_width"])}U',
        f'#define HUI_BODY_LCD_HEIGHT           {int(caps["lcd_height"])}U',
        f'#define HUI_BODY_OSD_PLANE_WIDTH      {int(caps["osd_width"])}U',
        f'#define HUI_BODY_OSD_PLANE_HEIGHT     {int(caps["osd_height"])}U',
        "#define HUI_BODY_BMP_FMT_RGBA4444     1",
        "#define HUI_BODY_BMP_FMT_RGBA8888     2",
        "",
        "/* ---- 2. appFw.so Segment & Cave Geometry ---- */",
        f'#define HUI_BODY_APPFW_SEG0_END       {_p(seg["seg0_end"]):#010X}UL',
        f"#define HUI_BODY_APPFW_CAVE_START     {cave_start:#010X}UL",
        f"#define HUI_BODY_APPFW_CAVE_END       {cave_end:#010X}UL",
        f"#define HUI_BODY_APPFW_CAVE_BYTES     (HUI_BODY_APPFW_CAVE_END - HUI_BODY_APPFW_CAVE_START)",
        f'#define HUI_BODY_APPFW_SEG1_DELTA     {_p(seg["seg1_delta"]):#010X}UL',
        "",
        "/* ---- 3. Hook & Trampoline Anchors ---- */",
        f"#define HUI_BODY_APPFW_PROCESS_INPUT_EVENT  {in_va:#010X}UL",
        f"#define HUI_BODY_APPFW_PROCESS_INPUT_BACK   {in_va + 4:#010X}UL",
        f'#define HUI_BODY_APPFW_HOOK_STOCK_INSN      {_p(hk_in["stock_insn"]):#010X}U',
        f'#define HUI_BODY_APPFW_HOOK_GUARD_W0        {_p(hk_in["guard_words"][0]):#010X}U',
        f'#define HUI_BODY_APPFW_HOOK_GUARD_W1        {_p(hk_in["guard_words"][1]):#010X}U',
        f'#define HUI_BODY_APPFW_HOOK_GUARD_W2        {_p(hk_in["guard_words"][2]):#010X}U',
        f'#define HUI_BODY_APPFW_HOOK_GUARD_W3        {_p(hk_in["guard_words"][3]):#010X}U',
        f"#define HUI_BODY_APPFW_HOOK_BRANCH_TO_CAVE  {in_branch:#010X}U",
        "",
        f"#define HUI_BODY_APPFW_TOUCH_PRESS          {tp_va:#010X}UL",
        f"#define HUI_BODY_APPFW_TOUCH_PRESS_BACK     {tp_va + 4:#010X}UL",
        f'#define HUI_BODY_APPFW_TOUCH_PRESS_STOCK    {_p(hk_tp["guard_words"][0]):#010X}U',
        f'#define HUI_BODY_APPFW_TOUCH_PRESS_W1       {_p(hk_tp["guard_words"][1]):#010X}U',
        f"#define HUI_BODY_APPFW_TOUCH_PRESS_BRANCH   {tp_branch:#010X}U",
        "",
        f"#define HUI_BODY_APPFW_TOUCH_MOVE           {tm_va:#010X}UL",
        f"#define HUI_BODY_APPFW_TOUCH_MOVE_BACK      {tm_va + 4:#010X}UL",
        f'#define HUI_BODY_APPFW_TOUCH_MOVE_STOCK     {_p(hk_tm["guard_words"][0]):#010X}U',
        f'#define HUI_BODY_APPFW_TOUCH_MOVE_W1        {_p(hk_tm["guard_words"][1]):#010X}U',
        f"#define HUI_BODY_APPFW_TOUCH_MOVE_BRANCH    {tm_branch:#010X}U",
        "",
        f"#define HUI_BODY_APPFW_TOUCH_RELEASE        {tr_va:#010X}UL",
        f"#define HUI_BODY_APPFW_TOUCH_RELEASE_BACK   {tr_va + 4:#010X}UL",
        f'#define HUI_BODY_APPFW_TOUCH_RELEASE_STOCK  {_p(hk_tr["guard_words"][0]):#010X}U',
        f'#define HUI_BODY_APPFW_TOUCH_RELEASE_W1     {_p(hk_tr["guard_words"][1]):#010X}U',
        f"#define HUI_BODY_APPFW_TOUCH_RELEASE_BRANCH {tr_branch:#010X}U",
        "",
        "/* ---- 4. Core Anchors & Singletons ---- */",
        f'#define HUI_BODY_APPFW_DLSYM_PLT            {_p(anc["dlsym_plt"]):#010X}UL',
        f'#define HUI_BODY_APPFW_MODEL_DATA_BASE      {_p(anc["model_data_base"]):#010X}UL',
        f'#define HUI_BODY_APPFW_MODEL_API_SINGLETON  {_p(anc["model_api_singleton"]):#010X}UL',
        f'#define HUI_BODY_APPFW_MODEL_DATA_LOCK      {_p(anc["model_data_lock"]):#010X}UL',
        f'#define HUI_BODY_APPFW_MODEL_DATA_UNLOCK    {_p(anc["model_data_unlock"]):#010X}UL',
        "#define HUI_BODY_SYSMODE_STILLS             2U",
        "#define HUI_BODY_SYSMODE_MOVIE              3U",
        "#define HUI_BODY_SYSMODE_PLAYBACK           4U",
    ]

    # Optional OSD sender (hideCpWidget)
    if anc.get("osd_sender_get_inst") and anc.get("osd_sender_hide_cp"):
        ogi = anc["osd_sender_get_inst"]
        ohc = anc["osd_sender_hide_cp"]
        lines += [
            "#define HUI_BODY_HAS_OSD_SENDER             1",
            f'#define HUI_BODY_APPFW_OSD_SENDER_GET_INST  {_p(ogi["va"]):#010X}UL',
            f'#define HUI_BODY_GUARD_OSD_SENDER_INST_W0   {_p(ogi["guard_words"][0]):#010X}U',
            f'#define HUI_BODY_GUARD_OSD_SENDER_INST_W1   {_p(ogi["guard_words"][1]):#010X}U',
            f'#define HUI_BODY_APPFW_OSD_SENDER_HIDE_CP   {_p(ohc["va"]):#010X}UL',
            f'#define HUI_BODY_GUARD_OSD_SENDER_HIDE_W0   {_p(ohc["guard_words"][0]):#010X}U',
            f'#define HUI_BODY_GUARD_OSD_SENDER_HIDE_W1   {_p(ohc["guard_words"][1]):#010X}U',
        ]
    else:
        lines += [
            "#define HUI_BODY_HAS_OSD_SENDER             0",
            "#define HUI_BODY_APPFW_OSD_SENDER_GET_INST  0UL",
            "#define HUI_BODY_GUARD_OSD_SENDER_INST_W0   0U",
            "#define HUI_BODY_GUARD_OSD_SENDER_INST_W1   0U",
            "#define HUI_BODY_APPFW_OSD_SENDER_HIDE_CP   0UL",
            "#define HUI_BODY_GUARD_OSD_SENDER_HIDE_W0   0U",
            "#define HUI_BODY_GUARD_OSD_SENDER_HIDE_W1   0U",
        ]

    # Reference getter guard (used by recon & overlay identity check)
    giso = anc.get("get_iso_sensitivity")
    if giso:
        lines += [
            "#define HUI_BODY_HAS_GET_ISO_GUARD          1",
            f'#define HUI_BODY_APPFW_GET_ISO_SENSITIVITY  {_p(giso["va"]):#010X}UL',
            f'#define HUI_BODY_APPFW_GET_ISO_GUARD_W0     {_p(giso["guard_words"][0]):#010X}U',
            f'#define HUI_BODY_APPFW_GET_ISO_GUARD_W1     {_p(giso["guard_words"][1]):#010X}U',
            f'#define HUI_BODY_APPFW_GET_ISO_GUARD_W2     {_p(giso["guard_words"][2]):#010X}U',
            f'#define HUI_BODY_APPFW_GET_ISO_GUARD_W3     {_p(giso["guard_words"][3]):#010X}U',
        ]
    else:
        lines += [
            "#define HUI_BODY_HAS_GET_ISO_GUARD          0",
            "#define HUI_BODY_APPFW_GET_ISO_SENSITIVITY  0UL",
            "#define HUI_BODY_APPFW_GET_ISO_GUARD_W0     0U",
            "#define HUI_BODY_APPFW_GET_ISO_GUARD_W1     0U",
            "#define HUI_BODY_APPFW_GET_ISO_GUARD_W2     0U",
            "#define HUI_BODY_APPFW_GET_ISO_GUARD_W3     0U",
        ]

    lines += [
        "",
        "/* ---- 5. ds_event Layout & Event IDs ---- */",
        f'#define HUI_BODY_DSEVENT_SIZE               {_p(ds["size"]):#X}U',
        f'#define HUI_BODY_DSEVENT_OFF_CATEGORY       {int(ds["off_category"])}U',
        f'#define HUI_BODY_DSEVENT_OFF_EVENT_ID       {int(ds["off_event_id"])}U',
        f'#define HUI_BODY_DSEVENT_OFF_WIDGET_ID      {int(ds["off_widget_id"])}U',
        f'#define HUI_BODY_DSEVENT_OFF_WIDGET_NAME    {int(ds["off_widget_name"])}U',
        f'#define HUI_BODY_DSEVENT_OFF_PARAM          {int(ds["off_param"])}U',
        f'#define HUI_BODY_DSEVENT_OFF_TOUCH_X        {int(ds["off_touch_x"])}U',
        f'#define HUI_BODY_DSEVENT_OFF_TOUCH_Y        {int(ds["off_touch_y"])}U',
        f'#define HUI_BODY_DSEVENT_OFF_RAW_EVENT_ID   {int(ds["off_raw_event_id"])}U',
        "",
    ]

    for k in ALL_EVENT_KEYS:
        rec = evs.get(k)
        ev_id = _p(rec["id"]) if rec else 0
        lines.append(f"#define HUI_BODY_{k:26s} {ev_id:#010X}U")

    # libObj.so anchors + internal GRM functions
    on_bmp_va = _p(lo["dynsyms"]["GRM_screenGetOnBitmap"])
    lines += [
        "",
        "/* ---- 6. libObj.so GRM & Internal Present Anchors ---- */",
        f"#define HUI_BODY_LIBOBJ_GRM_SCREEN_GET_ON_BMP {on_bmp_va:#010X}UL",
    ]
    if all(lo_int.get(k) for k in ("grm_singleton", "grm_set_freeze", "grm_set_visible", "grm_present")):
        lines.append("#define HUI_BODY_HAS_LIBOBJ_INTERNAL        1")
        for key, macro in (
            ("grm_singleton", "GRM_SINGLETON"),
            ("grm_set_freeze", "GRM_SET_FREEZE"),
            ("grm_set_visible", "GRM_SET_VISIBLE"),
            ("grm_present", "GRM_PRESENT"),
        ):
            rec = lo_int[key]
            lines += [
                f'#define HUI_BODY_LIBOBJ_{macro:20s} {_p(rec["va"]):#010X}UL',
                f'#define HUI_BODY_GUARD_LIBOBJ_{macro}_W0     {_p(rec["guard_words"][0]):#010X}U',
                f'#define HUI_BODY_GUARD_LIBOBJ_{macro}_W1     {_p(rec["guard_words"][1]):#010X}U',
            ]
    else:
        lines += [
            "#define HUI_BODY_HAS_LIBOBJ_INTERNAL        0",
            "#define HUI_BODY_LIBOBJ_GRM_SINGLETON       0UL",
            "#define HUI_BODY_GUARD_LIBOBJ_GRM_SINGLETON_W0 0U",
            "#define HUI_BODY_GUARD_LIBOBJ_GRM_SINGLETON_W1 0U",
            "#define HUI_BODY_LIBOBJ_GRM_SET_FREEZE      0UL",
            "#define HUI_BODY_GUARD_LIBOBJ_GRM_SET_FREEZE_W0 0U",
            "#define HUI_BODY_GUARD_LIBOBJ_GRM_SET_FREEZE_W1 0U",
            "#define HUI_BODY_LIBOBJ_GRM_SET_VISIBLE     0UL",
            "#define HUI_BODY_GUARD_LIBOBJ_GRM_SET_VISIBLE_W0 0U",
            "#define HUI_BODY_GUARD_LIBOBJ_GRM_SET_VISIBLE_W1 0U",
            "#define HUI_BODY_LIBOBJ_GRM_PRESENT         0UL",
            "#define HUI_BODY_GUARD_LIBOBJ_GRM_PRESENT_W0 0U",
            "#define HUI_BODY_GUARD_LIBOBJ_GRM_PRESENT_W1 0U",
        ]

    lines += ["", "/* ---- 7. Pure 5-Instruction model_data Accessors ---- */"]
    for k in ALL_ACCESSOR_KEYS:
        rec = accs.get(k)
        if rec:
            va = _p(rec["va"])
            w0, w1 = _p(rec["insns"][0]), _p(rec["insns"][1])
            lines += [
                f"#define HUI_BODY_HAS_ACC_{k:20s} 1",
                f"#define HUI_BODY_APPFW_ACC_{k:18s} {va:#010X}UL",
                f"#define HUI_BODY_GUARD_ACC_{k}_W0 {w0:#010X}U",
                f"#define HUI_BODY_GUARD_ACC_{k}_W1 {w1:#010X}U",
            ]
        else:
            lines += [
                f"#define HUI_BODY_HAS_ACC_{k:20s} 0",
                f"#define HUI_BODY_APPFW_ACC_{k:18s} 0UL",
                f"#define HUI_BODY_GUARD_ACC_{k}_W0 0U",
                f"#define HUI_BODY_GUARD_ACC_{k}_W1 0U",
            ]

    lines += ["", "/* ---- 8. Verified Zero-Backup_write Live RAM Setters ---- */"]
    for k in ALL_SETTER_KEYS:
        rec = sets.get(k)
        if rec:
            va = _p(rec["va"])
            w0, w1 = _p(rec["guard_words"][0]), _p(rec["guard_words"][1])
            lines += [
                f"#define HUI_BODY_HAS_SET_{k:24s} 1",
                f"#define HUI_BODY_APPFW_{k:26s} {va:#010X}UL",
                f"#define HUI_BODY_GUARD_SET_{k}_W0 {w0:#010X}U",
                f"#define HUI_BODY_GUARD_SET_{k}_W1 {w1:#010X}U",
            ]
        else:
            lines += [
                f"#define HUI_BODY_HAS_SET_{k:24s} 0",
                f"#define HUI_BODY_APPFW_{k:26s} 0UL",
                f"#define HUI_BODY_GUARD_SET_{k}_W0 0U",
                f"#define HUI_BODY_GUARD_SET_{k}_W1 0U",
            ]

    lines += ["", "#endif /* HUI_BODY_ADDRS_H */", ""]
    return "\n".join(lines)


ACC_DUMP_WORDS = {
    "SYSTEM_MODE": 2,
    "BATTERY": 4,
    "F_NUMBER": 2,
    "F_NUM_MIN": 1,
    "F_NUM_MAX": 1,
    "SHUTTER_SPD": 4,
    "EV_COMP": 2,
    "WB_MODE": 2,
    "WB_TEMP_IDX": 2,
    "WB_BASE": 6,
    "ISO_PRIMARY": 4,
    "ISO_ALT1": 4,
    "ISO_MOVIE": 4,
    "FOCUS_MODE": 2,
    "DRIVE_MODE": 2,
    "SHUTTER_TYPE": 2,
    "SILENT_MODE": 2,
    "METERING_MODE": 2,
    "STEADYSHOT_STILL": 2,
    "CREATIVE_LOOK": 4,
    "LCD_BRIGHT": 2,
    "GRID_LINES": 2,
    "PEAKING_LEVEL": 2,
    "AIRPLANE_MODE": 2,
    "MR_MODE": 2,
    "MOVIE_FMT": 2,
    "HISTOGRAM_YRGB": 8,
    "NORM_FOCUS_POS": 2,
    "PX_SHIFT": 2,
    "COMPRAW_NR": 2,
    "COMPRAW_HDR": 2,
}


def render_recon_tables(body: R.BodySpec) -> str:
    a = body.require_addrs()
    accs = a["accessors"]
    sets = a["setters"]
    lines = [
        f"/* Auto-generated state-recon tables for {body.id} ({body.model} fw {body.firmware}) -- DO NOT EDIT */",
        "#ifndef HUI_BODY_RECON_TABLES_H",
        "#define HUI_BODY_RECON_TABLES_H",
        "",
        "typedef struct { const char *name; u64 va; u32 w0, w1, w2, w3; u32 nwords; } acc_spec_t;",
        "static const acc_spec_t ACCS[] = {",
    ]
    for k in ALL_ACCESSOR_KEYS:
        rec = accs.get(k)
        if not rec:
            continue
        va = _p(rec["va"])
        ws = [_p(x) for x in rec["insns"][:4]]
        nw = ACC_DUMP_WORDS.get(k, 2)
        lines.append(
            f'    {{ "{k.lower()}", {va:#010X}UL, {ws[0]:#010X}U, {ws[1]:#010X}U, {ws[2]:#010X}U, {ws[3]:#010X}U, {nw} }},'
        )
    lines += [
        "};",
        "",
        "typedef struct { const char *name; u64 va; u32 w0, w1; } set_spec_t;",
        "static const set_spec_t SETS[] = {",
    ]
    for k in ALL_SETTER_KEYS:
        rec = sets.get(k)
        if not rec:
            continue
        va = _p(rec["va"])
        w0, w1 = _p(rec["guard_words"][0]), _p(rec["guard_words"][1])
        lines.append(f'    {{ "{k.lower()}", {va:#010X}UL, {w0:#010X}U, {w1:#010X}U }},')
    lines += ["};", "", "#endif /* HUI_BODY_RECON_TABLES_H */", ""]
    return "\n".join(lines)


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate hui_body_addrs.h for a registered Sony body.")
    ap.add_argument("--body", default=R.DEFAULT_BODY_ID, help="Body ID (e.g. a1m2_400, a1_400, a7r5_400)")
    ap.add_argument("--out", default=None, help="Output header path (default: bodies/<id>/build/hui_body_addrs.h)")
    args = ap.parse_args()

    body = R.load_body(args.body)
    out = Path(args.out) if args.out else (body.build_dir / "hui_body_addrs.h")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(render_header(body), encoding="ascii")
    tbl = out.parent / "hui_body_recon_tables.h"
    tbl.write_text(render_recon_tables(body), encoding="ascii")
    print(f"Generated {out} + {tbl.name} ({body.id}: {body.model} fw {body.firmware})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
