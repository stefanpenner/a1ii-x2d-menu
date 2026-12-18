---------------------------- MODULE TraceData ----------------------------
\* Auto-generated from docs/hui_menu.wasm (hui_fsm_gen.h) by trace_refine.mjs
Trace == <<
    \* 1: init_live_view
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 2: c1_closed_pass
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 3: wheel_iso_l0
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 4: wheel_ev_l0
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 5: menu_open
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "GRID", dragging |-> FALSE],
    \* 6: open_hub
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "SHEET", dragging |-> FALSE],
    \* 7: back_to_grid
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "GRID", dragging |-> FALSE],
    \* 8: open_find
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "SHEET", dragging |-> FALSE],
    \* 9: back_to_grid
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "GRID", dragging |-> FALSE],
    \* 10: open_profiles
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "SHEET", dragging |-> FALSE],
    \* 11: back_to_grid
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "GRID", dragging |-> FALSE],
    \* 12: tap_shutter_sheet
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "SHEET", dragging |-> FALSE],
    \* 13: start_drag_sheet
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "SHEET", dragging |-> TRUE],
    \* 14: shutter_interrupt
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 15: af_on
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> TRUE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 16: ael_on
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> TRUE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 17: enter_playback
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "PLAYBACK", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 18: ael_blocked_pb
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "PLAYBACK", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 19: menu_from_pb
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "GRID", dragging |-> FALSE],
    \* 20: open_sheet_c
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "SHEET", dragging |-> FALSE],
    \* 21: c1_focus_grid
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "GRID", dragging |-> FALSE],
    \* 22: c3_video_grid
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "GRID", dragging |-> FALSE],
    \* 23: c5_boost_close
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 24: rec_start
    [power |-> "ON", sm_switch |-> "MOVIE", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 25: menu_blocked_rec
    [power |-> "ON", sm_switch |-> "MOVIE", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 26: shot_blocked_rec
    [power |-> "ON", sm_switch |-> "MOVIE", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 27: ael_during_rec
    [power |-> "ON", sm_switch |-> "MOVIE", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 28: sm_still_stops
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 29: mode_a
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "PAS", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 30: mode_m
    [power |-> "ON", sm_switch |-> "STILL", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 31: sm_sq
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 32: rec_sq_start
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "RECORDING", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 33: rec_sq_stop
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 34: menu_before_pwr
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> TRUE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "GRID", dragging |-> FALSE],
    \* 35: power_off
    [power |-> "OFF", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "OFF", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 36: menu_while_off
    [power |-> "OFF", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "OFF", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE],
    \* 37: power_on
    [power |-> "ON", sm_switch |-> "SQ", mode_dial |-> "M", cam_mode |-> "LIVE_VIEW", shutter |-> "UP", af_lock |-> FALSE, ae_lock |-> FALSE, e_shutter |-> TRUE, pre_capture |-> TRUE, open_gate |-> TRUE, high_fps |-> FALSE, ui_screen |-> "NONE", dragging |-> FALSE]
>>
=============================================================================
