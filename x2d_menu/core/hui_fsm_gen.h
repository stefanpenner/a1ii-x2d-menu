/*
 * AUTO-GENERATED from x2d_menu/tla/HUI_UI_FSM.tla by x2d_menu/tools/gen_hui_fsm.py
 * DO NOT EDIT BY HAND — edit HUI_UI_FSM.tla and re-run gen_hui_fsm.py.
 *
 * Source SHA-256 : 08dd4c96ca8f0da37f4051835185ea276d45e05980ca36c996cc6e2f1fb25a51
 * TLC proof      : ✓ HUI_UI_FSM: no error — 21 distinct states, depth 4
 */
#ifndef HUI_FSM_GEN_H
#define HUI_FSM_GEN_H

#include <stdint.h>
#include <stdbool.h>

#define HUI_FSM_TLA_SHA256 "08dd4c96ca8f0da37f4051835185ea276d45e05980ca36c996cc6e2f1fb25a51"

typedef enum {
    HUI_FSM_NONE  = 0,
    HUI_FSM_GRID  = 1,
    HUI_FSM_SHEET = 2
} hui_fsm_screen_t;

typedef enum {
    HUI_FSM_ST_NONE = 0,
    HUI_FSM_ST_GRID = 1,
    HUI_FSM_ST_SHEET = 2,
    HUI_FSM_ST_SHEET_DRAG = 3,
    HUI_FSM_STATE_COUNT = 4
} hui_fsm_state_id_t;

typedef enum {
    HUI_FSM_EV_MENU = 0,
    HUI_FSM_EV_BACK = 1,
    HUI_FSM_EV_OPEN_SHEET = 2,
    HUI_FSM_EV_CLOSE_SHEET = 3,
    HUI_FSM_EV_DRAG_START = 4,
    HUI_FSM_EV_DRAG_END = 5,
    HUI_FSM_EV_TAB_JUMP = 6,
    HUI_FSM_EV_CAMERA_PRIORITY = 7,
    HUI_FSM_EV_EXIT_STOCK = 8,
    HUI_FSM_EV_COUNT = 9
} hui_fsm_event_t;

typedef struct {
    uint8_t next_screen;   /* hui_fsm_screen_t */
    uint8_t next_dragging; /* 0 or 1 */
    uint8_t consume;       /* 1 = HUI consumes event, 0 = pass to Sony */
    uint8_t swap_frozen;   /* derived: next_screen != HUI_FSM_NONE */
} hui_fsm_transition_t;

/* Exhaustively TLC-verified transition table: [state_id][event_id] */
static const hui_fsm_transition_t g_hui_fsm_table[HUI_FSM_STATE_COUNT][HUI_FSM_EV_COUNT] = {
    /* HUI_FSM_ST_NONE (screen=NONE, dragging=0) */
    {
        /* MENU            */ { HUI_FSM_GRID , 0, 1, 1 },
        /* BACK            */ { HUI_FSM_NONE , 0, 0, 0 },
        /* OPEN_SHEET      */ { HUI_FSM_NONE , 0, 0, 0 },
        /* CLOSE_SHEET     */ { HUI_FSM_NONE , 0, 0, 0 },
        /* DRAG_START      */ { HUI_FSM_NONE , 0, 0, 0 },
        /* DRAG_END        */ { HUI_FSM_NONE , 0, 0, 0 },
        /* TAB_JUMP        */ { HUI_FSM_NONE , 0, 0, 0 },
        /* CAMERA_PRIORITY */ { HUI_FSM_NONE , 0, 0, 0 },
        /* EXIT_STOCK      */ { HUI_FSM_NONE , 0, 0, 0 }
    },
    /* HUI_FSM_ST_GRID (screen=GRID, dragging=0) */
    {
        /* MENU            */ { HUI_FSM_NONE , 0, 1, 0 },
        /* BACK            */ { HUI_FSM_NONE , 0, 1, 0 },
        /* OPEN_SHEET      */ { HUI_FSM_SHEET, 0, 1, 1 },
        /* CLOSE_SHEET     */ { HUI_FSM_GRID , 0, 1, 1 },
        /* DRAG_START      */ { HUI_FSM_GRID , 0, 1, 1 },
        /* DRAG_END        */ { HUI_FSM_GRID , 0, 1, 1 },
        /* TAB_JUMP        */ { HUI_FSM_GRID , 0, 1, 1 },
        /* CAMERA_PRIORITY */ { HUI_FSM_NONE , 0, 0, 0 },
        /* EXIT_STOCK      */ { HUI_FSM_NONE , 0, 1, 0 }
    },
    /* HUI_FSM_ST_SHEET (screen=SHEET, dragging=0) */
    {
        /* MENU            */ { HUI_FSM_NONE , 0, 1, 0 },
        /* BACK            */ { HUI_FSM_GRID , 0, 1, 1 },
        /* OPEN_SHEET      */ { HUI_FSM_SHEET, 0, 1, 1 },
        /* CLOSE_SHEET     */ { HUI_FSM_GRID , 0, 1, 1 },
        /* DRAG_START      */ { HUI_FSM_SHEET, 1, 1, 1 },
        /* DRAG_END        */ { HUI_FSM_SHEET, 0, 1, 1 },
        /* TAB_JUMP        */ { HUI_FSM_GRID , 0, 1, 1 },
        /* CAMERA_PRIORITY */ { HUI_FSM_NONE , 0, 0, 0 },
        /* EXIT_STOCK      */ { HUI_FSM_NONE , 0, 1, 0 }
    },
    /* HUI_FSM_ST_SHEET_DRAG (screen=SHEET, dragging=1) */
    {
        /* MENU            */ { HUI_FSM_NONE , 0, 1, 0 },
        /* BACK            */ { HUI_FSM_GRID , 0, 1, 1 },
        /* OPEN_SHEET      */ { HUI_FSM_SHEET, 0, 1, 1 },
        /* CLOSE_SHEET     */ { HUI_FSM_GRID , 0, 1, 1 },
        /* DRAG_START      */ { HUI_FSM_SHEET, 1, 1, 1 },
        /* DRAG_END        */ { HUI_FSM_SHEET, 0, 1, 1 },
        /* TAB_JUMP        */ { HUI_FSM_GRID , 0, 1, 1 },
        /* CAMERA_PRIORITY */ { HUI_FSM_NONE , 0, 0, 0 },
        /* EXIT_STOCK      */ { HUI_FSM_NONE , 0, 1, 0 }
    }
};

static inline hui_fsm_state_id_t hui_fsm_encode(hui_fsm_screen_t scr, bool dragging) {
    if (scr == HUI_FSM_NONE) return HUI_FSM_ST_NONE;
    if (scr == HUI_FSM_GRID) return HUI_FSM_ST_GRID;
    return dragging ? HUI_FSM_ST_SHEET_DRAG : HUI_FSM_ST_SHEET;
}

static inline hui_fsm_transition_t hui_fsm_step(hui_fsm_screen_t scr, bool dragging, hui_fsm_event_t ev) {
    hui_fsm_state_id_t sid = hui_fsm_encode(scr, dragging);
    if ((unsigned)ev >= (unsigned)HUI_FSM_EV_COUNT) {
        hui_fsm_transition_t noop = { (uint8_t)scr, (uint8_t)(scr == HUI_FSM_SHEET && dragging), 0, (uint8_t)(scr != HUI_FSM_NONE) };
        return noop;
    }
    return g_hui_fsm_table[sid][ev];
}

static inline bool hui_fsm_invariants_ok(hui_fsm_screen_t scr, bool dragging, bool overlay_open, bool swap_frozen) {
    if (dragging && scr != HUI_FSM_SHEET) return false;        /* DragOnlyInSheet */
    if (overlay_open != (scr != HUI_FSM_NONE)) return false;   /* OverlayMatchesScreen */
    if (swap_frozen != overlay_open) return false;             /* SwapMatchesOpen */
    return true;
}

#endif /* HUI_FSM_GEN_H */
