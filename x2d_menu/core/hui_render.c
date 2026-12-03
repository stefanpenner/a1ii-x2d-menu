#include "hui_render.h"
#include "hui_icons.h"

/* ---- Shared Layout Geometry ---- */

hui_rect_t hui_layout_mode_mr_btn(const hui_state_t *st) {
    bool is_movie = (st && st->cam.shoot_mode == HUI_MODE_MOVIE);
    bool has_mr   = (st && st->cam.active_profile >= 0 && st->cam.active_profile < HUI_PROFILE_COUNT);
    int w = is_movie ? (has_mr ? 108 : 68) : (has_mr ? 82 : 40);
    hui_rect_t r = {20, 13, w, 28};
    return r;
}

static int compute_risk_start_x(const hui_state_t *st) {
    hui_rect_t m = hui_layout_mode_mr_btn(st);
    char af_s[16], sub_s[20], sum[48];
    hui_setting_format_index(HUI_SET_AF_MODE, st ? st->cam.af_mode_idx : 1, af_s, (int)sizeof(af_s));
    int sub_idx = st ? st->cam.subject_rec_idx : 0;
    hui_setting_format_index(HUI_SET_SUBJECT_REC, sub_idx, sub_s, (int)sizeof(sub_s));
    hui_str_copy(sum, (int)sizeof(sum), af_s);
    if (sub_idx == 0) {
        hui_str_cat(sum, (int)sizeof(sum), " · Auto+");
    } else if (sub_idx != 8) {
        hui_str_cat(sum, (int)sizeof(sum), " · ");
        hui_str_cat(sum, (int)sizeof(sum), sub_s);
    }
    int sw = hui_text_width(HUI_FONT_LABEL, sum, 0);
    return m.x + m.w + 12 + sw + 14;
}

hui_rect_t hui_layout_risk_pill(const hui_state_t *st, int idx) {
    hui_risk_pill_t pills[4];
    int cnt = hui_get_active_risk_pills(st, pills, 4);
    if (idx < 0 || idx >= cnt) {
        hui_rect_t empty = {0, 0, 0, 0};
        return empty;
    }
    int x = compute_risk_start_x(st);
    for (int i = 0; i <= idx; ++i) {
        int pw = hui_text_width(HUI_FONT_LABEL, pills[i].label, 0) + 18;
        if (pw < 56) pw = 56;
        if (x + pw > 586) {
            hui_rect_t empty = {0, 0, 0, 0};
            return empty;
        }
        if (i == idx) {
            hui_rect_t r = {x, 15, pw, 24};
            return r;
        }
        x += pw + 6;
    }
    hui_rect_t empty = {0, 0, 0, 0};
    return empty;
}

hui_rect_t hui_layout_find_btn(void) {
    hui_rect_t r = {594, 13, 74, 28};
    return r;
}

hui_rect_t hui_layout_ibis_btn(void) {
    hui_rect_t r = {676, 13, 68, 28};
    return r;
}

hui_rect_t hui_layout_cards_btn(void) {
    hui_rect_t r = {750, 11, 120, 32};
    return r;
}

hui_rect_t hui_layout_close_btn(void) {
    hui_rect_t r = {966, 11, 38, 32};
    return r;
}

hui_rect_t hui_layout_l0_ribbon_pill(int idx) {
    if (idx == 6) {
        hui_rect_t menu = {894, HUI_DOCK_Y + 9, 114, 48};
        return menu;
    }
    int start_x = 16;
    int pill_w = 136;
    int gap = 10;
    hui_rect_t r = {start_x + idx * (pill_w + gap), HUI_DOCK_Y + 9, pill_w, 48};
    return r;
}

hui_rect_t hui_layout_dock_tab(int tab_idx) {
    int total_w = 1000;
    int start_x = 12;
    int tab_w = total_w / HUI_TAB_COUNT; /* 200 */
    hui_rect_t r = {start_x + tab_idx * tab_w, HUI_DOCK_Y, tab_w, HUI_DOCK_H};
    return r;
}

hui_rect_t hui_layout_tile(hui_tab_t tab, int tile_idx) {
    int col = tile_idx % 3;
    int row = tile_idx / 3;
    int pad_x = 24;
    int gap_x = 17;
    int tile_w = 314; /* 3*314 + 2*17 = 976 */

    if (tab == HUI_TAB_SYSTEM) {
        int top_y = 68;
        int gap_y = 12;
        int tile_h = 206;
        hui_rect_t r = {
            pad_x + col * (tile_w + gap_x),
            top_y + row * (tile_h + gap_y),
            tile_w,
            tile_h
        };
        return r;
    } else {
        int top_y = 68;
        int gap_y = 14;
        int tile_h = 244; /* 2*244 + 14 = 502 -> ends at 570 */
        hui_rect_t r = {
            pad_x + col * (tile_w + gap_x),
            top_y + row * (tile_h + gap_y),
            tile_w,
            tile_h
        };
        return r;
    }
}

hui_rect_t hui_layout_system_exit_btn(void) {
    hui_rect_t r = {688, 513, 300, 40};
    return r;
}

hui_rect_t hui_layout_picker_back_btn(void) {
    hui_rect_t r = {24, 67, 124, 42};
    return r;
}

hui_rect_t hui_layout_picker_more_btn(void) {
    hui_rect_t r = {738, 67, 122, 42};
    return r;
}

hui_rect_t hui_layout_picker_done_btn(void) {
    hui_rect_t r = {872, 67, 128, 42};
    return r;
}

hui_rect_t hui_layout_picker_scale_track(void) {
    hui_rect_t r = {44, 224, 936, 160};
    return r;
}

hui_rect_t hui_layout_picker_minus_btn(void) {
    hui_rect_t r = {44, 406, 84, 58};
    return r;
}

hui_rect_t hui_layout_picker_plus_btn(void) {
    hui_rect_t r = {896, 406, 84, 58};
    return r;
}

hui_rect_t hui_layout_picker_preset_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 144;
    int area_w = 736;
    int gap = 12;
    int btn_w = (area_w - gap * (count - 1)) / count;
    int total_w = btn_w * count + gap * (count - 1);
    int start_x = area_x + (area_w - total_w) / 2;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 406, btn_w, 58};
    return r;
}

hui_rect_t hui_layout_picker_inline_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 44;
    int area_w = 936;
    int gap = 16;
    int btn_w = (area_w - gap * (count - 1)) / count;
    hui_rect_t r = {area_x + idx * (btn_w + gap), 500, btn_w, 84};
    return r;
}

/* White Balance Unified Layout (Left Kelvin + Right 2D A-B/G-M Tint Pad) */
hui_rect_t hui_layout_wb_scale_track(void) {
    hui_rect_t r = {32, 214, 644, 154};
    return r;
}

hui_rect_t hui_layout_wb_minus_btn(void) {
    hui_rect_t r = {32, 384, 62, 56};
    return r;
}

hui_rect_t hui_layout_wb_plus_btn(void) {
    hui_rect_t r = {614, 384, 62, 56};
    return r;
}

hui_rect_t hui_layout_wb_preset_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 104;
    int area_w = 500;
    int gap = 8;
    int btn_w = (area_w - gap * (count - 1)) / count;
    int total_w = btn_w * count + gap * (count - 1);
    int start_x = area_x + (area_w - total_w) / 2;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 384, btn_w, 56};
    return r;
}

hui_rect_t hui_layout_wb_tint_pad(void) {
    hui_rect_t r = {736, 178, 214, 214};
    return r;
}

hui_rect_t hui_layout_wb_tint_reset_btn(void) {
    hui_rect_t r = {916, 404, 62, 28};
    return r;
}

hui_rect_t hui_layout_picker_wb_mode_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 32;
    int area_w = 960;
    int gap = 10;
    int btn_w = (area_w - gap * (count - 1)) / count;
    int total_w = btn_w * count + gap * (count - 1);
    int start_x = area_x + (area_w - total_w) / 2;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 472, btn_w, 52};
    return r;
}

hui_rect_t hui_layout_wb_awb_prio_btn(int idx) {
    int start_x = 240;
    int btn_w = 240;
    int gap = 12;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 544, btn_w, 46};
    return r;
}

hui_rect_t hui_layout_picker_option_card(int idx, int count, bool has_inline) {
    int cols = (count <= 4) ? 2 : 3;
    int rows = (count + cols - 1) / cols;
    int area_x = 44;
    int area_y = 140;
    int area_w = 936;
    int area_h = has_inline ? 340 : 472;
    int gap_x = 16;
    int gap_y = 14;

    int card_w = (area_w - gap_x * (cols - 1)) / cols;
    int max_card_h = (area_h - gap_y * (rows - 1)) / rows;
    int card_h = max_card_h;
    if (card_h > 158) card_h = 158;
    if (card_h < 84)  card_h = 84;

    int total_h = rows * card_h + (rows - 1) * gap_y;
    int start_y = area_y + (area_h - total_h) / 2;
    if (start_y < area_y) start_y = area_y;

    int col = idx % cols;
    int row = idx / cols;
    hui_rect_t r = {
        area_x + col * (card_w + gap_x),
        start_y + row * (card_h + gap_y),
        card_w,
        card_h
    };
    return r;
}

hui_rect_t hui_layout_storage_routing_btn(void) {
    hui_rect_t r = {44, 444, 936, 56};
    return r;
}

hui_rect_t hui_layout_l3_breadcrumb_btn(void) {
    hui_rect_t r = {24, 67, 236, 42};
    return r;
}

hui_rect_t hui_layout_l3_card(int idx, int count) {
    int cols = 2;
    int rows = (count + 1) / 2;
    if (rows < 1) rows = 1;
    int area_x = 44;
    int area_y = 142;
    int area_w = 936;
    int area_h = 472;
    int gap_x = 18;
    int gap_y = 14;

    int card_w = (area_w - gap_x) / cols;
    int card_h = (area_h - gap_y * (rows - 1)) / rows;
    if (card_h > 142) card_h = 142;
    if (card_h < 88)  card_h = 88;

    int total_h = rows * card_h + (rows - 1) * gap_y;
    int start_y = area_y + (area_h - total_h) / 2;
    if (start_y < area_y) start_y = area_y;

    int col = idx % 2;
    int row = idx / 2;
    hui_rect_t r = {
        area_x + col * (card_w + gap_x),
        start_y + row * (card_h + gap_y),
        card_w,
        card_h
    };
    return r;
}

hui_rect_t hui_layout_profile_mode_btn(int idx) {
    int area_x = 44;
    int area_w = 936;
    int gap = 12;
    int btn_w = (area_w - gap * 4) / 5;
    hui_rect_t r = {area_x + idx * (btn_w + gap), 140, btn_w, 50};
    return r;
}

hui_rect_t hui_layout_profile_card(int idx) {
    int col = idx % 2;
    int row = idx / 2;
    int area_x = 44;
    int start_y = 206;
    int card_w = 459;
    int card_h = 170;
    int gap_x = 18;
    int gap_y = 16;
    hui_rect_t r = {
        area_x + col * (card_w + gap_x),
        start_y + row * (card_h + gap_y),
        card_w,
        card_h
    };
    return r;
}

hui_rect_t hui_layout_find_cat_tab(int idx) {
    int area_x = 32;
    int area_w = 960;
    int gap = 10;
    int btn_w = (area_w - gap * (HUI_FIND_CAT_COUNT - 1)) / HUI_FIND_CAT_COUNT;
    hui_rect_t r = {area_x + idx * (btn_w + gap), 138, btn_w, 46};
    return r;
}

hui_rect_t hui_layout_find_card(int idx) {
    int col = idx % 2;
    int row = idx / 2;
    int area_x = 32;
    int start_y = 204;
    int card_w = 472;
    int card_h = 124;
    int gap_x = 16;
    int gap_y = 16;
    hui_rect_t r = {
        area_x + col * (card_w + gap_x),
        start_y + row * (card_h + gap_y),
        card_w,
        card_h
    };
    return r;
}

int hui_layout_scale_step_px(hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_TRACKING_SENS:
    case HUI_SET_BRIGHTNESS:
        return 120;
    case HUI_SET_EV_COMP:
        return 30;
    case HUI_SET_WB_KELVIN:
    case HUI_SET_WHITE_BALANCE:
        return 22;
    case HUI_SET_AUDIO_GAIN:
        return 28;
    default:
        return 32;
    }
}

/* ---- Icon Mapping ---- */

static hui_icon_id_t tile_icon_for_setting(hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_SHUTTER:         return HUI_ICON_SHUTTER;
    case HUI_SET_APERTURE:        return HUI_ICON_APERTURE;
    case HUI_SET_ISO:             return HUI_ICON_ISO;
    case HUI_SET_EV_COMP:         return HUI_ICON_EV;
    case HUI_SET_WHITE_BALANCE:   return HUI_ICON_WB;
    case HUI_SET_AUDIO_GAIN:      return HUI_ICON_AUDIO;
    case HUI_SET_PROFILES_MR:     return HUI_ICON_PROFILES;
    case HUI_SET_AF_MODE:
    case HUI_SET_SUBJECT_REC:
    case HUI_SET_FOCUS_AREA:
    case HUI_SET_TRACKING_SENS:
    case HUI_SET_PEAKING_LEVEL:
    case HUI_SET_PEAKING_COLOR:
    case HUI_SET_TOUCH_OP:        return HUI_ICON_FOCUS;
    case HUI_SET_VIDEO_RES:
    case HUI_SET_VIDEO_FPS:
    case HUI_SET_VIDEO_CODEC:
    case HUI_SET_PICTURE_PROFILE:
    case HUI_SET_DESQUEEZE:       return HUI_ICON_VIDEO;
    case HUI_SET_STEADYSHOT:      return HUI_ICON_IBIS;
    case HUI_SET_STORAGE_INFO:
    case HUI_SET_CAMERA_SAFETY:   return HUI_ICON_LOCK;
    case HUI_SET_BRIGHTNESS:
    case HUI_SET_FINDER_MONITOR:
    case HUI_SET_GRID_LINES:
    case HUI_SET_CONTROLS_DIALS:
    case HUI_SET_CONNECTIVITY:    return HUI_ICON_SYSTEM;
    default:                      return HUI_ICON_CAPTURE;
    }
}

/* ---- Persistent Interactive Top Bar (used by L0 & L1/L2/L3) ---- */

static void render_top_bar_common(hui_surface_t *s, const hui_state_t *st,
                                  const hui_theme_colors_t *pal, bool is_l0) {
    hui_rect_t bar = {0, 0, HUI_WIDTH, HUI_TOPBAR_H};
    if (is_l0) {
        hui_fill_rect(s, bar, 0xB8090B0Eu);
        hui_hline(s, 0, HUI_TOPBAR_H - 1, HUI_WIDTH, 0x33FFFFFFu);
    } else {
        hui_fill_rect(s, bar, pal->bg_chrome);
        hui_hline(s, 0, HUI_TOPBAR_H - 1, HUI_WIDTH, pal->border_subtle);
    }

    /* Left: Mode / MR button */
    hui_rect_t mode_pill = hui_layout_mode_mr_btn(st);
    char mode_lbl[24];
    hui_str_copy(mode_lbl, (int)sizeof(mode_lbl), hui_shoot_mode_str(st->cam.shoot_mode));
    if (st->cam.active_profile >= 0 && st->cam.active_profile < HUI_PROFILE_COUNT) {
        hui_str_cat(mode_lbl, (int)sizeof(mode_lbl), " · ");
        hui_str_cat(mode_lbl, (int)sizeof(mode_lbl), hui_profile_info(st->cam.active_profile)->code);
    }
    bool mr_lit = (st->modal == HUI_MODAL_PROFILES) || (st->cam.shoot_mode == HUI_MODE_MOVIE);
    hui_draw_panel(s, mode_pill, 6,
                   mr_lit ? pal->accent_dim : pal->surface_press,
                   mr_lit ? pal->accent : pal->border_bright, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, mode_pill, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, mode_lbl, 0);

    /* AF Summary */
    char af_s[16], sub_s[20], sum[48];
    hui_setting_format_index(HUI_SET_AF_MODE, st->cam.af_mode_idx, af_s, (int)sizeof(af_s));
    hui_setting_format_index(HUI_SET_SUBJECT_REC, st->cam.subject_rec_idx, sub_s, (int)sizeof(sub_s));
    hui_str_copy(sum, (int)sizeof(sum), af_s);
    if (st->cam.subject_rec_idx == 0) {
        hui_str_cat(sum, (int)sizeof(sum), " · Auto+");
    } else if (st->cam.subject_rec_idx != 8) {
        hui_str_cat(sum, (int)sizeof(sum), " · ");
        hui_str_cat(sum, (int)sizeof(sum), sub_s);
    }
    int sum_x = mode_pill.x + mode_pill.w + 12;
    int sum_w = hui_text_width(HUI_FONT_LABEL, sum, 0);
    hui_rect_t sum_r = {sum_x, 13, sum_w + 6, 28};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, sum_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, sum, 0);

    /* Active-Risk Status Pills (ONLY shown when active, 1-tap jump!) */
    hui_risk_pill_t pills[4];
    int pcnt = hui_get_active_risk_pills(st, pills, 4);
    for (int i = 0; i < pcnt; ++i) {
        hui_rect_t pr = hui_layout_risk_pill(st, i);
        if (pr.w <= 0) break;
        uint32_t bg = pal->surface;
        uint32_t bd = pal->border_bright;
        uint32_t fg = pal->text_second;
        if (pills[i].kind == HUI_RISK_PRECAP) {
            bg = pal->amber_bg; bd = pal->amber; fg = pal->amber;
        } else if (pills[i].kind == HUI_RISK_S35) {
            bg = pal->red_bg; bd = pal->red; fg = pal->red;
        } else if (pills[i].kind == HUI_RISK_OPENGATE) {
            bg = pal->teal_bg; bd = pal->teal; fg = pal->teal;
        }
        hui_draw_panel(s, pr, 6, bg, bd, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              fg, pills[i].label, 0);
    }

    /* FIND button */
    hui_rect_t find_r = hui_layout_find_btn();
    bool find_active = (st->modal == HUI_MODAL_FIND);
    hui_draw_panel(s, find_r, 6,
                   find_active ? pal->accent_dim : pal->surface,
                   find_active ? pal->accent : pal->border_bright, 1.0f);
    hui_draw_icon(s, HUI_ICON_SEARCH, find_r.x + 16, find_r.y + 14, 13,
                  find_active ? pal->accent : pal->text_second);
    hui_rect_t find_t = {find_r.x + 26, find_r.y, find_r.w - 30, find_r.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, find_t, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          find_active ? pal->text_primary : pal->text_second, "FIND", 0);

    /* IBIS button */
    bool ibis_on = (st->cam.steadyshot_idx != 0);
    hui_rect_t ibis_r = hui_layout_ibis_btn();
    hui_draw_panel(s, ibis_r, 6,
                   ibis_on ? pal->surface : pal->surface_well,
                   ibis_on ? pal->border_bright : pal->border_subtle, 1.0f);
    hui_draw_icon(s, HUI_ICON_IBIS, ibis_r.x + 14, ibis_r.y + 14, 13,
                  ibis_on ? pal->text_primary : pal->text_tertiary);
    hui_rect_t ibis_t = {ibis_r.x + 24, ibis_r.y, ibis_r.w - 28, ibis_r.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, ibis_t, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          ibis_on ? pal->text_second : pal->text_tertiary,
                          ibis_on ? "IBIS" : "OFF", 0);

    /* Dual card slot badges */
    hui_draw_card_badge_pal(s, 754, 18, 1, st->cam.slot[0].rem_stills, st->cam.slot[0].inserted, pal);
    hui_draw_card_badge_pal(s, 814, 18, 2, st->cam.slot[1].rem_stills, st->cam.slot[1].inserted, pal);

    /* Battery */
    hui_draw_battery_icon_pal(s, 878, 19, st->cam.battery_pct, pal);
    char batt_s[12];
    hui_int_to_str(st->cam.battery_pct, batt_s, (int)sizeof(batt_s));
    hui_str_cat(batt_s, (int)sizeof(batt_s), "%");
    hui_rect_t batt_r = {916, 13, 44, 28};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, batt_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          st->cam.battery_pct <= 25 ? pal->amber : pal->text_primary, batt_s, 0);

    /* Close button (only in overlay; in L0 we leave right corner clean) */
    if (!is_l0) {
        hui_rect_t close_r = hui_layout_close_btn();
        hui_draw_panel(s, close_r, 8, pal->surface, pal->border, 1.0f);
        hui_draw_icon(s, HUI_ICON_CLOSE, close_r.x + close_r.w / 2, close_r.y + close_r.h / 2,
                      13, pal->text_second);
    }
}

/* ---- Feedback Toast Overlay ---- */

static void render_toast(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    if (!st || st->toast_ticks <= 0 || st->toast_text[0] == '\0') return;
    int tw = hui_text_width(HUI_FONT_LABEL, st->toast_text, 0);
    int w = tw + 52;
    if (w < 220) w = 220;
    if (w > 860) w = 860;
    hui_rect_t box = {(HUI_WIDTH - w) / 2, 576, w, 38};
    hui_draw_panel(s, box, 19, pal->toast_bg, pal->accent, 1.4f);
    hui_fill_circle(s, (float)(box.x + 20), (float)(box.y + box.h / 2), 4.5f, pal->accent);
    hui_rect_t tr = {box.x + 32, box.y, box.w - 44, box.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, st->toast_text, 0);
}

/* ---- Live Physical Dial Legend ---- */

static void render_dial_legend(hui_surface_t *s, const hui_state_t *st,
                               const hui_theme_colors_t *pal, int y) {
    char leg[128];
    hui_format_dial_legend(st, leg, (int)sizeof(leg));
    hui_rect_t r = {24, y, HUI_WIDTH - 48, 24};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_tertiary, leg, 1);
}

/* ---- L0 Live View HUD Overlay ---- */

void hui_render_l0_hud(const hui_state_t *st, uint32_t *fb_argb8888) {
    if (!st || !fb_argb8888) return;
    hui_surface_t surf;
    hui_surface_init(&surf, fb_argb8888, HUI_WIDTH, HUI_HEIGHT);
    const hui_theme_colors_t *pal = hui_theme_palette((hui_theme_t)st->cam.theme_idx);

    /* Top interactive micro-bar */
    render_top_bar_common(&surf, st, pal, true);

    /* Bottom interactive exposure ribbon */
    hui_rect_t rib = {0, HUI_DOCK_Y, HUI_WIDTH, HUI_DOCK_H};
    hui_fill_rect(&surf, rib, 0xCC090B0Eu);
    hui_hline(&surf, 0, HUI_DOCK_Y, HUI_WIDTH, 0x33FFFFFFu);

    bool is_movie = (st->cam.shoot_mode == HUI_MODE_MOVIE);
    const char *labels[6] = {
        "SHUTTER", "APERTURE", "ISO",
        is_movie ? "AUDIO" : "EV COMP",
        "WB", "FOCUS"
    };
    hui_setting_id_t ids[6] = {
        HUI_SET_SHUTTER, HUI_SET_APERTURE, HUI_SET_ISO,
        is_movie ? HUI_SET_AUDIO_GAIN : HUI_SET_EV_COMP,
        HUI_SET_WHITE_BALANCE, HUI_SET_AF_MODE
    };

    for (int i = 0; i < 6; ++i) {
        hui_rect_t pr = hui_layout_l0_ribbon_pill(i);
        hui_draw_panel(&surf, pr, 10, 0xD815181Du, pal->border_bright, 1.0f);

        hui_rect_t lr = {pr.x + 10, pr.y + 4, pr.w - 20, 15};
        hui_draw_text_aligned(&surf, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, labels[i], 0);

        char val[32];
        if (i == 5) {
            char af_s[12], sub_s[16];
            hui_setting_format_index(HUI_SET_AF_MODE, st->cam.af_mode_idx, af_s, (int)sizeof(af_s));
            hui_str_copy(val, (int)sizeof(val), af_s);
            if (st->cam.subject_rec_idx == 0) {
                hui_str_cat(val, (int)sizeof(val), " Auto+");
            } else if (st->cam.subject_rec_idx != 8) {
                hui_setting_format_index(HUI_SET_SUBJECT_REC, st->cam.subject_rec_idx, sub_s, (int)sizeof(sub_s));
                hui_str_cat(val, (int)sizeof(val), " ");
                hui_str_cat(val, (int)sizeof(val), sub_s);
            }
        } else {
            hui_setting_format_value(st, ids[i], val, (int)sizeof(val));
        }

        hui_rect_t vr = {pr.x + 10, pr.y + 20, pr.w - 20, 24};
        uint32_t vcol = (i == 3 && !is_movie && st->cam.ev_idx != 15) ? pal->accent : pal->text_primary;
        hui_draw_text_fit(&surf, HUI_FONT_BODY, HUI_FONT_LABEL, vr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          vcol, val, 0);
    }

    /* MENU pill on far right */
    hui_rect_t menu_r = hui_layout_l0_ribbon_pill(6);
    hui_draw_panel(&surf, menu_r, 10, pal->accent_dim, pal->accent, 1.4f);
    hui_draw_icon(&surf, HUI_ICON_CONTROL, menu_r.x + 24, menu_r.y + menu_r.h / 2, 16, pal->accent);
    hui_rect_t mt = {menu_r.x + 38, menu_r.y, menu_r.w - 44, menu_r.h};
    hui_draw_text_aligned(&surf, HUI_FONT_LABEL, mt, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, "MENU", 1);

    render_toast(&surf, st, pal);
}

/* ---- Bottom Navigation Dock ---- */

static void render_bottom_dock(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t dock = {0, HUI_DOCK_Y, HUI_WIDTH, HUI_DOCK_H};
    hui_fill_rect(s, dock, pal->bg_chrome);
    hui_hline(s, 0, HUI_DOCK_Y, HUI_WIDTH, pal->border_subtle);

    static const hui_icon_id_t tab_icons[HUI_TAB_COUNT] = {
        HUI_ICON_CONTROL, HUI_ICON_CAPTURE, HUI_ICON_FOCUS, HUI_ICON_VIDEO, HUI_ICON_SYSTEM
    };

    for (int i = 0; i < HUI_TAB_COUNT; ++i) {
        hui_rect_t tr = hui_layout_dock_tab(i);
        bool active = (st->active_tab == (hui_tab_t)i);

        if (active) {
            hui_rect_t ind = {tr.x + (tr.w - 76) / 2, HUI_DOCK_Y, 76, 3};
            hui_fill_round_rect(s, ind, 1, pal->accent);
        }

        uint32_t icon_col = active ? pal->accent : pal->text_tertiary;
        uint32_t text_col = active ? pal->text_primary : pal->text_second;

        hui_draw_icon(s, tab_icons[i], tr.x + tr.w / 2, tr.y + 23, 18, icon_col);

        hui_rect_t lbl_r = {tr.x, tr.y + 41, tr.w, 18};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, lbl_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              text_col, hui_tab_name((hui_tab_t)i), 2);
    }
}

/* ---- Inline Tile Micro-Visualizations ---- */

static void render_tile_ev_meter(hui_surface_t *s, hui_rect_t tile, int ev_idx, const hui_theme_colors_t *pal) {
    /* Mini -5 .. 0 .. +5 scale bar (31 steps, center = 15) */
    int bx = tile.x + 22;
    int bw = tile.w - 44;
    int by = tile.y + 144;

    hui_hline(s, bx, by + 12, bw, pal->border_bright);

    int steps = 30;
    int center_x = bx + (bw * 15) / steps;
    int cur_x = bx + (bw * hui_clampi(ev_idx, 0, steps)) / steps;

    if (ev_idx != 15) {
        int fx0 = cur_x < center_x ? cur_x : center_x;
        int fx1 = cur_x > center_x ? cur_x : center_x;
        hui_rect_t fill = {fx0, by + 10, fx1 - fx0, 5};
        hui_fill_round_rect(s, fill, 2, pal->accent);
    }

    for (int i = 0; i <= steps; i += 3) {
        int tx = bx + (bw * i) / steps;
        bool is_end = (i == 0 || i == 15 || i == 30);
        int th = is_end ? 12 : 7;
        int ty = by + 12 - th / 2;
        uint32_t col = (i == 15) ? pal->text_primary :
                       is_end ? pal->text_second : pal->text_tertiary;
        hui_rect_t tick = {tx, ty, (i == 15) ? 2 : 1, th};
        hui_fill_rect(s, tick, col);
    }

    hui_fill_circle(s, (float)cur_x + 0.5f, (float)(by + 12), 5.0f, pal->accent);
    hui_fill_circle(s, (float)cur_x + 0.5f, (float)(by + 12), 2.0f, pal->text_primary);

    hui_rect_t l_min = {bx - 2, by + 22, 32, 16};
    hui_rect_t l_mid = {center_x - 16, by + 22, 32, 16};
    hui_rect_t l_max = {bx + bw - 30, by + 22, 32, 16};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, l_min, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE, pal->text_tertiary, "-5", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, l_mid, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_second, "0", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, l_max, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->text_tertiary, "+5", 0);
}

static void render_audio_meter_bars(hui_surface_t *s, int x, int y, int w, int lvl_l, int lvl_r,
                                    const hui_theme_colors_t *pal) {
    const char *ch[2] = {"L", "R"};
    int lvls[2] = { hui_clampi(lvl_l, 0, 100), hui_clampi(lvl_r, 0, 100) };
    int segs = 16;
    int bx = x + 18;
    int bw = w - 18;
    int gap = 3;
    int sw = (bw - gap * (segs - 1)) / segs;

    for (int row = 0; row < 2; ++row) {
        int ry = y + row * 16;
        hui_rect_t lr = {x, ry - 2, 14, 14};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, ch[row], 0);
        int lit_segs = (lvls[row] * segs + 50) / 100;
        for (int i = 0; i < segs; ++i) {
            hui_rect_t seg = {bx + i * (sw + gap), ry, sw, 9};
            uint32_t col = pal->surface_well;
            if (i < lit_segs) {
                if (i >= 14) col = pal->red;
                else if (i >= 11) col = pal->amber;
                else col = pal->green;
            }
            hui_fill_round_rect(s, seg, 2, col);
        }
    }
}

static void render_tile_segmented_bar(hui_surface_t *s, hui_rect_t tile, int idx, int count,
                                      bool single_active, const hui_theme_colors_t *pal) {
    int bx = tile.x + 22;
    int bw = tile.w - 44;
    int by = tile.y + (tile.h > 220 ? 152 : 128);
    int gap = 8;
    int seg_w = (bw - gap * (count - 1)) / count;

    for (int i = 0; i < count; ++i) {
        hui_rect_t seg = {bx + i * (seg_w + gap), by, seg_w, 10};
        bool lit = single_active ? (i == idx) : (i <= idx);
        uint32_t col = lit ? pal->accent : pal->border_bright;
        hui_fill_round_rect(s, seg, 4, col);
    }
}

/* ---- Standard L1 Tile Renderer ---- */

static void render_tile(hui_surface_t *s, const hui_state_t *st, hui_tab_t tab,
                        int tile_idx, const hui_theme_colors_t *pal) {
    hui_rect_t r = hui_layout_tile(tab, tile_idx);
    hui_setting_id_t id = hui_tab_tile_setting_ex(st, tab, tile_idx);

    bool focused = (st->focused_tile == tile_idx);
    bool pressed = (st->pressed_tile == tile_idx);

    uint32_t bg = pressed ? pal->surface_press :
                  focused ? pal->surface_focus : pal->surface;
    uint32_t bd = focused ? pal->accent : pal->border;
    float bw = focused ? 2.0f : 1.0f;

    hui_draw_panel(s, r, 14, bg, bd, bw);

    if (focused) {
        hui_rect_t bar = {r.x + 22, r.y + 10, 32, 3};
        hui_fill_round_rect(s, bar, 1, pal->accent);
    }

    /* Title */
    const char *title = hui_setting_title(id);
    if (tab == HUI_TAB_CONTROL && id == HUI_SET_AF_MODE) {
        title = (st->cam.shoot_mode == HUI_MODE_MOVIE) ? "MONITOR / FOCUS" : "FOCUS QUICK";
    }
    hui_rect_t title_r = {r.x + 22, r.y + 20, r.w - 92, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, title_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          focused ? pal->text_primary : pal->text_second, title, 1);

    /* Top-right icon + subtle drill-in chevron › */
    bool has_depth = (hui_setting_l3_sheet(id) != HUI_L3_NONE) ||
                     (id == HUI_SET_PROFILES_MR || id == HUI_SET_STORAGE_INFO ||
                      id == HUI_SET_ISO || id == HUI_SET_EV_COMP ||
                      id == HUI_SET_WHITE_BALANCE || id == HUI_SET_DRIVE_MODE);
    int icon_x = has_depth ? (r.x + r.w - 46) : (r.x + r.w - 30);
    hui_draw_icon(s, tile_icon_for_setting(id), icon_x, r.y + 30, 17,
                  focused ? pal->accent : pal->text_tertiary);
    if (has_depth) {
        hui_rect_t chev_r = {r.x + r.w - 30, r.y + 18, 16, 24};
        hui_draw_text_aligned(s, HUI_FONT_BODY, chev_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              focused ? pal->accent : pal->text_tertiary, "›", 0);
    }

    /* Hero Value */
    char val_s[40];
    hui_setting_format_value(st, id, val_s, (int)sizeof(val_s));

    bool has_micro = (id == HUI_SET_EV_COMP ||
                      id == HUI_SET_TRACKING_SENS ||
                      id == HUI_SET_BRIGHTNESS ||
                      id == HUI_SET_AUDIO_GAIN);

    int val_y = has_micro ? (r.y + (r.h > 220 ? 60 : 52))
                          : (r.y + (r.h > 220 ? 82 : 68));
    int val_h = has_micro ? 54 : 66;
    hui_rect_t val_r = {r.x + 22, val_y, r.w - 44, val_h};

    hui_draw_text_fit(s, HUI_FONT_VALUE_LG, HUI_FONT_VALUE_MD,
                      val_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                      pal->text_primary, val_s, 0);

    /* Micro-visualizations */
    if (id == HUI_SET_EV_COMP) {
        render_tile_ev_meter(s, r, st->cam.ev_idx, pal);
    } else if (id == HUI_SET_AUDIO_GAIN) {
        render_audio_meter_bars(s, r.x + 22, r.y + 136, r.w - 44,
                                st->cam.audio_level_l, st->cam.audio_level_r, pal);
    } else if (id == HUI_SET_TRACKING_SENS) {
        render_tile_segmented_bar(s, r, st->cam.tracking_sens_idx, 5, false, pal);
    } else if (id == HUI_SET_BRIGHTNESS) {
        render_tile_segmented_bar(s, r, st->cam.brightness_idx, 5, true, pal);
    }

    /* Footer sublabel */
    char sub_s[56];
    hui_setting_format_sublabel(st, id, sub_s, (int)sizeof(sub_s));
    bool scrubbable = (id != HUI_SET_STORAGE_INFO && id != HUI_SET_PROFILES_MR &&
                       id != HUI_SET_CONTROLS_DIALS && id != HUI_SET_CONNECTIVITY &&
                       id != HUI_SET_CAMERA_SAFETY);
    int sub_w = (focused && scrubbable) ? (r.w - 98) : (r.w - 44);
    hui_rect_t sub_r = {r.x + 22, r.y + r.h - 34, sub_w, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, sub_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_tertiary, sub_s, 0);

    if (focused && scrubbable) {
        hui_rect_t cue = {r.x + r.w - 68, r.y + r.h - 34, 48, 20};
        hui_draw_panel(s, cue, 5, pal->accent_dim, pal->accent, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, cue, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->accent, "DIAL", 0);
    }
}

/* ---- System Bottom Return-to-Stock Action Strip ---- */

static void render_system_action_strip(hui_surface_t *s, const hui_state_t *st,
                                       const hui_theme_colors_t *pal) {
    hui_rect_t strip = {24, 504, 976, 58};
    bool focused = (st->focused_tile == 6);
    hui_draw_panel(s, strip, 12,
                   focused ? pal->surface_focus : pal->surface_well,
                   focused ? pal->accent : pal->border,
                   focused ? 2.0f : 1.0f);

    hui_rect_t meta = {44, 515, 250, 36};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, meta, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "SONY α1 II  ·  HUI VER. 4.00", 1);

    hui_rect_t safe_pill = {288, 520, 148, 26};
    hui_draw_panel(s, safe_pill, 6, pal->green_bg, pal->green, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, safe_pill, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->green, "RAM-ONLY · RO SAFE", 0);

    hui_rect_t btn = hui_layout_system_exit_btn();
    hui_draw_panel(s, btn, 9,
                   focused ? pal->accent : pal->surface_press,
                   focused ? pal->accent : pal->border_bright, 1.2f);
    hui_draw_icon(s, HUI_ICON_EXIT, btn.x + 22, btn.y + btn.h / 2, 16, pal->text_primary);
    hui_rect_t lbl = {btn.x + 38, btn.y, btn.w - 46, btn.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lbl, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, "RETURN TO STOCK SONY UI", 1);
}

/* ---- Modal Header (Shared by L2, L3, MR, FIND, Storage) ---- */

static void render_modal_header(hui_surface_t *s, const hui_theme_colors_t *pal,
                                const char *back_label, bool wide_back,
                                const char *title, const char *subtitle,
                                bool show_more) {
    hui_rect_t hdr = {0, HUI_CANVAS_Y, HUI_WIDTH, 68};
    hui_fill_rect(s, hdr, pal->bg_chrome);
    hui_hline(s, 0, HUI_CANVAS_Y + 68, HUI_WIDTH, pal->border_subtle);

    hui_rect_t back = wide_back ? hui_layout_l3_breadcrumb_btn() : hui_layout_picker_back_btn();
    hui_draw_panel(s, back, 10, pal->surface, pal->border_bright, 1.0f);
    hui_draw_icon(s, HUI_ICON_BACK, back.x + 20, back.y + back.h / 2, 12, pal->text_primary);
    hui_rect_t back_lbl = {back.x + 28, back.y, back.w - 36, back.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, back_lbl,
                          wide_back ? HUI_ALIGN_LEFT : HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, back_label, wide_back ? 0 : 2);

    int tx0 = wide_back ? 270 : 190;
    int tx1 = show_more ? 724 : 856;
    hui_rect_t tr = {tx0, HUI_CANVAS_Y + 10, tx1 - tx0, 24};
    hui_draw_text_aligned(s, HUI_FONT_BODY, tr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, title, 1);

    if (subtitle && *subtitle) {
        hui_rect_t sr = {tx0, HUI_CANVAS_Y + 38, tx1 - tx0, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, sr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, subtitle, 1);
    }

    if (show_more) {
        hui_rect_t more = hui_layout_picker_more_btn();
        hui_draw_panel(s, more, 10, pal->surface, pal->border_bright, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, more, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, "MORE  ›", 1);
    }

    hui_rect_t done = hui_layout_picker_done_btn();
    hui_draw_panel(s, done, 10, pal->accent, pal->accent, 0.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, done, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, "DONE", 2);
}

/* ---- Inline Sub-Controls Bar (for L2 Scale & Option Pickers) ---- */

static void render_inline_ctrls(hui_surface_t *s, const hui_state_t *st,
                                hui_setting_id_t parent_id, const hui_theme_colors_t *pal) {
    hui_inline_ctrl_t ctrls[HUI_MAX_INLINE];
    int cnt = hui_setting_get_inline_ctrls(parent_id, ctrls, HUI_MAX_INLINE);
    if (cnt <= 0) return;

    for (int i = 0; i < cnt; ++i) {
        hui_rect_t cr = hui_layout_picker_inline_btn(i, cnt);
        hui_setting_id_t sid = ctrls[i].setting_id;
        bool is_tog = hui_setting_is_toggle(sid);
        int val = hui_setting_get(st, sid);
        bool lit = (is_tog && val != 0) ||
                   (sid == HUI_SET_PRECAPTURE_BUF && st->cam.precapture_on) ||
                   (sid == HUI_SET_C5_SPEED_BOOST && val != 0);

        hui_draw_panel(s, cr, 12,
                       lit ? pal->surface_focus : pal->surface,
                       lit ? pal->accent : pal->border,
                       lit ? 1.5f : 1.0f);

        hui_rect_t lr = {cr.x + 18, cr.y + 12, cr.w - 90, 18};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_second, ctrls[i].label, 1);

        if (is_tog) {
            hui_draw_toggle_pill_pal(s, cr.x + cr.w - 70, cr.y + 28, val != 0, pal);
            hui_rect_t vr = {cr.x + 18, cr.y + 38, cr.w - 96, 30};
            hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, vr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                                  val ? pal->text_primary : pal->text_second,
                                  val ? "On" : "Off", 0);
        } else {
            char vs[32];
            hui_setting_format_index(sid, val, vs, (int)sizeof(vs));
            hui_rect_t vr = {cr.x + 18, cr.y + 38, cr.w - 72, 30};
            hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, vr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, vs, 0);
            hui_rect_t ar = {cr.x + cr.w - 44, cr.y + 36, 28, 30};
            hui_draw_text_aligned(s, HUI_FONT_BODY, ar, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                  pal->accent, "›", 0);
        }
    }
}

/* ---- Scale Track Helper ---- */

static void render_scale_ruler(hui_surface_t *s, const hui_state_t *st,
                               hui_setting_id_t scale_id, hui_rect_t track,
                               const hui_theme_colors_t *pal) {
    hui_draw_panel(s, track, 16, pal->surface_well, pal->border, 1.0f);

    int count = hui_setting_count(scale_id);
    int cur_val = hui_setting_get(st, scale_id);
    int step_px = hui_layout_scale_step_px(scale_id);
    int stride = hui_setting_major_stride(scale_id);
    int center_x = track.x + track.w / 2;
    int sub_px = st->dragging_scale ? st->drag_px_accum : 0;

    hui_rect_t clip_r = {track.x + 10, track.y + 4, track.w - 20, track.h - 8};
    hui_set_clip(s, clip_r);

    int base_y = track.y + 100;
    hui_hline(s, track.x + 16, base_y, track.w - 32, pal->border_subtle);

    for (int i = 0; i < count; ++i) {
        int tx = center_x + (i - cur_val) * step_px + sub_px;
        if (tx < track.x - 60 || tx > track.x + track.w + 60) continue;

        bool is_cur = (i == cur_val);
        bool is_major = (i % stride == 0) || (i == 0) || (i == count - 1);
        if (scale_id == HUI_SET_ISO) {
            is_major = (i == 0) || (i >= 4 && (i - 4) % 3 == 0);
        }

        /* Highlight S-Log3 Dual Base ISO markers (800 = idx 13, 2500 = idx 18) */
        bool is_base_iso = (scale_id == HUI_SET_ISO &&
                            st->cam.picture_prof_idx == 1 &&
                            (i == 13 || i == 18));

        int th = is_major ? 46 : (is_base_iso ? 38 : 24);
        int ty = base_y - th;
        uint32_t col = is_cur ? pal->accent :
                       is_base_iso ? pal->teal :
                       is_major ? pal->text_primary : pal->text_tertiary;
        int tw = is_cur ? 3 : (is_major ? 2 : 1);

        hui_rect_t tick = {tx - tw / 2, ty, tw, th};
        hui_fill_round_rect(s, tick, 1, col);

        if (is_base_iso && tx >= track.x + 40 && tx <= track.x + track.w - 40) {
            hui_rect_t br = {tx - 24, track.y + 22, 48, 16};
            hui_draw_text_aligned(s, HUI_FONT_LABEL, br, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->teal, "BASE", 0);
        }

        if ((is_major || is_base_iso) && tx >= track.x + 52 && tx <= track.x + track.w - 52) {
            char lbl[16];
            hui_setting_format_index(scale_id, i, lbl, (int)sizeof(lbl));
            hui_rect_t lr = {tx - 44, base_y + 14, 88, 28};
            hui_draw_text_aligned(s, HUI_FONT_LABEL, lr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  is_cur ? pal->accent : (is_base_iso ? pal->teal : pal->text_second),
                                  lbl, 0);
        }
    }

    hui_reset_clip(s);

    /* Center orange precision needle */
    hui_rect_t needle = {center_x - 1, track.y + 18, 3, 88};
    hui_fill_round_rect(s, needle, 1, pal->accent);
    hui_fill_triangle_aa(s,
                         (float)(center_x - 9), (float)(track.y + 6),
                         (float)(center_x + 9), (float)(track.y + 6),
                         (float)center_x,       (float)(track.y + 18),
                         pal->accent);
}

/* ---- L2 White Balance Unified Kelvin + 2D A-B / G-M Tint Pad Picker ---- */

static void render_picker_wb(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal, "BACK", false, "WHITE BALANCE",
                        "KELVIN SCALE · 2D A–B / G–M TINT · AWB PRIORITY", false);

    /* Left: Hero Kelvin + Tint coordinate */
    char val_s[32], shift_s[24];
    hui_setting_format_value(st, HUI_SET_WHITE_BALANCE, val_s, (int)sizeof(val_s));
    hui_format_wb_shift(st, shift_s, (int)sizeof(shift_s));

    hui_rect_t hero_r = {32, 134, 420, 62};
    hui_draw_text_aligned(s, HUI_FONT_VALUE_LG, hero_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, val_s, 0);

    hui_rect_t sh_pill = {470, 150, 160, 32};
    hui_draw_panel(s, sh_pill, 8, pal->surface, pal->border_bright, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, sh_pill, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          (st->cam.wb_shift_ab != 0 || st->cam.wb_shift_gm != 0) ? pal->accent : pal->text_second,
                          shift_s, 1);

    /* Left: Kelvin Scale Ruler */
    render_scale_ruler(s, st, HUI_SET_WB_KELVIN, hui_layout_wb_scale_track(), pal);

    /* Left: - / Presets / + */
    hui_rect_t minus_r = hui_layout_wb_minus_btn();
    hui_rect_t plus_r  = hui_layout_wb_plus_btn();
    hui_draw_panel(s, minus_r, 12, pal->surface, pal->border_bright, 1.0f);
    hui_draw_panel(s, plus_r,  12, pal->surface, pal->border_bright, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, minus_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_primary, "–", 0);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, plus_r,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_primary, "+", 0);

    hui_preset_item_t presets[HUI_MAX_PRESETS];
    int pcnt = hui_setting_get_presets(HUI_SET_WB_KELVIN, presets, HUI_MAX_PRESETS);
    for (int i = 0; i < pcnt; ++i) {
        hui_rect_t pr = hui_layout_wb_preset_btn(i, pcnt);
        bool active = (st->cam.wb_mode_idx == 6 && st->cam.wb_kelvin_idx == presets[i].value_idx);
        hui_draw_panel(s, pr, 10, active ? pal->accent_dim : pal->surface,
                       active ? pal->accent : pal->border, active ? 1.8f : 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, presets[i].label, 0);
    }

    /* Right: Interactive 2D A-B / G-M Tint Shift Pad Card */
    hui_rect_t pad_card = {696, 138, 296, 302};
    hui_draw_panel(s, pad_card, 16, pal->surface, pal->border, 1.0f);

    hui_rect_t pt = {pad_card.x + 18, pad_card.y + 12, 260, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, pt, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_second, "2D  A–B / G–M  TINT PAD", 1);

    hui_rect_t pad = hui_layout_wb_tint_pad();
    hui_draw_panel(s, pad, 10, pal->surface_well, pal->border_bright, 1.0f);

    /* Subtle quadrant color hints (unless Night Red theme) */
    if (st->cam.theme_idx != HUI_THEME_NIGHT_RED) {
        int hw = pad.w / 2, hh = pad.h / 2;
        hui_rect_t q_tl = {pad.x + 2,      pad.y + 2,      hw - 2, hh - 2}; /* B + G (Cyan/Teal) */
        hui_rect_t q_tr = {pad.x + hw,     pad.y + 2,      hw - 2, hh - 2}; /* A + G (Warm Green) */
        hui_rect_t q_bl = {pad.x + 2,      pad.y + hh,     hw - 2, hh - 2}; /* B + M (Violet) */
        hui_rect_t q_br = {pad.x + hw,     pad.y + hh,     hw - 2, hh - 2}; /* A + M (Warm Rose) */
        hui_fill_rect(s, q_tl, 0x1A2E8B99u);
        hui_fill_rect(s, q_tr, 0x1A998A2Eu);
        hui_fill_rect(s, q_bl, 0x1A6B3FA0u);
        hui_fill_rect(s, q_br, 0x1AC45A3Bu);
    }

    /* Fine 4x4 gridlines + center axes */
    for (int i = 1; i < 4; ++i) {
        int gx = pad.x + (pad.w * i) / 4;
        int gy = pad.y + (pad.h * i) / 4;
        uint32_t gc = (i == 2) ? pal->border_bright : pal->border_subtle;
        hui_vline(s, gx, pad.y + 4, pad.h - 8, gc);
        hui_hline(s, pad.x + 4, gy, pad.w - 8, gc);
    }

    /* Axis labels: G (top), M (bottom), B (left), A (right) */
    hui_rect_t lg = {pad.x + pad.w / 2 - 12, pad.y + 4, 24, 16};
    hui_rect_t lm = {pad.x + pad.w / 2 - 12, pad.y + pad.h - 20, 24, 16};
    hui_rect_t lb = {pad.x + 6, pad.y + pad.h / 2 - 8, 18, 16};
    hui_rect_t la = {pad.x + pad.w - 24, pad.y + pad.h / 2 - 8, 18, 16};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lg, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->green, "G", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lm, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->red,   "M", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lb, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->teal,  "B", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, la, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->amber, "A", 0);

    /* Live 2D crosshair dot */
    float dot_x = (float)pad.x + 0.5f * (float)pad.w + ((float)st->cam.wb_shift_ab / 14.0f) * ((float)pad.w * 0.44f);
    float dot_y = (float)pad.y + 0.5f * (float)pad.h - ((float)st->cam.wb_shift_gm / 14.0f) * ((float)pad.h * 0.44f);
    hui_fill_circle(s, dot_x, dot_y, 9.0f, pal->accent);
    hui_fill_circle(s, dot_x, dot_y, 3.5f, pal->text_primary);

    /* Footer inside Tint Pad card: coord + RESET */
    hui_rect_t cr = {pad_card.x + 18, 404, 180, 28};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, cr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, shift_s, 1);

    hui_rect_t rst = hui_layout_wb_tint_reset_btn();
    hui_draw_panel(s, rst, 6, pal->surface_press, pal->border_bright, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, rst, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_second, "RESET", 0);

    /* Bottom Row 1: WB Mode pills */
    hui_option_item_t modes[8];
    int mcnt = hui_setting_get_options(HUI_SET_WHITE_BALANCE, modes, 8);
    for (int i = 0; i < mcnt; ++i) {
        hui_rect_t mr = hui_layout_picker_wb_mode_btn(i, mcnt);
        bool active = (st->cam.wb_mode_idx == i);
        hui_draw_panel(s, mr, 10, active ? pal->accent_dim : pal->surface,
                       active ? pal->accent : pal->border, active ? 1.8f : 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, mr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, modes[i].title, 0);
    }

    /* Bottom Row 2: AWB Priority */
    hui_rect_t ap_lbl = {32, 544, 196, 46};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, ap_lbl, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "AWB PRIORITY", 1);
    const char *ap_names[3] = {"Standard", "Ambience", "White"};
    for (int i = 0; i < 3; ++i) {
        hui_rect_t br = hui_layout_wb_awb_prio_btn(i);
        bool active = (st->cam.awb_priority_idx == i);
        hui_draw_panel(s, br, 10, active ? pal->accent_dim : pal->surface,
                       active ? pal->accent : pal->border, active ? 1.6f : 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, br, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, ap_names[i], 0);
    }

    render_dial_legend(s, st, pal, 642);
}

/* ---- L2 Precision Scale Picker ---- */

static void render_picker_scale(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    if (st->picker_setting == HUI_SET_WHITE_BALANCE) {
        render_picker_wb(s, st, pal);
        return;
    }

    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    hui_setting_id_t setting = st->picker_setting;
    bool has_l3 = (hui_setting_l3_sheet(setting) != HUI_L3_NONE);

    render_modal_header(s, pal, "BACK", false, hui_setting_title(setting),
                        hui_setting_short_hint(setting), has_l3);

    /* Hero Value */
    char val_s[40];
    hui_setting_format_value(st, setting, val_s, (int)sizeof(val_s));
    if (setting == HUI_SET_BRIGHTNESS) {
        hui_setting_format_index(HUI_SET_BRIGHTNESS, st->cam.brightness_idx, val_s, (int)sizeof(val_s));
    }

    if (setting == HUI_SET_AUDIO_GAIN) {
        hui_rect_t hero_r = {44, 134, 240, 62};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_LG, hero_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, val_s, 1);
        render_audio_meter_bars(s, 310, 148, 670, st->cam.audio_level_l, st->cam.audio_level_r, pal);
    } else {
        hui_rect_t hero_r = {120, 134, HUI_WIDTH - 240, 62};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_LG, hero_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, val_s, 1);
        hui_rect_t underline = {(HUI_WIDTH - 52) / 2, 204, 52, 3};
        hui_fill_round_rect(s, underline, 1, pal->accent);
    }

    render_scale_ruler(s, st, setting, hui_layout_picker_scale_track(), pal);

    /* Minus / Presets / Plus */
    hui_rect_t minus_r = hui_layout_picker_minus_btn();
    hui_rect_t plus_r  = hui_layout_picker_plus_btn();
    hui_draw_panel(s, minus_r, 12, pal->surface, pal->border_bright, 1.0f);
    hui_draw_panel(s, plus_r,  12, pal->surface, pal->border_bright, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, minus_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_primary, "–", 0);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, plus_r,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_primary, "+", 0);

    hui_preset_item_t presets[HUI_MAX_PRESETS];
    int pcount = hui_setting_get_presets(setting, presets, HUI_MAX_PRESETS);
    int cur_val = hui_setting_get(st, setting);
    for (int i = 0; i < pcount; ++i) {
        hui_rect_t pr = hui_layout_picker_preset_btn(i, pcount);
        bool active = (cur_val == presets[i].value_idx);
        hui_draw_panel(s, pr, 12, active ? pal->accent_dim : pal->surface,
                       active ? pal->accent : pal->border, active ? 2.0f : 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_BODY, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, presets[i].label, 0);
    }

    /* Coupled inline sub-controls */
    render_inline_ctrls(s, st, setting, pal);

    render_dial_legend(s, st, pal, 642);
}

/* ---- L2 Discrete Option Card Picker (with Calm Conflict Dimming + Inline Sub-Controls) ---- */

static void render_picker_options(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    hui_setting_id_t setting = st->picker_setting;
    bool has_l3 = (hui_setting_l3_sheet(setting) != HUI_L3_NONE);

    hui_inline_ctrl_t inline_ctrls[HUI_MAX_INLINE];
    bool has_inline = (hui_setting_get_inline_ctrls(setting, inline_ctrls, HUI_MAX_INLINE) > 0);

    render_modal_header(s, pal, "BACK", false, hui_setting_title(setting),
                        has_l3 ? "SELECT OPTION  ·  TAP MORE › FOR PRO SETTINGS"
                               : "TAP OR USE D-PAD / DIAL TO SELECT",
                        has_l3);

    hui_option_item_t items[10];
    int count = hui_setting_get_options(setting, items, 10);
    int cur = hui_setting_get(st, setting);

    for (int i = 0; i < count; ++i) {
        hui_rect_t r = hui_layout_picker_option_card(i, count, has_inline);
        bool selected = (i == cur);
        bool focused  = (i == st->picker_focus);

        char conflict_why[32];
        bool conflict = !selected && hui_option_conflict(st, setting, i, conflict_why, (int)sizeof(conflict_why));

        uint32_t fill = selected ? pal->accent_dim :
                        conflict ? pal->surface_well :
                        focused  ? pal->surface_focus : pal->surface;
        uint32_t bd   = selected ? pal->accent :
                        conflict ? pal->border_subtle :
                        focused  ? pal->border_bright : pal->border;
        float bw = (selected || focused) ? 2.0f : 1.0f;

        hui_draw_panel(s, r, 14, fill, bd, bw);

        if (selected) {
            hui_fill_circle(s, (float)(r.x + r.w - 28), (float)(r.y + 26), 11.0f, pal->accent);
            hui_draw_icon(s, HUI_ICON_CHECK, r.x + r.w - 28, r.y + 26, 11, pal->text_primary);
        } else if (conflict) {
            int cw = hui_text_width(HUI_FONT_LABEL, conflict_why, 0) + 18;
            if (cw > r.w - 32) cw = r.w - 32;
            hui_rect_t cb = {r.x + r.w - cw - 14, r.y + 14, cw, 24};
            hui_draw_panel(s, cb, 6, pal->amber_bg, pal->amber, 1.0f);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, cb, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->amber, conflict_why, 0);
        }

        int mid = r.y + r.h / 2;
        hui_rect_t tr = {r.x + 22, mid - 26, r.w - 64, 30};
        hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY,
                          tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          conflict ? pal->text_tertiary : pal->text_primary,
                          items[i].title, 0);

        hui_rect_t dr = {r.x + 22, mid + 8, r.w - 40, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, dr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              selected ? pal->text_primary :
                              conflict ? pal->text_tertiary : pal->text_second,
                              items[i].desc, 0);
    }

    if (has_inline) {
        render_inline_ctrls(s, st, setting, pal);
    }

    render_dial_legend(s, st, pal, 642);
}

/* ---- L2 Read-Only Storage & Dual-Slot Routing Modal ---- */

static void render_slot_card(hui_surface_t *s, hui_rect_t r, int slot_num,
                             const hui_card_slot_t *slot, const hui_theme_colors_t *pal) {
    hui_draw_panel(s, r, 16, pal->surface, pal->border, 1.0f);

    hui_rect_t hr = {r.x + 24, r.y + 20, 140, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, hr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, slot_num == 1 ? "SLOT 1" : "SLOT 2", 2);

    hui_rect_t badge = {r.x + r.w - 102, r.y + 18, 78, 24};
    bool ok = slot->inserted && slot->healthy;
    hui_draw_panel(s, badge, 6, ok ? pal->green_bg : pal->amber_bg,
                   ok ? pal->green : pal->amber, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, badge, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          ok ? pal->green : pal->amber,
                          slot->inserted ? (slot->healthy ? "READY" : "CHECK") : "EMPTY", 1);

    hui_rect_t mt = {r.x + 24, r.y + 54, r.w - 48, 34};
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, mt, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, slot->inserted ? slot->media_type : "No Card", 0);

    char cap_s[48], pct_s[12];
    hui_int_to_str(slot->free_pct, pct_s, (int)sizeof(pct_s));
    hui_str_copy(cap_s, (int)sizeof(cap_s), slot->capacity_gb);
    hui_str_cat(cap_s, (int)sizeof(cap_s), "  ·  ");
    hui_str_cat(cap_s, (int)sizeof(cap_s), pct_s);
    hui_str_cat(cap_s, (int)sizeof(cap_s), "% FREE");
    hui_rect_t cr = {r.x + 24, r.y + 96, r.w - 48, 22};
    hui_draw_text_aligned(s, HUI_FONT_BODY, cr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, cap_s, 0);

    int bar_w = r.w - 48;
    hui_rect_t bar_bg = {r.x + 24, r.y + 132, bar_w, 10};
    hui_fill_round_rect(s, bar_bg, 5, pal->surface_well);
    int used_pct = 100 - hui_clampi(slot->free_pct, 0, 100);
    int fill_w = (bar_w * used_pct) / 100;
    if (fill_w < 10 && used_pct > 0) fill_w = 10;
    if (fill_w > 0) {
        hui_rect_t bar_fg = {r.x + 24, r.y + 132, fill_w, 10};
        hui_fill_round_rect(s, bar_fg, 5, used_pct > 85 ? pal->amber : pal->accent);
    }

    hui_hline(s, r.x + 24, r.y + 162, r.w - 48, pal->border_subtle);

    char stills_s[32], vid_s[32];
    hui_int_to_str(slot->rem_stills, stills_s, (int)sizeof(stills_s));
    hui_str_cat(stills_s, (int)sizeof(stills_s), " RAW");
    hui_int_to_str(slot->rem_video_min, vid_s, (int)sizeof(vid_s));
    hui_str_cat(vid_s, (int)sizeof(vid_s), " MIN");

    hui_rect_t m1_l = {r.x + 24, r.y + 180, 210, 24};
    hui_rect_t m1_v = {r.x + r.w - 184, r.y + 180, 160, 24};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, m1_l, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE, pal->text_tertiary, "STILLS REMAINING", 1);
    hui_draw_text_aligned(s, HUI_FONT_BODY,  m1_v, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->text_primary, stills_s, 0);

    hui_rect_t m2_l = {r.x + 24, r.y + 220, 210, 24};
    hui_rect_t m2_v = {r.x + r.w - 184, r.y + 220, 160, 24};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, m2_l, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE, pal->text_tertiary, "VIDEO REMAINING", 1);
    hui_draw_text_aligned(s, HUI_FONT_BODY,  m2_v, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->text_primary, vid_s, 0);
}

static void render_storage_readonly_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal, "BACK", false, "STORAGE & DUAL-SLOT ROUTING",
                        "READ-ONLY MEDIA TELEMETRY · ZERO FORMAT CALLS", false);

    hui_rect_t c1 = {44,  144, 456, 276};
    hui_rect_t c2 = {524, 144, 456, 276};
    render_slot_card(s, c1, 1, &st->cam.slot[0], pal);
    render_slot_card(s, c2, 2, &st->cam.slot[1], pal);

    /* Dual-Slot Routing row (safe camera mode toggle — NEVER formats media!) */
    hui_rect_t rt = hui_layout_storage_routing_btn();
    hui_draw_panel(s, rt, 12, pal->surface, pal->border_bright, 1.0f);
    hui_rect_t rl = {rt.x + 24, rt.y, 260, rt.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, rl, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "DUAL-SLOT RECORDING MODE", 1);
    char route_s[32];
    hui_setting_format_index(HUI_SET_DUAL_SLOT_MODE, st->cam.dual_slot_mode_idx, route_s, (int)sizeof(route_s));
    hui_rect_t rv = {rt.x + 320, rt.y, 580, rt.h};
    hui_draw_text_aligned(s, HUI_FONT_BODY, rv, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, route_s, 0);
    hui_rect_t ra = {rt.x + rt.w - 34, rt.y, 20, rt.h};
    hui_draw_text_aligned(s, HUI_FONT_BODY, ra, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->accent, "›", 0);

    /* Prominent Read-Only Safety Banner */
    hui_rect_t banner = {44, 518, 936, 108};
    hui_draw_panel(s, banner, 14, pal->amber_bg, pal->amber, 1.2f);
    hui_draw_icon(s, HUI_ICON_LOCK, banner.x + 42, banner.y + 54, 26, pal->amber);

    hui_rect_t b_title = {banner.x + 80, banner.y + 20, banner.w - 104, 26};
    hui_draw_text_aligned(s, HUI_FONT_BODY, b_title, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->amber, "READ-ONLY CARD STATUS — FORMAT VIA SONY STOCK MENU", 0);

    hui_rect_t b_sub1 = {banner.x + 80, banner.y + 54, banner.w - 104, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, b_sub1, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary,
                          "Card format & partition tools are strictly unreachable in HUI (AGENTS.md safety).", 0);

    hui_rect_t b_sub2 = {banner.x + 80, banner.y + 78, banner.w - 104, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, b_sub2, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second,
                          "Use SYSTEM -> RETURN TO STOCK SONY UI to format cards safely via Sony firmware.", 0);

    render_dial_legend(s, st, pal, 644);
}

/* ---- L3 Pro Drill-In Sheet ---- */

static void render_l3_sheet(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal,
                        hui_l3_sheet_breadcrumb(st->l3_sheet), true,
                        hui_l3_sheet_title(st->l3_sheet),
                        "PRO DRILL-IN SHEET (L3)  ·  TAP [×] FOR LIVE VIEW",
                        false);

    hui_l3_item_t items[HUI_MAX_L3_ROWS];
    int count = hui_l3_sheet_get_items(st, st->l3_sheet, items, HUI_MAX_L3_ROWS);

    for (int i = 0; i < count; ++i) {
        hui_rect_t r = hui_layout_l3_card(i, count);
        bool focused = (i == st->l3_focus);

        if (items[i].kind == HUI_L3_ITEM_EXIT_STOCK) {
            hui_draw_panel(s, r, 14, focused ? pal->accent : pal->accent_dim, pal->accent, 1.8f);
            hui_draw_icon(s, HUI_ICON_EXIT, r.x + 30, r.y + r.h / 2, 20, pal->text_primary);
            hui_rect_t tr = {r.x + 56, r.y + r.h / 2 - 22, r.w - 74, 24};
            hui_rect_t dr = {r.x + 56, r.y + r.h / 2 + 6,  r.w - 74, 18};
            hui_draw_text_aligned(s, HUI_FONT_BODY, tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                                  pal->text_primary, items[i].title, 0);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, dr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                                  pal->text_primary, items[i].desc, 0);
            continue;
        }

        bool is_pool = (items[i].kind == HUI_L3_ITEM_POOL_BIT);
        bool is_tog  = (items[i].kind == HUI_L3_ITEM_SETTING && hui_setting_is_toggle(items[i].setting_id));
        bool is_ro   = (items[i].kind == HUI_L3_ITEM_READONLY);

        bool active_on = false;
        if (is_pool) active_on = ((st->cam.auto_pool_mask & (1u << items[i].pool_bit)) != 0);
        else if (is_tog) active_on = (hui_setting_get(st, items[i].setting_id) != 0);

        hui_draw_panel(s, r, 14,
                       focused ? pal->surface_focus : pal->surface,
                       focused ? pal->accent : (active_on ? pal->border_bright : pal->border),
                       focused ? 2.0f : 1.0f);

        int mid = r.y + r.h / 2;
        int right_reserve = (is_pool || is_tog) ? 88 : 168;
        hui_rect_t tr = {r.x + 22, mid - 22, r.w - right_reserve - 22, 24};
        hui_rect_t dr = {r.x + 22, mid + 6,  r.w - right_reserve - 22, 18};

        hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, items[i].title, 0);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, dr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_second, items[i].desc, 0);

        if (is_pool || is_tog) {
            hui_draw_toggle_pill_pal(s, r.x + r.w - 72, mid - 14, active_on, pal);
        } else if (is_ro) {
            hui_rect_t vp = {r.x + r.w - 146, mid - 16, 126, 32};
            hui_draw_panel(s, vp, 8, pal->green_bg, pal->green, 1.0f);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, vp, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->green, items[i].ro_value ? items[i].ro_value : "SAFE", 0);
        } else {
            char vs[32];
            hui_setting_format_index(items[i].setting_id, hui_setting_get(st, items[i].setting_id),
                                     vs, (int)sizeof(vs));
            hui_rect_t vp = {r.x + r.w - 154, mid - 18, 134, 36};
            hui_draw_panel(s, vp, 8, pal->surface_press, pal->border_bright, 1.0f);
            hui_draw_text_fit(s, HUI_FONT_LABEL, HUI_FONT_LABEL, vp, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, vs, 0);
        }
    }

    render_dial_legend(s, st, pal, 642);
}

/* ---- Quick Profiles Sheet (MR1-MR4 + Still/Movie Mode Strip) ---- */

static void render_profiles_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal, "BACK", false, "MODE & QUICK PROFILES",
                        "1-TAP STILL / MOVIE SWITCH & MEMORY RECALL (MR1–MR4)", false);

    /* Top Mode Selector Strip */
    const char *m_names[5] = {"M · MANUAL", "A · APERTURE", "S · SHUTTER", "P · PROGRAM", "MOVIE"};
    for (int i = 0; i < 5; ++i) {
        hui_rect_t mr = hui_layout_profile_mode_btn(i);
        bool active = ((int)st->cam.shoot_mode == i);
        hui_draw_panel(s, mr, 10, active ? pal->accent_dim : pal->surface,
                       active ? pal->accent : pal->border, active ? 1.8f : 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, mr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, m_names[i], 0);
    }

    /* 2x2 MR1-MR4 Rich Profile Cards */
    for (int i = 0; i < HUI_PROFILE_COUNT; ++i) {
        hui_rect_t r = hui_layout_profile_card(i);
        const hui_profile_info_t *pi = hui_profile_info(i);
        bool active  = (st->cam.active_profile == i);
        bool focused = (st->profile_focus == i);

        hui_draw_panel(s, r, 16,
                       active ? pal->accent_dim : (focused ? pal->surface_focus : pal->surface),
                       active ? pal->accent : (focused ? pal->border_bright : pal->border),
                       (active || focused) ? 2.0f : 1.0f);

        /* Code badge (MR1..MR4) */
        hui_rect_t code_b = {r.x + 24, r.y + 22, 60, 26};
        hui_draw_panel(s, code_b, 6, active ? pal->accent : pal->surface_press,
                       active ? pal->accent : pal->border_bright, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, code_b, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, pi->code, 1);

        /* Category badge */
        hui_rect_t cat_b = {r.x + 94, r.y + 22, 86, 26};
        hui_draw_panel(s, cat_b, 6, pal->surface_well, pal->border, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, cat_b, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_second, pi->badge, 1);

        if (active) {
            hui_fill_circle(s, (float)(r.x + r.w - 30), (float)(r.y + 34), 12.0f, pal->accent);
            hui_draw_icon(s, HUI_ICON_CHECK, r.x + r.w - 30, r.y + 34, 12, pal->text_primary);
        }

        /* Profile Title */
        hui_rect_t name_r = {r.x + 24, r.y + 64, r.w - 48, 34};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, name_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, pi->name, 0);

        /* Bundled Settings Preview */
        hui_rect_t sum_r = {r.x + 24, r.y + 114, r.w - 48, 32};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, sum_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, pi->summary, 0);
    }

    render_dial_legend(s, st, pal, 642);
}

/* ---- FIND Plain-English Quick-Jump Index ---- */

static void render_find_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal, "BACK", false, "FIND — QUICK-JUMP INDEX",
                        "PLAIN-ENGLISH TASK DIRECTORY · ZERO SONY ABBREVIATIONS", false);

    /* 5 Task Category Pills */
    for (int i = 0; i < HUI_FIND_CAT_COUNT; ++i) {
        hui_rect_t tr = hui_layout_find_cat_tab(i);
        bool active = ((int)st->find_cat == i);
        hui_draw_panel(s, tr, 10, active ? pal->accent_dim : pal->surface,
                       active ? pal->accent : pal->border, active ? 1.8f : 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, tr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second,
                              hui_find_cat_name((hui_find_cat_t)i), 0);
    }

    /* 2x3 Plain-English Jump Cards */
    hui_find_item_t items[HUI_MAX_FIND_ITEMS];
    int cnt = hui_find_get_items(st->find_cat, items, HUI_MAX_FIND_ITEMS);

    for (int i = 0; i < cnt; ++i) {
        hui_rect_t r = hui_layout_find_card(i);
        bool focused = (i == st->find_focus);
        bool is_exit = items[i].is_exit_stock;

        hui_draw_panel(s, r, 14,
                       is_exit ? pal->accent_dim : (focused ? pal->surface_focus : pal->surface),
                       (focused || is_exit) ? pal->accent : pal->border,
                       (focused || is_exit) ? 2.0f : 1.0f);

        /* Destination tab badge */
        hui_rect_t tb = {r.x + 20, r.y + 16, 84, 22};
        hui_draw_panel(s, tb, 5, pal->surface_well, pal->border, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, tb, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_second, hui_tab_name(items[i].target_tab), 1);

        if (items[i].target_l3 != HUI_L3_NONE) {
            hui_rect_t l3b = {r.x + 112, r.y + 16, 46, 22};
            hui_draw_panel(s, l3b, 5, pal->teal_bg, pal->teal, 1.0f);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, l3b, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->teal, "PRO", 0);
        }

        hui_rect_t title_r = {r.x + 20, r.y + 46, r.w - 64, 30};
        hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, title_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, items[i].title, 0);

        hui_rect_t sub_r = {r.x + 20, r.y + 84, r.w - 64, 22};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, sub_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              is_exit ? pal->text_primary : pal->text_second, items[i].subtitle, 0);

        hui_rect_t arr = {r.x + r.w - 40, r.y + r.h / 2 - 14, 24, 28};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, arr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              (focused || is_exit) ? pal->accent : pal->text_tertiary, "›", 0);
    }

    render_dial_legend(s, st, pal, 642);
}

/* ---- Main Frame Render Entrypoint ---- */

void hui_render(const hui_state_t *st, uint32_t *fb_argb8888) {
    if (!st || !fb_argb8888) return;

    hui_surface_t surf;
    hui_surface_init(&surf, fb_argb8888, HUI_WIDTH, HUI_HEIGHT);

    if (!st->overlay_open) {
        hui_clear(&surf, 0x00000000u);
        return;
    }

    const hui_theme_colors_t *pal = hui_theme_palette((hui_theme_t)st->cam.theme_idx);
    hui_clear(&surf, pal->bg_canvas);

    /* Persistent Interactive Top Bar */
    render_top_bar_common(&surf, st, pal, false);

    if (st->modal == HUI_MODAL_PICKER_SCALE) {
        render_picker_scale(&surf, st, pal);
    } else if (st->modal == HUI_MODAL_PICKER_OPTIONS) {
        render_picker_options(&surf, st, pal);
    } else if (st->modal == HUI_MODAL_STORAGE_RO) {
        render_storage_readonly_modal(&surf, st, pal);
    } else if (st->modal == HUI_MODAL_L3_SHEET) {
        render_l3_sheet(&surf, st, pal);
    } else if (st->modal == HUI_MODAL_PROFILES) {
        render_profiles_modal(&surf, st, pal);
    } else if (st->modal == HUI_MODAL_FIND) {
        render_find_modal(&surf, st, pal);
    } else {
        for (int i = 0; i < 6; ++i) {
            render_tile(&surf, st, st->active_tab, i, pal);
        }
        if (st->active_tab == HUI_TAB_SYSTEM) {
            render_system_action_strip(&surf, st, pal);
        }
        render_dial_legend(&surf, st, pal, 581);
        render_bottom_dock(&surf, st, pal);
    }

    /* Non-blocking feedback toast */
    render_toast(&surf, st, pal);
}
