#include "hui_input.h"
#include "hui_render.h"
#include "hui_gfx.h"

void hui_close_modal(hui_state_t *st) {
    if (st->modal != HUI_MODAL_NONE) {
        st->modal = HUI_MODAL_NONE;
        st->dragging_scale = false;
        st->drag_px_accum = 0;
        st->dirty = true;
    }
}

void hui_switch_tab(hui_state_t *st, hui_tab_t tab) {
    int t = hui_clampi((int)tab, 0, HUI_TAB_COUNT - 1);
    st->modal = HUI_MODAL_NONE;
    st->dragging_scale = false;
    st->drag_px_accum = 0;
    st->pressed_tile = -1;
    if (st->active_tab != (hui_tab_t)t) {
        st->active_tab = (hui_tab_t)t;
        st->focused_tile = 0;
        st->dirty = true;
    } else if (st->focused_tile >= 6 && st->active_tab != HUI_TAB_SYSTEM) {
        st->focused_tile = 0;
        st->dirty = true;
    }
}

void hui_open_setting_modal(hui_state_t *st, hui_setting_id_t id) {
    st->dragging_scale = false;
    st->drag_px_accum = 0;
    st->pressed_tile = -1;

    if (id == HUI_SET_STORAGE_INFO) {
        st->modal = HUI_MODAL_STORAGE_RO;
        st->picker_setting = id;
        st->dirty = true;
        return;
    }

    if (hui_setting_is_toggle(id)) {
        int cur = hui_setting_get(st, id);
        hui_setting_set(st, id, cur ? 0 : 1);
        return;
    }

    st->picker_setting = id;
    if (hui_setting_is_scale(id)) {
        st->modal = HUI_MODAL_PICKER_SCALE;
    } else {
        st->modal = HUI_MODAL_PICKER_OPTIONS;
        st->picker_focus = hui_setting_get(st, id);
    }
    st->dirty = true;
}

static void trigger_exit_to_stock(hui_state_t *st) {
    hui_state_set_overlay(st, false);
    if (st->backend.on_exit_to_stock) {
        st->backend.on_exit_to_stock(st->backend.ctx);
    }
}

/* ---- Touch Handling Inside Modals ---- */

static void handle_touch_scale_picker(hui_state_t *st, hui_event_t ev) {
    hui_setting_id_t setting = st->picker_setting;
    hui_setting_id_t scale_id = (setting == HUI_SET_WHITE_BALANCE) ? HUI_SET_WB_KELVIN : setting;

    if (ev.type == HUI_EVT_TOUCH_DOWN) {
        if (hui_rect_contains(hui_layout_close_btn(), ev.x, ev.y)) {
            hui_state_set_overlay(st, false);
            return;
        }
        if (hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y) ||
            hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
            hui_close_modal(st);
            return;
        }
        if (hui_rect_contains(hui_layout_picker_minus_btn(), ev.x, ev.y)) {
            hui_setting_step(st, scale_id, -1);
            return;
        }
        if (hui_rect_contains(hui_layout_picker_plus_btn(), ev.x, ev.y)) {
            hui_setting_step(st, scale_id, +1);
            return;
        }
        if (hui_rect_contains(hui_layout_picker_scale_track(), ev.x, ev.y)) {
            st->dragging_scale = true;
            st->drag_start_x   = ev.x;
            st->drag_start_val = hui_setting_get(st, scale_id);
            st->drag_px_accum  = 0;
            st->dirty = true;
            return;
        }

        /* Preset pills */
        hui_preset_item_t presets[HUI_MAX_PRESETS];
        int pcount = hui_setting_get_presets(scale_id, presets, HUI_MAX_PRESETS);
        for (int i = 0; i < pcount; ++i) {
            if (hui_rect_contains(hui_layout_picker_preset_btn(i, pcount), ev.x, ev.y)) {
                hui_setting_set(st, scale_id, presets[i].value_idx);
                return;
            }
        }

        /* WB Mode selector pills when editing White Balance */
        if (setting == HUI_SET_WHITE_BALANCE) {
            int mcnt = hui_setting_count(HUI_SET_WHITE_BALANCE);
            for (int i = 0; i < mcnt; ++i) {
                if (hui_rect_contains(hui_layout_picker_wb_mode_btn(i, mcnt), ev.x, ev.y)) {
                    hui_setting_set(st, HUI_SET_WHITE_BALANCE, i);
                    return;
                }
            }
        }
    } else if (ev.type == HUI_EVT_TOUCH_MOVE) {
        if (st->dragging_scale) {
            int step_px = hui_layout_scale_step_px(scale_id);
            int dx = ev.x - st->drag_start_x;
            /* Dragging finger left moves higher values under the center needle */
            int delta_steps = -dx / step_px;
            int rem_px = dx + delta_steps * step_px;
            int target = hui_clampi(st->drag_start_val + delta_steps, 0, hui_setting_count(scale_id) - 1);
            int old_val = hui_setting_get(st, scale_id);
            if (target != old_val) {
                hui_setting_set(st, scale_id, target);
            }
            /* Clamp sub-step offset at endpoints */
            if ((target == 0 && rem_px > 0) ||
                (target == hui_setting_count(scale_id) - 1 && rem_px < 0)) {
                rem_px = 0;
            }
            if (st->drag_px_accum != rem_px) {
                st->drag_px_accum = rem_px;
                st->dirty = true;
            }
        }
    } else if (ev.type == HUI_EVT_TOUCH_UP) {
        if (st->dragging_scale) {
            st->dragging_scale = false;
            st->drag_px_accum = 0;
            st->dirty = true;
        }
    }
}

static void handle_touch_option_picker(hui_state_t *st, hui_event_t ev) {
    if (ev.type != HUI_EVT_TOUCH_DOWN) return;

    if (hui_rect_contains(hui_layout_close_btn(), ev.x, ev.y)) {
        hui_state_set_overlay(st, false);
        return;
    }
    if (hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y) ||
        hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
        hui_close_modal(st);
        return;
    }

    int count = hui_setting_count(st->picker_setting);
    for (int i = 0; i < count; ++i) {
        if (hui_rect_contains(hui_layout_picker_option_card(i, count), ev.x, ev.y)) {
            st->picker_focus = i;
            hui_setting_set(st, st->picker_setting, i);
            st->dirty = true;
            return;
        }
    }
}

static void handle_touch_storage_modal(hui_state_t *st, hui_event_t ev) {
    if (ev.type != HUI_EVT_TOUCH_DOWN) return;
    if (hui_rect_contains(hui_layout_close_btn(), ev.x, ev.y)) {
        hui_state_set_overlay(st, false);
        return;
    }
    if (hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y) ||
        hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
        hui_close_modal(st);
        return;
    }
}

/* ---- Touch Handling on Root 5-Screen Dashboard ---- */

static void handle_touch_root(hui_state_t *st, hui_event_t ev) {
    if (ev.type == HUI_EVT_TOUCH_DOWN) {
        if (hui_rect_contains(hui_layout_close_btn(), ev.x, ev.y)) {
            hui_state_set_overlay(st, false);
            return;
        }

        /* Bottom navigation dock */
        for (int i = 0; i < HUI_TAB_COUNT; ++i) {
            if (hui_rect_contains(hui_layout_dock_tab(i), ev.x, ev.y)) {
                hui_switch_tab(st, (hui_tab_t)i);
                return;
            }
        }

        /* System Return-to-Stock strip */
        if (st->active_tab == HUI_TAB_SYSTEM &&
            hui_rect_contains(hui_layout_system_exit_btn(), ev.x, ev.y)) {
            st->focused_tile = 6;
            trigger_exit_to_stock(st);
            return;
        }

        /* 3x2 Tiles */
        for (int i = 0; i < 6; ++i) {
            if (hui_rect_contains(hui_layout_tile(st->active_tab, i), ev.x, ev.y)) {
                st->focused_tile = i;
                st->pressed_tile = i;
                st->dirty = true;
                return;
            }
        }
    } else if (ev.type == HUI_EVT_TOUCH_UP) {
        if (st->pressed_tile >= 0 && st->pressed_tile < 6) {
            int idx = st->pressed_tile;
            st->pressed_tile = -1;
            st->dirty = true;
            if (hui_rect_contains(hui_layout_tile(st->active_tab, idx), ev.x, ev.y)) {
                hui_open_setting_modal(st, hui_tab_tile_setting(st->active_tab, idx));
            }
        }
    }
}

/* ---- Physical Button & Dial Handling ---- */

static void handle_physical_modal(hui_state_t *st, hui_event_t ev) {
    if (st->modal == HUI_MODAL_STORAGE_RO) {
        if (ev.type == HUI_EVT_BTN_CENTER || ev.type == HUI_EVT_BTN_TRASH ||
            ev.type == HUI_EVT_BTN_LEFT) {
            hui_close_modal(st);
        }
        return;
    }

    if (st->modal == HUI_MODAL_PICKER_SCALE) {
        hui_setting_id_t setting = st->picker_setting;
        hui_setting_id_t scale_id = (setting == HUI_SET_WHITE_BALANCE) ? HUI_SET_WB_KELVIN : setting;
        int stride = hui_setting_major_stride(scale_id);

        switch (ev.type) {
        case HUI_EVT_BTN_LEFT:
        case HUI_EVT_DIAL_FRONT_CCW:
            hui_setting_step(st, scale_id, -1);
            break;
        case HUI_EVT_BTN_RIGHT:
        case HUI_EVT_DIAL_FRONT_CW:
            hui_setting_step(st, scale_id, +1);
            break;
        case HUI_EVT_DIAL_REAR_CCW:
        case HUI_EVT_BTN_DOWN:
            hui_setting_step(st, scale_id, -stride);
            break;
        case HUI_EVT_DIAL_REAR_CW:
        case HUI_EVT_BTN_UP:
            hui_setting_step(st, scale_id, +stride);
            break;
        case HUI_EVT_BTN_TRASH:
            if (setting == HUI_SET_EV_COMP && st->cam.ev_idx != 9) {
                /* Trash resets EV to ±0.0 first; second press closes */
                hui_setting_set(st, HUI_SET_EV_COMP, 9);
            } else {
                hui_close_modal(st);
            }
            break;
        case HUI_EVT_BTN_CENTER:
            hui_close_modal(st);
            break;
        default:
            break;
        }
        return;
    }

    if (st->modal == HUI_MODAL_PICKER_OPTIONS) {
        int count = hui_setting_count(st->picker_setting);
        if (count <= 0) {
            hui_close_modal(st);
            return;
        }
        int cols = (count <= 4) ? 2 : 3;

        switch (ev.type) {
        case HUI_EVT_BTN_LEFT:
        case HUI_EVT_DIAL_FRONT_CCW:
        case HUI_EVT_DIAL_REAR_CCW:
            st->picker_focus = (st->picker_focus > 0) ? (st->picker_focus - 1) : (count - 1);
            hui_setting_set(st, st->picker_setting, st->picker_focus);
            st->dirty = true;
            break;
        case HUI_EVT_BTN_RIGHT:
        case HUI_EVT_DIAL_FRONT_CW:
        case HUI_EVT_DIAL_REAR_CW:
            st->picker_focus = (st->picker_focus + 1) % count;
            hui_setting_set(st, st->picker_setting, st->picker_focus);
            st->dirty = true;
            break;
        case HUI_EVT_BTN_UP:
            if (st->picker_focus - cols >= 0) {
                st->picker_focus -= cols;
                hui_setting_set(st, st->picker_setting, st->picker_focus);
                st->dirty = true;
            }
            break;
        case HUI_EVT_BTN_DOWN:
            if (st->picker_focus + cols < count) {
                st->picker_focus += cols;
                hui_setting_set(st, st->picker_setting, st->picker_focus);
                st->dirty = true;
            }
            break;
        case HUI_EVT_BTN_CENTER:
            hui_setting_set(st, st->picker_setting, st->picker_focus);
            hui_close_modal(st);
            break;
        case HUI_EVT_BTN_TRASH:
            hui_close_modal(st);
            break;
        default:
            break;
        }
    }
}

static void handle_physical_root(hui_state_t *st, hui_event_t ev) {
    switch (ev.type) {
    case HUI_EVT_BTN_LEFT:
        if (st->focused_tile == 6) {
            st->focused_tile = 3;
        } else if ((st->focused_tile % 3) > 0) {
            st->focused_tile -= 1;
        } else {
            st->focused_tile += 2;
        }
        st->dirty = true;
        break;

    case HUI_EVT_BTN_RIGHT:
        if (st->focused_tile == 6) {
            st->focused_tile = 5;
        } else if ((st->focused_tile % 3) < 2) {
            st->focused_tile += 1;
        } else {
            st->focused_tile -= 2;
        }
        st->dirty = true;
        break;

    case HUI_EVT_BTN_UP:
        if (st->focused_tile == 6) {
            st->focused_tile = 4;
        } else if (st->focused_tile >= 3) {
            st->focused_tile -= 3;
        } else {
            st->focused_tile += 3;
        }
        st->dirty = true;
        break;

    case HUI_EVT_BTN_DOWN:
        if (st->focused_tile < 3) {
            st->focused_tile += 3;
        } else if (st->focused_tile < 6 && st->active_tab == HUI_TAB_SYSTEM) {
            st->focused_tile = 6; /* Focus "RETURN TO STOCK SONY UI" */
        } else if (st->focused_tile == 6) {
            st->focused_tile = 1;
        } else {
            st->focused_tile -= 3;
        }
        st->dirty = true;
        break;

    case HUI_EVT_BTN_CENTER:
        if (st->focused_tile == 6 && st->active_tab == HUI_TAB_SYSTEM) {
            trigger_exit_to_stock(st);
        } else if (st->focused_tile >= 0 && st->focused_tile < 6) {
            hui_open_setting_modal(st, hui_tab_tile_setting(st->active_tab, st->focused_tile));
        }
        break;

    case HUI_EVT_DIAL_FRONT_CW:
        if (st->focused_tile >= 0 && st->focused_tile < 6) {
            hui_setting_id_t id = hui_tab_tile_setting(st->active_tab, st->focused_tile);
            if (hui_setting_is_toggle(id)) {
                hui_setting_set(st, id, 1);
            } else {
                hui_setting_step(st, id, +1);
            }
        }
        break;

    case HUI_EVT_DIAL_FRONT_CCW:
        if (st->focused_tile >= 0 && st->focused_tile < 6) {
            hui_setting_id_t id = hui_tab_tile_setting(st->active_tab, st->focused_tile);
            if (hui_setting_is_toggle(id)) {
                hui_setting_set(st, id, 0);
            } else {
                hui_setting_step(st, id, -1);
            }
        }
        break;

    case HUI_EVT_DIAL_REAR_CW:
        hui_switch_tab(st, (hui_tab_t)(((int)st->active_tab + 1) % HUI_TAB_COUNT));
        break;

    case HUI_EVT_DIAL_REAR_CCW:
        hui_switch_tab(st, (hui_tab_t)(((int)st->active_tab + HUI_TAB_COUNT - 1) % HUI_TAB_COUNT));
        break;

    case HUI_EVT_BTN_TRASH:
        hui_state_set_overlay(st, false);
        break;

    default:
        break;
    }
}

/* ---- Main Event Entrypoint ---- */

bool hui_handle_event(hui_state_t *st, hui_event_t ev) {
    if (!st || ev.type == HUI_EVT_NONE) return false;

    /* MENU button always toggles overlay open/closed and is consumed */
    if (ev.type == HUI_EVT_BTN_MENU) {
        hui_state_set_overlay(st, !st->overlay_open);
        return true;
    }

    /* When overlay is closed, pass all other events untouched to stock camera firmware */
    if (!st->overlay_open) {
        return false;
    }

    /* Quick-jump physical camera buttons while overlay is open */
    if (ev.type == HUI_EVT_BTN_FN) {
        if (st->modal != HUI_MODAL_NONE) {
            hui_close_modal(st);
        } else {
            hui_switch_tab(st, (hui_tab_t)(((int)st->active_tab + 1) % HUI_TAB_COUNT));
        }
        return true;
    }
    if (ev.type == HUI_EVT_BTN_C1) { hui_switch_tab(st, HUI_TAB_FOCUS);   return true; }
    if (ev.type == HUI_EVT_BTN_C2) { hui_switch_tab(st, HUI_TAB_CAPTURE); return true; }
    if (ev.type == HUI_EVT_BTN_C3) { hui_switch_tab(st, HUI_TAB_VIDEO);   return true; }
    if (ev.type == HUI_EVT_BTN_C4) { hui_switch_tab(st, HUI_TAB_SYSTEM);  return true; }

    /* Touch vs Physical routing */
    bool is_touch = (ev.type == HUI_EVT_TOUCH_DOWN ||
                     ev.type == HUI_EVT_TOUCH_MOVE ||
                     ev.type == HUI_EVT_TOUCH_UP);

    if (st->modal == HUI_MODAL_PICKER_SCALE) {
        if (is_touch) handle_touch_scale_picker(st, ev);
        else          handle_physical_modal(st, ev);
    } else if (st->modal == HUI_MODAL_PICKER_OPTIONS) {
        if (is_touch) handle_touch_option_picker(st, ev);
        else          handle_physical_modal(st, ev);
    } else if (st->modal == HUI_MODAL_STORAGE_RO) {
        if (is_touch) handle_touch_storage_modal(st, ev);
        else          handle_physical_modal(st, ev);
    } else {
        if (is_touch) handle_touch_root(st, ev);
        else          handle_physical_root(st, ev);
    }

    return true;
}
