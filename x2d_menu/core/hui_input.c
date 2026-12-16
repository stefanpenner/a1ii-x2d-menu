#include "hui_input.h"
#include "hui_render.h"
#include "hui_gfx.h"

static void trigger_exit_to_stock(hui_state_t *st) {
    hui_state_set_overlay(st, false);
    if (st->backend.on_exit_to_stock) {
        st->backend.on_exit_to_stock(st->backend.ctx);
    }
}

void hui_close_modal(hui_state_t *st) {
    if (!st) return;
    st->dragging_scale = false;
    st->dragging_wb_pad = false;
    st->dragging_l3_fader = false;
    st->l3_drag_row = -1;
    st->drag_px_accum = 0;

    if (st->modal == HUI_MODAL_L3_SHEET && st->l3_return_modal != HUI_MODAL_NONE) {
        st->modal = st->l3_return_modal;
        st->picker_setting = st->l3_return_setting;
        st->l3_sheet = HUI_L3_NONE;
        st->l3_return_modal = HUI_MODAL_NONE;
        st->l3_page = 0;
        st->dirty = true;
        return;
    }

    if (st->modal != HUI_MODAL_NONE) {
        st->modal = HUI_MODAL_NONE;
        st->l3_sheet = HUI_L3_NONE;
        st->l3_return_modal = HUI_MODAL_NONE;
        st->l3_page = 0;
        st->wb_tint_view = false;
        if (st->direct_from_l0) {
            st->direct_from_l0 = false;
            hui_state_set_overlay(st, false);
            return;
        }
        st->dirty = true;
    }
}

void hui_switch_tab(hui_state_t *st, hui_tab_t tab) {
    int t = hui_clampi((int)tab, 0, HUI_TAB_COUNT - 1);
    st->modal = HUI_MODAL_NONE;
    st->l3_sheet = HUI_L3_NONE;
    st->l3_return_modal = HUI_MODAL_NONE;
    st->l3_page = 0;
    st->wb_tint_view = false;
    st->direct_from_l0 = false;
    st->dragging_scale = false;
    st->dragging_wb_pad = false;
    st->dragging_l3_fader = false;
    st->l3_drag_row = -1;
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

void hui_open_l3_sheet(hui_state_t *st, hui_l3_sheet_t sheet, bool keep_return) {
    if (!st || sheet == HUI_L3_NONE) return;
    if (keep_return && st->modal != HUI_MODAL_L3_SHEET) {
        st->l3_return_modal   = st->modal;
        st->l3_return_setting = st->picker_setting;
    } else if (!keep_return) {
        st->l3_return_modal   = HUI_MODAL_NONE;
    }
    st->modal = HUI_MODAL_L3_SHEET;
    st->l3_sheet = sheet;
    st->l3_focus = 0;
    st->l3_page  = 0;
    st->dragging_scale = false;
    st->dragging_wb_pad = false;
    st->dragging_l3_fader = false;
    st->l3_drag_row = -1;
    st->dirty = true;
}

void hui_open_profiles(hui_state_t *st) {
    if (!st) return;
    st->modal = HUI_MODAL_PROFILES;
    st->l3_sheet = HUI_L3_NONE;
    st->l3_return_modal = HUI_MODAL_NONE;
    st->profile_focus = (st->cam.active_profile >= 0) ? st->cam.active_profile : 0;
    st->dragging_scale = false;
    st->dragging_wb_pad = false;
    st->dragging_l3_fader = false;
    st->dirty = true;
}

void hui_open_find(hui_state_t *st, hui_find_cat_t cat) {
    if (!st) return;
    st->modal = HUI_MODAL_FIND;
    st->l3_sheet = HUI_L3_NONE;
    st->l3_return_modal = HUI_MODAL_NONE;
    st->find_cat = (hui_find_cat_t)hui_clampi((int)cat, 0, HUI_FIND_CAT_COUNT - 1);
    st->find_focus = 0;
    st->dragging_scale = false;
    st->dragging_wb_pad = false;
    st->dragging_l3_fader = false;
    st->dirty = true;
}

void hui_open_hub(hui_state_t *st) {
    if (!st) return;
    st->modal = HUI_MODAL_HUB;
    st->l3_sheet = HUI_L3_NONE;
    st->l3_return_modal = HUI_MODAL_NONE;
    st->hub_focus = (st->active_tab >= HUI_TAB_CAPTURE) ? ((int)st->active_tab - 1) : 0;
    st->dragging_scale = false;
    st->dragging_wb_pad = false;
    st->dragging_l3_fader = false;
    st->dirty = true;
}

void hui_open_setting_modal(hui_state_t *st, hui_setting_id_t id) {
    st->dragging_scale = false;
    st->dragging_wb_pad = false;
    st->dragging_l3_fader = false;
    st->l3_drag_row = -1;
    st->drag_px_accum = 0;
    st->pressed_tile = -1;
    st->l3_sheet = HUI_L3_NONE;
    st->l3_return_modal = HUI_MODAL_NONE;
    st->l3_page = 0;
    st->wb_tint_view = false;

    if (id == HUI_SET_STORAGE_INFO) {
        st->modal = HUI_MODAL_STORAGE_RO;
        st->picker_setting = id;
        st->dirty = true;
        return;
    }
    if (id == HUI_SET_PROFILES_MR) {
        hui_open_profiles(st);
        return;
    }
    if (id == HUI_SET_CONTROLS_DIALS) {
        hui_open_l3_sheet(st, HUI_L3_CONTROLS_HW, false);
        return;
    }
    if (id == HUI_SET_CONNECTIVITY) {
        hui_open_l3_sheet(st, HUI_L3_CONNECTIVITY_PWR, false);
        return;
    }
    if (id == HUI_SET_CAMERA_SAFETY) {
        hui_open_l3_sheet(st, HUI_L3_CAMERA_SAFETY, false);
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

/* ---- L0-Only Top Bar Touch Hit-Testing ---- */

static bool handle_touch_l0_top_bar(hui_state_t *st, int x, int y) {
    if (y < 0 || y >= HUI_TOPBAR_H) return false;

    if (hui_rect_contains(hui_layout_mode_mr_btn(st), x, y)) {
        hui_state_set_overlay(st, true);
        st->direct_from_l0 = true;
        hui_open_profiles(st);
        return true;
    }
    hui_risk_pill_t pills[4];
    int pcnt = hui_get_active_risk_pills(st, pills, 4);
    for (int i = 0; i < pcnt; ++i) {
        hui_rect_t pr = hui_layout_risk_pill(st, i);
        if (pr.w > 0 && hui_rect_contains(pr, x, y)) {
            hui_state_set_overlay(st, true);
            st->direct_from_l0 = true;
            hui_open_setting_modal(st, pills[i].jump_setting);
            return true;
        }
    }
    return false;
}

/* ---- Helper: Set setting from horizontal fader touch X ---- */

static void apply_fader_touch(hui_state_t *st, hui_setting_id_t sid, hui_rect_t fr, int x) {
    if (sid == HUI_SET_WHITE_BALANCE) sid = HUI_SET_WB_KELVIN;
    int cnt = hui_setting_count(sid);
    if (cnt <= 1 || fr.w <= 8) return;
    int pad = 6;
    int span = fr.w - pad * 2;
    int rel = hui_clampi(x - (fr.x + pad), 0, span);
    int target = (rel * (cnt - 1) + span / 2) / span;
    hui_setting_set(st, sid, target);
}

/* ---- L0 Live View Interactive Touch & Speed-Edit Handling ---- */

static bool handle_touch_l0(hui_state_t *st, hui_event_t ev) {
    if (st->speed_edit_active) {
        hui_rect_t plate = hui_layout_l0_speed_plate();
        if (ev.type == HUI_EVT_TOUCH_DOWN && hui_rect_contains(plate, ev.x, ev.y)) {
            st->dragging_scale = true;
            apply_fader_touch(st, st->speed_edit_setting, hui_layout_l0_speed_fader(), ev.x);
            st->speed_edit_ticks = 110;
            return true;
        }
        if (ev.type == HUI_EVT_TOUCH_MOVE && st->dragging_scale) {
            apply_fader_touch(st, st->speed_edit_setting, hui_layout_l0_speed_fader(), ev.x);
            st->speed_edit_ticks = 110;
            return true;
        }
        if (ev.type == HUI_EVT_TOUCH_UP && st->dragging_scale) {
            st->dragging_scale = false;
            return true;
        }
    }

    if (st->l0_mode == HUI_L0_CLEAN) return false;

    int bot_y = (st->l0_mode == HUI_L0_FULL) ? (HUI_HEIGHT - 72) : (HUI_HEIGHT - 60);

    if (ev.type != HUI_EVT_TOUCH_DOWN) {
        if ((st->l0_mode == HUI_L0_FULL && ev.y < HUI_TOPBAR_H) || ev.y >= bot_y) return true;
        return false;
    }

    if (st->l0_mode == HUI_L0_FULL && ev.y < HUI_TOPBAR_H) {
        return handle_touch_l0_top_bar(st, ev.x, ev.y);
    }

    if (ev.y >= bot_y) {
        hui_rect_t menu_r = hui_layout_l0_ribbon_pill(6);
        if (ev.x >= menu_r.x) {
            hui_state_set_overlay(st, true);
            st->direct_from_l0 = false;
            return true;
        }

        bool is_movie = (st->cam.shoot_mode == HUI_MODE_MOVIE);
        hui_setting_id_t ids[6] = {
            HUI_SET_SHUTTER, HUI_SET_APERTURE, HUI_SET_ISO,
            is_movie ? HUI_SET_AUDIO_GAIN : HUI_SET_EV_COMP,
            HUI_SET_WHITE_BALANCE, HUI_SET_AF_MODE
        };
        for (int idx = 0; idx < 6; ++idx) {
            hui_rect_t pr = hui_layout_l0_ribbon_pill(idx);
            if (ev.x >= pr.x && ev.x < pr.x + pr.w) {
                hui_state_set_overlay(st, true);
                st->direct_from_l0 = true;
                hui_open_setting_modal(st, ids[idx]);
                return true;
            }
        }
        return true;
    }

    return false;
}

/* ---- Inline Sub-Controls Touch Handler ---- */

static bool handle_touch_inline_ctrls(hui_state_t *st, hui_setting_id_t parent_id, int x, int y) {
    hui_inline_ctrl_t ctrls[HUI_MAX_INLINE];
    int cnt = hui_setting_get_inline_ctrls(parent_id, ctrls, HUI_MAX_INLINE);
    for (int i = 0; i < cnt; ++i) {
        if (hui_rect_contains(hui_layout_picker_inline_btn(i, cnt), x, y)) {
            hui_setting_id_t sid = ctrls[i].setting_id;
            hui_setting_cycle(st, sid);
            if (sid == HUI_SET_PRECAPTURE_ON && st->cam.precapture_on) {
                hui_setting_set(st, HUI_SET_SHUTTER_TYPE, 2);
                hui_show_toast(st, "Pre-Capture Active (Electronic Shutter)");
            } else if (sid == HUI_SET_THEME) {
                char ts[32], msg[64];
                hui_setting_format_index(HUI_SET_THEME, st->cam.theme_idx, ts, (int)sizeof(ts));
                hui_str_copy(msg, (int)sizeof(msg), "Theme: ");
                hui_str_cat(msg, (int)sizeof(msg), ts);
                hui_show_toast(st, msg);
            }
            return true;
        }
    }
    return false;
}

/* ---- Pure-Integer 2D White Balance Tint Pad Mapping ---- */

static void update_wb_tint_from_point(hui_state_t *st, int x, int y) {
    hui_rect_t pad = hui_layout_wb_tint_pad();
    int cx = pad.x + pad.w / 2;
    int cy = pad.y + pad.h / 2;
    int half_span = (pad.w * 44) / 100;
    if (half_span < 1) half_span = 1;
    int dx = x - cx;
    int dy = cy - y;
    int ab = (dx >= 0) ? ((dx * 14 + half_span / 2) / half_span)
                       : -(((-dx) * 14 + half_span / 2) / half_span);
    int gm = (dy >= 0) ? ((dy * 14 + half_span / 2) / half_span)
                       : -(((-dy) * 14 + half_span / 2) / half_span);
    hui_set_wb_shift(st, ab, gm);
}

/* ---- L2 Scale Picker Touch Handling (Symmetric Drag + Tap-to-Jump + Split WB!) ---- */

static int div_round_nearest(int num, int den) {
    if (den <= 0) return 0;
    int half = den / 2;
    return (num >= 0) ? ((num + half) / den) : -(((-num) + half) / den);
}

static void handle_touch_scale_picker(hui_state_t *st, hui_event_t ev) {
    hui_setting_id_t setting = st->picker_setting;
    bool is_wb = (setting == HUI_SET_WHITE_BALANCE);
    hui_setting_id_t scale_id = is_wb ? HUI_SET_WB_KELVIN : setting;

    if (ev.type == HUI_EVT_TOUCH_DOWN) {
        if (hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y) ||
            hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
            if (is_wb && st->wb_tint_view && hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y)) {
                st->wb_tint_view = false;
                st->dirty = true;
            } else {
                hui_close_modal(st);
            }
            return;
        }

        if (is_wb) {
            /* Header aux button toggles TEMP <-> TINT */
            if (hui_rect_contains(hui_layout_picker_more_btn(), ev.x, ev.y)) {
                st->wb_tint_view = !st->wb_tint_view;
                st->dragging_scale = false;
                st->dragging_wb_pad = false;
                st->dirty = true;
                return;
            }
            if (st->wb_tint_view) {
                if (hui_rect_contains(hui_layout_wb_tint_pad(), ev.x, ev.y)) {
                    st->dragging_wb_pad = true;
                    update_wb_tint_from_point(st, ev.x, ev.y);
                    return;
                }
                if (hui_rect_contains(hui_layout_wb_tint_reset_btn(), ev.x, ev.y)) {
                    hui_set_wb_shift(st, 0, 0);
                    hui_show_toast(st, "WB Tint Reset (A0 G0)");
                    return;
                }
                if (hui_rect_contains(hui_layout_wb_tint_awb_btn(), ev.x, ev.y)) {
                    hui_setting_cycle(st, HUI_SET_AWB_PRIORITY);
                    return;
                }
                if (hui_rect_contains(hui_layout_wb_tint_back_btn(), ev.x, ev.y)) {
                    st->wb_tint_view = false;
                    st->dirty = true;
                    return;
                }
                return;
            }
            /* TEMP View */
            if (hui_rect_contains(hui_layout_wb_scale_track(), ev.x, ev.y)) {
                st->dragging_scale = true;
                st->drag_moved     = false;
                st->drag_start_x   = ev.x;
                st->drag_start_val = hui_setting_get(st, scale_id);
                st->drag_px_accum  = 0;
                st->dirty = true;
                return;
            }
            hui_preset_item_t presets[HUI_MAX_PRESETS];
            int pcnt = hui_setting_get_presets(HUI_SET_WB_KELVIN, presets, HUI_MAX_PRESETS);
            for (int i = 0; i < pcnt; ++i) {
                if (hui_rect_contains(hui_layout_wb_preset_btn(i, pcnt), ev.x, ev.y)) {
                    hui_setting_set(st, HUI_SET_WB_KELVIN, presets[i].value_idx);
                    return;
                }
            }
            if (hui_rect_contains(hui_layout_wb_mode_card(), ev.x, ev.y)) {
                hui_setting_cycle(st, HUI_SET_WHITE_BALANCE);
                return;
            }
            if (hui_rect_contains(hui_layout_wb_tint_card(), ev.x, ev.y)) {
                st->wb_tint_view = true;
                st->dirty = true;
                return;
            }
            return;
        }

        hui_l3_sheet_t l3 = hui_setting_l3_sheet(setting);
        if (l3 != HUI_L3_NONE && hui_rect_contains(hui_layout_picker_more_btn(), ev.x, ev.y)) {
            hui_open_l3_sheet(st, l3, true);
            return;
        }

        if (hui_rect_contains(hui_layout_picker_scale_track(), ev.x, ev.y)) {
            st->dragging_scale = true;
            st->drag_moved     = false;
            st->drag_start_x   = ev.x;
            st->drag_start_val = hui_setting_get(st, scale_id);
            st->drag_px_accum  = 0;
            st->dirty = true;
            return;
        }

        hui_preset_item_t presets[HUI_MAX_PRESETS];
        int pcount = hui_setting_get_presets(scale_id, presets, HUI_MAX_PRESETS);
        for (int i = 0; i < pcount; ++i) {
            if (hui_rect_contains(hui_layout_picker_preset_btn(i, pcount), ev.x, ev.y)) {
                hui_setting_set(st, scale_id, presets[i].value_idx);
                return;
            }
        }

        handle_touch_inline_ctrls(st, setting, ev.x, ev.y);
    } else if (ev.type == HUI_EVT_TOUCH_MOVE) {
        if (st->dragging_wb_pad) {
            update_wb_tint_from_point(st, ev.x, ev.y);
            return;
        }
        if (st->dragging_scale) {
            int dx = ev.x - st->drag_start_x;
            if (!st->drag_moved && (dx >= 10 || dx <= -10)) {
                st->drag_moved = true;
            }
            if (!st->drag_moved) return;

            int step_px = hui_layout_scale_step_px(scale_id);
            int delta_steps = div_round_nearest(-dx, step_px);
            int rem_px = dx + delta_steps * step_px;
            int max_idx = hui_setting_count(scale_id) - 1;
            int target = hui_clampi(st->drag_start_val + delta_steps, 0, max_idx);
            int old_val = hui_setting_get(st, scale_id);
            if (target != old_val) {
                hui_setting_set(st, scale_id, target);
            }
            if ((target == 0 && rem_px > 0) || (target == max_idx && rem_px < 0)) {
                rem_px = 0;
            }
            if (st->drag_px_accum != rem_px) {
                st->drag_px_accum = rem_px;
                st->dirty = true;
            }
        }
    } else if (ev.type == HUI_EVT_TOUCH_UP) {
        if (st->dragging_scale && !st->drag_moved) {
            hui_rect_t trk = is_wb ? hui_layout_wb_scale_track() : hui_layout_picker_scale_track();
            int center_x = trk.x + trk.w / 2;
            int step_px  = hui_layout_scale_step_px(scale_id);
            int tap_steps = div_round_nearest(st->drag_start_x - center_x, step_px);
            if (tap_steps != 0) {
                hui_setting_step(st, scale_id, tap_steps);
            }
        }
        if (st->dragging_scale || st->dragging_wb_pad) {
            st->dragging_scale  = false;
            st->dragging_wb_pad = false;
            st->drag_moved      = false;
            st->drag_px_accum   = 0;
            st->dirty = true;
        }
    }
}

/* ---- L2 Option Grid Touch Handling ---- */

static void handle_touch_option_picker(hui_state_t *st, hui_event_t ev) {
    if (ev.type != HUI_EVT_TOUCH_DOWN) return;

    if (hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y) ||
        hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
        hui_close_modal(st);
        return;
    }

    hui_l3_sheet_t l3 = hui_setting_l3_sheet(st->picker_setting);
    if (l3 != HUI_L3_NONE && hui_rect_contains(hui_layout_picker_more_btn(), ev.x, ev.y)) {
        hui_open_l3_sheet(st, l3, true);
        return;
    }

    hui_inline_ctrl_t ctrls[HUI_MAX_INLINE];
    bool has_inline = (hui_setting_get_inline_ctrls(st->picker_setting, ctrls, HUI_MAX_INLINE) > 0);
    if (has_inline && handle_touch_inline_ctrls(st, st->picker_setting, ev.x, ev.y)) {
        return;
    }

    int count = hui_setting_count(st->picker_setting);
    for (int i = 0; i < count; ++i) {
        if (hui_rect_contains(hui_layout_picker_option_card(i, count, has_inline), ev.x, ev.y)) {
            st->picker_focus = i;
            hui_resolve_option_conflict(st, st->picker_setting, i);
            st->dirty = true;
            return;
        }
    }
}

/* ---- L2 Read-Only Storage Modal Touch Handling ---- */

static void handle_touch_storage_modal(hui_state_t *st, hui_event_t ev) {
    if (ev.type != HUI_EVT_TOUCH_DOWN) return;

    if (hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y) ||
        hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
        hui_close_modal(st);
        return;
    }
    if (hui_rect_contains(hui_layout_storage_routing_btn(), ev.x, ev.y)) {
        hui_setting_cycle(st, HUI_SET_DUAL_SLOT_MODE);
        return;
    }
}

/* ---- Paginated 4-Row L3 Pro Sheet Touch & Scrubbing ---- */

static void activate_l3_item_step(hui_state_t *st, const hui_l3_item_t *item, int delta) {
    if (!item) return;
    if (item->kind == HUI_L3_ITEM_EXIT_STOCK) {
        trigger_exit_to_stock(st);
    } else if (item->kind == HUI_L3_ITEM_POOL_BIT) {
        hui_toggle_auto_pool_bit(st, item->pool_bit);
    } else if (item->kind == HUI_L3_ITEM_SETTING) {
        if (delta == 0) {
            hui_setting_cycle(st, item->setting_id);
        } else {
            hui_setting_step(st, item->setting_id, delta);
        }
        if (item->setting_id == HUI_SET_THEME) {
            char ts[32], msg[64];
            hui_setting_format_index(HUI_SET_THEME, st->cam.theme_idx, ts, (int)sizeof(ts));
            hui_str_copy(msg, (int)sizeof(msg), "Theme: ");
            hui_str_cat(msg, (int)sizeof(msg), ts);
            hui_show_toast(st, msg);
        }
    }
}

static void handle_touch_l3_sheet(hui_state_t *st, hui_event_t ev) {
    hui_l3_item_t items[HUI_MAX_L3_ROWS];
    int total = hui_l3_sheet_get_items(st, st->l3_sheet, items, HUI_MAX_L3_ROWS);
    int pages = (total + HUI_L3_PAGE_SIZE - 1) / HUI_L3_PAGE_SIZE;
    if (pages < 1) pages = 1;
    int page = hui_clampi(st->l3_page, 0, pages - 1);
    int start_idx = page * HUI_L3_PAGE_SIZE;
    int vis_count = total - start_idx;
    if (vis_count > HUI_L3_PAGE_SIZE) vis_count = HUI_L3_PAGE_SIZE;

    if (ev.type == HUI_EVT_TOUCH_MOVE) {
        if (st->dragging_l3_fader && st->l3_drag_row >= 0 && st->l3_drag_row < total) {
            int k = st->l3_drag_row - start_idx;
            if (k >= 0 && k < vis_count) {
                hui_rect_t ctrl = hui_layout_l3_ctrl_col(k, vis_count);
                hui_rect_t fader_r = {ctrl.x, ctrl.y, ctrl.w - 82, ctrl.h};
                apply_fader_touch(st, items[st->l3_drag_row].setting_id, fader_r, ev.x);
            }
        }
        return;
    }
    if (ev.type == HUI_EVT_TOUCH_UP) {
        st->dragging_l3_fader = false;
        st->l3_drag_row = -1;
        return;
    }
    if (ev.type != HUI_EVT_TOUCH_DOWN) return;

    if (hui_rect_contains(hui_layout_l3_breadcrumb_btn(), ev.x, ev.y)) {
        hui_close_modal(st);
        return;
    }
    if (pages > 1 && hui_rect_contains(hui_layout_picker_more_btn(), ev.x, ev.y)) {
        st->l3_page = (page + 1) % pages;
        st->l3_focus = st->l3_page * HUI_L3_PAGE_SIZE;
        st->dirty = true;
        return;
    }
    if (hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
        st->l3_return_modal = HUI_MODAL_NONE;
        hui_close_modal(st);
        return;
    }

    for (int k = 0; k < vis_count; ++k) {
        int i = start_idx + k;
        hui_rect_t row = hui_layout_l3_card(k, vis_count);
        if (!hui_rect_contains(row, ev.x, ev.y)) continue;

        st->l3_focus = i;
        st->dirty = true;
        hui_rect_t ctrl = hui_layout_l3_ctrl_col(k, vis_count);

        if (items[i].kind == HUI_L3_ITEM_EXIT_STOCK) {
            trigger_exit_to_stock(st);
            return;
        }
        if (items[i].kind == HUI_L3_ITEM_READONLY) {
            return;
        }
        if (items[i].kind == HUI_L3_ITEM_POOL_BIT) {
            hui_rect_t seg = {ctrl.x + ctrl.w - 196, ctrl.y, 196, ctrl.h};
            if (ev.x >= seg.x && ev.x < seg.x + seg.w) {
                bool want_on = (ev.x >= seg.x + 98);
                bool cur_on  = ((st->cam.auto_pool_mask & (1u << items[i].pool_bit)) != 0);
                if (want_on != cur_on) hui_toggle_auto_pool_bit(st, items[i].pool_bit);
            } else {
                hui_toggle_auto_pool_bit(st, items[i].pool_bit);
            }
            return;
        }

        hui_setting_id_t sid = items[i].setting_id;
        int opt_cnt = hui_setting_count(sid);

        if (hui_setting_is_toggle(sid)) {
            hui_rect_t seg = {ctrl.x + ctrl.w - 196, ctrl.y, 196, ctrl.h};
            if (ev.x >= seg.x && ev.x < seg.x + seg.w) {
                hui_setting_set(st, sid, (ev.x >= seg.x + 98) ? 1 : 0);
            } else {
                hui_setting_cycle(st, sid);
            }
            return;
        }

        if (hui_setting_is_l3_fader(sid) || opt_cnt > 4) {
            hui_rect_t fader_r = {ctrl.x, ctrl.y, ctrl.w - 82, ctrl.h};
            if (ev.x >= ctrl.x - 10 && ev.x <= ctrl.x + ctrl.w + 10) {
                st->dragging_l3_fader = true;
                st->l3_drag_row = i;
                apply_fader_touch(st, sid, fader_r, ev.x);
            } else {
                activate_l3_item_step(st, &items[i], 0);
            }
            return;
        }

        if (ev.x >= ctrl.x && ev.x < ctrl.x + ctrl.w && opt_cnt >= 2) {
            int seg_idx = ((ev.x - ctrl.x) * opt_cnt) / ctrl.w;
            seg_idx = hui_clampi(seg_idx, 0, opt_cnt - 1);
            hui_setting_set(st, sid, seg_idx);
            if (sid == HUI_SET_THEME) {
                char ts[32], msg[64];
                hui_setting_format_index(HUI_SET_THEME, st->cam.theme_idx, ts, (int)sizeof(ts));
                hui_str_copy(msg, (int)sizeof(msg), "Theme: ");
                hui_str_cat(msg, (int)sizeof(msg), ts);
                hui_show_toast(st, msg);
            }
            return;
        }

        activate_l3_item_step(st, &items[i], 0);
        return;
    }
}

/* ---- Hasselblad 2x2 Category Hub Touch Handling ---- */

static void handle_touch_hub(hui_state_t *st, hui_event_t ev) {
    if (ev.type != HUI_EVT_TOUCH_DOWN) return;

    if (hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y) ||
        hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
        hui_close_modal(st);
        return;
    }

    static const hui_tab_t k_hub_tabs[4] = {
        HUI_TAB_CAPTURE, HUI_TAB_FOCUS, HUI_TAB_VIDEO, HUI_TAB_SYSTEM
    };
    for (int i = 0; i < 4; ++i) {
        if (hui_rect_contains(hui_layout_hub_card(i), ev.x, ev.y)) {
            st->hub_focus = i;
            hui_switch_tab(st, k_hub_tabs[i]);
            return;
        }
    }
}

/* ---- Quick Profiles (MR1-MR4) Touch Handling ---- */

static void handle_touch_profiles(hui_state_t *st, hui_event_t ev) {
    if (ev.type != HUI_EVT_TOUCH_DOWN) return;

    if (hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y) ||
        hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
        hui_close_modal(st);
        return;
    }

    for (int i = 0; i < 5; ++i) {
        if (hui_rect_contains(hui_layout_profile_mode_btn(i), ev.x, ev.y)) {
            st->cam.shoot_mode = (hui_shoot_mode_t)i;
            st->cam.active_profile = -1;
            st->dirty = true;
            char msg[48];
            hui_str_copy(msg, (int)sizeof(msg), "Shooting Mode: ");
            hui_str_cat(msg, (int)sizeof(msg), hui_shoot_mode_str((hui_shoot_mode_t)i));
            hui_show_toast(st, msg);
            return;
        }
    }

    for (int i = 0; i < HUI_PROFILE_COUNT; ++i) {
        if (hui_rect_contains(hui_layout_profile_card(i), ev.x, ev.y)) {
            st->profile_focus = i;
            hui_apply_profile(st, i);
            return;
        }
    }
}

/* ---- FIND Plain-English Quick-Jump Touch Handling ---- */

static void activate_find_item(hui_state_t *st, const hui_find_item_t *it) {
    if (!it) return;
    if (it->is_exit_stock) {
        trigger_exit_to_stock(st);
        return;
    }
    st->active_tab = it->target_tab;
    st->direct_from_l0 = false;
    if (it->target_l3 != HUI_L3_NONE) {
        st->picker_setting = it->target_setting;
        st->modal = hui_setting_is_scale(it->target_setting) ? HUI_MODAL_PICKER_SCALE : HUI_MODAL_PICKER_OPTIONS;
        hui_open_l3_sheet(st, it->target_l3, true);
    } else {
        hui_open_setting_modal(st, it->target_setting);
    }
}

static void handle_touch_find(hui_state_t *st, hui_event_t ev) {
    if (ev.type != HUI_EVT_TOUCH_DOWN) return;

    if (hui_rect_contains(hui_layout_picker_back_btn(), ev.x, ev.y) ||
        hui_rect_contains(hui_layout_picker_done_btn(), ev.x, ev.y)) {
        hui_close_modal(st);
        return;
    }

    for (int i = 0; i < HUI_FIND_CAT_COUNT; ++i) {
        if (hui_rect_contains(hui_layout_find_cat_tab(i), ev.x, ev.y)) {
            st->find_cat = (hui_find_cat_t)i;
            st->find_focus = 0;
            st->dirty = true;
            return;
        }
    }

    hui_find_item_t items[HUI_MAX_FIND_ITEMS];
    int cnt = hui_find_get_items(st->find_cat, items, HUI_MAX_FIND_ITEMS);
    for (int i = 0; i < cnt; ++i) {
        if (hui_rect_contains(hui_layout_find_card(i), ev.x, ev.y)) {
            st->find_focus = i;
            activate_find_item(st, &items[i]);
            return;
        }
    }
}

/* ---- L1 Root Dashboard Touch Handling (Single 76px Bottom Bar + Press/Cancel/Swipe!) ---- */

static void handle_touch_root(hui_state_t *st, hui_event_t ev) {
    if (ev.type == HUI_EVT_TOUCH_DOWN) {
        /* 4-button 76px bottom thumb bar */
        if (ev.y >= HUI_DOCK_Y) {
            if (hui_rect_contains(hui_layout_dock_tab(0), ev.x, ev.y)) {
                if (st->active_tab == HUI_TAB_CONTROL) hui_open_profiles(st);
                else hui_switch_tab(st, HUI_TAB_CONTROL);
                return;
            }
            if (hui_rect_contains(hui_layout_dock_tab(1), ev.x, ev.y)) {
                hui_open_hub(st);
                return;
            }
            if (hui_rect_contains(hui_layout_dock_tab(2), ev.x, ev.y)) {
                hui_open_find(st, st->find_cat);
                return;
            }
            if (hui_rect_contains(hui_layout_dock_tab(3), ev.x, ev.y)) {
                hui_state_set_overlay(st, false);
                return;
            }
            return;
        }

        if (st->active_tab == HUI_TAB_SYSTEM &&
            hui_rect_contains(hui_layout_system_exit_btn(), ev.x, ev.y)) {
            st->focused_tile = 6;
            trigger_exit_to_stock(st);
            return;
        }

        st->drag_start_x = ev.x;
        st->drag_start_y = ev.y;
        st->drag_moved   = false;
        st->pressed_tile = -1;
        for (int i = 0; i < 6; ++i) {
            if (hui_rect_contains(hui_layout_tile(st->active_tab, i), ev.x, ev.y)) {
                st->focused_tile = i;
                st->pressed_tile = i;
                st->dirty = true;
                return;
            }
        }
    } else if (ev.type == HUI_EVT_TOUCH_MOVE) {
        if (st->pressed_tile >= 0) {
            int dx = ev.x - st->drag_start_x;
            int dy = ev.y - st->drag_start_y;
            int adx = dx < 0 ? -dx : dx;
            int ady = dy < 0 ? -dy : dy;
            if (adx >= 18 || ady >= 18) st->drag_moved = true;
            if (!hui_rect_contains(hui_layout_tile(st->active_tab, st->pressed_tile), ev.x, ev.y)) {
                st->pressed_tile = -1;
                st->dirty = true;
            }
        }
    } else if (ev.type == HUI_EVT_TOUCH_UP) {
        int dx = ev.x - st->drag_start_x;
        int dy = ev.y - st->drag_start_y;
        int adx = dx < 0 ? -dx : dx;
        int ady = dy < 0 ? -dy : dy;

        if (st->drag_moved && adx >= 72 && adx > ady * 2) {
            st->pressed_tile = -1;
            st->drag_moved = false;
            int next_tab = (dx < 0)
                ? (((int)st->active_tab + 1) % HUI_TAB_COUNT)
                : (((int)st->active_tab + HUI_TAB_COUNT - 1) % HUI_TAB_COUNT);
            hui_switch_tab(st, (hui_tab_t)next_tab);
            return;
        }

        if (st->pressed_tile >= 0) {
            int tile = st->pressed_tile;
            st->pressed_tile = -1;
            st->drag_moved = false;
            if (hui_rect_contains(hui_layout_tile(st->active_tab, tile), ev.x, ev.y)) {
                hui_open_setting_modal(st, hui_tab_tile_setting_ex(st, st->active_tab, tile));
            } else {
                st->dirty = true;
            }
        }
        st->drag_moved = false;
    }
}

/* ---- Physical Button & Dial Handling Inside Modals ---- */

static void handle_physical_modal(hui_state_t *st, hui_event_t ev) {
    if (st->modal == HUI_MODAL_HUB) {
        static const hui_tab_t k_hub_tabs[4] = {
            HUI_TAB_CAPTURE, HUI_TAB_FOCUS, HUI_TAB_VIDEO, HUI_TAB_SYSTEM
        };
        switch (ev.type) {
        case HUI_EVT_BTN_LEFT:
        case HUI_EVT_DIAL_FRONT_CCW:
            st->hub_focus = (st->hub_focus + 3) % 4;
            st->dirty = true;
            break;
        case HUI_EVT_BTN_RIGHT:
        case HUI_EVT_DIAL_FRONT_CW:
            st->hub_focus = (st->hub_focus + 1) % 4;
            st->dirty = true;
            break;
        case HUI_EVT_BTN_UP:
            if (st->hub_focus >= 2) { st->hub_focus -= 2; st->dirty = true; }
            break;
        case HUI_EVT_BTN_DOWN:
            if (st->hub_focus < 2) { st->hub_focus += 2; st->dirty = true; }
            break;
        case HUI_EVT_BTN_CENTER:
            hui_switch_tab(st, k_hub_tabs[hui_clampi(st->hub_focus, 0, 3)]);
            break;
        case HUI_EVT_BTN_TRASH:
            hui_close_modal(st);
            break;
        default:
            break;
        }
        return;
    }

    if (st->modal == HUI_MODAL_STORAGE_RO) {
        if (ev.type == HUI_EVT_DIAL_FRONT_CW || ev.type == HUI_EVT_DIAL_FRONT_CCW) {
            hui_setting_cycle(st, HUI_SET_DUAL_SLOT_MODE);
        } else if (ev.type == HUI_EVT_BTN_CENTER || ev.type == HUI_EVT_BTN_TRASH ||
                   ev.type == HUI_EVT_BTN_LEFT) {
            hui_close_modal(st);
        }
        return;
    }

    if (st->modal == HUI_MODAL_PICKER_SCALE) {
        hui_setting_id_t setting = st->picker_setting;
        hui_setting_id_t scale_id = (setting == HUI_SET_WHITE_BALANCE) ? HUI_SET_WB_KELVIN : setting;
        int stride = hui_setting_major_stride(scale_id);

        if (setting == HUI_SET_WHITE_BALANCE && st->wb_tint_view) {
            switch (ev.type) {
            case HUI_EVT_BTN_LEFT:
            case HUI_EVT_DIAL_FRONT_CCW: hui_set_wb_shift(st, st->cam.wb_shift_ab - 1, st->cam.wb_shift_gm); break;
            case HUI_EVT_BTN_RIGHT:
            case HUI_EVT_DIAL_FRONT_CW:  hui_set_wb_shift(st, st->cam.wb_shift_ab + 1, st->cam.wb_shift_gm); break;
            case HUI_EVT_BTN_UP:
            case HUI_EVT_DIAL_REAR_CW:   hui_set_wb_shift(st, st->cam.wb_shift_ab, st->cam.wb_shift_gm + 1); break;
            case HUI_EVT_BTN_DOWN:
            case HUI_EVT_DIAL_REAR_CCW:  hui_set_wb_shift(st, st->cam.wb_shift_ab, st->cam.wb_shift_gm - 1); break;
            case HUI_EVT_BTN_TRASH:      st->wb_tint_view = false; st->dirty = true; break;
            case HUI_EVT_BTN_CENTER:     hui_close_modal(st); break;
            default: break;
            }
            return;
        }

        switch (ev.type) {
        case HUI_EVT_BTN_LEFT:
        case HUI_EVT_DIAL_FRONT_CCW: hui_setting_step(st, scale_id, -1); break;
        case HUI_EVT_BTN_RIGHT:
        case HUI_EVT_DIAL_FRONT_CW:  hui_setting_step(st, scale_id, +1); break;
        case HUI_EVT_DIAL_REAR_CCW:
        case HUI_EVT_BTN_DOWN:       hui_setting_step(st, scale_id, -stride); break;
        case HUI_EVT_DIAL_REAR_CW:
        case HUI_EVT_BTN_UP:         hui_setting_step(st, scale_id, +stride); break;
        case HUI_EVT_BTN_TRASH:
        case HUI_EVT_BTN_CENTER:     hui_close_modal(st); break;
        default: break;
        }
        return;
    }

    if (st->modal == HUI_MODAL_PICKER_OPTIONS) {
        int count = hui_setting_count(st->picker_setting);
        if (count <= 0) { hui_close_modal(st); return; }
        int cols = (count <= 4) ? 2 : 3;

        switch (ev.type) {
        case HUI_EVT_BTN_LEFT:
        case HUI_EVT_DIAL_FRONT_CCW:
        case HUI_EVT_DIAL_REAR_CCW:
            st->picker_focus = (st->picker_focus > 0) ? (st->picker_focus - 1) : (count - 1);
            hui_resolve_option_conflict(st, st->picker_setting, st->picker_focus);
            st->dirty = true;
            break;
        case HUI_EVT_BTN_RIGHT:
        case HUI_EVT_DIAL_FRONT_CW:
        case HUI_EVT_DIAL_REAR_CW:
            st->picker_focus = (st->picker_focus + 1) % count;
            hui_resolve_option_conflict(st, st->picker_setting, st->picker_focus);
            st->dirty = true;
            break;
        case HUI_EVT_BTN_UP:
            if (st->picker_focus - cols >= 0) {
                st->picker_focus -= cols;
                hui_resolve_option_conflict(st, st->picker_setting, st->picker_focus);
                st->dirty = true;
            }
            break;
        case HUI_EVT_BTN_DOWN:
            if (st->picker_focus + cols < count) {
                st->picker_focus += cols;
                hui_resolve_option_conflict(st, st->picker_setting, st->picker_focus);
                st->dirty = true;
            }
            break;
        case HUI_EVT_BTN_CENTER:
            hui_resolve_option_conflict(st, st->picker_setting, st->picker_focus);
            hui_close_modal(st);
            break;
        case HUI_EVT_BTN_TRASH:
            hui_close_modal(st);
            break;
        default:
            break;
        }
        return;
    }

    if (st->modal == HUI_MODAL_L3_SHEET) {
        hui_l3_item_t items[HUI_MAX_L3_ROWS];
        int count = hui_l3_sheet_get_items(st, st->l3_sheet, items, HUI_MAX_L3_ROWS);
        if (count <= 0) { hui_close_modal(st); return; }
        int pages = (count + HUI_L3_PAGE_SIZE - 1) / HUI_L3_PAGE_SIZE;
        int fi = hui_clampi(st->l3_focus, 0, count - 1);

        switch (ev.type) {
        case HUI_EVT_BTN_UP:
            st->l3_focus = (fi > 0) ? (fi - 1) : (count - 1);
            st->l3_page  = st->l3_focus / HUI_L3_PAGE_SIZE;
            st->dirty = true;
            break;
        case HUI_EVT_BTN_DOWN:
            st->l3_focus = (fi + 1) % count;
            st->l3_page  = st->l3_focus / HUI_L3_PAGE_SIZE;
            st->dirty = true;
            break;
        case HUI_EVT_DIAL_REAR_CW:
            if (pages > 1) {
                st->l3_page = (st->l3_page + 1) % pages;
                st->l3_focus = st->l3_page * HUI_L3_PAGE_SIZE;
                st->dirty = true;
            }
            break;
        case HUI_EVT_DIAL_REAR_CCW:
            if (pages > 1) {
                st->l3_page = (st->l3_page + pages - 1) % pages;
                st->l3_focus = st->l3_page * HUI_L3_PAGE_SIZE;
                st->dirty = true;
            }
            break;
        case HUI_EVT_BTN_LEFT:
        case HUI_EVT_DIAL_FRONT_CCW:
            activate_l3_item_step(st, &items[fi], -1);
            break;
        case HUI_EVT_BTN_RIGHT:
        case HUI_EVT_DIAL_FRONT_CW:
            activate_l3_item_step(st, &items[fi], +1);
            break;
        case HUI_EVT_BTN_CENTER:
            activate_l3_item_step(st, &items[fi], 0);
            break;
        case HUI_EVT_BTN_TRASH:
            hui_close_modal(st);
            break;
        default:
            break;
        }
        return;
    }

    if (st->modal == HUI_MODAL_PROFILES) {
        switch (ev.type) {
        case HUI_EVT_BTN_LEFT:
        case HUI_EVT_DIAL_FRONT_CCW:
            st->profile_focus = (st->profile_focus + HUI_PROFILE_COUNT - 1) % HUI_PROFILE_COUNT;
            st->dirty = true;
            break;
        case HUI_EVT_BTN_RIGHT:
        case HUI_EVT_DIAL_FRONT_CW:
            st->profile_focus = (st->profile_focus + 1) % HUI_PROFILE_COUNT;
            st->dirty = true;
            break;
        case HUI_EVT_BTN_UP:
            if (st->profile_focus >= 2) { st->profile_focus -= 2; st->dirty = true; }
            break;
        case HUI_EVT_BTN_DOWN:
            if (st->profile_focus + 2 < HUI_PROFILE_COUNT) { st->profile_focus += 2; st->dirty = true; }
            break;
        case HUI_EVT_BTN_CENTER:
            hui_apply_profile(st, st->profile_focus);
            hui_close_modal(st);
            break;
        case HUI_EVT_BTN_TRASH:
            hui_close_modal(st);
            break;
        default:
            break;
        }
        return;
    }

    if (st->modal == HUI_MODAL_FIND) {
        hui_find_item_t items[HUI_MAX_FIND_ITEMS];
        int cnt = hui_find_get_items(st->find_cat, items, HUI_MAX_FIND_ITEMS);
        switch (ev.type) {
        case HUI_EVT_DIAL_REAR_CW:
            st->find_cat = (hui_find_cat_t)(((int)st->find_cat + 1) % HUI_FIND_CAT_COUNT);
            st->find_focus = 0;
            st->dirty = true;
            break;
        case HUI_EVT_DIAL_REAR_CCW:
            st->find_cat = (hui_find_cat_t)(((int)st->find_cat + HUI_FIND_CAT_COUNT - 1) % HUI_FIND_CAT_COUNT);
            st->find_focus = 0;
            st->dirty = true;
            break;
        case HUI_EVT_BTN_LEFT:
            st->find_focus = (st->find_focus > 0) ? (st->find_focus - 1) : (cnt - 1);
            st->dirty = true;
            break;
        case HUI_EVT_BTN_RIGHT:
            st->find_focus = (st->find_focus + 1) % cnt;
            st->dirty = true;
            break;
        case HUI_EVT_BTN_UP:
            if (st->find_focus >= 2) { st->find_focus -= 2; st->dirty = true; }
            break;
        case HUI_EVT_BTN_DOWN:
            if (st->find_focus + 2 < cnt) { st->find_focus += 2; st->dirty = true; }
            break;
        case HUI_EVT_BTN_CENTER:
            activate_find_item(st, &items[hui_clampi(st->find_focus, 0, cnt - 1)]);
            break;
        case HUI_EVT_BTN_TRASH:
            hui_close_modal(st);
            break;
        default:
            break;
        }
    }
}

/* ---- Physical Button & Dial Handling on L1 Dashboard ---- */

static void handle_physical_root(hui_state_t *st, hui_event_t ev) {
    switch (ev.type) {
    case HUI_EVT_BTN_LEFT:
        if (st->focused_tile == 6) st->focused_tile = 3;
        else if ((st->focused_tile % 3) > 0) st->focused_tile -= 1;
        else st->focused_tile += 2;
        st->dirty = true;
        break;
    case HUI_EVT_BTN_RIGHT:
        if (st->focused_tile == 6) st->focused_tile = 5;
        else if ((st->focused_tile % 3) < 2) st->focused_tile += 1;
        else st->focused_tile -= 2;
        st->dirty = true;
        break;
    case HUI_EVT_BTN_UP:
        if (st->focused_tile == 6) st->focused_tile = 4;
        else if (st->focused_tile >= 3) st->focused_tile -= 3;
        else st->focused_tile += 3;
        st->dirty = true;
        break;
    case HUI_EVT_BTN_DOWN:
        if (st->focused_tile < 3) st->focused_tile += 3;
        else if (st->focused_tile < 6 && st->active_tab == HUI_TAB_SYSTEM) st->focused_tile = 6;
        else if (st->focused_tile == 6) st->focused_tile = 1;
        else st->focused_tile -= 3;
        st->dirty = true;
        break;
    case HUI_EVT_BTN_CENTER:
        if (st->focused_tile == 6 && st->active_tab == HUI_TAB_SYSTEM) {
            trigger_exit_to_stock(st);
        } else if (st->focused_tile >= 0 && st->focused_tile < 6) {
            hui_open_setting_modal(st, hui_tab_tile_setting_ex(st, st->active_tab, st->focused_tile));
        }
        break;
    case HUI_EVT_DIAL_FRONT_CW:
        if (st->focused_tile >= 0 && st->focused_tile < 6) {
            hui_setting_id_t id = hui_tab_tile_setting_ex(st, st->active_tab, st->focused_tile);
            if (hui_setting_is_toggle(id)) hui_setting_set(st, id, 1);
            else hui_setting_step(st, id, +1);
        }
        break;
    case HUI_EVT_DIAL_FRONT_CCW:
        if (st->focused_tile >= 0 && st->focused_tile < 6) {
            hui_setting_id_t id = hui_tab_tile_setting_ex(st, st->active_tab, st->focused_tile);
            if (hui_setting_is_toggle(id)) hui_setting_set(st, id, 0);
            else hui_setting_step(st, id, -1);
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

    if (ev.type == HUI_EVT_BTN_MENU) {
        hui_state_set_overlay(st, !st->overlay_open);
        return true;
    }

    bool is_touch = (ev.type == HUI_EVT_TOUCH_DOWN ||
                     ev.type == HUI_EVT_TOUCH_MOVE ||
                     ev.type == HUI_EVT_TOUCH_UP);

    if (!st->overlay_open) {
        if (ev.type == HUI_EVT_BTN_DISP) {
            st->l0_mode = (hui_l0_hud_mode_t)(((int)st->l0_mode + 1) % HUI_L0_MODE_COUNT);
            const char *m_lbl = (st->l0_mode == HUI_L0_FULL)    ? "L0 HUD: FULL" :
                                (st->l0_mode == HUI_L0_MINIMAL) ? "L0 HUD: MINIMAL" :
                                                                  "L0 HUD: CLEAN";
            hui_show_toast(st, m_lbl);
            return true;
        }
        if (ev.type == HUI_EVT_SPEED_SHUTTER)  { hui_trigger_speed_edit(st, HUI_SET_SHUTTER);       return true; }
        if (ev.type == HUI_EVT_SPEED_APERTURE) { hui_trigger_speed_edit(st, HUI_SET_APERTURE);      return true; }
        if (ev.type == HUI_EVT_SPEED_EV)       { hui_trigger_speed_edit(st, HUI_SET_EV_COMP);       return true; }
        if (ev.type == HUI_EVT_SPEED_WB)       { hui_trigger_speed_edit(st, HUI_SET_WHITE_BALANCE); return true; }

        if (ev.type == HUI_EVT_DIAL_FRONT_CW || ev.type == HUI_EVT_DIAL_FRONT_CCW) {
            hui_setting_id_t sid = st->speed_edit_active ? st->speed_edit_setting : HUI_SET_SHUTTER;
            hui_trigger_speed_edit(st, sid);
            hui_setting_step(st, sid, (ev.type == HUI_EVT_DIAL_FRONT_CW) ? +1 : -1);
            return true;
        }
        if (ev.type == HUI_EVT_DIAL_REAR_CW || ev.type == HUI_EVT_DIAL_REAR_CCW) {
            hui_setting_id_t sid = st->speed_edit_active ? st->speed_edit_setting : HUI_SET_APERTURE;
            hui_trigger_speed_edit(st, sid);
            hui_setting_step(st, sid, (ev.type == HUI_EVT_DIAL_REAR_CW) ? +1 : -1);
            return true;
        }
        if (st->speed_edit_active) {
            if (ev.type == HUI_EVT_BTN_LEFT || ev.type == HUI_EVT_BTN_RIGHT) {
                hui_setting_step(st, st->speed_edit_setting, (ev.type == HUI_EVT_BTN_RIGHT) ? +1 : -1);
                st->speed_edit_ticks = 110;
                return true;
            }
            if (ev.type == HUI_EVT_BTN_TRASH || ev.type == HUI_EVT_BTN_CENTER) {
                hui_dismiss_speed_edit(st);
                return true;
            }
        }
        if (is_touch) return handle_touch_l0(st, ev);
        return false;
    }

    if (ev.type == HUI_EVT_BTN_FN) {
        if (st->modal != HUI_MODAL_NONE) hui_close_modal(st);
        else hui_switch_tab(st, (hui_tab_t)(((int)st->active_tab + 1) % HUI_TAB_COUNT));
        return true;
    }
    if (ev.type == HUI_EVT_BTN_C1) { hui_switch_tab(st, HUI_TAB_FOCUS);   return true; }
    if (ev.type == HUI_EVT_BTN_C2) { hui_switch_tab(st, HUI_TAB_CAPTURE); return true; }
    if (ev.type == HUI_EVT_BTN_C3) { hui_switch_tab(st, HUI_TAB_VIDEO);   return true; }
    if (ev.type == HUI_EVT_BTN_C4) { hui_switch_tab(st, HUI_TAB_SYSTEM);  return true; }

    if (st->modal == HUI_MODAL_PICKER_SCALE) {
        if (is_touch) handle_touch_scale_picker(st, ev);
        else          handle_physical_modal(st, ev);
    } else if (st->modal == HUI_MODAL_PICKER_OPTIONS) {
        if (is_touch) handle_touch_option_picker(st, ev);
        else          handle_physical_modal(st, ev);
    } else if (st->modal == HUI_MODAL_STORAGE_RO) {
        if (is_touch) handle_touch_storage_modal(st, ev);
        else          handle_physical_modal(st, ev);
    } else if (st->modal == HUI_MODAL_L3_SHEET) {
        if (is_touch) handle_touch_l3_sheet(st, ev);
        else          handle_physical_modal(st, ev);
    } else if (st->modal == HUI_MODAL_PROFILES) {
        if (is_touch) handle_touch_profiles(st, ev);
        else          handle_physical_modal(st, ev);
    } else if (st->modal == HUI_MODAL_FIND) {
        if (is_touch) handle_touch_find(st, ev);
        else          handle_physical_modal(st, ev);
    } else if (st->modal == HUI_MODAL_HUB) {
        if (is_touch) handle_touch_hub(st, ev);
        else          handle_physical_modal(st, ev);
    } else {
        if (is_touch) handle_touch_root(st, ev);
        else          handle_physical_root(st, ev);
    }

    return true;
}
