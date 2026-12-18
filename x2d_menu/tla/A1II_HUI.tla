---------------------------- MODULE A1II_HUI ----------------------------
(*
 * Formal TLA+ model of the Sony alpha 1 II (ILCE-1M2, Ver. 4.00) camera body
 * and the RAM-only HUI ("X2D-style") menu overlay.
 *
 * Design goals:
 *   1. Model the physical A1 II body states (power, Still/Movie/S&Q switch,
 *      mode dial, live view, recording, playback, AF/AE lock, OSD swap-freeze).
 *   2. Abstract the HUI UI to its structural navigation/modal/drag states so
 *      TLC can exhaustively check the entire state space in ~1 second.
 *   3. Check BOTH:
 *        - HardwareStrictGate = TRUE  (physical camera hook: when closed, only
 *          MENU enters HUI; all other inputs pass straight to Sony firmware)
 *        - HardwareStrictGate = FALSE (interactive web/macOS emulator: L0
 *          speed-edit & C1-C4 shortcuts active from Live View)
 *)

EXTENDS Integers, FiniteSets

CONSTANT HardwareStrictGate   \* BOOLEAN: TRUE = hardware hook, FALSE = simulator

VARIABLES
    \* ---- Physical Sony A1 II Body ----
    power,          \* "OFF" | "ON"
    sm_switch,      \* "STILL" | "MOVIE" | "SQ"
    mode_dial,      \* "M" | "PAS" | "MR"
    cam_mode,       \* "OFF" | "LIVE_VIEW" | "RECORDING" | "PLAYBACK"
    af_lock,        \* BOOLEAN (S1 half-press / AF-ON)
    ae_lock,        \* BOOLEAN (AEL toggle)

    \* ---- HUI Overlay & Abstracted UI State ----
    overlay,        \* "CLOSED" | "OPEN"
    swap_frozen,    \* BOOLEAN (libObj.so OSD double-buffer freeze)
    ui_screen,      \* "NONE" | "L1" | "HUB" | "L2" | "L3_FROM_L1" | "L3_FROM_L2" | "FIND" | "PROFILES"
    direct_l0,      \* BOOLEAN (opened L2/PROFILES straight from L0 -> unwind skips L1)
    dragging,       \* BOOLEAN (active touch drag on scale/WB pad/L3 fader)
    speed_edit,     \* BOOLEAN (L0 zero-chrome speed-edit plate)
    last_consumer   \* "NONE" | "SONY" | "HUI"

vars == <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
          overlay, swap_frozen, ui_screen, direct_l0, dragging,
          speed_edit, last_consumer>>

PowerVals     == {"OFF", "ON"}
SmVals        == {"STILL", "MOVIE", "SQ"}
ModeDialVals  == {"M", "PAS", "MR"}
CamModeVals   == {"OFF", "LIVE_VIEW", "RECORDING", "PLAYBACK"}
OverlayVals   == {"CLOSED", "OPEN"}
UiScreenVals  == {"NONE", "L1", "HUB", "L2", "L3_FROM_L1", "L3_FROM_L2", "FIND", "PROFILES"}
ConsumerVals  == {"NONE", "SONY", "HUI"}

DraggableScreens == {"L2", "L3_FROM_L1", "L3_FROM_L2"}
DirectL0Screens  == {"L2", "L3_FROM_L2", "PROFILES"}
CanDrag          == (overlay = "OPEN" /\ ui_screen \in DraggableScreens)
                    \/ (overlay = "CLOSED" /\ speed_edit)

\* ---- Helpers ----

CloseOverlayVars ==
    /\ overlay'     = "CLOSED"
    /\ swap_frozen' = FALSE
    /\ ui_screen'   = "NONE"
    /\ direct_l0'   = FALSE
    /\ dragging'    = FALSE

OpenOverlayTo(scr, from_l0) ==
    /\ overlay'     = "OPEN"
    /\ swap_frozen' = TRUE
    /\ ui_screen'   = scr
    /\ direct_l0'   = from_l0
    /\ dragging'    = FALSE
    /\ speed_edit'  = FALSE

\* ---- Initial State ----

Init ==
    /\ power         = "ON"
    /\ sm_switch     = "STILL"
    /\ mode_dial     = "M"
    /\ cam_mode      = "LIVE_VIEW"
    /\ af_lock       = FALSE
    /\ ae_lock       = FALSE
    /\ overlay       = "CLOSED"
    /\ swap_frozen   = FALSE
    /\ ui_screen     = "NONE"
    /\ direct_l0     = FALSE
    /\ dragging      = FALSE
    /\ speed_edit    = FALSE
    /\ last_consumer = "NONE"

\* ---- Physical Camera Body Actions ----

PowerOff ==
    /\ power = "ON"
    /\ power'         = "OFF"
    /\ cam_mode'      = "OFF"
    /\ af_lock'       = FALSE
    /\ ae_lock'       = FALSE
    /\ speed_edit'    = FALSE
    /\ CloseOverlayVars
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<sm_switch, mode_dial>>

PowerOn ==
    /\ power = "OFF"
    /\ power'         = "ON"
    /\ cam_mode'      = "LIVE_VIEW"
    /\ af_lock'       = FALSE
    /\ ae_lock'       = FALSE
    /\ speed_edit'    = FALSE
    /\ CloseOverlayVars
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<sm_switch, mode_dial>>

\* Shutter S1 half-press: exits Menu/Playback -> Live View & locks AF.
\* During RECORDING, locks AF without stopping recording. Never swallowed by HUI.
ShutterHalf ==
    /\ power = "ON"
    /\ IF cam_mode = "RECORDING" THEN
          /\ cam_mode'      = "RECORDING"
          /\ af_lock'       = TRUE
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, ae_lock>>
       ELSE
          /\ cam_mode'      = "LIVE_VIEW"
          /\ af_lock'       = TRUE
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, ae_lock>>

\* Shutter S2 full release: exits Menu/Playback -> Live View & captures still.
\* Blocked during active video RECORDING (no still capture mid-recording).
ShutterFull ==
    /\ power = "ON"
    /\ cam_mode # "RECORDING"
    /\ cam_mode'      = "LIVE_VIEW"
    /\ af_lock'       = FALSE
    /\ speed_edit'    = FALSE
    /\ CloseOverlayVars
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, ae_lock>>

\* Red Movie REC button: toggles recording.
\* Starting REC closes Menu/Playback and moves sm_switch out of STILL if needed.
MovieRec ==
    /\ power = "ON"
    /\ IF cam_mode = "RECORDING" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE
          /\ cam_mode'      = "RECORDING"
          /\ sm_switch'     = IF sm_switch = "STILL" THEN "MOVIE" ELSE sm_switch
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, af_lock, ae_lock>>

\* Still / Movie / S&Q hardware switch under the Mode Dial.
\* Switching to STILL while recording cleanly stops recording.
SetStillMovie(sm) ==
    /\ sm \in SmVals
    /\ sm # sm_switch
    /\ sm_switch' = sm
    /\ IF power = "OFF" THEN
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, cam_mode, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE IF cam_mode = "RECORDING" /\ sm = "STILL" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE IF cam_mode = "PLAYBACK" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, cam_mode, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

\* Mode Dial (M / PAS / MR). Ignored while actively recording.
SetModeDial(m) ==
    /\ m \in ModeDialVals
    /\ m # mode_dial
    /\ cam_mode # "RECORDING"
    /\ mode_dial' = m
    /\ IF power = "ON" /\ cam_mode = "PLAYBACK" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, cam_mode, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

\* AF-ON button: exits Menu/Playback -> Live View and engages AF lock.
AfOn ==
    /\ power = "ON"
    /\ IF cam_mode = "RECORDING" THEN
          /\ af_lock'       = TRUE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE
          /\ cam_mode'      = "LIVE_VIEW"
          /\ af_lock'       = TRUE
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, ae_lock>>

\* AEL button: toggles AE lock only when actively shooting (Live View w/ closed menu or Recording).
AelToggle ==
    /\ power = "ON"
    /\ overlay = "CLOSED"
    /\ cam_mode \in {"LIVE_VIEW", "RECORDING"}
    /\ ae_lock'       = ~ae_lock
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock,
                   overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

\* Front C5 Speed Boost button: only meaningful in Still Live View; closes Menu if open.
C5SpeedBoost ==
    /\ power = "ON"
    /\ cam_mode # "RECORDING"
    /\ IF HardwareStrictGate /\ overlay = "OPEN" THEN
          \* Current hardware overlay maps C5_ON inside open menu to System tab (L1)
          /\ ui_screen'     = "L1"
          /\ direct_l0'     = FALSE
          /\ dragging'      = FALSE
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                         overlay, swap_frozen, speed_edit>>
       ELSE
          /\ cam_mode'      = "LIVE_VIEW"
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, af_lock, ae_lock>>

\* Playback (▶) button: blocked during RECORDING.
\* In HardwareStrictGate when menu is open, PLAY_ON acts as Back/Unwind (HUI_EVT_BTN_TRASH).
PlayBtn ==
    /\ power = "ON"
    /\ cam_mode # "RECORDING"
    /\ IF cam_mode = "PLAYBACK" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE IF HardwareStrictGate /\ overlay = "OPEN" THEN
          \* On hardware, PLAY_ON inside HUI unwinds one level (same as BackTrash)
          /\ IF ui_screen = "L3_FROM_L2" THEN
                /\ ui_screen'     = "L2"
                /\ dragging'      = FALSE
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                               overlay, swap_frozen, direct_l0, speed_edit>>
             ELSE IF ui_screen \in {"L2", "L3_FROM_L1", "HUB", "FIND", "PROFILES"} /\ ~direct_l0 THEN
                /\ ui_screen'     = "L1"
                /\ dragging'      = FALSE
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                               overlay, swap_frozen, direct_l0, speed_edit>>
             ELSE
                /\ CloseOverlayVars
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock, speed_edit>>
       ELSE
          /\ cam_mode'      = "PLAYBACK"
          /\ af_lock'       = FALSE
          /\ ae_lock'       = FALSE
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial>>

\* ---- HUI Overlay & Navigation Actions ----

\* MENU button: blocked during RECORDING; toggles HUI overlay (exits Playback first).
MenuBtn ==
    /\ power = "ON"
    /\ cam_mode # "RECORDING"
    /\ IF overlay = "OPEN" THEN
          /\ CloseOverlayVars
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock, speed_edit>>
       ELSE
          /\ cam_mode'      = "LIVE_VIEW"
          /\ OpenOverlayTo("L1", FALSE)
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, af_lock, ae_lock>>

\* Custom C1-C4 buttons: switch tab to L1 (clearing any modal/drag).
\* Under HardwareStrictGate, C1-C4 only act in HUI when overlay is already OPEN.
CustomC1to4 ==
    /\ power = "ON"
    /\ cam_mode # "RECORDING"
    /\ IF overlay = "OPEN" THEN
          /\ ui_screen'     = "L1"
          /\ direct_l0'     = FALSE
          /\ dragging'      = FALSE
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                         overlay, swap_frozen, speed_edit>>
       ELSE IF ~HardwareStrictGate THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ OpenOverlayTo("L1", FALSE)
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, af_lock, ae_lock>>
       ELSE
          \* Passes untouched to Sony stock firmware
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

\* Deterministic Back / Trash unwind chain:
\*   Playback -> Live View
\*   L0 Speed-Edit -> Live View
\*   L3_FROM_L2 -> L2
\*   L2 / L3_FROM_L1 / HUB / FIND / PROFILES -> L1 (or CLOSED if direct_l0)
\*   L1 -> CLOSED
BackTrashBtn ==
    /\ power = "ON"
    /\ IF cam_mode = "PLAYBACK" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE IF overlay = "CLOSED" /\ speed_edit /\ ~HardwareStrictGate THEN
          /\ speed_edit'    = FALSE
          /\ dragging'      = FALSE
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0>>
       ELSE IF overlay = "OPEN" THEN
          /\ IF ui_screen = "L3_FROM_L2" THEN
                /\ ui_screen'     = "L2"
                /\ dragging'      = FALSE
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                               overlay, swap_frozen, direct_l0, speed_edit>>
             ELSE IF ui_screen \in {"L2", "L3_FROM_L1", "HUB", "FIND", "PROFILES"} /\ ~direct_l0 THEN
                /\ ui_screen'     = "L1"
                /\ dragging'      = FALSE
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                               overlay, swap_frozen, direct_l0, speed_edit>>
             ELSE
                /\ CloseOverlayVars
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock, speed_edit>>
       ELSE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

\* UI navigation inside OPEN HUI overlay
OpenFromL1(target) ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ ui_screen = "L1"
    /\ target \in {"HUB", "L2", "L3_FROM_L1", "FIND", "PROFILES"}
    /\ ui_screen'     = target
    /\ direct_l0'     = FALSE
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   overlay, swap_frozen, speed_edit>>

\* From HUB, FIND, or PROFILES jumping into L1, L2, or L3
JumpFromAux(target) ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ ui_screen \in {"HUB", "FIND", "PROFILES"}
    /\ target \in {"L1", "L2", "L3_FROM_L1"}
    /\ ui_screen'     = target
    /\ direct_l0'     = FALSE
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   overlay, swap_frozen, speed_edit>>

\* Drill from L2 into its L3 pro sheet (preserves direct_l0 so double-back returns to L0)
DrillL2ToL3 ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ ui_screen = "L2"
    /\ ui_screen'     = "L3_FROM_L2"
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   overlay, swap_frozen, direct_l0, speed_edit>>

\* Direct L0 ribbon / control-wheel jump into L2 or PROFILES (simulator / L0 HUD mode)
OpenDirectFromL0(target) ==
    /\ ~HardwareStrictGate
    /\ power = "ON"
    /\ cam_mode = "LIVE_VIEW"
    /\ overlay = "CLOSED"
    /\ target \in {"L2", "PROFILES"}
    /\ OpenOverlayTo(target, TRUE)
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock>>

\* L0 Zero-Chrome Speed-Edit Plate (simulator / L0 HUD mode only)
TriggerSpeedEdit ==
    /\ ~HardwareStrictGate
    /\ power = "ON"
    /\ cam_mode = "LIVE_VIEW"
    /\ overlay = "CLOSED"
    /\ ~speed_edit
    /\ speed_edit'    = TRUE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   overlay, swap_frozen, ui_screen, direct_l0, dragging>>

DismissSpeedEdit ==
    /\ power = "ON"
    /\ speed_edit
    /\ speed_edit'    = FALSE
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   overlay, swap_frozen, ui_screen, direct_l0>>

\* Touch drag on L2 scale/WB pad, L3 fader, or L0 Speed-Edit fader
StartDrag ==
    /\ power = "ON"
    /\ CanDrag
    /\ ~dragging
    /\ dragging'      = TRUE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   overlay, swap_frozen, ui_screen, direct_l0, speed_edit>>

EndDrag ==
    /\ power = "ON"
    /\ dragging
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   overlay, swap_frozen, ui_screen, direct_l0, speed_edit>>

\* "Return to Stock Sony UI" button inside System / FIND
ExitToStock ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ CloseOverlayVars
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock, speed_edit>>

\* ---- Next-State Relation ----

Next ==
    \/ PowerOff
    \/ PowerOn
    \/ ShutterHalf
    \/ ShutterFull
    \/ MovieRec
    \/ \E sm \in SmVals : SetStillMovie(sm)
    \/ \E m \in ModeDialVals : SetModeDial(m)
    \/ AfOn
    \/ AelToggle
    \/ C5SpeedBoost
    \/ PlayBtn
    \/ MenuBtn
    \/ CustomC1to4
    \/ BackTrashBtn
    \/ \E t \in {"HUB", "L2", "L3_FROM_L1", "FIND", "PROFILES"} : OpenFromL1(t)
    \/ \E t \in {"L1", "L2", "L3_FROM_L1"} : JumpFromAux(t)
    \/ DrillL2ToL3
    \/ \E t \in {"L2", "PROFILES"} : OpenDirectFromL0(t)
    \/ TriggerSpeedEdit
    \/ DismissSpeedEdit
    \/ StartDrag
    \/ EndDrag
    \/ ExitToStock

Spec == Init /\ [][Next]_vars

\* ---- Safety Invariants ----

TypeOK ==
    /\ power         \in PowerVals
    /\ sm_switch     \in SmVals
    /\ mode_dial     \in ModeDialVals
    /\ cam_mode      \in CamModeVals
    /\ af_lock       \in BOOLEAN
    /\ ae_lock       \in BOOLEAN
    /\ overlay       \in OverlayVals
    /\ swap_frozen   \in BOOLEAN
    /\ ui_screen     \in UiScreenVals
    /\ direct_l0     \in BOOLEAN
    /\ dragging      \in BOOLEAN
    /\ speed_edit    \in BOOLEAN
    /\ last_consumer \in ConsumerVals

\* 1. Power-off always leaves body, OSD freeze, and UI completely clean
PowerOffClean ==
    (power = "OFF") <=> (cam_mode = "OFF")

PowerOffNoResidue ==
    (power = "OFF") =>
        /\ ~af_lock /\ ~ae_lock
        /\ overlay = "CLOSED" /\ ~swap_frozen
        /\ ui_screen = "NONE" /\ ~direct_l0 /\ ~dragging /\ ~speed_edit

\* 2. Hardware OSD double-buffer freeze ALWAYS matches overlay open state
SwapFreezeMatchesOverlay ==
    swap_frozen <=> (overlay = "OPEN")

\* 3. Recording can only happen when ON, in MOVIE or S&Q, with menu closed & no playback
RecordingConsistent ==
    (cam_mode = "RECORDING") =>
        /\ power = "ON"
        /\ sm_switch \in {"MOVIE", "SQ"}
        /\ overlay = "CLOSED"
        /\ ~swap_frozen
        /\ ~speed_edit

\* 4. Playback is mutually exclusive with menu, AF/AE lock, and speed-edit
PlaybackExclusive ==
    (cam_mode = "PLAYBACK") =>
        /\ power = "ON"
        /\ overlay = "CLOSED"
        /\ ~swap_frozen
        /\ ~af_lock /\ ~ae_lock
        /\ ~speed_edit

\* 5. Overlay only opens in Live View; closed overlay has zero stale modal/drag state
OverlayCoherent ==
    /\ (overlay = "OPEN") =>
          /\ cam_mode = "LIVE_VIEW"
          /\ ui_screen # "NONE"
          /\ ~speed_edit
    /\ (overlay = "CLOSED") =>
          /\ ui_screen = "NONE"
          /\ ~direct_l0
          /\ (~speed_edit => ~dragging)

\* 6. No stuck drag state outside draggable screens (L2, L3, or L0 Speed-Edit)
DragCoherent ==
    dragging => CanDrag

\* 7. Direct-from-L0 flag only set on screens reachable directly from L0 (or their L3 child)
DirectL0Coherent ==
    direct_l0 => (overlay = "OPEN" /\ ui_screen \in DirectL0Screens)

\* 8. Speed-Edit plate only visible in Live View with overlay closed, and NEVER under HardwareStrictGate
SpeedEditCoherent ==
    speed_edit => (~HardwareStrictGate /\ cam_mode = "LIVE_VIEW" /\ overlay = "CLOSED")

\* 9. Bounded 3-tier unwind depth (exact number of Back/Trash presses to return to Live View)
UnwindDepth ==
    IF overlay = "CLOSED" THEN 0
    ELSE IF ui_screen = "L1" THEN 1
    ELSE IF ui_screen = "L3_FROM_L2" THEN (IF direct_l0 THEN 2 ELSE 3)
    ELSE (IF direct_l0 THEN 1 ELSE 2)

MaxDepthThree == UnwindDepth <= 3

\* ---- Action Properties (verified on every single transition!) ----

\* Every Back/Trash press while HUI is open strictly reduces unwind depth by 1
BoundedUnwind ==
    [][ (overlay = "OPEN" /\ BackTrashBtn) => (UnwindDepth' = UnwindDepth - 1) ]_vars

\* Shutter, Power, REC, and AF-ON are NEVER swallowed by HUI
CriticalBodyInputsNeverSwallowed ==
    [][ (ShutterHalf \/ ShutterFull \/ MovieRec \/ PowerOff \/ PowerOn \/ AfOn)
        => (last_consumer' = "SONY") ]_vars

\* Under HardwareStrictGate, when overlay is CLOSED, only MenuBtn can ever open HUI
HardwareClosedGateStrict ==
    [][ (HardwareStrictGate /\ overlay = "CLOSED" /\ overlay' = "OPEN")
        => MenuBtn ]_vars

=============================================================================
