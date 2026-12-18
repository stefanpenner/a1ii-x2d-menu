---------------------------- MODULE A1II_HUI ----------------------------
(*
 * Formal TLA+ model of the Sony alpha 1 II (ILCE-1M2, Ver. 4.00) camera body
 * and the current HUI ("X2D-style") menu overlay.
 *
 * Models:
 *   1. Physical A1 II body: power, Still/Movie/S&Q switch, Mode dial,
 *      2-stage S1/S2 shutter, Live View / Recording / Playback, AF/AE lock,
 *      OSD swap-freeze, and flagship setting interlocks (Electronic Shutter x
 *      Pre-Capture x Open Gate).
 *   2. Current HUI UI: 3-tier progressive disclosure (L0 Speed-Edit, L1, HUB,
 *      L2, L3_FROM_L1, L3_FROM_L2, FIND, PROFILES, direct_l0, drag state).
 *   3. Safety invariants, action properties (BoundedUnwind, event ownership),
 *      and temporal liveness (AlwaysRecoverableToLiveView).
 *)

EXTENDS Integers, FiniteSets

CONSTANT HardwareStrictGate   \* BOOLEAN: TRUE = hardware hook, FALSE = simulator

VARIABLES
    \* ---- Physical Sony A1 II Body ----
    power,          \* "OFF" | "ON"
    sm_switch,      \* "STILL" | "MOVIE" | "SQ"
    mode_dial,      \* "M" | "PAS" | "MR"
    cam_mode,       \* "OFF" | "LIVE_VIEW" | "RECORDING" | "PLAYBACK"
    shutter,        \* "UP" | "S1" | "S2" (2-stage physical shutter button)
    af_lock,        \* BOOLEAN (S1 half-press / AF-ON)
    ae_lock,        \* BOOLEAN (AEL toggle)

    \* ---- A1 II Flagship Setting Interlocks ----
    e_shutter,      \* BOOLEAN (TRUE = Electronic/Auto, FALSE = Mechanical)
    pre_capture,    \* BOOLEAN (requires e_shutter)
    open_gate,      \* BOOLEAN (Open Gate 3x3 — requires ~high_fps)
    high_fps,       \* BOOLEAN (60p / 120p — requires ~open_gate)

    \* ---- HUI Overlay & Abstracted UI State ----
    overlay,        \* "CLOSED" | "OPEN"
    swap_frozen,    \* BOOLEAN (libObj.so OSD double-buffer freeze)
    ui_screen,      \* "NONE" | "L1" | "HUB" | "L2" | "L3_FROM_L1" | "L3_FROM_L2" | "FIND" | "PROFILES"
    direct_l0,      \* BOOLEAN (opened L2/PROFILES straight from L0 -> unwind skips L1)
    dragging,       \* BOOLEAN (active touch drag on L2, L3, or L0 Speed-Edit)
    speed_edit,     \* BOOLEAN (L0 zero-chrome speed-edit plate)
    last_consumer   \* "NONE" | "SONY" | "HUI"

vars == <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
          e_shutter, pre_capture, open_gate, high_fps, high_fps,
          overlay, swap_frozen, ui_screen, direct_l0, dragging,
          speed_edit, last_consumer>>

PowerVals     == {"OFF", "ON"}
SmVals        == {"STILL", "MOVIE", "SQ"}
ModeDialVals  == {"M", "PAS", "MR"}
CamModeVals   == {"OFF", "LIVE_VIEW", "RECORDING", "PLAYBACK"}
ShutterVals   == {"UP", "S1", "S2"}
OverlayVals   == {"CLOSED", "OPEN"}
UiScreenVals  == {"NONE", "L1", "HUB", "L2", "L3_FROM_L1", "L3_FROM_L2", "FIND", "PROFILES"}
ConsumerVals  == {"NONE", "SONY", "HUI"}

DraggableScreens == {"L2", "L3_FROM_L1", "L3_FROM_L2"}
DirectL0Screens  == {"L2", "L3_FROM_L2", "PROFILES"}
CanDrag          == (overlay = "OPEN" /\ ui_screen \in DraggableScreens)
                    \/ (overlay = "CLOSED" /\ speed_edit)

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
    /\ shutter       = "UP"
    /\ af_lock       = FALSE
    /\ ae_lock       = FALSE
    /\ e_shutter     = TRUE
    /\ pre_capture   = TRUE
    /\ open_gate     = TRUE
    /\ high_fps      = FALSE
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
    /\ shutter'       = "UP"
    /\ af_lock'       = FALSE
    /\ ae_lock'       = FALSE
    /\ speed_edit'    = FALSE
    /\ CloseOverlayVars
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<sm_switch, mode_dial, e_shutter, pre_capture, open_gate, high_fps>>

PowerOn ==
    /\ power = "OFF"
    /\ power'         = "ON"
    /\ cam_mode'      = "LIVE_VIEW"
    /\ shutter'       = "UP"
    /\ af_lock'       = FALSE
    /\ ae_lock'       = FALSE
    /\ speed_edit'    = FALSE
    /\ CloseOverlayVars
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<sm_switch, mode_dial, e_shutter, pre_capture, open_gate, high_fps>>

\* 2-stage Shutter: UP -> S1 (half-press) -> S2 (full release) -> S1 -> UP
ShutterPressS1 ==
    /\ power = "ON"
    /\ shutter = "UP"
    /\ shutter'       = "S1"
    /\ af_lock'       = TRUE
    /\ speed_edit'    = FALSE
    /\ CloseOverlayVars
    /\ cam_mode'      = IF cam_mode = "RECORDING" THEN "RECORDING" ELSE "LIVE_VIEW"
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, ae_lock, e_shutter, pre_capture, open_gate, high_fps>>

ShutterPressS2 ==
    /\ power = "ON"
    /\ shutter = "S1"
    /\ cam_mode = "LIVE_VIEW"   \* Still capture blocked during active video RECORDING
    /\ shutter'       = "S2"
    /\ speed_edit'    = FALSE
    /\ CloseOverlayVars
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, high_fps>>

ShutterReleaseS2 ==
    /\ power = "ON"
    /\ shutter = "S2"
    /\ shutter'       = "S1"
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, high_fps,
                   overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

ShutterReleaseS1 ==
    /\ power = "ON"
    /\ shutter = "S1"
    /\ shutter'       = "UP"
    /\ af_lock'       = FALSE
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, high_fps,
                   overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

\* Red Movie REC button (only when shutter is not mid-capture S2)
MovieRec ==
    /\ power = "ON"
    /\ shutter # "S2"
    /\ IF cam_mode = "RECORDING" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE
          /\ cam_mode'      = "RECORDING"
          /\ sm_switch'     = IF sm_switch = "STILL" THEN "MOVIE" ELSE sm_switch
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps>>

\* Still / Movie / S&Q switch
SetStillMovie(sm) ==
    /\ sm \in SmVals
    /\ sm # sm_switch
    /\ shutter = "UP"
    /\ sm_switch' = sm
    /\ IF power = "OFF" THEN
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE IF cam_mode = "RECORDING" /\ sm = "STILL" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE IF cam_mode = "PLAYBACK" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

\* Mode Dial (M / PAS / MR). Ignored while recording or mid-shutter.
SetModeDial(m) ==
    /\ m \in ModeDialVals
    /\ m # mode_dial
    /\ cam_mode # "RECORDING"
    /\ shutter = "UP"
    /\ mode_dial' = m
    /\ IF power = "ON" /\ cam_mode = "PLAYBACK" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

\* ---- A1 II Flagship Setting Interlocks (matches hui_state.c conflict rules) ----

ToggleShutterType ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ e_shutter'   = ~e_shutter
    /\ pre_capture' = IF e_shutter THEN FALSE ELSE pre_capture  \* Mech shutter disables Pre-Capture
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   open_gate, high_fps, overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

TogglePreCapture ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ IF pre_capture THEN
          /\ pre_capture' = FALSE
          /\ UNCHANGED e_shutter
       ELSE
          /\ pre_capture' = TRUE
          /\ e_shutter'   = TRUE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   open_gate, high_fps, overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

ToggleOpenGate ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ IF open_gate THEN
          /\ open_gate' = FALSE
          /\ UNCHANGED high_fps
       ELSE
          /\ open_gate' = TRUE
          /\ high_fps'  = FALSE  \* Open Gate 3x3 max 30p (disables 60p/120p)
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

ToggleHighFps ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ IF high_fps THEN
          /\ high_fps' = FALSE
          /\ UNCHANGED open_gate
       ELSE
          /\ high_fps'  = TRUE
          /\ open_gate' = FALSE  \* 60p/120p exits Open Gate 3x3 cleanly
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

\* ---- Other Body & HUI Buttons ----

AfOn ==
    /\ power = "ON"
    /\ shutter # "S2"
    /\ IF cam_mode = "RECORDING" THEN
          /\ af_lock'       = TRUE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE
          /\ cam_mode'      = "LIVE_VIEW"
          /\ af_lock'       = TRUE
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps>>

AelToggle ==
    /\ power = "ON"
    /\ overlay = "CLOSED"
    /\ cam_mode \in {"LIVE_VIEW", "RECORDING"}
    /\ ae_lock'       = ~ae_lock
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock,
                   e_shutter, pre_capture, open_gate, high_fps,
                   overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

C5SpeedBoost ==
    /\ power = "ON"
    /\ cam_mode # "RECORDING"
    /\ shutter = "UP"
    /\ IF HardwareStrictGate /\ overlay = "OPEN" THEN
          /\ ui_screen'     = "L1"
          /\ direct_l0'     = FALSE
          /\ dragging'      = FALSE
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, speed_edit>>
       ELSE
          /\ cam_mode'      = "LIVE_VIEW"
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps>>

PlayBtn ==
    /\ power = "ON"
    /\ cam_mode # "RECORDING"
    /\ shutter = "UP"
    /\ IF cam_mode = "PLAYBACK" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE IF HardwareStrictGate /\ overlay = "OPEN" THEN
          /\ IF ui_screen = "L3_FROM_L2" THEN
                /\ ui_screen'     = "L2"
                /\ dragging'      = FALSE
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                               e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, direct_l0, speed_edit>>
             ELSE IF ui_screen \in {"L2", "L3_FROM_L1", "HUB", "FIND", "PROFILES"} /\ ~direct_l0 THEN
                /\ ui_screen'     = "L1"
                /\ dragging'      = FALSE
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                               e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, direct_l0, speed_edit>>
             ELSE
                /\ CloseOverlayVars
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                               e_shutter, pre_capture, open_gate, high_fps, speed_edit>>
       ELSE
          /\ cam_mode'      = "PLAYBACK"
          /\ af_lock'       = FALSE
          /\ ae_lock'       = FALSE
          /\ speed_edit'    = FALSE
          /\ CloseOverlayVars
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, e_shutter, pre_capture, open_gate, high_fps>>

MenuBtn ==
    /\ power = "ON"
    /\ cam_mode # "RECORDING"
    /\ shutter = "UP"
    /\ IF overlay = "OPEN" THEN
          /\ CloseOverlayVars
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, speed_edit>>
       ELSE
          /\ cam_mode'      = "LIVE_VIEW"
          /\ OpenOverlayTo("L1", FALSE)
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps>>

CustomC1to4 ==
    /\ power = "ON"
    /\ cam_mode # "RECORDING"
    /\ shutter = "UP"
    /\ IF overlay = "OPEN" THEN
          /\ ui_screen'     = "L1"
          /\ direct_l0'     = FALSE
          /\ dragging'      = FALSE
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, speed_edit>>
       ELSE IF ~HardwareStrictGate THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ OpenOverlayTo("L1", FALSE)
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps>>
       ELSE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

BackTrashBtn ==
    /\ power = "ON"
    /\ shutter = "UP"
    /\ IF cam_mode = "PLAYBACK" THEN
          /\ cam_mode'      = "LIVE_VIEW"
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>
       ELSE IF overlay = "CLOSED" /\ speed_edit /\ ~HardwareStrictGate THEN
          /\ speed_edit'    = FALSE
          /\ dragging'      = FALSE
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, ui_screen, direct_l0>>
       ELSE IF overlay = "OPEN" THEN
          /\ IF ui_screen = "L3_FROM_L2" THEN
                /\ ui_screen'     = "L2"
                /\ dragging'      = FALSE
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                               e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, direct_l0, speed_edit>>
             ELSE IF ui_screen \in {"L2", "L3_FROM_L1", "HUB", "FIND", "PROFILES"} /\ ~direct_l0 THEN
                /\ ui_screen'     = "L1"
                /\ dragging'      = FALSE
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                               e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, direct_l0, speed_edit>>
             ELSE
                /\ CloseOverlayVars
                /\ last_consumer' = "HUI"
                /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                               e_shutter, pre_capture, open_gate, high_fps, speed_edit>>
       ELSE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps,
                         overlay, swap_frozen, ui_screen, direct_l0, dragging, speed_edit>>

OpenFromL1(target) ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ ui_screen = "L1"
    /\ target \in {"HUB", "L2", "L3_FROM_L1", "FIND", "PROFILES"}
    /\ ui_screen'     = target
    /\ direct_l0'     = FALSE
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, speed_edit>>

JumpFromAux(target) ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ ui_screen \in {"HUB", "FIND", "PROFILES"}
    /\ target \in {"L1", "L2", "L3_FROM_L1"}
    /\ ui_screen'     = target
    /\ direct_l0'     = FALSE
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, speed_edit>>

DrillL2ToL3 ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ ui_screen = "L2"
    /\ ui_screen'     = "L3_FROM_L2"
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, direct_l0, speed_edit>>

OpenDirectFromL0(target) ==
    /\ ~HardwareStrictGate
    /\ power = "ON"
    /\ cam_mode = "LIVE_VIEW"
    /\ shutter = "UP"
    /\ overlay = "CLOSED"
    /\ target \in {"L2", "PROFILES"}
    /\ OpenOverlayTo(target, TRUE)
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps>>

TriggerSpeedEdit ==
    /\ ~HardwareStrictGate
    /\ power = "ON"
    /\ cam_mode = "LIVE_VIEW"
    /\ shutter = "UP"
    /\ overlay = "CLOSED"
    /\ ~speed_edit
    /\ speed_edit'    = TRUE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, ui_screen, direct_l0, dragging>>

DismissSpeedEdit ==
    /\ power = "ON"
    /\ speed_edit
    /\ speed_edit'    = FALSE
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, ui_screen, direct_l0>>

StartDrag ==
    /\ power = "ON"
    /\ CanDrag
    /\ ~dragging
    /\ dragging'      = TRUE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, ui_screen, direct_l0, speed_edit>>

EndDrag ==
    /\ power = "ON"
    /\ dragging
    /\ dragging'      = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, overlay, swap_frozen, ui_screen, direct_l0, speed_edit>>

ExitToStock ==
    /\ power = "ON"
    /\ overlay = "OPEN"
    /\ CloseOverlayVars
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, speed_edit>>

Next ==
    \/ PowerOff
    \/ PowerOn
    \/ ShutterPressS1
    \/ ShutterPressS2
    \/ ShutterReleaseS2
    \/ ShutterReleaseS1
    \/ MovieRec
    \/ \E sm \in SmVals : SetStillMovie(sm)
    \/ \E m \in ModeDialVals : SetModeDial(m)
    \/ ToggleShutterType
    \/ TogglePreCapture
    \/ ToggleOpenGate
    \/ ToggleHighFps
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

\* Fairness for checking recoverability: if the user releases shutter / stops rec / unwinds, it succeeds
RecoverySpec ==
    Spec
    /\ SF_vars(PowerOn)
    /\ SF_vars(ShutterReleaseS2)
    /\ SF_vars(ShutterReleaseS1)
    /\ SF_vars(MovieRec)
    /\ SF_vars(BackTrashBtn)

\* ---- Safety Invariants ----

TypeOK ==
    /\ power         \in PowerVals
    /\ sm_switch     \in SmVals
    /\ mode_dial     \in ModeDialVals
    /\ cam_mode      \in CamModeVals
    /\ shutter       \in ShutterVals
    /\ af_lock       \in BOOLEAN
    /\ ae_lock       \in BOOLEAN
    /\ e_shutter     \in BOOLEAN
    /\ pre_capture   \in BOOLEAN
    /\ open_gate     \in BOOLEAN
    /\ high_fps      \in BOOLEAN
    /\ overlay       \in OverlayVals
    /\ swap_frozen   \in BOOLEAN
    /\ ui_screen     \in UiScreenVals
    /\ direct_l0     \in BOOLEAN
    /\ dragging      \in BOOLEAN
    /\ speed_edit    \in BOOLEAN
    /\ last_consumer \in ConsumerVals

PowerOffClean ==
    (power = "OFF") <=> (cam_mode = "OFF")

PowerOffNoResidue ==
    (power = "OFF") =>
        /\ shutter = "UP" /\ ~af_lock /\ ~ae_lock
        /\ overlay = "CLOSED" /\ ~swap_frozen
        /\ ui_screen = "NONE" /\ ~direct_l0 /\ ~dragging /\ ~speed_edit

SwapFreezeMatchesOverlay ==
    swap_frozen <=> (overlay = "OPEN")

RecordingConsistent ==
    (cam_mode = "RECORDING") =>
        /\ power = "ON"
        /\ sm_switch \in {"MOVIE", "SQ"}
        /\ shutter # "S2"
        /\ overlay = "CLOSED"
        /\ ~swap_frozen
        /\ ~speed_edit

PlaybackExclusive ==
    (cam_mode = "PLAYBACK") =>
        /\ power = "ON"
        /\ shutter = "UP"
        /\ overlay = "CLOSED"
        /\ ~swap_frozen
        /\ ~af_lock /\ ~ae_lock
        /\ ~speed_edit

ShutterCoherent ==
    /\ (shutter = "S2") => (cam_mode = "LIVE_VIEW" /\ overlay = "CLOSED")
    /\ (shutter # "UP") => (power = "ON" /\ overlay = "CLOSED" /\ ~speed_edit)

\* Real A1 II hardware setting interlocks (exact match to hui_state.c)
InterlocksValid ==
    /\ pre_capture => e_shutter
    /\ open_gate   => ~high_fps

OverlayCoherent ==
    /\ (overlay = "OPEN") =>
          /\ cam_mode = "LIVE_VIEW"
          /\ shutter = "UP"
          /\ ui_screen # "NONE"
          /\ ~speed_edit
    /\ (overlay = "CLOSED") =>
          /\ ui_screen = "NONE"
          /\ ~direct_l0
          /\ (~speed_edit => ~dragging)

DragCoherent ==
    dragging => CanDrag

DirectL0Coherent ==
    direct_l0 => (overlay = "OPEN" /\ ui_screen \in DirectL0Screens)

SpeedEditCoherent ==
    speed_edit => (~HardwareStrictGate /\ cam_mode = "LIVE_VIEW" /\ overlay = "CLOSED")

UnwindDepth ==
    IF overlay = "CLOSED" THEN 0
    ELSE IF ui_screen = "L1" THEN 1
    ELSE IF ui_screen = "L3_FROM_L2" THEN (IF direct_l0 THEN 2 ELSE 3)
    ELSE (IF direct_l0 THEN 1 ELSE 2)

MaxDepthThree == UnwindDepth <= 3

\* ---- Action & Liveness Properties ----

BoundedUnwind ==
    [][ (overlay = "OPEN" /\ BackTrashBtn) => (UnwindDepth' = UnwindDepth - 1) ]_vars

CriticalBodyInputsNeverSwallowed ==
    [][ (ShutterPressS1 \/ ShutterPressS2 \/ MovieRec \/ PowerOff \/ PowerOn \/ AfOn)
        => (last_consumer' = "SONY") ]_vars

HardwareClosedGateStrict ==
    [][ (HardwareStrictGate /\ overlay = "CLOSED" /\ overlay' = "OPEN")
        => MenuBtn ]_vars

\* Liveness: from ANY reachable state, the camera can always return to clean Live View
AlwaysRecoverableToLiveView ==
    TRUE ~> (cam_mode = "LIVE_VIEW" /\ overlay = "CLOSED" /\ ~swap_frozen /\ ~dragging)

=============================================================================
