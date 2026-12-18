#!/usr/bin/env python3
"""
Generate x2d_menu/core/hui_fsm_gen.h directly from TLC's evaluation of
x2d_menu/tla/HUI_UI_FSM.tla.

Step 1: Run TLC to exhaustively model-check HUI_UI_FSM.tla (safety + liveness).
Step 2: Run TLC on a tiny export wrapper that evaluates Transition(scr, drag, ev)
        for every reachable (scr, drag) x event pair and prints exact rows.
Step 3: Emit a freestanding, zero-malloc C99 header stamped with the SHA-256 of
        HUI_UI_FSM.tla.
"""

import hashlib
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TLA_DIR = ROOT / "x2d_menu" / "tla"
SPEC_PATH = TLA_DIR / "HUI_UI_FSM.tla"
OUT_HDR = ROOT / "x2d_menu" / "core" / "hui_fsm_gen.h"

STATES = [
    ("NONE",  False, "HUI_FSM_ST_NONE"),
    ("GRID",  False, "HUI_FSM_ST_GRID"),
    ("SHEET", False, "HUI_FSM_ST_SHEET"),
    ("SHEET", True,  "HUI_FSM_ST_SHEET_DRAG"),
]

EVENTS = [
    "MENU",
    "BACK",
    "OPEN_SHEET",
    "CLOSE_SHEET",
    "DRAG_START",
    "DRAG_END",
    "TAB_JUMP",
    "CAMERA_PRIORITY",
    "EXIT_STOCK",
]


def find_tlc() -> str:
    cand = Path("/Users/stef/.ai/bin/tlc")
    if cand.exists():
        return str(cand)
    return "tlc"


def verify_spec(tlc: str) -> str:
    res = subprocess.run(
        [tlc, "HUI_UI_FSM.tla"],
        cwd=TLA_DIR,
        capture_output=True,
        text=True,
    )
    if res.returncode != 0:
        sys.stderr.write("TLC verification of HUI_UI_FSM.tla FAILED:\n")
        sys.stderr.write(res.stdout + res.stderr)
        sys.exit(1)
    return res.stdout.strip()


def evaluate_table_via_tlc(tlc: str) -> dict:
    # Build a temporary TLA+ module in TLA_DIR that evaluates Transition() inside TLC!
    state_exprs = []
    for s_idx, (scr, drag, _) in enumerate(STATES):
        d_str = "TRUE" if drag else "FALSE"
        for e_idx, ev in enumerate(EVENTS):
            state_exprs.append(
                f'PrintT(<<"FSM_ROW", {s_idx}, {e_idx}, '
                f'Transition("{scr}", {d_str}, "{ev}").scr, '
                f'Transition("{scr}", {d_str}, "{ev}").drag, '
                f'Transition("{scr}", {d_str}, "{ev}").consume>>)'
            )

    body = " /\\ ".join(state_exprs)
    export_tla = TLA_DIR / "_HUI_UI_FSM_Export.tla"
    export_cfg = TLA_DIR / "_HUI_UI_FSM_Export.cfg"
    try:
        export_tla.write_text(
            "---- MODULE _HUI_UI_FSM_Export ----\n"
            "EXTENDS HUI_UI_FSM\n"
            f"ASSUME {body}\n"
            "===================================\n"
        )
        export_cfg.write_text("INIT Init\nNEXT Next\n")
        res = subprocess.run(
            [tlc, "--raw", "-c", "_HUI_UI_FSM_Export.cfg", "_HUI_UI_FSM_Export.tla"],
            cwd=TLA_DIR,
            capture_output=True,
            text=True,
        )
        if res.returncode != 0:
            sys.stderr.write("TLC table evaluation FAILED:\n" + res.stdout + res.stderr)
            sys.exit(1)

        table = {}
        pat = re.compile(r'<<"FSM_ROW",\s*(\d+),\s*(\d+),\s*"(\w+)",\s*(TRUE|FALSE),\s*(TRUE|FALSE)>>')
        for m in pat.finditer(res.stdout):
            s_idx, e_idx = int(m.group(1)), int(m.group(2))
            next_scr = m.group(3)
            next_drag = (m.group(4) == "TRUE")
            consume = (m.group(5) == "TRUE")
            table[(s_idx, e_idx)] = (next_scr, next_drag, consume)

        expected = len(STATES) * len(EVENTS)
        if len(table) != expected:
            sys.stderr.write(f"Expected {expected} FSM rows from TLC, got {len(table)}\n")
            sys.exit(1)
        return table
    finally:
        for p in (export_tla, export_cfg):
            if p.exists():
                p.unlink()


def emit_header(table: dict, spec_sha: str, tlc_summary: str) -> None:
    scr_enum = {"NONE": "HUI_FSM_NONE", "GRID": "HUI_FSM_GRID", "SHEET": "HUI_FSM_SHEET"}
    st_lookup = {(scr, drag): idx for idx, (scr, drag, _) in enumerate(STATES)}

    lines = [
        "/*",
        " * AUTO-GENERATED from x2d_menu/tla/HUI_UI_FSM.tla by x2d_menu/tools/gen_hui_fsm.py",
        " * DO NOT EDIT BY HAND — edit HUI_UI_FSM.tla and re-run gen_hui_fsm.py.",
        " *",
        f" * Source SHA-256 : {spec_sha}",
        f" * TLC proof      : {tlc_summary}",
        " */",
        "#ifndef HUI_FSM_GEN_H",
        "#define HUI_FSM_GEN_H",
        "",
        "#include <stdint.h>",
        "#include <stdbool.h>",
        "",
        f'#define HUI_FSM_TLA_SHA256 "{spec_sha}"',
        "",
        "typedef enum {",
        "    HUI_FSM_NONE  = 0,",
        "    HUI_FSM_GRID  = 1,",
        "    HUI_FSM_SHEET = 2",
        "} hui_fsm_screen_t;",
        "",
        "typedef enum {",
    ]
    for i, (_, _, name) in enumerate(STATES):
        lines.append(f"    {name} = {i},")
    lines += [
        f"    HUI_FSM_STATE_COUNT = {len(STATES)}",
        "} hui_fsm_state_id_t;",
        "",
        "typedef enum {",
    ]
    for i, ev in enumerate(EVENTS):
        lines.append(f"    HUI_FSM_EV_{ev} = {i},")
    lines += [
        f"    HUI_FSM_EV_COUNT = {len(EVENTS)}",
        "} hui_fsm_event_t;",
        "",
        "typedef struct {",
        "    uint8_t next_screen;   /* hui_fsm_screen_t */",
        "    uint8_t next_dragging; /* 0 or 1 */",
        "    uint8_t consume;       /* 1 = HUI consumes event, 0 = pass to Sony */",
        "    uint8_t swap_frozen;   /* derived: next_screen != HUI_FSM_NONE */",
        "} hui_fsm_transition_t;",
        "",
        "/* Exhaustively TLC-verified transition table: [state_id][event_id] */",
        f"static const hui_fsm_transition_t g_hui_fsm_table[HUI_FSM_STATE_COUNT][HUI_FSM_EV_COUNT] = {{",
    ]

    for s_idx, (scr, drag, s_name) in enumerate(STATES):
        lines.append(f"    /* {s_name} (screen={scr}, dragging={int(drag)}) */")
        lines.append("    {")
        for e_idx, ev in enumerate(EVENTS):
            n_scr, n_drag, cons = table[(s_idx, e_idx)]
            assert (n_scr, n_drag) in st_lookup, f"Invalid state ({n_scr}, {n_drag})!"
            swap = 1 if n_scr != "NONE" else 0
            comma = "," if e_idx + 1 < len(EVENTS) else ""
            lines.append(
                f"        /* {ev:15s} */ {{ {scr_enum[n_scr]:13s}, {int(n_drag)}, {int(cons)}, {swap} }}{comma}"
            )
        comma = "," if s_idx + 1 < len(STATES) else ""
        lines.append(f"    }}{comma}")

    lines += [
        "};",
        "",
        "static inline hui_fsm_state_id_t hui_fsm_encode(hui_fsm_screen_t scr, bool dragging) {",
        "    if (scr == HUI_FSM_NONE) return HUI_FSM_ST_NONE;",
        "    if (scr == HUI_FSM_GRID) return HUI_FSM_ST_GRID;",
        "    return dragging ? HUI_FSM_ST_SHEET_DRAG : HUI_FSM_ST_SHEET;",
        "}",
        "",
        "static inline hui_fsm_transition_t hui_fsm_step(hui_fsm_screen_t scr, bool dragging, hui_fsm_event_t ev) {",
        "    hui_fsm_state_id_t sid = hui_fsm_encode(scr, dragging);",
        "    if ((unsigned)ev >= (unsigned)HUI_FSM_EV_COUNT) {",
        "        hui_fsm_transition_t noop = { (uint8_t)scr, (uint8_t)(scr == HUI_FSM_SHEET && dragging), 0, (uint8_t)(scr != HUI_FSM_NONE) };",
        "        return noop;",
        "    }",
        "    return g_hui_fsm_table[sid][ev];",
        "}",
        "",
        "static inline bool hui_fsm_invariants_ok(hui_fsm_screen_t scr, bool dragging, bool overlay_open, bool swap_frozen) {",
        "    if (dragging && scr != HUI_FSM_SHEET) return false;        /* DragOnlyInSheet */",
        "    if (overlay_open != (scr != HUI_FSM_NONE)) return false;   /* OverlayMatchesScreen */",
        "    if (swap_frozen != overlay_open) return false;             /* SwapMatchesOpen */",
        "    return true;",
        "}",
        "",
        "#endif /* HUI_FSM_GEN_H */",
        "",
    ]

    OUT_HDR.write_text("\n".join(lines))


def main() -> None:
    tlc = find_tlc()
    spec_sha = hashlib.sha256(SPEC_PATH.read_bytes()).hexdigest()
    summary = verify_spec(tlc)
    print(f"TLC proof: {summary}")
    table = evaluate_table_via_tlc(tlc)
    emit_header(table, spec_sha, summary)
    print(f"Generated {OUT_HDR.relative_to(ROOT)} ({len(table)} TLC-verified transitions, sha256={spec_sha[:12]}...)")


if __name__ == "__main__":
    main()
