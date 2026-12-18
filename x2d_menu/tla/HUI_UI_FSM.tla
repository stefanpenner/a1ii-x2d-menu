---------------------------- MODULE HUI_UI_FSM ----------------------------
(*
 * Single-source-of-truth TLA+ UI State Machine for the Sony alpha 1 II HUI
 * overlay, grounded in the real camera hardware:
 *
 *   - Closed (NONE): Sony owns 100% of Live View, dials, and touch.
 *     ONLY MENU opens HUI. Zero L0 speed-edit widgets or L0 drags.
 *   - Strict 2-level hierarchy: NONE (Live View) -> GRID (L1) -> SHEET (L2/Pro/Hub/Find/MR).
 *   - Zero hidden return flags (no direct_from_l0, no l3_return_modal).
 *   - Single drag state, strictly scoped to SHEET.
 *   - swap_frozen is derived: screen # "NONE".
 *   - Camera-priority hardware controls (Shutter S1/S2, Movie REC, AF-ON,
 *     PLAY, C5, Power OFF, USB Shutdown) ALWAYS close HUI and pass to Sony.
 *
 * This module is BOTH exhaustively verified by TLC AND compiled directly into
 * x2d_menu/core/hui_fsm_gen.h by x2d_menu/tools/gen_hui_fsm.py.
 *)

EXTENDS Integers, TLC

Screens == {"NONE", "GRID", "SHEET"}

Events == {
    "MENU",
    "BACK",
    "OPEN_SHEET",
    "CLOSE_SHEET",
    "DRAG_START",
    "DRAG_END",
    "TAB_JUMP",
    "CAMERA_PRIORITY",
    "EXIT_STOCK"
}

\* Pure, total deterministic UI transition function — evaluated by TLC & emitted to C!
Transition(scr, drag, ev) ==
    IF ev = "MENU" THEN
        IF scr = "NONE"
            THEN [scr |-> "GRID", drag |-> FALSE, consume |-> TRUE]
            ELSE [scr |-> "NONE", drag |-> FALSE, consume |-> TRUE]
    ELSE IF ev = "BACK" THEN
        IF scr = "SHEET"
            THEN [scr |-> "GRID", drag |-> FALSE, consume |-> TRUE]
        ELSE IF scr = "GRID"
            THEN [scr |-> "NONE", drag |-> FALSE, consume |-> TRUE]
            ELSE [scr |-> "NONE", drag |-> FALSE, consume |-> FALSE]
    ELSE IF ev = "OPEN_SHEET" THEN
        IF scr = "NONE"
            THEN [scr |-> "NONE",  drag |-> FALSE, consume |-> FALSE]
            ELSE [scr |-> "SHEET", drag |-> FALSE, consume |-> TRUE]
    ELSE IF ev = "CLOSE_SHEET" THEN
        IF scr = "SHEET"
            THEN [scr |-> "GRID", drag |-> FALSE, consume |-> TRUE]
            ELSE [scr |-> scr,    drag |-> FALSE, consume |-> (scr # "NONE")]
    ELSE IF ev = "DRAG_START" THEN
        IF scr = "SHEET"
            THEN [scr |-> "SHEET", drag |-> TRUE,  consume |-> TRUE]
            ELSE [scr |-> scr,     drag |-> FALSE, consume |-> (scr # "NONE")]
    ELSE IF ev = "DRAG_END" THEN
        IF scr = "SHEET"
            THEN [scr |-> "SHEET", drag |-> FALSE, consume |-> TRUE]
            ELSE [scr |-> scr,     drag |-> FALSE, consume |-> (scr # "NONE")]
    ELSE IF ev = "TAB_JUMP" THEN
        IF scr = "NONE"
            THEN [scr |-> "NONE", drag |-> FALSE, consume |-> FALSE]
            ELSE [scr |-> "GRID", drag |-> FALSE, consume |-> TRUE]
    ELSE IF ev = "CAMERA_PRIORITY" THEN
        \* Shutter, REC, AF-ON, PLAY, C5, Power, USB Shutdown ALWAYS close & pass to Sony
        [scr |-> "NONE", drag |-> FALSE, consume |-> FALSE]
    ELSE \* "EXIT_STOCK"
        [scr |-> "NONE", drag |-> FALSE, consume |-> (scr # "NONE")]

\* ---- State Machine & Properties Checked by TLC ----

VARIABLES screen, dragging, last_ev, last_consume

vars == <<screen, dragging, last_ev, last_consume>>

OverlayOpen == screen # "NONE"
SwapFrozen  == OverlayOpen

UnwindDepth ==
    IF screen = "NONE" THEN 0
    ELSE IF screen = "GRID" THEN 1
    ELSE 2

Init ==
    /\ screen       = "NONE"
    /\ dragging     = FALSE
    /\ last_ev      = "NONE"
    /\ last_consume = FALSE

Step(ev) ==
    LET r == Transition(screen, dragging, ev) IN
    /\ screen'       = r.scr
    /\ dragging'     = r.drag
    /\ last_ev'      = ev
    /\ last_consume' = r.consume

Next == \E ev \in Events : Step(ev)

Spec == Init /\ [][Next]_vars /\ SF_vars(Step("MENU"))

\* ---- Safety Invariants ----

TypeOK ==
    /\ screen       \in Screens
    /\ dragging     \in BOOLEAN
    /\ last_consume \in BOOLEAN

DragOnlyInSheet == dragging => (screen = "SHEET")
MaxDepthTwo     == UnwindDepth <= 2

\* ---- Action & Liveness Properties ----

\* Closed overlay NEVER consumes anything except MENU, and ONLY MENU can open it
ClosedGateStrict ==
    [][ (screen = "NONE" /\ screen' # "NONE") => (last_ev' = "MENU" /\ last_consume') ]_vars

ClosedNeverSwallowsNonMenu ==
    [][ (screen = "NONE" /\ last_ev' # "MENU") => (~last_consume' /\ screen' = "NONE") ]_vars

\* Camera-priority controls ALWAYS close HUI, clear drag, unfreeze swap, and pass to Sony
CameraPriorityPasses ==
    [][ (last_ev' = "CAMERA_PRIORITY")
        => (screen' = "NONE" /\ ~dragging' /\ ~SwapFrozen' /\ ~last_consume') ]_vars

\* Every BACK press while open strictly reduces unwind depth by 1 (max 2 presses to Live View)
BoundedUnwind ==
    [][ (OverlayOpen /\ last_ev' = "BACK") => (UnwindDepth' = UnwindDepth - 1 /\ ~dragging') ]_vars

\* Liveness: from ANY UI state, BACK always recovers cleanly to Live View
AlwaysRecovers == TRUE ~> (screen = "NONE" /\ ~dragging /\ ~SwapFrozen)

=============================================================================
