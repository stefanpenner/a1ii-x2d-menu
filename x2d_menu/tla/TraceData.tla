---------------------------- MODULE TraceData ----------------------------
\* Auto-generated from docs/hui_menu.wasm by trace_refine.mjs
Trace == <<
    \* 1: init_live_view
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 2: menu_open
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L1", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 3: open_hub
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "HUB", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 4: back_to_l1
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L1", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 5: open_find
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "FIND", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 6: back_to_l1
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L1", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 7: open_profiles
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "PROFILES", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 8: back_to_l1
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L1", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 9: tap_shutter_l2
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L2", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 10: start_drag_l2
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L2", direct_l0 |-> FALSE, dragging |-> TRUE, speed_edit |-> FALSE],
    \* 11: shutter_interrupt
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 12: trigger_ev_se
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> TRUE],
    \* 13: drag_l0_se
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> TRUE, speed_edit |-> TRUE],
    \* 14: dismiss_se_back
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 15: wheel_iso_l0
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L2", direct_l0 |-> TRUE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 16: back_direct_l0
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 17: af_on
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> TRUE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 18: ael_on
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> TRUE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 19: enter_playback
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "PLAYBACK", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 20: ael_blocked_pb
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "PLAYBACK", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 21: menu_from_pb
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L1", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 22: c1_focus
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L1", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 23: c3_video
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L1", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 24: c5_boost
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 25: rec_start
    [power |-> "ON", sm_switch |-> "MOVIE", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 26: menu_blocked_rec
    [power |-> "ON", sm_switch |-> "MOVIE", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 27: shot_blocked_rec
    [power |-> "ON", sm_switch |-> "MOVIE", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 28: ael_during_rec
    [power |-> "ON", sm_switch |-> "MOVIE", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 29: sm_still_stops_rec
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 30: mode_a
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "PAS", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 31: mode_m
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 32: sm_sq
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 33: rec_sq_start
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 34: rec_sq_stop
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 35: menu_before_pwr
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "OPEN", swap_frozen |-> TRUE, ui_screen |-> "L1", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 36: power_off
    [power |-> "OFF", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "OFF", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 37: menu_while_off
    [power |-> "OFF", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "OFF", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE],
    \* 38: power_on
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, overlay |-> "CLOSED", swap_frozen |-> FALSE, ui_screen |-> "NONE", direct_l0 |-> FALSE, dragging |-> FALSE, speed_edit |-> FALSE]
>>
=============================================================================
