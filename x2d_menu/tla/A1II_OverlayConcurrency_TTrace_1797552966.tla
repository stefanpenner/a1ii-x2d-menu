---- MODULE A1II_OverlayConcurrency_TTrace_1797552966 ----
EXTENDS Sequences, TLCExt, A1II_OverlayConcurrency, Toolbox, Naturals, TLC

_expression ==
    LET A1II_OverlayConcurrency_TEExpression == INSTANCE A1II_OverlayConcurrency_TEExpression
    IN A1II_OverlayConcurrency_TEExpression!expression
----

_trace ==
    LET A1II_OverlayConcurrency_TETrace == INSTANCE A1II_OverlayConcurrency_TETrace
    IN A1II_OverlayConcurrency_TETrace!trace
----

_inv ==
    ~(
        TLCGet("level") = Len(_TETrace)
        /\
        key_owner = ("NONE")
        /\
        overlay_open = (FALSE)
        /\
        sony_key = (FALSE)
        /\
        lock_held_by = ("NONE")
        /\
        shutting_down = (TRUE)
        /\
        phys_key = (FALSE)
        /\
        swap_frozen = (FALSE)
        /\
        usb_pc = ("DONE")
        /\
        sony_touch = (FALSE)
        /\
        phys_touch = (FALSE)
        /\
        touch_owner = ("NONE")
        /\
        ui_pc = ("CHECKED_MENU_OPEN")
    )
----

_init ==
    /\ swap_frozen = _TETrace[1].swap_frozen
    /\ touch_owner = _TETrace[1].touch_owner
    /\ lock_held_by = _TETrace[1].lock_held_by
    /\ phys_touch = _TETrace[1].phys_touch
    /\ usb_pc = _TETrace[1].usb_pc
    /\ overlay_open = _TETrace[1].overlay_open
    /\ sony_key = _TETrace[1].sony_key
    /\ key_owner = _TETrace[1].key_owner
    /\ sony_touch = _TETrace[1].sony_touch
    /\ shutting_down = _TETrace[1].shutting_down
    /\ ui_pc = _TETrace[1].ui_pc
    /\ phys_key = _TETrace[1].phys_key
----

_next ==
    /\ \E i,j \in DOMAIN _TETrace:
        /\ \/ /\ j = i + 1
              /\ i = TLCGet("level")
        /\ swap_frozen  = _TETrace[i].swap_frozen
        /\ swap_frozen' = _TETrace[j].swap_frozen
        /\ touch_owner  = _TETrace[i].touch_owner
        /\ touch_owner' = _TETrace[j].touch_owner
        /\ lock_held_by  = _TETrace[i].lock_held_by
        /\ lock_held_by' = _TETrace[j].lock_held_by
        /\ phys_touch  = _TETrace[i].phys_touch
        /\ phys_touch' = _TETrace[j].phys_touch
        /\ usb_pc  = _TETrace[i].usb_pc
        /\ usb_pc' = _TETrace[j].usb_pc
        /\ overlay_open  = _TETrace[i].overlay_open
        /\ overlay_open' = _TETrace[j].overlay_open
        /\ sony_key  = _TETrace[i].sony_key
        /\ sony_key' = _TETrace[j].sony_key
        /\ key_owner  = _TETrace[i].key_owner
        /\ key_owner' = _TETrace[j].key_owner
        /\ sony_touch  = _TETrace[i].sony_touch
        /\ sony_touch' = _TETrace[j].sony_touch
        /\ shutting_down  = _TETrace[i].shutting_down
        /\ shutting_down' = _TETrace[j].shutting_down
        /\ ui_pc  = _TETrace[i].ui_pc
        /\ ui_pc' = _TETrace[j].ui_pc
        /\ phys_key  = _TETrace[i].phys_key
        /\ phys_key' = _TETrace[j].phys_key

\* Uncomment the ASSUME below to write the states of the error trace
\* to the given file in Json format. Note that you can pass any tuple
\* to `JsonSerialize`. For example, a sub-sequence of _TETrace.
    \* ASSUME
    \*     LET J == INSTANCE Json
    \*         IN J!JsonSerialize("A1II_OverlayConcurrency_TTrace_1797552966.json", _TETrace)

=============================================================================

 Note that you can extract this module `A1II_OverlayConcurrency_TEExpression`
  to a dedicated file to reuse `expression` (the module in the 
  dedicated `A1II_OverlayConcurrency_TEExpression.tla` file takes precedence 
  over the module `A1II_OverlayConcurrency_TEExpression` below).

---- MODULE A1II_OverlayConcurrency_TEExpression ----
EXTENDS Sequences, TLCExt, A1II_OverlayConcurrency, Toolbox, Naturals, TLC

expression == 
    [
        \* To hide variables of the `A1II_OverlayConcurrency` spec from the error trace,
        \* remove the variables below.  The trace will be written in the order
        \* of the fields of this record.
        swap_frozen |-> swap_frozen
        ,touch_owner |-> touch_owner
        ,lock_held_by |-> lock_held_by
        ,phys_touch |-> phys_touch
        ,usb_pc |-> usb_pc
        ,overlay_open |-> overlay_open
        ,sony_key |-> sony_key
        ,key_owner |-> key_owner
        ,sony_touch |-> sony_touch
        ,shutting_down |-> shutting_down
        ,ui_pc |-> ui_pc
        ,phys_key |-> phys_key
        
        \* Put additional constant-, state-, and action-level expressions here:
        \* ,_stateNumber |-> _TEPosition
        \* ,_swap_frozenUnchanged |-> swap_frozen = swap_frozen'
        
        \* Format the `swap_frozen` variable as Json value.
        \* ,_swap_frozenJson |->
        \*     LET J == INSTANCE Json
        \*     IN J!ToJson(swap_frozen)
        
        \* Lastly, you may build expressions over arbitrary sets of states by
        \* leveraging the _TETrace operator.  For example, this is how to
        \* count the number of times a spec variable changed up to the current
        \* state in the trace.
        \* ,_swap_frozenModCount |->
        \*     LET F[s \in DOMAIN _TETrace] ==
        \*         IF s = 1 THEN 0
        \*         ELSE IF _TETrace[s].swap_frozen # _TETrace[s-1].swap_frozen
        \*             THEN 1 + F[s-1] ELSE F[s-1]
        \*     IN F[_TEPosition - 1]
    ]

=============================================================================



Parsing and semantic processing can take forever if the trace below is long.
 In this case, it is advised to uncomment the module below to deserialize the
 trace from a generated binary file.

\*
\*---- MODULE A1II_OverlayConcurrency_TETrace ----
\*EXTENDS IOUtils, A1II_OverlayConcurrency, TLC
\*
\*trace == IODeserialize("A1II_OverlayConcurrency_TTrace_1797552966.bin", TRUE)
\*
\*=============================================================================
\*

---- MODULE A1II_OverlayConcurrency_TETrace ----
EXTENDS A1II_OverlayConcurrency, TLC

trace == 
    <<
    ([key_owner |-> "NONE",overlay_open |-> FALSE,sony_key |-> FALSE,lock_held_by |-> "NONE",shutting_down |-> FALSE,phys_key |-> FALSE,swap_frozen |-> FALSE,usb_pc |-> "IDLE",sony_touch |-> FALSE,phys_touch |-> FALSE,touch_owner |-> "NONE",ui_pc |-> "IDLE"]),
    ([key_owner |-> "NONE",overlay_open |-> FALSE,sony_key |-> FALSE,lock_held_by |-> "NONE",shutting_down |-> FALSE,phys_key |-> FALSE,swap_frozen |-> FALSE,usb_pc |-> "IDLE",sony_touch |-> FALSE,phys_touch |-> FALSE,touch_owner |-> "NONE",ui_pc |-> "CHECKED_MENU_OPEN"]),
    ([key_owner |-> "NONE",overlay_open |-> FALSE,sony_key |-> FALSE,lock_held_by |-> "NONE",shutting_down |-> TRUE,phys_key |-> FALSE,swap_frozen |-> FALSE,usb_pc |-> "SET_FLAG",sony_touch |-> FALSE,phys_touch |-> FALSE,touch_owner |-> "NONE",ui_pc |-> "CHECKED_MENU_OPEN"]),
    ([key_owner |-> "NONE",overlay_open |-> FALSE,sony_key |-> FALSE,lock_held_by |-> "NONE",shutting_down |-> TRUE,phys_key |-> FALSE,swap_frozen |-> FALSE,usb_pc |-> "DONE",sony_touch |-> FALSE,phys_touch |-> FALSE,touch_owner |-> "NONE",ui_pc |-> "CHECKED_MENU_OPEN"])
    >>
----


=============================================================================

---- CONFIG A1II_OverlayConcurrency_TTrace_1797552966 ----
CONSTANTS
    UseSyncShutdown = FALSE
    UseOwnerTracking = FALSE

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
\* Generated on Thu Dec 17 17:16:06 MST 2026