--------------------- MODULE A1II_OverlayConcurrency ---------------------
(*
 * 2-thread hardware concurrency & press/release pairing model of
 * x2d_menu/platform/a1m2/hui_a1m2_overlay.c on the Sony A1 II (im.elf):
 *
 *   - UIThread:  appFw.so event loop calling hui_a1m2_on_input_event() and
 *                hui_a1m2_on_touch() via cave trampoline.
 *   - USBThread: libJiritsu USB service thread calling hui_a1m2_shutdown()
 *                during RAM-only putback / hot-reload.
 *
 * Compare two configs:
 *   - A1II_OverlayConcurrency_Buggy.cfg  (UseSyncShutdown=FALSE, UseOwnerTracking=FALSE)
 *       Matches current hui_a1m2_overlay.c -> TLC finds real counterexamples:
 *         (1) Putback completes while UIThread re-opens overlay & freezes OSD swap!
 *         (2) Finger/key pressed while closed & released while open leaves
 *             Sony stuck thinking finger/key is still held down!
 *   - A1II_OverlayConcurrency_Fixed.cfg  (UseSyncShutdown=TRUE, UseOwnerTracking=TRUE)
 *       Adds handler mutex/quiesce on shutdown + DOWN-owner routing for MOVE/UP
 *       -> TLC proves all safety & termination invariants hold!
 *)

EXTENDS Integers

CONSTANTS
    UseSyncShutdown,   \* BOOLEAN: synchronize UIThread vs USBThread shutdown
    UseOwnerTracking   \* BOOLEAN: route UP/MOVE to whoever owned DOWN

VARIABLES
    \* Shared runtime state
    shutting_down,     \* BOOLEAN (g_rt.shutting_down)
    overlay_open,      \* BOOLEAN (g_hui.overlay_open)
    swap_frozen,       \* BOOLEAN (libObj.so GRM swap freeze)
    lock_held_by,      \* "NONE" | "UI" | "USB" (only used when UseSyncShutdown)

    \* UIThread program counter (models interleaving between check and act)
    ui_pc,             \* "IDLE" | "CHECKED_MENU_OPEN" | "TOGGLED_OPEN" | "IN_BLIT"

    \* USBThread program counter (putback / shutdown)
    usb_pc,            \* "IDLE" | "SET_FLAG" | "DONE"

    \* Physical finger/key + what Sony firmware thinks + owner tracking
    phys_touch,        \* BOOLEAN (physical finger touching LCD)
    sony_touch,        \* BOOLEAN (what Sony WidgetSystem believes)
    touch_owner,       \* "NONE" | "SONY" | "HUI"

    phys_key,          \* BOOLEAN (physical nav key held down)
    sony_key,          \* BOOLEAN (what Sony appFw believes)
    key_owner          \* "NONE" | "SONY" | "HUI"

vars == <<shutting_down, overlay_open, swap_frozen, lock_held_by,
          ui_pc, usb_pc,
          phys_touch, sony_touch, touch_owner,
          phys_key, sony_key, key_owner>>

Init ==
    /\ shutting_down = FALSE
    /\ overlay_open  = FALSE
    /\ swap_frozen   = FALSE
    /\ lock_held_by  = "NONE"
    /\ ui_pc         = "IDLE"
    /\ usb_pc        = "IDLE"
    /\ phys_touch    = FALSE
    /\ sony_touch    = FALSE
    /\ touch_owner   = "NONE"
    /\ phys_key      = FALSE
    /\ sony_key      = FALSE
    /\ key_owner     = "NONE"

\* ---- UIThread: MENU_ON opens overlay (split across interleaving points!) ----

\* Step 1: UIThread enters hui_a1m2_on_input_event(MENU_ON) and checks shutting_down
UI_MenuOpen_Enter ==
    /\ ui_pc = "IDLE"
    /\ ~overlay_open
    /\ IF UseSyncShutdown THEN
          /\ lock_held_by = "NONE"
          /\ ~shutting_down
          /\ lock_held_by' = "UI"
          /\ ui_pc'        = "CHECKED_MENU_OPEN"
       ELSE
          /\ ~shutting_down
          /\ ui_pc'        = "CHECKED_MENU_OPEN"
          /\ UNCHANGED lock_held_by
    /\ UNCHANGED <<shutting_down, overlay_open, swap_frozen, usb_pc,
                   phys_touch, sony_touch, touch_owner, phys_key, sony_key, key_owner>>

\* Step 2: UIThread sets overlay_open = TRUE and freezes Sony's OSD swap
UI_MenuOpen_Freeze ==
    /\ ui_pc = "CHECKED_MENU_OPEN"
    /\ overlay_open' = TRUE
    /\ swap_frozen'  = TRUE
    /\ ui_pc'        = "IN_BLIT"
    /\ UNCHANGED <<shutting_down, lock_held_by, usb_pc,
                   phys_touch, sony_touch, touch_owner, phys_key, sony_key, key_owner>>

\* Step 3: UIThread finishes blit and leaves handler
UI_MenuOpen_Finish ==
    /\ ui_pc = "IN_BLIT"
    /\ ui_pc' = "IDLE"
    /\ lock_held_by' = IF UseSyncShutdown THEN "NONE" ELSE lock_held_by
    /\ UNCHANGED <<shutting_down, overlay_open, swap_frozen, usb_pc,
                   phys_touch, sony_touch, touch_owner, phys_key, sony_key, key_owner>>

\* UIThread closes overlay (MENU_ON while open, or Shutter/Power auto-close)
UI_CloseOverlay ==
    /\ ui_pc = "IDLE"
    /\ overlay_open
    /\ ~shutting_down
    /\ IF UseSyncShutdown THEN lock_held_by = "NONE" ELSE TRUE
    /\ overlay_open' = FALSE
    /\ swap_frozen'  = FALSE
    /\ UNCHANGED <<shutting_down, lock_held_by, ui_pc, usb_pc,
                   phys_touch, sony_touch, touch_owner, phys_key, sony_key, key_owner>>

\* ---- USBThread: hui_a1m2_shutdown() during RAM-only putback ----

\* Step 1: USBThread sets shutting_down = TRUE (acquiring lock under UseSyncShutdown)
USB_Shutdown_Start ==
    /\ usb_pc = "IDLE"
    /\ IF UseSyncShutdown THEN
          /\ lock_held_by = "NONE"
          /\ lock_held_by'  = "USB"
          /\ shutting_down' = TRUE
          /\ usb_pc'        = "SET_FLAG"
       ELSE
          /\ shutting_down' = TRUE
          /\ usb_pc'        = "SET_FLAG"
          /\ UNCHANGED lock_held_by
    /\ UNCHANGED <<overlay_open, swap_frozen, ui_pc,
                   phys_touch, sony_touch, touch_owner, phys_key, sony_key, key_owner>>

\* Step 2: USBThread checks overlay_open, unfreezes swap if open, finishes putback
USB_Shutdown_Finish ==
    /\ usb_pc = "SET_FLAG"
    /\ IF overlay_open THEN
          /\ overlay_open' = FALSE
          /\ swap_frozen'  = FALSE
       ELSE
          /\ UNCHANGED <<overlay_open, swap_frozen>>
    /\ usb_pc'       = "DONE"
    /\ lock_held_by' = IF UseSyncShutdown THEN "NONE" ELSE lock_held_by
    /\ UNCHANGED <<shutting_down, ui_pc,
                   phys_touch, sony_touch, touch_owner, phys_key, sony_key, key_owner>>

\* ---- Touch PRESS / RELEASE routing across overlay open/close ----

TouchDown ==
    /\ ui_pc = "IDLE"
    /\ ~phys_touch
    /\ phys_touch' = TRUE
    /\ IF overlay_open /\ ~shutting_down THEN
          /\ touch_owner' = "HUI"
          /\ UNCHANGED sony_touch
       ELSE
          /\ touch_owner' = "SONY"
          /\ sony_touch'  = TRUE
    /\ UNCHANGED <<shutting_down, overlay_open, swap_frozen, lock_held_by,
                   ui_pc, usb_pc, phys_key, sony_key, key_owner>>

TouchUp ==
    /\ ui_pc = "IDLE"
    /\ phys_touch
    /\ phys_touch'  = FALSE
    /\ touch_owner' = "NONE"
    /\ IF UseOwnerTracking THEN
          \* Always deliver UP to whoever received DOWN
          /\ sony_touch' = IF touch_owner = "SONY" THEN FALSE ELSE sony_touch
       ELSE
          \* Current cave trampoline checks live overlay_open instead of DOWN owner!
          /\ sony_touch' = IF (overlay_open /\ ~shutting_down) THEN sony_touch ELSE FALSE
    /\ UNCHANGED <<shutting_down, overlay_open, swap_frozen, lock_held_by,
                   ui_pc, usb_pc, phys_key, sony_key, key_owner>>

\* ---- Nav Key PRESS / RELEASE routing across overlay open/close ----

KeyDown ==
    /\ ui_pc = "IDLE"
    /\ ~phys_key
    /\ phys_key' = TRUE
    /\ IF overlay_open /\ ~shutting_down THEN
          /\ key_owner' = "HUI"
          /\ UNCHANGED sony_key
       ELSE
          /\ key_owner' = "SONY"
          /\ sony_key'  = TRUE
    /\ UNCHANGED <<shutting_down, overlay_open, swap_frozen, lock_held_by,
                   ui_pc, usb_pc, phys_touch, sony_touch, touch_owner>>

KeyUp ==
    /\ ui_pc = "IDLE"
    /\ phys_key
    /\ phys_key'  = FALSE
    /\ key_owner' = "NONE"
    /\ IF UseOwnerTracking THEN
          /\ sony_key' = IF key_owner = "SONY" THEN FALSE ELSE sony_key
       ELSE
          \* Current hui_a1m2_on_input_event swallows KEY_OFF whenever overlay_open is TRUE
          /\ sony_key' = IF (overlay_open /\ ~shutting_down) THEN sony_key ELSE FALSE
    /\ UNCHANGED <<shutting_down, overlay_open, swap_frozen, lock_held_by,
                   ui_pc, usb_pc, phys_touch, sony_touch, touch_owner>>

Next ==
    \/ UI_MenuOpen_Enter
    \/ UI_MenuOpen_Freeze
    \/ UI_MenuOpen_Finish
    \/ UI_CloseOverlay
    \/ USB_Shutdown_Start
    \/ USB_Shutdown_Finish
    \/ TouchDown
    \/ TouchUp
    \/ KeyDown
    \/ KeyUp

Fairness ==
    /\ WF_vars(UI_MenuOpen_Freeze)
    /\ WF_vars(UI_MenuOpen_Finish)
    /\ WF_vars(USB_Shutdown_Finish)

Spec == Init /\ [][Next]_vars /\ Fairness

\* ---- Safety Invariants ----

\* 1. Once USB putback/shutdown completes, overlay MUST be closed & OSD swap unfrozen
ShutdownLeavesOsdClean ==
    (usb_pc = "DONE") => (~overlay_open /\ ~swap_frozen /\ ui_pc = "IDLE")

\* 2. Sony firmware NEVER thinks finger is stuck down after physical release
NoStuckSonyTouch ==
    (~phys_touch) => (~sony_touch)

\* 3. Sony firmware NEVER thinks nav key is stuck down after physical release
NoStuckSonyKey ==
    (~phys_key) => (~sony_key)

\* 4. No concurrent blit while shutdown is finished
NoBlitAfterShutdown ==
    (usb_pc = "DONE") => (ui_pc # "IN_BLIT")

\* ---- Liveness Property ----

\* Once shutdown begins, it always finishes with OSD cleanly unfrozen
ShutdownCompletesCleanly ==
    (usb_pc = "SET_FLAG") ~> (usb_pc = "DONE" /\ ~overlay_open /\ ~swap_frozen)

=============================================================================
