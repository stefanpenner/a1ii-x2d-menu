------------------------- MODULE A1II_HUI_Simple -------------------------
(*
 * Simplified HUI ("v3") UI architecture modeled on the EXACT SAME Sony A1 II
 * camera body as A1II_HUI.tla, for an apples-to-apples TLC complexity comparison.
 *
 * UI simplifications informed by TLA+ analysis of A1II_HUI.tla:
 *   1. Eliminate L0 interactive Speed-Edit mode (dials adjust exposure passively
 *      on Sony Live View; zero interactive widgets or drags while overlay=CLOSED).
 *   2. Eliminate `direct_l0` hidden return flag (same screen always behaves the
 *      same way on Back — no context-dependent surprise).
 *   3. Collapse 8 UI screens (NONE/L1/HUB/L2/L3_FROM_L1/L3_FROM_L2/FIND/PROFILES)
 *      into a strict 2-level hierarchy: NONE (Live View) -> GRID (L1) -> SHEET (L2/Pro/Search/MR).
 *   4. Scope dragging strictly to SHEET (impossible to stick drag on L0 timer expiry).
 *   5. Uniform physical-button contract: Shutter, REC, AF-ON, PLAY, C5, PWR ALWAYS
 *      close HUI and execute their camera action (zero dual-purpose overrides).
 *)

EXTENDS Integers, FiniteSets

VARIABLES
    \* ---- Identical Physical Sony A1 II Body (10 variables) ----
    power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
    e_shutter, pre_capture, open_gate, high_fps,

    \* ---- Simplified HUI UI (only 3 variables + last_consumer!) ----
    ui_screen,      \* "NONE" | "GRID" | "SHEET"  (swap_frozen IS ui_screen # "NONE"!)
    dragging,       \* BOOLEAN (valid ONLY when ui_screen = "SHEET")
    last_consumer   \* "NONE" | "SONY" | "HUI"

vars == <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
          e_shutter, pre_capture, open_gate,
          ui_screen, dragging, last_consumer>>

\* Derived — overlay & swap_frozen cannot even drift out of sync by construction!
OverlayOpen == ui_screen # "NONE"
SwapFrozen  == OverlayOpen

PowerVals    == {"OFF", "ON"}
SmVals       == {"STILL", "MOVIE", "SQ"}
ModeDialVals == {"M", "PAS", "MR"}
CamModeVals  == {"OFF", "LIVE_VIEW", "RECORDING", "PLAYBACK"}
ShutterVals  == {"UP", "S1", "S2"}
UiScreenVals == {"NONE", "GRID", "SHEET"}
ConsumerVals == {"NONE", "SONY", "HUI"}

CloseUI ==
    /\ ui_screen' = "NONE"
    /\ dragging'  = FALSE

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
    /\ ui_screen     = "NONE"
    /\ dragging      = FALSE
    /\ last_consumer = "NONE"

\* ---- Identical Camera Body Actions ----

PowerOff ==
    /\ power = "ON"
    /\ power' = "OFF" /\ cam_mode' = "OFF" /\ shutter' = "UP"
    /\ af_lock' = FALSE /\ ae_lock' = FALSE
    /\ CloseUI
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<sm_switch, mode_dial, e_shutter, pre_capture, open_gate, high_fps>>

PowerOn ==
    /\ power = "OFF"
    /\ power' = "ON" /\ cam_mode' = "LIVE_VIEW" /\ shutter' = "UP"
    /\ af_lock' = FALSE /\ ae_lock' = FALSE
    /\ CloseUI
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<sm_switch, mode_dial, e_shutter, pre_capture, open_gate, high_fps>>

ShutterPressS1 ==
    /\ power = "ON" /\ shutter = "UP"
    /\ shutter' = "S1" /\ af_lock' = TRUE
    /\ CloseUI
    /\ cam_mode' = IF cam_mode = "RECORDING" THEN "RECORDING" ELSE "LIVE_VIEW"
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, ae_lock, e_shutter, pre_capture, open_gate, high_fps>>

ShutterPressS2 ==
    /\ power = "ON" /\ shutter = "S1" /\ cam_mode = "LIVE_VIEW"
    /\ shutter' = "S2"
    /\ CloseUI
    /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock, e_shutter, pre_capture, open_gate, high_fps>>

ShutterReleaseS2 ==
    /\ power = "ON" /\ shutter = "S2"
    /\ shutter' = "S1" /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>

ShutterReleaseS1 ==
    /\ power = "ON" /\ shutter = "S1"
    /\ shutter' = "UP" /\ af_lock' = FALSE /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>

MovieRec ==
    /\ power = "ON" /\ shutter # "S2"
    /\ IF cam_mode = "RECORDING" THEN
          /\ cam_mode' = "LIVE_VIEW" /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>
       ELSE
          /\ cam_mode' = "RECORDING"
          /\ sm_switch' = IF sm_switch = "STILL" THEN "MOVIE" ELSE sm_switch
          /\ CloseUI /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, mode_dial, shutter, af_lock, ae_lock, e_shutter, pre_capture, open_gate, high_fps>>

SetStillMovie(sm) ==
    /\ sm \in SmVals /\ sm # sm_switch /\ shutter = "UP"
    /\ sm_switch' = sm /\ last_consumer' = "SONY"
    /\ cam_mode' = IF power = "OFF" THEN "OFF"
                   ELSE IF (cam_mode = "RECORDING" /\ sm = "STILL") \/ cam_mode = "PLAYBACK" THEN "LIVE_VIEW"
                   ELSE cam_mode
    /\ UNCHANGED <<power, mode_dial, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>

SetModeDial(m) ==
    /\ m \in ModeDialVals /\ m # mode_dial /\ cam_mode # "RECORDING" /\ shutter = "UP"
    /\ mode_dial' = m /\ last_consumer' = "SONY"
    /\ cam_mode' = IF power = "ON" /\ cam_mode = "PLAYBACK" THEN "LIVE_VIEW" ELSE cam_mode
    /\ UNCHANGED <<power, sm_switch, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>

ToggleShutterType ==
    /\ power = "ON" /\ OverlayOpen
    /\ e_shutter' = ~e_shutter
    /\ pre_capture' = IF e_shutter THEN FALSE ELSE pre_capture
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   open_gate, high_fps, ui_screen, dragging>>

TogglePreCapture ==
    /\ power = "ON" /\ OverlayOpen
    /\ IF pre_capture THEN pre_capture' = FALSE /\ UNCHANGED e_shutter
       ELSE pre_capture' = TRUE /\ e_shutter' = TRUE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   open_gate, high_fps, ui_screen, dragging>>

ToggleOpenGate ==
    /\ power = "ON" /\ OverlayOpen
    /\ IF open_gate THEN open_gate' = FALSE /\ UNCHANGED high_fps
       ELSE open_gate' = TRUE /\ high_fps' = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, ui_screen, dragging>>

ToggleHighFps ==
    /\ power = "ON" /\ OverlayOpen
    /\ IF high_fps THEN high_fps' = FALSE /\ UNCHANGED open_gate
       ELSE high_fps' = TRUE /\ open_gate' = FALSE
    /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, ui_screen, dragging>>

AfOn ==
    /\ power = "ON" /\ shutter # "S2"
    /\ af_lock' = TRUE /\ last_consumer' = "SONY"
    /\ IF cam_mode = "RECORDING" THEN
          UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, ae_lock,
                      e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>
       ELSE
          /\ cam_mode' = "LIVE_VIEW" /\ CloseUI
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, ae_lock, e_shutter, pre_capture, open_gate, high_fps>>

AelToggle ==
    /\ power = "ON" /\ ~OverlayOpen /\ cam_mode \in {"LIVE_VIEW", "RECORDING"}
    /\ ae_lock' = ~ae_lock /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock,
                   e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>

\* Uniform body contract: C5 & PLAY ALWAYS do their camera job cleanly
C5SpeedBoost ==
    /\ power = "ON" /\ cam_mode # "RECORDING" /\ shutter = "UP"
    /\ cam_mode' = "LIVE_VIEW" /\ CloseUI /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock, e_shutter, pre_capture, open_gate, high_fps>>

PlayBtn ==
    /\ power = "ON" /\ cam_mode # "RECORDING" /\ shutter = "UP"
    /\ IF cam_mode = "PLAYBACK" THEN
          /\ cam_mode' = "LIVE_VIEW" /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>
       ELSE
          /\ cam_mode' = "PLAYBACK" /\ af_lock' = FALSE /\ ae_lock' = FALSE
          /\ CloseUI /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, e_shutter, pre_capture, open_gate, high_fps>>

\* ---- Radically Simpler UI Navigation (only 4 actions!) ----

MenuBtn ==
    /\ power = "ON" /\ cam_mode # "RECORDING" /\ shutter = "UP"
    /\ IF OverlayOpen THEN
          /\ CloseUI /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps>>
       ELSE
          /\ cam_mode' = "LIVE_VIEW" /\ ui_screen' = "GRID" /\ dragging' = FALSE
          /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps>>

\* Always 1-step deterministic unwind: SHEET -> GRID -> NONE (max depth = 2!)
BackTrashBtn ==
    /\ power = "ON" /\ shutter = "UP"
    /\ IF cam_mode = "PLAYBACK" THEN
          /\ cam_mode' = "LIVE_VIEW" /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>
       ELSE IF ui_screen = "SHEET" THEN
          /\ ui_screen' = "GRID" /\ dragging' = FALSE /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps>>
       ELSE IF ui_screen = "GRID" THEN
          /\ CloseUI /\ last_consumer' = "HUI"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps>>
       ELSE
          /\ last_consumer' = "SONY"
          /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps, ui_screen, dragging>>

OpenSheet ==
    /\ power = "ON" /\ ui_screen = "GRID"
    /\ ui_screen' = "SHEET" /\ dragging' = FALSE /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps>>

StartDrag ==
    /\ power = "ON" /\ ui_screen = "SHEET" /\ ~dragging
    /\ dragging' = TRUE /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, ui_screen>>

EndDrag ==
    /\ power = "ON" /\ dragging
    /\ dragging' = FALSE /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps, ui_screen>>

Next ==
    \/ PowerOff \/ PowerOn
    \/ ShutterPressS1 \/ ShutterPressS2 \/ ShutterReleaseS2 \/ ShutterReleaseS1
    \/ MovieRec
    \/ \E sm \in SmVals : SetStillMovie(sm)
    \/ \E m \in ModeDialVals : SetModeDial(m)
    \/ ToggleShutterType \/ TogglePreCapture \/ ToggleOpenGate \/ ToggleHighFps
    \/ AfOn \/ AelToggle \/ C5SpeedBoost \/ PlayBtn
    \/ MenuBtn \/ BackTrashBtn \/ OpenSheet \/ StartDrag \/ EndDrag

Spec == Init /\ [][Next]_vars

RecoverySpec ==
    Spec
    /\ SF_vars(PowerOn)
    /\ SF_vars(ShutterReleaseS2)
    /\ SF_vars(ShutterReleaseS1)
    /\ SF_vars(MovieRec)
    /\ SF_vars(BackTrashBtn)

\* ---- Invariants & Properties ----

TypeOK ==
    /\ power \in PowerVals /\ sm_switch \in SmVals /\ mode_dial \in ModeDialVals
    /\ cam_mode \in CamModeVals /\ shutter \in ShutterVals
    /\ af_lock \in BOOLEAN /\ ae_lock \in BOOLEAN
    /\ e_shutter \in BOOLEAN /\ pre_capture \in BOOLEAN /\ open_gate \in BOOLEAN /\ high_fps \in BOOLEAN
    /\ ui_screen \in UiScreenVals /\ dragging \in BOOLEAN /\ last_consumer \in ConsumerVals

PowerOffClean == (power = "OFF") <=> (cam_mode = "OFF")
PowerOffNoResidue == (power = "OFF") => (shutter = "UP" /\ ~af_lock /\ ~ae_lock /\ ~OverlayOpen /\ ~dragging)
RecordingConsistent == (cam_mode = "RECORDING") => (power = "ON" /\ sm_switch \in {"MOVIE", "SQ"} /\ shutter # "S2" /\ ~OverlayOpen)
PlaybackExclusive == (cam_mode = "PLAYBACK") => (power = "ON" /\ shutter = "UP" /\ ~OverlayOpen /\ ~af_lock /\ ~ae_lock)
ShutterCoherent == ((shutter = "S2") => (cam_mode = "LIVE_VIEW" /\ ~OverlayOpen)) /\ ((shutter # "UP") => (power = "ON" /\ ~OverlayOpen))
InterlocksValid == (pre_capture => e_shutter) /\ (open_gate => ~high_fps)
DragCoherent == dragging => (ui_screen = "SHEET")

UnwindDepth == IF ui_screen = "NONE" THEN 0 ELSE IF ui_screen = "GRID" THEN 1 ELSE 2
MaxDepthTwo == UnwindDepth <= 2

BoundedUnwind == [][ (OverlayOpen /\ BackTrashBtn) => (UnwindDepth' = UnwindDepth - 1) ]_vars
CriticalBodyInputsNeverSwallowed ==
    [][ (ShutterPressS1 \/ ShutterPressS2 \/ MovieRec \/ PowerOff \/ PowerOn \/ AfOn \/ PlayBtn \/ C5SpeedBoost)
        => (last_consumer' = "SONY") ]_vars
AlwaysRecoverableToLiveView ==
    TRUE ~> (cam_mode = "LIVE_VIEW" /\ ~OverlayOpen /\ ~SwapFrozen /\ ~dragging)

=============================================================================
