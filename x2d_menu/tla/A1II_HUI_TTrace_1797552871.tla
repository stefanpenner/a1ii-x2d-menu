---- MODULE A1II_HUI_TTrace_1797552871 ----
EXTENDS Sequences, TLCExt, Toolbox, Naturals, TLC, A1II_HUI

_expression ==
    LET A1II_HUI_TEExpression == INSTANCE A1II_HUI_TEExpression
    IN A1II_HUI_TEExpression!expression
----

_trace ==
    LET A1II_HUI_TETrace == INSTANCE A1II_HUI_TETrace
    IN A1II_HUI_TETrace!trace
----

_inv ==
    ~(
        TLCGet("level") = Len(_TETrace)
        /\
        ui_screen = ("NONE")
        /\
        overlay = ("CLOSED")
        /\
        ae_lock = (FALSE)
        /\
        direct_l0 = (FALSE)
        /\
        open_gate = (TRUE)
        /\
        shutter = ("UP")
        /\
        swap_frozen = (FALSE)
        /\
        e_shutter = (TRUE)
        /\
        pre_capture = (TRUE)
        /\
        speed_edit = (FALSE)
        /\
        cam_mode = ("PLAYBACK")
        /\
        sm_switch = ("STILL")
        /\
        dragging = (FALSE)
        /\
        mode_dial = ("M")
        /\
        last_consumer = ("SONY")
        /\
        power = ("ON")
        /\
        af_lock = (FALSE)
        /\
        high_fps = ()
    )
----

_init ==
    /\ overlay = _TETrace[1].overlay
    /\ mode_dial = _TETrace[1].mode_dial
    /\ af_lock = _TETrace[1].af_lock
    /\ shutter = _TETrace[1].shutter
    /\ pre_capture = _TETrace[1].pre_capture
    /\ cam_mode = _TETrace[1].cam_mode
    /\ ae_lock = _TETrace[1].ae_lock
    /\ direct_l0 = _TETrace[1].direct_l0
    /\ sm_switch = _TETrace[1].sm_switch
    /\ swap_frozen = _TETrace[1].swap_frozen
    /\ open_gate = _TETrace[1].open_gate
    /\ power = _TETrace[1].power
    /\ high_fps = _TETrace[1].high_fps
    /\ e_shutter = _TETrace[1].e_shutter
    /\ last_consumer = _TETrace[1].last_consumer
    /\ dragging = _TETrace[1].dragging
    /\ speed_edit = _TETrace[1].speed_edit
    /\ ui_screen = _TETrace[1].ui_screen
----

_next ==
    /\ \E i,j \in DOMAIN _TETrace:
        /\ \/ /\ j = i + 1
              /\ i = TLCGet("level")
        /\ overlay  = _TETrace[i].overlay
        /\ overlay' = _TETrace[j].overlay
        /\ mode_dial  = _TETrace[i].mode_dial
        /\ mode_dial' = _TETrace[j].mode_dial
        /\ af_lock  = _TETrace[i].af_lock
        /\ af_lock' = _TETrace[j].af_lock
        /\ shutter  = _TETrace[i].shutter
        /\ shutter' = _TETrace[j].shutter
        /\ pre_capture  = _TETrace[i].pre_capture
        /\ pre_capture' = _TETrace[j].pre_capture
        /\ cam_mode  = _TETrace[i].cam_mode
        /\ cam_mode' = _TETrace[j].cam_mode
        /\ ae_lock  = _TETrace[i].ae_lock
        /\ ae_lock' = _TETrace[j].ae_lock
        /\ direct_l0  = _TETrace[i].direct_l0
        /\ direct_l0' = _TETrace[j].direct_l0
        /\ sm_switch  = _TETrace[i].sm_switch
        /\ sm_switch' = _TETrace[j].sm_switch
        /\ swap_frozen  = _TETrace[i].swap_frozen
        /\ swap_frozen' = _TETrace[j].swap_frozen
        /\ open_gate  = _TETrace[i].open_gate
        /\ open_gate' = _TETrace[j].open_gate
        /\ power  = _TETrace[i].power
        /\ power' = _TETrace[j].power
        /\ high_fps  = _TETrace[i].high_fps
        /\ high_fps' = _TETrace[j].high_fps
        /\ e_shutter  = _TETrace[i].e_shutter
        /\ e_shutter' = _TETrace[j].e_shutter
        /\ last_consumer  = _TETrace[i].last_consumer
        /\ last_consumer' = _TETrace[j].last_consumer
        /\ dragging  = _TETrace[i].dragging
        /\ dragging' = _TETrace[j].dragging
        /\ speed_edit  = _TETrace[i].speed_edit
        /\ speed_edit' = _TETrace[j].speed_edit
        /\ ui_screen  = _TETrace[i].ui_screen
        /\ ui_screen' = _TETrace[j].ui_screen

\* Uncomment the ASSUME below to write the states of the error trace
\* to the given file in Json format. Note that you can pass any tuple
\* to `JsonSerialize`. For example, a sub-sequence of _TETrace.
    \* ASSUME
    \*     LET J == INSTANCE Json
    \*         IN J!JsonSerialize("A1II_HUI_TTrace_1797552871.json", _TETrace)

=============================================================================

 Note that you can extract this module `A1II_HUI_TEExpression`
  to a dedicated file to reuse `expression` (the module in the 
  dedicated `A1II_HUI_TEExpression.tla` file takes precedence 
  over the module `A1II_HUI_TEExpression` below).

---- MODULE A1II_HUI_TEExpression ----
EXTENDS Sequences, TLCExt, Toolbox, Naturals, TLC, A1II_HUI

expression == 
    [
        \* To hide variables of the `A1II_HUI` spec from the error trace,
        \* remove the variables below.  The trace will be written in the order
        \* of the fields of this record.
        overlay |-> overlay
        ,mode_dial |-> mode_dial
        ,af_lock |-> af_lock
        ,shutter |-> shutter
        ,pre_capture |-> pre_capture
        ,cam_mode |-> cam_mode
        ,ae_lock |-> ae_lock
        ,direct_l0 |-> direct_l0
        ,sm_switch |-> sm_switch
        ,swap_frozen |-> swap_frozen
        ,open_gate |-> open_gate
        ,power |-> power
        ,high_fps |-> high_fps
        ,e_shutter |-> e_shutter
        ,last_consumer |-> last_consumer
        ,dragging |-> dragging
        ,speed_edit |-> speed_edit
        ,ui_screen |-> ui_screen
        
        \* Put additional constant-, state-, and action-level expressions here:
        \* ,_stateNumber |-> _TEPosition
        \* ,_overlayUnchanged |-> overlay = overlay'
        
        \* Format the `overlay` variable as Json value.
        \* ,_overlayJson |->
        \*     LET J == INSTANCE Json
        \*     IN J!ToJson(overlay)
        
        \* Lastly, you may build expressions over arbitrary sets of states by
        \* leveraging the _TETrace operator.  For example, this is how to
        \* count the number of times a spec variable changed up to the current
        \* state in the trace.
        \* ,_overlayModCount |->
        \*     LET F[s \in DOMAIN _TETrace] ==
        \*         IF s = 1 THEN 0
        \*         ELSE IF _TETrace[s].overlay # _TETrace[s-1].overlay
        \*             THEN 1 + F[s-1] ELSE F[s-1]
        \*     IN F[_TEPosition - 1]
    ]

=============================================================================



Parsing and semantic processing can take forever if the trace below is long.
 In this case, it is advised to uncomment the module below to deserialize the
 trace from a generated binary file.

\*
\*---- MODULE A1II_HUI_TETrace ----
\*EXTENDS IOUtils, TLC, A1II_HUI
\*
\*trace == IODeserialize("A1II_HUI_TTrace_1797552871.bin", TRUE)
\*
\*=============================================================================
\*

---- MODULE A1II_HUI_TETrace ----
EXTENDS TLC, A1II_HUI

trace == 
    <<
    ([ui_screen |-> "NONE",overlay |-> "CLOSED",ae_lock |-> FALSE,direct_l0 |-> FALSE,open_gate |-> TRUE,shutter |-> "UP",swap_frozen |-> FALSE,e_shutter |-> TRUE,pre_capture |-> TRUE,speed_edit |-> FALSE,cam_mode |-> "LIVE_VIEW",sm_switch |-> "STILL",dragging |-> FALSE,mode_dial |-> "M",last_consumer |-> "NONE",power |-> "ON",af_lock |-> FALSE,high_fps |-> FALSE]),
    ([ui_screen |-> "NONE",overlay |-> "CLOSED",ae_lock |-> FALSE,direct_l0 |-> FALSE,open_gate |-> TRUE,shutter |-> "UP",swap_frozen |-> FALSE,e_shutter |-> TRUE,pre_capture |-> TRUE,speed_edit |-> FALSE,cam_mode |-> "OFF",sm_switch |-> "STILL",dragging |-> FALSE,mode_dial |-> "M",last_consumer |-> "SONY",power |-> "OFF",af_lock |-> FALSE,high_fps |-> FALSE]),
    ([ui_screen |-> "NONE",overlay |-> "CLOSED",ae_lock |-> FALSE,direct_l0 |-> FALSE,open_gate |-> TRUE,shutter |-> "UP",swap_frozen |-> FALSE,e_shutter |-> TRUE,pre_capture |-> TRUE,speed_edit |-> FALSE,cam_mode |-> "LIVE_VIEW",sm_switch |-> "STILL",dragging |-> FALSE,mode_dial |-> "M",last_consumer |-> "SONY",power |-> "ON",af_lock |-> FALSE,high_fps |-> FALSE]),
    ([ui_screen |-> "NONE",overlay |-> "CLOSED",ae_lock |-> FALSE,direct_l0 |-> FALSE,open_gate |-> TRUE,shutter |-> "UP",swap_frozen |-> FALSE,e_shutter |-> TRUE,pre_capture |-> TRUE,speed_edit |-> FALSE,cam_mode |-> "PLAYBACK",sm_switch |-> "STILL",dragging |-> FALSE,mode_dial |-> "M",last_consumer |-> "SONY",power |-> "ON",af_lock |-> FALSE,high_fps |-> ])
    >>
----


=============================================================================

---- CONFIG A1II_HUI_TTrace_1797552871 ----
CONSTANTS
    HardwareStrictGate = FALSE

INVARIANT
    _inv

CHECK_DEADLOCK
    \* CHECK_DEADLOCK off because of PROPERTY or INVARIANT above.
    FALSE

INIT
    _init

NEXT
    _next

CONSTANT
    _TETrace <- _trace

ALIAS
    _expression
=============================================================================
\* Generated on Thu Dec 17 17:14:32 MST 2026