------------------------- MODULE A1II_HUI_Trace -------------------------
(*
 * TLC Trace-Refinement Validator:
 * Validates a concrete execution trace recorded from the compiled C/WASM
 * binary (driven by hui_fsm_gen.h) directly against A1II_HUI_Simple.tla!
 *)

EXTENDS Integers, Sequences, TraceData

VARIABLES
    idx,
    power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
    e_shutter, pre_capture, open_gate, high_fps,
    ui_screen, dragging, last_consumer

M == INSTANCE A1II_HUI_Simple

LoadRow(r) ==
    /\ power       = r.power
    /\ sm_switch   = r.sm_switch
    /\ mode_dial   = r.mode_dial
    /\ cam_mode    = r.cam_mode
    /\ shutter     = r.shutter
    /\ af_lock     = r.af_lock
    /\ ae_lock     = r.ae_lock
    /\ e_shutter   = r.e_shutter
    /\ pre_capture = r.pre_capture
    /\ open_gate   = r.open_gate
    /\ high_fps    = r.high_fps
    /\ ui_screen   = r.ui_screen
    /\ dragging    = r.dragging

LoadRowPrime(r) ==
    /\ power'       = r.power
    /\ sm_switch'   = r.sm_switch
    /\ mode_dial'   = r.mode_dial
    /\ cam_mode'    = r.cam_mode
    /\ shutter'     = r.shutter
    /\ af_lock'     = r.af_lock
    /\ ae_lock'     = r.ae_lock
    /\ e_shutter'   = r.e_shutter
    /\ pre_capture' = r.pre_capture
    /\ open_gate'   = r.open_gate
    /\ high_fps'    = r.high_fps
    /\ ui_screen'   = r.ui_screen
    /\ dragging'    = r.dragging

\* Composite single-click Shutter release: S1 -> S2 -> S1 -> UP
ShutterClickMacro ==
    /\ power = "ON" /\ cam_mode # "RECORDING" /\ shutter = "UP"
    /\ cam_mode' = "LIVE_VIEW" /\ shutter' = "UP" /\ af_lock' = FALSE
    /\ ui_screen' = "NONE" /\ dragging' = FALSE /\ last_consumer' = "SONY"
    /\ UNCHANGED <<power, sm_switch, mode_dial, ae_lock, e_shutter, pre_capture, open_gate, high_fps>>

\* Tab jump (C1-C4 while open): returns to GRID cleanly
TabJumpAction ==
    /\ power = "ON" /\ ui_screen # "NONE"
    /\ ui_screen' = "GRID" /\ dragging' = FALSE /\ last_consumer' = "HUI"
    /\ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps>>

TraceInit ==
    /\ idx = 1
    /\ LoadRow(Trace[1])
    /\ last_consumer = "NONE"

TraceNext ==
    IF idx < Len(Trace) THEN
       /\ idx' = idx + 1
       /\ LoadRowPrime(Trace[idx + 1])
       /\ \/ M!Next
          \/ ShutterClickMacro
          \/ TabJumpAction
          \/ UNCHANGED <<power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                         e_shutter, pre_capture, open_gate, high_fps,
                         ui_screen, dragging, last_consumer>>
    ELSE
       UNCHANGED <<idx, power, sm_switch, mode_dial, cam_mode, shutter, af_lock, ae_lock,
                   e_shutter, pre_capture, open_gate, high_fps,
                   ui_screen, dragging, last_consumer>>

TraceSpec == TraceInit /\ [][TraceNext]_<<idx, M!vars>>

TraceInvariants ==
    /\ M!TypeOK
    /\ M!PowerOffClean
    /\ M!PowerOffNoResidue
    /\ M!RecordingConsistent
    /\ M!PlaybackExclusive
    /\ M!ShutterCoherent
    /\ M!InterlocksValid
    /\ M!DragCoherent
    /\ M!MaxDepthTwo

=============================================================================
