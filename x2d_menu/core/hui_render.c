#include "hui_render.h"
#include "hui_icons.h"

/* ---- Shared Persistent 42px Flush Top Command Bar Geometry ---- */

hui_rect_t hui_layout_mode_mr_btn(const hui_state_t *st) {
    bool is_movie = (st && st->cam.shoot_mode == HUI_MODE_MOVIE);
    bool has_mr   = (st && st->cam.active_profile >= 0 && st->cam.active_profile < HUI_PROFILE_COUNT);
    int w = is_movie ? (has_mr ? 104 : 64) : (has_mr ? 78 : 34);
    hui_rect_t r = {16, 8, w, 26};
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
        hui_str_cat(sum, (int)sizeof(sum), " · AUTO+");
    } else if (sub_idx != 8) {
        hui_str_cat(sum, (int)sizeof(sum), " · ");
        hui_str_cat(sum, (int)sizeof(sum), sub_s);
    }
    int sw = hui_text_width(HUI_FONT_LABEL, sum, 1);
    return m.x + m.w + 12 + sw + 16;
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
        /* 6px dot + 6px gap + tracked text + subtle padding */
        int pw = 18 + hui_text_width(HUI_FONT_LABEL, pills[i].label, 1) + 8;
        if (pw < 56) pw = 56;
        if (x + pw > 602) {
            hui_rect_t empty = {0, 0, 0, 0};
            return empty;
        }
        if (i == idx) {
            hui_rect_t r = {x, 9, pw, 24};
            return r;
        }
        x += pw + 8;
    }
    hui_rect_t empty = {0, 0, 0, 0};
    return empty;
}

hui_rect_t hui_layout_find_btn(void) {
    hui_rect_t r = {610, 8, 68, 26};
    return r;
}

hui_rect_t hui_layout_ibis_btn(void) {
    hui_rect_t r = {686, 8, 60, 26};
    return r;
}

hui_rect_t hui_layout_cards_btn(void) {
    hui_rect_t r = {754, 7, 120, 28};
    return r;
}

hui_rect_t hui_layout_close_btn(void) {
    hui_rect_t r = {968, 7, 40, 28};
    return r;
}

/* ---- L0 Live View Ribbon & Zero-Chrome Speed-Edit Plate ---- */

hui_rect_t hui_layout_l0_ribbon_pill(int idx) {
    int y = HUI_HEIGHT - 56; /* 626..682 */
    int h = 56;
    if (idx == 6) {
        hui_rect_t menu = {904, y, 120, h};
        return menu;
    }
    int cell_w = 150; /* 6 * 150 = 900 */
    hui_rect_t r = {idx * cell_w, y, cell_w, h};
    return r;
}

hui_rect_t hui_layout_l0_speed_plate(void) {
    hui_rect_t r = {(HUI_WIDTH - 344) / 2, 546, 344, 68};
    return r;
}

hui_rect_t hui_layout_l0_speed_fader(void) {
    hui_rect_t p = hui_layout_l0_speed_plate();
    hui_rect_t f = {p.x + 18, p.y + 40, p.w - 36, 20};
    return f;
}

/* ---- L1 Flush Hairline Matrix & Bottom Tab Bar Geometry ---- */

hui_rect_t hui_layout_dock_tab(int tab_idx) {
    int tab_w = HUI_WIDTH / HUI_TAB_COUNT; /* 204 */
    int rem = HUI_WIDTH - tab_w * HUI_TAB_COUNT;
    int x = tab_idx * tab_w + (rem / 2);
    hui_rect_t r = {x, HUI_DOCK_Y, tab_w, HUI_DOCK_H};
    return r;
}

hui_rect_t hui_layout_tile(hui_tab_t tab, int tile_idx) {
    int col = tile_idx % 3;
    int row = tile_idx / 3;
    int pad_x = 16;
    int gap_x = 6;
    int tile_w = 326; /* 3*326 + 2*6 = 990 */
    int start_x = pad_x + 1;

    if (tab == HUI_TAB_SYSTEM) {
        int top_y = 54;
        int gap_y = 6;
        int tile_h = 226; /* 54..280, 286..512 */
        hui_rect_t r = {
            start_x + col * (tile_w + gap_x),
            top_y + row * (tile_h + gap_y),
            tile_w,
            tile_h
        };
        return r;
    } else {
        int top_y = 54;
        int gap_y = 6;
        int tile_h = 263; /* 54..317, 323..586 */
        hui_rect_t r = {
            start_x + col * (tile_w + gap_x),
            top_y + row * (tile_h + gap_y),
            tile_w,
            tile_h
        };
        return r;
    }
}

hui_rect_t hui_layout_system_exit_btn(void) {
    hui_rect_t r = {702, 528, 294, 40};
    return r;
}

/* ---- L2 Picker Sub-Header & Scale Geometry ---- */

hui_rect_t hui_layout_picker_back_btn(void) {
    hui_rect_t r = {16, 51, 114, 38};
    return r;
}

hui_rect_t hui_layout_picker_more_btn(void) {
    hui_rect_t r = {756, 51, 118, 38};
    return r;
}

hui_rect_t hui_layout_picker_done_btn(void) {
    hui_rect_t r = {886, 51, 122, 38};
    return r;
}

hui_rect_t hui_layout_picker_scale_track(void) {
    hui_rect_t r = {32, 224, 960, 158};
    return r;
}

hui_rect_t hui_layout_picker_minus_btn(void) {
    hui_rect_t r = {32, 398, 76, 52};
    return r;
}

hui_rect_t hui_layout_picker_plus_btn(void) {
    hui_rect_t r = {916, 398, 76, 52};
    return r;
}

hui_rect_t hui_layout_picker_preset_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 120;
    int area_w = 784;
    int gap = 6;
    int btn_w = (area_w - gap * (count - 1)) / count;
    int total_w = btn_w * count + gap * (count - 1);
    int start_x = area_x + (area_w - total_w) / 2;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 398, btn_w, 52};
    return r;
}

hui_rect_t hui_layout_picker_inline_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 32;
    int area_w = 960;
    int gap = 8;
    int btn_w = (area_w - gap * (count - 1)) / count;
    hui_rect_t r = {area_x + idx * (btn_w + gap), 478, btn_w, 84};
    return r;
}

/* ---- L2 White Balance Unified Kelvin + 2D A-B / G-M Tint Pad ---- */

hui_rect_t hui_layout_wb_scale_track(void) {
    hui_rect_t r = {24, 198, 656, 156};
    return r;
}

hui_rect_t hui_layout_wb_minus_btn(void) {
    hui_rect_t r = {24, 370, 58, 52};
    return r;
}

hui_rect_t hui_layout_wb_plus_btn(void) {
    hui_rect_t r = {622, 370, 58, 52};
    return r;
}

hui_rect_t hui_layout_wb_preset_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 90;
    int area_w = 524;
    int gap = 6;
    int btn_w = (area_w - gap * (count - 1)) / count;
    int total_w = btn_w * count + gap * (count - 1);
    int start_x = area_x + (area_w - total_w) / 2;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 370, btn_w, 52};
    return r;
}

hui_rect_t hui_layout_wb_tint_pad(void) {
    hui_rect_t r = {736, 154, 224, 224};
    return r;
}

hui_rect_t hui_layout_wb_tint_reset_btn(void) {
    hui_rect_t r = {926, 388, 62, 26};
    return r;
}

hui_rect_t hui_layout_picker_wb_mode_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 24;
    int area_w = 976;
    int gap = 6;
    int btn_w = (area_w - gap * (count - 1)) / count;
    int total_w = btn_w * count + gap * (count - 1);
    int start_x = area_x + (area_w - total_w) / 2;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 456, btn_w, 50};
    return r;
}

hui_rect_t hui_layout_wb_awb_prio_btn(int idx) {
    int start_x = 232;
    int btn_w = 250;
    int gap = 6;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 526, btn_w, 46};
    return r;
}

/* ---- L2 Option Grid & Read-Only Storage ---- */

hui_rect_t hui_layout_picker_option_card(int idx, int count, bool has_inline) {
    int cols = (count <= 4) ? 2 : 3;
    int rows = (count + cols - 1) / cols;
    int area_x = 32;
    int area_y = 116;
    int area_w = 960;
    int area_h = has_inline ? 344 : 494;
    int gap_x = 6;
    int gap_y = 6;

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
    hui_rect_t r = {32, 424, 960, 56};
    return r;
}

/* ---- L3 Pro Drill-In 3-Column Swiss Typographic Table Geometry ---- */

hui_rect_t hui_layout_l3_breadcrumb_btn(void) {
    hui_rect_t r = {16, 51, 232, 38};
    return r;
}

hui_rect_t hui_layout_l3_card(int idx, int count) {
    if (count < 1) count = 1;
    int row_h = (count <= 6) ? 66 : 58;
    int total_h = count * row_h;
    int avail_y = 116;
    int avail_h = 508;
    int start_y = avail_y + (avail_h - total_h) / 2;
    if (start_y < avail_y) start_y = avail_y;
    hui_rect_t r = {16, start_y + idx * row_h, 992, row_h};
    return r;
}

hui_rect_t hui_layout_l3_ctrl_col(int idx, int count) {
    hui_rect_t row = hui_layout_l3_card(idx, count);
    hui_rect_t ctrl = {386, row.y + (row.h - 30) / 2, 428, 30};
    return ctrl;
}

/* ---- Quick Profiles (MR1-MR4) & FIND Geometry ---- */

hui_rect_t hui_layout_profile_mode_btn(int idx) {
    int area_x = 32;
    int area_w = 960;
    int gap = 6;
    int btn_w = (area_w - gap * 4) / 5;
    hui_rect_t r = {area_x + idx * (btn_w + gap), 118, btn_w, 46};
    return r;
}

hui_rect_t hui_layout_profile_card(int idx) {
    int col = idx % 2;
    int row = idx / 2;
    int area_x = 32;
    int start_y = 184;
    int card_w = 477;
    int card_h = 176;
    int gap_x = 6;
    int gap_y = 6;
    hui_rect_t r = {
        area_x + col * (card_w + gap_x),
        start_y + row * (card_h + gap_y),
        card_w,
        card_h
    };
    return r;
}

hui_rect_t hui_layout_find_cat_tab(int idx) {
    int area_x = 24;
    int area_w = 976;
    int gap = 6;
    int btn_w = (area_w - gap * (HUI_FIND_CAT_COUNT - 1)) / HUI_FIND_CAT_COUNT;
    hui_rect_t r = {area_x + idx * (btn_w + gap), 116, btn_w, 42};
    return r;
}

hui_rect_t hui_layout_find_card(int idx) {
    int col = idx % 2;
    int row = idx / 2;
    int area_x = 24;
    int start_y = 176;
    int card_w = 485;
    int card_h = 132;
    int gap_x = 6;
    int gap_y = 6;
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

/* ---- Helper: Normalized [0..1] value for vernier faders ---- */

static float setting_norm01(const hui_state_t *st, hui_setting_id_t id) {
    if (id == HUI_SET_WHITE_BALANCE) id = HUI_SET_WB_KELVIN;
    int cnt = hui_setting_count(id);
    if (cnt <= 1) return 0.0f;
    int val = hui_setting_get(st, id);
    return (float)val / (float)(cnt - 1);
}

static bool setting_is_bipolar(hui_setting_id_t id) {
    return (id == HUI_SET_EV_COMP ||
            id == HUI_SET_BRIGHTNESS ||
            id == HUI_SET_LOOK_CONTRAST ||
            id == HUI_SET_LOOK_SAT ||
            id == HUI_SET_LOOK_SHARP ||
            id == HUI_SET_FLASH_COMP);
}

/* ---- Persistent 42px Flush Top Command Bar (Semantic Dots, Zero Pill-Soup) ---- */

static void render_top_bar_common(hui_surface_t *s, const hui_state_t *st,
                                  const hui_theme_colors_t *pal, bool is_l0) {
    hui_rect_t bar = {0, 0, HUI_WIDTH, HUI_TOPBAR_H};
    if (is_l0) {
        hui_fill_rect(s, bar, (pal->bg_chrome & 0x00FFFFFFu) | 0xD4000000u);
    } else {
        hui_fill_rect(s, bar, pal->bg_chrome);
    }
    hui_hline(s, 0, HUI_TOPBAR_H - 1, HUI_WIDTH, pal->border);

    /* Left: Flush 2px Mode / MR tag */
    hui_rect_t mode_pill = hui_layout_mode_mr_btn(st);
    char mode_lbl[24];
    hui_str_copy(mode_lbl, (int)sizeof(mode_lbl), hui_shoot_mode_str(st->cam.shoot_mode));
    if (st->cam.active_profile >= 0 && st->cam.active_profile < HUI_PROFILE_COUNT) {
        hui_str_cat(mode_lbl, (int)sizeof(mode_lbl), " · ");
        hui_str_cat(mode_lbl, (int)sizeof(mode_lbl), hui_profile_info(st->cam.active_profile)->code);
    }
    bool mr_lit = (st->modal == HUI_MODAL_PROFILES) || (st->cam.shoot_mode == HUI_MODE_MOVIE) ||
                  (st->cam.active_profile >= 0);
    hui_draw_panel(s, mode_pill, 2, pal->surface_focus, pal->border_bright, 1.0f);
    if (mr_lit) {
        hui_rect_t fil = {mode_pill.x, mode_pill.y + mode_pill.h - 2, mode_pill.w, 2};
        hui_fill_rect(s, fil, pal->accent);
    }
    hui_draw_text_aligned(s, HUI_FONT_LABEL, mode_pill, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, mode_lbl, 1);

    /* Quiet tracked AF Summary */
    char af_s[16], sub_s[20], sum[48];
    hui_setting_format_index(HUI_SET_AF_MODE, st->cam.af_mode_idx, af_s, (int)sizeof(af_s));
    hui_setting_format_index(HUI_SET_SUBJECT_REC, st->cam.subject_rec_idx, sub_s, (int)sizeof(sub_s));
    hui_str_copy(sum, (int)sizeof(sum), af_s);
    if (st->cam.subject_rec_idx == 0) {
        hui_str_cat(sum, (int)sizeof(sum), " · AUTO+");
    } else if (st->cam.subject_rec_idx != 8) {
        hui_str_cat(sum, (int)sizeof(sum), " · ");
        hui_str_cat(sum, (int)sizeof(sum), sub_s);
    }
    int sum_x = mode_pill.x + mode_pill.w + 12;
    int sum_w = hui_text_width(HUI_FONT_LABEL, sum, 1);
    hui_rect_t sum_r = {sum_x, 8, sum_w + 6, 26};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, sum_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, sum, 1);

    /* SpaceTime Semantic Optical Dot + Tracked Text Risk Indicators (ZERO pill-soup!) */
    hui_risk_pill_t pills[4];
    int pcnt = hui_get_active_risk_pills(st, pills, 4);
    for (int i = 0; i < pcnt; ++i) {
        hui_rect_t pr = hui_layout_risk_pill(st, i);
        if (pr.w <= 0) break;
        uint32_t dot_col = pal->text_tertiary;
        uint32_t txt_col = pal->text_second;
        if (pills[i].kind == HUI_RISK_PRECAP) {
            dot_col = pal->amber;
            txt_col = pal->text_primary;
        } else if (pills[i].kind == HUI_RISK_S35) {
            dot_col = pal->red;
            txt_col = pal->text_primary;
        } else if (pills[i].kind == HUI_RISK_OPENGATE) {
            dot_col = pal->teal;
            txt_col = pal->text_primary;
        }
        /* Subtle 6px semantic optical dot + flush tracked text */
        hui_fill_circle(s, (float)(pr.x + 6), (float)(pr.y + pr.h / 2), 3.0f, dot_col);
        hui_rect_t tr = {pr.x + 15, pr.y, pr.w - 15, pr.h};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              txt_col, pills[i].label, 1);
    }

    /* Right: Quiet FIND action */
    hui_rect_t find_r = hui_layout_find_btn();
    bool find_active = (st->modal == HUI_MODAL_FIND);
    if (find_active) {
        hui_draw_panel(s, find_r, 2, pal->surface_focus, pal->border_bright, 1.0f);
        hui_rect_t fil = {find_r.x, find_r.y + find_r.h - 2, find_r.w, 2};
        hui_fill_rect(s, fil, pal->accent);
    }
    hui_draw_icon(s, HUI_ICON_SEARCH, find_r.x + 13, find_r.y + find_r.h / 2, 12,
                  find_active ? pal->accent : pal->text_second);
    hui_rect_t find_t = {find_r.x + 23, find_r.y, find_r.w - 25, find_r.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, find_t, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          find_active ? pal->text_primary : pal->text_second, "FIND", 1);

    /* Right: IBIS semantic sage dot + text */
    bool ibis_on = (st->cam.steadyshot_idx != 0);
    hui_rect_t ibis_r = hui_layout_ibis_btn();
    hui_fill_circle(s, (float)(ibis_r.x + 8), (float)(ibis_r.y + ibis_r.h / 2), 3.0f,
                    ibis_on ? pal->green : pal->text_tertiary);
    hui_rect_t ibis_t = {ibis_r.x + 17, ibis_r.y, ibis_r.w - 17, ibis_r.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, ibis_t, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          ibis_on ? pal->text_second : pal->text_tertiary,
                          ibis_on ? "IBIS" : "OFF", 1);

    /* Hairline vertical separator */
    hui_vline(s, 748, 12, 18, pal->border);

    /* Dual card badges */
    hui_draw_card_badge_pal(s, 756, 13, 1, st->cam.slot[0].rem_stills, st->cam.slot[0].inserted, pal);
    hui_draw_card_badge_pal(s, 816, 13, 2, st->cam.slot[1].rem_stills, st->cam.slot[1].inserted, pal);

    /* Flat battery bar + percentage */
    hui_draw_battery_icon_pal(s, 882, 14, st->cam.battery_pct, pal);
    char batt_s[12];
    hui_int_to_str(st->cam.battery_pct, batt_s, (int)sizeof(batt_s));
    hui_str_cat(batt_s, (int)sizeof(batt_s), "%");
    hui_rect_t batt_r = {918, 8, 42, 26};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, batt_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          st->cam.battery_pct <= 25 ? pal->amber : pal->text_primary, batt_s, 0);

    /* Flush close button (L1-L3) */
    if (!is_l0) {
        hui_rect_t close_r = hui_layout_close_btn();
        hui_draw_panel(s, close_r, 2, pal->surface_lift, pal->border, 1.0f);
        hui_draw_icon(s, HUI_ICON_CLOSE, close_r.x + close_r.w / 2, close_r.y + close_r.h / 2,
                      12, pal->text_second);
    }
}

/* ---- Razor-Clean 2px Architectural Feedback Toast ---- */

static void render_toast(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    if (!st || st->toast_ticks <= 0 || st->toast_text[0] == '\0') return;
    int tw = hui_text_width(HUI_FONT_LABEL, st->toast_text, 1);
    int w = tw + 46;
    if (w < 200) w = 200;
    if (w > 840) w = 840;
    hui_rect_t box = {(HUI_WIDTH - w) / 2, 578, w, 34};
    hui_draw_panel(s, box, 2, pal->toast_bg, pal->border_bright, 1.0f);
    hui_rect_t fil = {box.x, box.y, box.w, 2};
    hui_fill_rect(s, fil, pal->accent);
    hui_fill_circle(s, (float)(box.x + 16), (float)(box.y + box.h / 2 + 1), 3.0f, pal->accent);
    hui_rect_t tr = {box.x + 28, box.y + 1, box.w - 38, box.h - 1};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, st->toast_text, 1);
}

/* ---- Live Physical Dial Legend ---- */

static void render_dial_legend(hui_surface_t *s, const hui_state_t *st,
                               const hui_theme_colors_t *pal, int y) {
    char leg[128];
    hui_format_dial_legend(st, leg, (int)sizeof(leg));
    hui_rect_t r = {16, y, HUI_WIDTH - 32, 22};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_tertiary, leg, 1);
}

/* ---- Zero-Chrome Speed-Edit Plate (SpaceTime floating plate in L0) ---- */

static void render_speed_edit_plate(hui_surface_t *s, const hui_state_t *st,
                                    const hui_theme_colors_t *pal) {
    if (!st || !st->speed_edit_active) return;

    hui_rect_t p = hui_layout_l0_speed_plate();
    hui_draw_panel(s, p, 2, (pal->bg_chrome & 0x00FFFFFFu) | 0xEB000000u, pal->border_bright, 1.0f);

    /* Crisp 2px Hasselblad orange top filament (or spectral for WB!) */
    if (st->speed_edit_setting == HUI_SET_WHITE_BALANCE) {
        hui_draw_spectral_filament(s, p.x + 1, p.y, p.w - 2, 2, 0xE6u, pal->is_night_red);
    } else {
        hui_rect_t top_fil = {p.x, p.y, p.w, 2};
        hui_fill_rect(s, top_fil, pal->accent);
    }

    /* Row 1: Tracked label left + crisp large tabular value right */
    hui_setting_id_t sid = st->speed_edit_setting;
    hui_rect_t lr = {p.x + 18, p.y + 10, 160, 24};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, hui_setting_title(sid), 1);

    char val_s[32];
    hui_setting_format_value(st, sid, val_s, (int)sizeof(val_s));
    hui_rect_t vr = {p.x + 178, p.y + 8, p.w - 196, 28};
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, vr, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, val_s, 0);

    /* Row 2: Inline vernier needle fader */
    hui_rect_t fr = hui_layout_l0_speed_fader();
    hui_draw_vernier_fader(s, fr, setting_norm01(st, sid), setting_is_bipolar(sid),
                           11, true, pal);
}

/* ---- L0 Live View HUD Overlay (3-Mode: Full / Minimal / Clean + Speed-Edit) ---- */

void hui_render_l0_hud(const hui_state_t *st, uint32_t *fb_argb8888) {
    if (!st || !fb_argb8888) return;
    hui_surface_t surf;
    hui_surface_init(&surf, fb_argb8888, HUI_WIDTH, HUI_HEIGHT);
    const hui_theme_colors_t *pal = hui_theme_palette((hui_theme_t)st->cam.theme_idx);

    if (st->l0_mode == HUI_L0_FULL) {
        /* 1. Flush 42px Top Command Bar */
        render_top_bar_common(&surf, st, pal, true);

        /* 2. Compact Live Luminance Histogram corner well (bottom-right above ribbon) */
        if (st->cam.histogram_on) {
            uint8_t bins[48];
            bool s_clip = false, h_clip = false;
            hui_compute_histogram(st, bins, &s_clip, &h_clip);
            hui_rect_t hr = {824, 554, 184, 62};
            hui_draw_histogram(&surf, hr, bins, s_clip, h_clip, true, pal);
        }

        /* 3. Flush 56px Bottom Interactive Exposure Ribbon with 1px spectral seam */
        hui_rect_t rib = {0, HUI_HEIGHT - 56, HUI_WIDTH, 56};
        hui_fill_rect(&surf, rib, (pal->bg_chrome & 0x00FFFFFFu) | 0xDE000000u);
        hui_draw_spectral_filament(&surf, 0, rib.y, HUI_WIDTH, 1, 0xB8u, pal->is_night_red);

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
            if (i > 0) hui_vline(&surf, pr.x, pr.y + 8, pr.h - 16, pal->border);

            hui_rect_t lr = {pr.x + 14, pr.y + 7, pr.w - 20, 14};
            hui_draw_text_aligned(&surf, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                                  pal->text_tertiary, labels[i], 1);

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

            hui_rect_t vr = {pr.x + 14, pr.y + 24, pr.w - 22, 24};
            uint32_t vcol = (i == 3 && !is_movie && st->cam.ev_idx != 15) ? pal->accent : pal->text_primary;
            hui_draw_text_fit(&surf, HUI_FONT_BODY, HUI_FONT_LABEL, vr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              vcol, val, 0);
        }

        /* Right flush MENU cell with 2px orange left filament */
        hui_rect_t menu_r = hui_layout_l0_ribbon_pill(6);
        hui_fill_rect(&surf, menu_r, pal->surface_focus);
        hui_rect_t mfil = {menu_r.x, menu_r.y + 1, 2, menu_r.h - 1};
        hui_fill_rect(&surf, mfil, pal->accent);
        hui_draw_icon(&surf, HUI_ICON_CONTROL, menu_r.x + 28, menu_r.y + menu_r.h / 2, 15, pal->accent);
        hui_rect_t mt = {menu_r.x + 42, menu_r.y, menu_r.w - 50, menu_r.h};
        hui_draw_text_aligned(&surf, HUI_FONT_LABEL, mt, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, "MENU", 2);
    } else if (st->l0_mode == HUI_L0_MINIMAL) {
        /* MINIMAL MODE: Pure open sky + flush 42px bottom exposure hairline strip ONLY */
        hui_rect_t rib = {0, HUI_HEIGHT - 42, HUI_WIDTH, 42};
        hui_fill_rect(&surf, rib, (pal->bg_chrome & 0x00FFFFFFu) | 0xD8000000u);
        hui_draw_spectral_filament(&surf, 0, rib.y, HUI_WIDTH, 1, 0x99u, pal->is_night_red);

        bool is_movie = (st->cam.shoot_mode == HUI_MODE_MOVIE);
        hui_setting_id_t ids[6] = {
            HUI_SET_SHUTTER, HUI_SET_APERTURE, HUI_SET_ISO,
            is_movie ? HUI_SET_AUDIO_GAIN : HUI_SET_EV_COMP,
            HUI_SET_WHITE_BALANCE, HUI_SET_AF_MODE
        };
        for (int i = 0; i < 6; ++i) {
            hui_rect_t pr = {i * 150, rib.y, 150, rib.h};
            if (i > 0) hui_vline(&surf, pr.x, pr.y + 11, 20, pal->border);

            char val[32];
            if (i == 2) {
                char iv[16];
                hui_setting_format_value(st, HUI_SET_ISO, iv, (int)sizeof(iv));
                hui_str_copy(val, (int)sizeof(val), "ISO ");
                hui_str_cat(val, (int)sizeof(val), iv);
            } else if (i == 5) {
                char af_s[12];
                hui_setting_format_index(HUI_SET_AF_MODE, st->cam.af_mode_idx, af_s, (int)sizeof(af_s));
                hui_str_copy(val, (int)sizeof(val), af_s);
                if (st->cam.subject_rec_idx == 0) hui_str_cat(val, (int)sizeof(val), " Auto+");
            } else {
                hui_setting_format_value(st, ids[i], val, (int)sizeof(val));
            }
            uint32_t vcol = (i == 3 && !is_movie && st->cam.ev_idx != 15) ? pal->accent : pal->text_primary;
            hui_draw_text_fit(&surf, HUI_FONT_BODY, HUI_FONT_LABEL, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              vcol, val, 0);
        }

        hui_rect_t menu_r = {904, rib.y, 120, rib.h};
        hui_vline(&surf, menu_r.x, menu_r.y + 1, menu_r.h - 1, pal->accent);
        hui_draw_text_aligned(&surf, HUI_FONT_LABEL, menu_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_second, "MENU", 2);
    }
    /* HUI_L0_CLEAN: 100% unobstructed viewfinder (still shows Speed-Edit Plate if active!) */

    /* Zero-Chrome Speed-Edit Plate works across Full, Minimal, AND Clean */
    render_speed_edit_plate(&surf, st, pal);

    render_toast(&surf, st, pal);
}

/* ---- Flush 52px SpaceTime Top-Filament Bottom Tab Bar ---- */

static void render_bottom_dock(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t dock = {0, HUI_DOCK_Y, HUI_WIDTH, HUI_DOCK_H};
    hui_fill_rect(s, dock, pal->bg_chrome);
    hui_hline(s, 0, HUI_DOCK_Y, HUI_WIDTH, pal->border);

    static const hui_icon_id_t tab_icons[HUI_TAB_COUNT] = {
        HUI_ICON_CONTROL, HUI_ICON_CAPTURE, HUI_ICON_FOCUS, HUI_ICON_VIDEO, HUI_ICON_SYSTEM
    };

    for (int i = 0; i < HUI_TAB_COUNT; ++i) {
        hui_rect_t tr = hui_layout_dock_tab(i);
        bool active = (st->active_tab == (hui_tab_t)i);

        if (active) {
            hui_fill_rect(s, tr, pal->surface_focus);
            /* Crisp 2px Hasselblad shutter-orange top-edge filament */
            hui_rect_t ind = {tr.x, HUI_DOCK_Y, tr.w, 2};
            hui_fill_rect(s, ind, pal->accent);
        }
        if (i > 0) {
            hui_vline(s, tr.x, HUI_DOCK_Y + 10, HUI_DOCK_H - 20, pal->border_subtle);
        }

        uint32_t icon_col = active ? pal->accent : pal->text_tertiary;
        uint32_t text_col = active ? pal->text_primary : pal->text_second;

        hui_draw_icon(s, tab_icons[i], tr.x + tr.w / 2, tr.y + 18, 16, icon_col);

        hui_rect_t lbl_r = {tr.x, tr.y + 32, tr.w, 16};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, lbl_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              text_col, hui_tab_name((hui_tab_t)i), 2);
    }
}

/* ---- Inline Tile Micro-Visualizations (Vernier Faders & Slim Architectural Audio VU) ---- */

static void render_audio_meter_bars(hui_surface_t *s, int x, int y, int w, int lvl_l, int lvl_r,
                                    const hui_theme_colors_t *pal) {
    const char *ch[2] = {"L", "R"};
    int lvls[2] = { hui_clampi(lvl_l, 0, 100), hui_clampi(lvl_r, 0, 100) };
    int segs = 22;
    int bx = x + 16;
    int bw = w - 16;
    int gap = 2;
    int sw = (bw - gap * (segs - 1)) / segs;

    for (int row = 0; row < 2; ++row) {
        int ry = y + row * 14;
        hui_rect_t lr = {x, ry - 2, 12, 12};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, ch[row], 0);
        int lit_segs = (lvls[row] * segs + 50) / 100;
        for (int i = 0; i < segs; ++i) {
            hui_rect_t seg = {bx + i * (sw + gap), ry, sw, 6};
            uint32_t col = pal->surface_well;
            if (i < lit_segs) {
                if (i >= 19) col = pal->red;
                else if (i >= 15) col = pal->amber;
                else col = pal->green;
            }
            hui_fill_rect(s, seg, col);
        }
    }

    /* Hairline -12 / -6 / 0 dB scale ticks */
    int ty = y + 28;
    hui_rect_t t1 = {bx + (bw * 40) / 100 - 16, ty, 32, 14};
    hui_rect_t t2 = {bx + (bw * 72) / 100 - 16, ty, 32, 14};
    hui_rect_t t3 = {bx + bw - 24, ty, 24, 14};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, t1, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_tertiary, "-12", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, t2, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_tertiary, "-6",  0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, t3, HUI_ALIGN_RIGHT,  HUI_VALIGN_MIDDLE, pal->text_tertiary, "0",   0);
}

/* ---- L1 Architectural Tile Renderer (2px Radius, Top-Edge Orange Filament) ---- */

static void render_tile(hui_surface_t *s, const hui_state_t *st, hui_tab_t tab,
                        int tile_idx, const hui_theme_colors_t *pal) {
    hui_rect_t r = hui_layout_tile(tab, tile_idx);
    hui_setting_id_t id = hui_tab_tile_setting_ex(st, tab, tile_idx);

    bool focused = (st->focused_tile == tile_idx);
    bool pressed = (st->pressed_tile == tile_idx);

    uint32_t bg = pressed ? pal->surface_press :
                  focused ? pal->surface_focus : pal->surface;
    uint32_t bd = focused ? pal->border_bright : pal->border;

    hui_draw_panel(s, r, 2, bg, bd, 1.0f);

    /* Signature SpaceTime × Hasselblad full-width 2px top-edge filament on focused tile */
    if (focused) {
        hui_rect_t fil = {r.x, r.y, r.w, 2};
        hui_fill_rect(s, fil, pal->accent);
    }

    /* Title */
    const char *title = hui_setting_title(id);
    if (tab == HUI_TAB_CONTROL && id == HUI_SET_AF_MODE) {
        title = (st->cam.shoot_mode == HUI_MODE_MOVIE) ? "MONITOR / FOCUS" : "FOCUS QUICK";
    }
    hui_rect_t title_r = {r.x + 20, r.y + 18, r.w - 88, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, title_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          focused ? pal->text_primary : pal->text_second, title, 1);

    /* Top-right icon + subtle drill-in chevron › */
    bool has_depth = (hui_setting_l3_sheet(id) != HUI_L3_NONE) ||
                     (id == HUI_SET_PROFILES_MR || id == HUI_SET_STORAGE_INFO ||
                      id == HUI_SET_ISO || id == HUI_SET_EV_COMP ||
                      id == HUI_SET_WHITE_BALANCE || id == HUI_SET_DRIVE_MODE);
    int icon_x = has_depth ? (r.x + r.w - 44) : (r.x + r.w - 28);
    hui_draw_icon(s, tile_icon_for_setting(id), icon_x, r.y + 28, 16,
                  focused ? pal->accent : pal->text_tertiary);
    if (has_depth) {
        hui_rect_t chev_r = {r.x + r.w - 28, r.y + 16, 16, 24};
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

    int val_y = has_micro ? (r.y + (r.h > 230 ? 64 : 52))
                          : (r.y + (r.h > 230 ? 92 : 76));
    int val_h = has_micro ? 54 : 66;
    hui_rect_t val_r = {r.x + 20, val_y, r.w - 40, val_h};

    hui_draw_text_fit(s, HUI_FONT_VALUE_LG, HUI_FONT_VALUE_MD,
                      val_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                      pal->text_primary, val_s, 0);

    /* Inline Vernier Needle Faders & Slim Audio VU Meter */
    if (id == HUI_SET_EV_COMP) {
        hui_rect_t fr = {r.x + 20, r.y + 150, r.w - 40, 22};
        hui_draw_vernier_fader(s, fr, setting_norm01(st, HUI_SET_EV_COMP), true, 11, focused || (st->cam.ev_idx != 15), pal);
        hui_rect_t l0 = {fr.x, fr.y + 22, 28, 14};
        hui_rect_t l1 = {fr.x + fr.w / 2 - 14, fr.y + 22, 28, 14};
        hui_rect_t l2 = {fr.x + fr.w - 28, fr.y + 22, 28, 14};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, l0, HUI_ALIGN_LEFT,   HUI_VALIGN_MIDDLE, pal->text_tertiary, "-5", 0);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, l1, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_second,   "0",  0);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, l2, HUI_ALIGN_RIGHT,  HUI_VALIGN_MIDDLE, pal->text_tertiary, "+5", 0);
    } else if (id == HUI_SET_AUDIO_GAIN) {
        render_audio_meter_bars(s, r.x + 20, r.y + 144, r.w - 40,
                                st->cam.audio_level_l, st->cam.audio_level_r, pal);
    } else if (id == HUI_SET_TRACKING_SENS) {
        hui_rect_t fr = {r.x + 20, r.y + 156, r.w - 40, 22};
        hui_draw_vernier_fader(s, fr, setting_norm01(st, HUI_SET_TRACKING_SENS), false, 5, true, pal);
    } else if (id == HUI_SET_BRIGHTNESS) {
        hui_rect_t fr = {r.x + 20, r.y + 132, r.w - 40, 22};
        hui_draw_vernier_fader(s, fr, setting_norm01(st, HUI_SET_BRIGHTNESS), true, 5, true, pal);
    }

    /* Footer sublabel */
    char sub_s[56];
    hui_setting_format_sublabel(st, id, sub_s, (int)sizeof(sub_s));
    bool scrubbable = (id != HUI_SET_STORAGE_INFO && id != HUI_SET_PROFILES_MR &&
                       id != HUI_SET_CONTROLS_DIALS && id != HUI_SET_CONNECTIVITY &&
                       id != HUI_SET_CAMERA_SAFETY);
    int sub_w = (focused && scrubbable) ? (r.w - 92) : (r.w - 40);
    hui_rect_t sub_r = {r.x + 20, r.y + r.h - 32, sub_w, 18};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, sub_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_tertiary, sub_s, 0);

    if (focused && scrubbable) {
        hui_rect_t cue = {r.x + r.w - 64, r.y + r.h - 32, 46, 18};
        hui_draw_panel(s, cue, 2, pal->surface_well, pal->border_bright, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, cue, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->accent, "DIAL", 1);
    }
}

/* ---- System Bottom Flush Return-to-Stock Action Strip ---- */

static void render_system_action_strip(hui_surface_t *s, const hui_state_t *st,
                                       const hui_theme_colors_t *pal) {
    hui_rect_t strip = {17, 519, 990, 58};
    bool focused = (st->focused_tile == 6);
    hui_draw_panel(s, strip, 2,
                   focused ? pal->surface_focus : pal->surface,
                   focused ? pal->border_bright : pal->border, 1.0f);
    if (focused) {
        hui_rect_t fil = {strip.x, strip.y, strip.w, 2};
        hui_fill_rect(s, fil, pal->accent);
    }

    hui_rect_t meta = {36, 530, 260, 36};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, meta, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "SONY α1 II  ·  HUI VER. 4.00", 1);

    /* Semantic sage dot + RAM-ONLY RO SAFE indicator (zero heavy green pill border!) */
    hui_fill_circle(s, 294.0f, 548.0f, 3.0f, pal->green);
    hui_rect_t safe_txt = {304, 530, 200, 36};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, safe_txt, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->green, "RAM-ONLY · RO SAFE", 1);

    hui_rect_t btn = hui_layout_system_exit_btn();
    hui_draw_panel(s, btn, 2,
                   focused ? pal->accent : pal->surface_focus,
                   focused ? pal->accent : pal->border_bright, 1.0f);
    hui_draw_icon(s, HUI_ICON_EXIT, btn.x + 20, btn.y + btn.h / 2, 15, pal->text_primary);
    hui_rect_t lbl = {btn.x + 36, btn.y, btn.w - 44, btn.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lbl, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, "RETURN TO STOCK SONY UI", 1);
}

/* ---- Flush Modal Sub-Header (Shared by L2, L3, MR, FIND, Storage) ---- */

static void render_modal_header(hui_surface_t *s, const hui_theme_colors_t *pal,
                                const char *back_label, bool wide_back,
                                const char *title, const char *subtitle,
                                bool show_more) {
    hui_rect_t hdr = {0, HUI_CANVAS_Y, HUI_WIDTH, 56};
    hui_fill_rect(s, hdr, pal->bg_chrome);
    hui_hline(s, 0, HUI_CANVAS_Y + 56, HUI_WIDTH, pal->border);

    hui_rect_t back = wide_back ? hui_layout_l3_breadcrumb_btn() : hui_layout_picker_back_btn();
    hui_draw_panel(s, back, 2, pal->surface, pal->border_bright, 1.0f);
    hui_draw_icon(s, HUI_ICON_BACK, back.x + 18, back.y + back.h / 2, 11, pal->text_primary);
    hui_rect_t back_lbl = {back.x + 26, back.y, back.w - 34, back.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, back_lbl,
                          wide_back ? HUI_ALIGN_LEFT : HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, back_label, wide_back ? 0 : 2);

    int tx0 = wide_back ? 264 : 170;
    int tx1 = show_more ? 742 : 870;
    hui_rect_t tr = {tx0, HUI_CANVAS_Y + 8, tx1 - tx0, 22};
    hui_draw_text_aligned(s, HUI_FONT_BODY, tr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, title, 1);

    if (subtitle && *subtitle) {
        hui_rect_t sr = {tx0, HUI_CANVAS_Y + 32, tx1 - tx0, 18};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, sr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, subtitle, 1);
    }

    if (show_more) {
        hui_rect_t more = hui_layout_picker_more_btn();
        hui_draw_panel(s, more, 2, pal->surface, pal->border_bright, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, more, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, "MORE  ›", 1);
    }

    hui_rect_t done = hui_layout_picker_done_btn();
    hui_draw_panel(s, done, 2, pal->accent, pal->accent, 0.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, done, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, "DONE", 2);
}

/* ---- Inline Sub-Controls Bar (Architectural 2px Hairline Cells) ---- */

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

        hui_draw_panel(s, cr, 2,
                       lit ? pal->surface_focus : pal->surface,
                       lit ? pal->border_bright : pal->border, 1.0f);
        if (lit) {
            hui_rect_t fil = {cr.x, cr.y, cr.w, 2};
            hui_fill_rect(s, fil, pal->accent);
        }

        hui_rect_t lr = {cr.x + 18, cr.y + 12, cr.w - 96, 18};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_second, ctrls[i].label, 1);

        if (is_tog) {
            hui_draw_toggle_pill_pal(s, cr.x + cr.w - 82, cr.y + 30, val != 0, pal);
            hui_rect_t vr = {cr.x + 18, cr.y + 38, cr.w - 110, 30};
            hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, vr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                                  val ? pal->text_primary : pal->text_second,
                                  val ? "On" : "Off", 0);
        } else {
            char vs[32];
            hui_setting_format_index(sid, val, vs, (int)sizeof(vs));
            hui_rect_t vr = {cr.x + 18, cr.y + 38, cr.w - 72, 30};
            hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, vr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, vs, 0);
            hui_rect_t ar = {cr.x + cr.w - 40, cr.y + 36, 24, 30};
            hui_draw_text_aligned(s, HUI_FONT_BODY, ar, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                  pal->accent, "›", 0);
        }
    }
}

/* ---- Precision Vernier Scale Track Helper ---- */

static void render_scale_ruler(hui_surface_t *s, const hui_state_t *st,
                               hui_setting_id_t scale_id, hui_rect_t track,
                               bool show_spectral, const hui_theme_colors_t *pal) {
    hui_draw_panel(s, track, 2, pal->surface_well, pal->border, 1.0f);
    if (show_spectral) {
        hui_draw_spectral_filament(s, track.x + 1, track.y, track.w - 2, 1, 0xCCu, pal->is_night_red);
    }

    int count = hui_setting_count(scale_id);
    int cur_val = hui_setting_get(st, scale_id);
    int step_px = hui_layout_scale_step_px(scale_id);
    int stride = hui_setting_major_stride(scale_id);
    int center_x = track.x + track.w / 2;
    int sub_px = st->dragging_scale ? st->drag_px_accum : 0;

    hui_rect_t clip_r = {track.x + 8, track.y + 4, track.w - 16, track.h - 8};
    hui_set_clip(s, clip_r);

    int base_y = track.y + 98;
    hui_hline(s, track.x + 14, base_y, track.w - 28, pal->border_subtle);

    for (int i = 0; i < count; ++i) {
        int tx = center_x + (i - cur_val) * step_px + sub_px;
        if (tx < track.x - 60 || tx > track.x + track.w + 60) continue;

        bool is_cur = (i == cur_val);
        bool is_major = (i % stride == 0) || (i == 0) || (i == count - 1);
        if (scale_id == HUI_SET_ISO) {
            is_major = (i == 0) || (i >= 4 && (i - 4) % 3 == 0);
        }

        bool is_base_iso = (scale_id == HUI_SET_ISO &&
                            st->cam.picture_prof_idx == 1 &&
                            (i == 13 || i == 18));

        int th = is_major ? 44 : (is_base_iso ? 36 : 22);
        int ty = base_y - th;
        uint32_t col = is_cur ? pal->accent :
                       is_base_iso ? pal->teal :
                       is_major ? pal->text_second : pal->border_bright;
        int tw = is_cur ? 2 : 1;

        hui_rect_t tick = {tx - tw / 2, ty, tw, th};
        hui_fill_rect(s, tick, col);

        if (is_base_iso && tx >= track.x + 40 && tx <= track.x + track.w - 40) {
            hui_rect_t br = {tx - 24, track.y + 20, 48, 16};
            hui_draw_text_aligned(s, HUI_FONT_LABEL, br, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->teal, "BASE", 1);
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

    /* Razor-sharp 2px vernier center needle + minimal top pointer */
    hui_rect_t needle = {center_x - 1, track.y + 16, 2, 88};
    hui_fill_rect(s, needle, pal->accent);
    hui_fill_triangle_aa(s,
                         (float)(center_x - 7), (float)(track.y + 6),
                         (float)(center_x + 7), (float)(track.y + 6),
                         (float)center_x,       (float)(track.y + 16),
                         pal->accent);
}

/* ---- L2 White Balance Unified Kelvin + 2D A-B / G-M Tint Pad (Spectral Filament!) ---- */

static void render_picker_wb(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal, "BACK", false, "WHITE BALANCE",
                        "KELVIN SCALE · 2D A–B / G–M TINT · AWB PRIORITY", false);

    /* Left: Hero Kelvin + Tint coordinate */
    char val_s[32], shift_s[24];
    hui_setting_format_value(st, HUI_SET_WHITE_BALANCE, val_s, (int)sizeof(val_s));
    hui_format_wb_shift(st, shift_s, (int)sizeof(shift_s));

    hui_rect_t hero_r = {24, 118, 420, 62};
    hui_draw_text_aligned(s, HUI_FONT_VALUE_LG, hero_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, val_s, 0);

    hui_rect_t sh_pill = {524, 134, 156, 30};
    hui_draw_panel(s, sh_pill, 2, pal->surface, pal->border_bright, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, sh_pill, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          (st->cam.wb_shift_ab != 0 || st->cam.wb_shift_gm != 0) ? pal->accent : pal->text_second,
                          shift_s, 1);

    /* Left: Kelvin Scale Ruler with 1px prismatic spectral top filament */
    render_scale_ruler(s, st, HUI_SET_WB_KELVIN, hui_layout_wb_scale_track(), true, pal);

    /* Left: - / Presets / + */
    hui_rect_t minus_r = hui_layout_wb_minus_btn();
    hui_rect_t plus_r  = hui_layout_wb_plus_btn();
    hui_draw_panel(s, minus_r, 2, pal->surface, pal->border_bright, 1.0f);
    hui_draw_panel(s, plus_r,  2, pal->surface, pal->border_bright, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, minus_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_primary, "–", 0);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, plus_r,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_primary, "+", 0);

    hui_preset_item_t presets[HUI_MAX_PRESETS];
    int pcnt = hui_setting_get_presets(HUI_SET_WB_KELVIN, presets, HUI_MAX_PRESETS);
    for (int i = 0; i < pcnt; ++i) {
        hui_rect_t pr = hui_layout_wb_preset_btn(i, pcnt);
        bool active = (st->cam.wb_mode_idx == 6 && st->cam.wb_kelvin_idx == presets[i].value_idx);
        hui_draw_panel(s, pr, 2, active ? pal->surface_focus : pal->surface,
                       active ? pal->border_bright : pal->border, 1.0f);
        if (active) {
            hui_rect_t fil = {pr.x, pr.y, pr.w, 2};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_aligned(s, HUI_FONT_LABEL, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, presets[i].label, 0);
    }

    /* Right: Interactive 2D A-B / G-M Tint Pad Card with 2px prismatic spectral filament! */
    hui_rect_t pad_card = {696, 118, 304, 304};
    hui_draw_panel(s, pad_card, 2, pal->surface, pal->border, 1.0f);
    hui_draw_spectral_filament(s, pad_card.x + 1, pad_card.y, pad_card.w - 2, 2, 0xD8u, pal->is_night_red);

    hui_rect_t pt = {pad_card.x + 16, pad_card.y + 10, pad_card.w - 32, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, pt, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_second, "2D  A–B / G–M  TINT PAD", 1);

    hui_rect_t pad = hui_layout_wb_tint_pad();
    hui_draw_panel(s, pad, 2, pal->surface_well, pal->border_bright, 1.0f);

    if (!pal->is_night_red) {
        int hw = pad.w / 2, hh = pad.h / 2;
        hui_rect_t q_tl = {pad.x + 1,  pad.y + 1,  hw - 1, hh - 1};
        hui_rect_t q_tr = {pad.x + hw, pad.y + 1,  hw - 1, hh - 1};
        hui_rect_t q_bl = {pad.x + 1,  pad.y + hh, hw - 1, hh - 1};
        hui_rect_t q_br = {pad.x + hw, pad.y + hh, hw - 1, hh - 1};
        hui_fill_rect(s, q_tl, 0x162E8B99u);
        hui_fill_rect(s, q_tr, 0x16998A2Eu);
        hui_fill_rect(s, q_bl, 0x166B3FA0u);
        hui_fill_rect(s, q_br, 0x16C45A3Bu);
    }

    for (int i = 1; i < 4; ++i) {
        int gx = pad.x + (pad.w * i) / 4;
        int gy = pad.y + (pad.h * i) / 4;
        uint32_t gc = (i == 2) ? pal->border_bright : pal->border_subtle;
        hui_vline(s, gx, pad.y + 2, pad.h - 4, gc);
        hui_hline(s, pad.x + 2, gy, pad.w - 4, gc);
    }

    hui_rect_t lg = {pad.x + pad.w / 2 - 12, pad.y + 4, 24, 16};
    hui_rect_t lm = {pad.x + pad.w / 2 - 12, pad.y + pad.h - 20, 24, 16};
    hui_rect_t lb = {pad.x + 6, pad.y + pad.h / 2 - 8, 18, 16};
    hui_rect_t la = {pad.x + pad.w - 24, pad.y + pad.h / 2 - 8, 18, 16};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lg, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->green, "G", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lm, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->red,   "M", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lb, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->teal,  "B", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, la, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->amber, "A", 0);

    float dot_x = (float)pad.x + 0.5f * (float)pad.w + ((float)st->cam.wb_shift_ab / 14.0f) * ((float)pad.w * 0.44f);
    float dot_y = (float)pad.y + 0.5f * (float)pad.h - ((float)st->cam.wb_shift_gm / 14.0f) * ((float)pad.h * 0.44f);
    /* Crisp crosshair hairlines intersecting dot */
    hui_hline(s, pad.x + 2, (int)(dot_y + 0.5f), pad.w - 4, (pal->accent & 0x00FFFFFFu) | 0x44000000u);
    hui_vline(s, (int)(dot_x + 0.5f), pad.y + 2, pad.h - 4, (pal->accent & 0x00FFFFFFu) | 0x44000000u);
    hui_fill_circle(s, dot_x, dot_y, 7.0f, pal->accent);
    hui_fill_circle(s, dot_x, dot_y, 2.5f, pal->text_primary);

    hui_rect_t cr = {pad_card.x + 18, 388, 180, 26};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, cr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, shift_s, 1);

    hui_rect_t rst = hui_layout_wb_tint_reset_btn();
    hui_draw_panel(s, rst, 2, pal->surface_focus, pal->border_bright, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, rst, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_second, "RESET", 1);

    /* Bottom Row 1: WB Mode architectural cells */
    hui_option_item_t modes[8];
    int mcnt = hui_setting_get_options(HUI_SET_WHITE_BALANCE, modes, 8);
    for (int i = 0; i < mcnt; ++i) {
        hui_rect_t mr = hui_layout_picker_wb_mode_btn(i, mcnt);
        bool active = (st->cam.wb_mode_idx == i);
        hui_draw_panel(s, mr, 2, active ? pal->surface_focus : pal->surface,
                       active ? pal->border_bright : pal->border, 1.0f);
        if (active) {
            hui_rect_t fil = {mr.x, mr.y, mr.w, 2};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_aligned(s, HUI_FONT_LABEL, mr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, modes[i].title, 0);
    }

    /* Bottom Row 2: AWB Priority */
    hui_rect_t ap_lbl = {24, 526, 196, 46};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, ap_lbl, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "AWB PRIORITY", 1);
    const char *ap_names[3] = {"Standard", "Ambience", "White"};
    for (int i = 0; i < 3; ++i) {
        hui_rect_t br = hui_layout_wb_awb_prio_btn(i);
        bool active = (st->cam.awb_priority_idx == i);
        hui_draw_panel(s, br, 2, active ? pal->surface_focus : pal->surface,
                       active ? pal->border_bright : pal->border, 1.0f);
        if (active) {
            hui_rect_t fil = {br.x, br.y + br.h - 2, br.w, 2};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_aligned(s, HUI_FONT_LABEL, br, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, ap_names[i], 0);
    }

    render_dial_legend(s, st, pal, 646);
}

/* ---- L2 Precision Scale Picker (with Live Histogram in EV Comp!) ---- */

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

    char val_s[40];
    hui_setting_format_value(st, setting, val_s, (int)sizeof(val_s));
    if (setting == HUI_SET_BRIGHTNESS) {
        hui_setting_format_index(HUI_SET_BRIGHTNESS, st->cam.brightness_idx, val_s, (int)sizeof(val_s));
    }

    if (setting == HUI_SET_EV_COMP) {
        /* Left: Hero EV Readout + clip status | Right: Live Continuous Luminance Histogram */
        hui_rect_t hero_r = {32, 118, 360, 56};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_LG, hero_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, val_s, 1);

        uint8_t bins[48];
        bool s_clip = false, h_clip = false;
        hui_compute_histogram(st, bins, &s_clip, &h_clip);

        /* Live shadow/highlight clip indicators beneath EV value */
        hui_fill_circle(s, 38.0f, 194.0f, 3.0f, s_clip ? pal->teal : pal->border_bright);
        hui_rect_t stxt = {48, 184, 130, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, stxt, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              s_clip ? pal->teal : pal->text_tertiary,
                              s_clip ? "SHADOW CLIP" : "SHADOWS OK", 1);

        hui_fill_circle(s, 194.0f, 194.0f, 3.0f, h_clip ? pal->red : pal->border_bright);
        hui_rect_t htxt = {204, 184, 150, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, htxt, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              h_clip ? pal->red : pal->text_tertiary,
                              h_clip ? "HIGHLIGHT CLIP" : "HIGHLIGHTS OK", 1);

        hui_rect_t hist_r = {540, 114, 452, 96};
        hui_draw_histogram(s, hist_r, bins, s_clip, h_clip, true, pal);
    } else if (setting == HUI_SET_AUDIO_GAIN) {
        hui_rect_t hero_r = {32, 126, 240, 62};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_LG, hero_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, val_s, 1);
        render_audio_meter_bars(s, 300, 138, 692, st->cam.audio_level_l, st->cam.audio_level_r, pal);
    } else {
        hui_rect_t hero_r = {120, 122, HUI_WIDTH - 240, 62};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_LG, hero_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, val_s, 1);
        hui_rect_t underline = {(HUI_WIDTH - 52) / 2, 192, 52, 2};
        hui_fill_rect(s, underline, pal->accent);
    }

    render_scale_ruler(s, st, setting, hui_layout_picker_scale_track(), false, pal);

    /* Minus / Presets / Plus (architectural 2px cells) */
    hui_rect_t minus_r = hui_layout_picker_minus_btn();
    hui_rect_t plus_r  = hui_layout_picker_plus_btn();
    hui_draw_panel(s, minus_r, 2, pal->surface, pal->border_bright, 1.0f);
    hui_draw_panel(s, plus_r,  2, pal->surface, pal->border_bright, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, minus_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_primary, "–", 0);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, plus_r,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_primary, "+", 0);

    hui_preset_item_t presets[HUI_MAX_PRESETS];
    int pcount = hui_setting_get_presets(setting, presets, HUI_MAX_PRESETS);
    int cur_val = hui_setting_get(st, setting);
    for (int i = 0; i < pcount; ++i) {
        hui_rect_t pr = hui_layout_picker_preset_btn(i, pcount);
        bool active = (cur_val == presets[i].value_idx);
        hui_draw_panel(s, pr, 2, active ? pal->surface_focus : pal->surface,
                       active ? pal->border_bright : pal->border, 1.0f);
        if (active) {
            hui_rect_t fil = {pr.x, pr.y, pr.w, 2};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_aligned(s, HUI_FONT_BODY, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, presets[i].label, 0);
    }

    render_inline_ctrls(s, st, setting, pal);
    render_dial_legend(s, st, pal, 646);
}

/* ---- L2 Discrete Option Grid (2px Architectural Cells + Semantic Conflict Dots) ---- */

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

        uint32_t fill = selected ? pal->surface_focus :
                        conflict ? pal->surface_well :
                        focused  ? pal->surface_lift : pal->surface;
        uint32_t bd   = (selected || focused) ? pal->border_bright :
                        conflict ? pal->border_subtle : pal->border;

        hui_draw_panel(s, r, 2, fill, bd, 1.0f);

        if (selected) {
            /* Signature 2px orange top filament */
            hui_rect_t fil = {r.x, r.y, r.w, 2};
            hui_fill_rect(s, fil, pal->accent);
            /* Crisp 6px active optical indicator dot top-right */
            hui_fill_circle(s, (float)(r.x + r.w - 20), (float)(r.y + 20), 4.0f, pal->accent);
        } else if (conflict) {
            /* Calm SpaceTime semantic warm dot + tracked conflict reason (no chunky border!) */
            int cw = hui_text_width(HUI_FONT_LABEL, conflict_why, 0);
            int cx = r.x + r.w - cw - 16;
            hui_fill_circle(s, (float)(cx - 10), (float)(r.y + 20), 3.0f, pal->amber);
            hui_rect_t cb = {cx, r.y + 10, cw + 4, 20};
            hui_draw_text_aligned(s, HUI_FONT_LABEL, cb, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                                  pal->amber, conflict_why, 0);
        }

        int mid = r.y + r.h / 2;
        hui_rect_t tr = {r.x + 20, mid - 24, r.w - 56, 30};
        hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY,
                          tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          conflict ? pal->text_tertiary : pal->text_primary,
                          items[i].title, 0);

        hui_rect_t dr = {r.x + 20, mid + 8, r.w - 36, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, dr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              selected ? pal->text_second :
                              conflict ? pal->text_tertiary : pal->text_second,
                              items[i].desc, 0);
    }

    if (has_inline) {
        render_inline_ctrls(s, st, setting, pal);
    }

    render_dial_legend(s, st, pal, 646);
}

/* ---- L2 Read-Only Storage & Dual-Slot Routing Modal ---- */

static void render_slot_card(hui_surface_t *s, hui_rect_t r, int slot_num,
                             const hui_card_slot_t *slot, const hui_theme_colors_t *pal) {
    hui_draw_panel(s, r, 2, pal->surface, pal->border, 1.0f);

    hui_rect_t hr = {r.x + 22, r.y + 18, 120, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, hr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, slot_num == 1 ? "SLOT 1" : "SLOT 2", 2);

    bool ok = slot->inserted && slot->healthy;
    hui_fill_circle(s, (float)(r.x + r.w - 86), (float)(r.y + 28), 3.0f, ok ? pal->green : pal->amber);
    hui_rect_t badge = {r.x + r.w - 76, r.y + 18, 60, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, badge, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          ok ? pal->green : pal->amber,
                          slot->inserted ? (slot->healthy ? "READY" : "CHECK") : "EMPTY", 1);

    hui_rect_t mt = {r.x + 22, r.y + 52, r.w - 44, 34};
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, mt, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, slot->inserted ? slot->media_type : "No Card", 0);

    char cap_s[48], pct_s[12];
    hui_int_to_str(slot->free_pct, pct_s, (int)sizeof(pct_s));
    hui_str_copy(cap_s, (int)sizeof(cap_s), slot->capacity_gb);
    hui_str_cat(cap_s, (int)sizeof(cap_s), "  ·  ");
    hui_str_cat(cap_s, (int)sizeof(cap_s), pct_s);
    hui_str_cat(cap_s, (int)sizeof(cap_s), "% FREE");
    hui_rect_t cr = {r.x + 22, r.y + 94, r.w - 44, 22};
    hui_draw_text_aligned(s, HUI_FONT_BODY, cr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, cap_s, 0);

    /* Slim architectural 6px capacity bar */
    int bar_w = r.w - 44;
    hui_rect_t bar_bg = {r.x + 22, r.y + 130, bar_w, 6};
    hui_fill_rect(s, bar_bg, pal->surface_well);
    int used_pct = 100 - hui_clampi(slot->free_pct, 0, 100);
    int fill_w = (bar_w * used_pct) / 100;
    if (fill_w < 8 && used_pct > 0) fill_w = 8;
    if (fill_w > 0) {
        hui_rect_t bar_fg = {r.x + 22, r.y + 130, fill_w, 6};
        hui_fill_rect(s, bar_fg, used_pct > 85 ? pal->amber : pal->accent);
    }

    hui_hline(s, r.x + 22, r.y + 158, r.w - 44, pal->border_subtle);

    char stills_s[32], vid_s[32];
    hui_int_to_str(slot->rem_stills, stills_s, (int)sizeof(stills_s));
    hui_str_cat(stills_s, (int)sizeof(stills_s), " RAW");
    hui_int_to_str(slot->rem_video_min, vid_s, (int)sizeof(vid_s));
    hui_str_cat(vid_s, (int)sizeof(vid_s), " MIN");

    hui_rect_t m1_l = {r.x + 22, r.y + 178, 210, 24};
    hui_rect_t m1_v = {r.x + r.w - 182, r.y + 178, 160, 24};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, m1_l, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE, pal->text_tertiary, "STILLS REMAINING", 1);
    hui_draw_text_aligned(s, HUI_FONT_BODY,  m1_v, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->text_primary, stills_s, 0);

    hui_rect_t m2_l = {r.x + 22, r.y + 216, 210, 24};
    hui_rect_t m2_v = {r.x + r.w - 182, r.y + 216, 160, 24};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, m2_l, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE, pal->text_tertiary, "VIDEO REMAINING", 1);
    hui_draw_text_aligned(s, HUI_FONT_BODY,  m2_v, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->text_primary, vid_s, 0);
}

static void render_storage_readonly_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal, "BACK", false, "STORAGE & DUAL-SLOT ROUTING",
                        "READ-ONLY MEDIA TELEMETRY · ZERO FORMAT CALLS", false);

    hui_rect_t c1 = {32,  120, 477, 282};
    hui_rect_t c2 = {515, 120, 477, 282};
    render_slot_card(s, c1, 1, &st->cam.slot[0], pal);
    render_slot_card(s, c2, 2, &st->cam.slot[1], pal);

    hui_rect_t rt = hui_layout_storage_routing_btn();
    hui_draw_panel(s, rt, 2, pal->surface, pal->border_bright, 1.0f);
    hui_rect_t rl = {rt.x + 22, rt.y, 260, rt.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, rl, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "DUAL-SLOT RECORDING MODE", 1);
    char route_s[32];
    hui_setting_format_index(HUI_SET_DUAL_SLOT_MODE, st->cam.dual_slot_mode_idx, route_s, (int)sizeof(route_s));
    hui_rect_t rv = {rt.x + 320, rt.y, 598, rt.h};
    hui_draw_text_aligned(s, HUI_FONT_BODY, rv, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, route_s, 0);
    hui_rect_t ra = {rt.x + rt.w - 32, rt.y, 20, rt.h};
    hui_draw_text_aligned(s, HUI_FONT_BODY, ra, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->accent, "›", 0);

    hui_rect_t banner = {32, 496, 960, 114};
    hui_draw_panel(s, banner, 2, pal->amber_bg, pal->border_bright, 1.0f);
    hui_rect_t lfil = {banner.x, banner.y, 2, banner.h};
    hui_fill_rect(s, lfil, pal->amber);
    hui_draw_icon(s, HUI_ICON_LOCK, banner.x + 38, banner.y + 57, 24, pal->amber);

    hui_rect_t b_title = {banner.x + 74, banner.y + 20, banner.w - 96, 26};
    hui_draw_text_aligned(s, HUI_FONT_BODY, b_title, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->amber, "READ-ONLY CARD STATUS — FORMAT VIA SONY STOCK MENU", 0);
    hui_rect_t b_sub1 = {banner.x + 74, banner.y + 54, banner.w - 96, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, b_sub1, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary,
                          "Card format & partition tools are strictly unreachable in HUI (AGENTS.md safety).", 0);
    hui_rect_t b_sub2 = {banner.x + 74, banner.y + 78, banner.w - 96, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, b_sub2, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second,
                          "Use SYSTEM -> RETURN TO STOCK SONY UI to format cards safely via Sony firmware.", 0);

    render_dial_legend(s, st, pal, 646);
}

/* ---- L3 Pro Drill-In Sheet: 3-Column Swiss Typographic Table ---- */

static void render_l3_segmented(hui_surface_t *s, hui_rect_t box, int cur, int cnt,
                                hui_setting_id_t sid, bool is_bool_labels,
                                const hui_theme_colors_t *pal) {
    if (cnt < 2) cnt = 2;
    hui_draw_panel(s, box, 2, pal->surface_well, pal->border, 1.0f);
    int seg_w = box.w / cnt;

    for (int i = 0; i < cnt; ++i) {
        int sx = box.x + i * seg_w;
        int sw = (i == cnt - 1) ? (box.x + box.w - sx) : seg_w;
        hui_rect_t sr = {sx + 1, box.y + 1, sw - 2, box.h - 2};
        bool active = (i == cur);
        if (i > 0) hui_vline(s, sx, box.y + 2, box.h - 4, pal->border);

        if (active) {
            hui_fill_rect(s, sr, pal->surface_focus);
            hui_rect_t fil = {sr.x, sr.y + sr.h - 2, sr.w, 2};
            hui_fill_rect(s, fil, (is_bool_labels && i == 0) ? pal->text_second : pal->accent);
        }

        char lbl[24];
        if (is_bool_labels) {
            hui_str_copy(lbl, (int)sizeof(lbl), i ? "ON" : "OFF");
        } else {
            hui_setting_format_index(sid, i, lbl, (int)sizeof(lbl));
        }
        hui_draw_text_fit(s, HUI_FONT_LABEL, HUI_FONT_LABEL, sr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          active ? pal->text_primary : pal->text_tertiary, lbl, 0);
    }
}

static void render_l3_sheet(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal,
                        hui_l3_sheet_breadcrumb(st->l3_sheet), true,
                        hui_l3_sheet_title(st->l3_sheet),
                        "PRO DRILL-IN SHEET (L3)  ·  3-COLUMN SWISS TABLE",
                        false);

    hui_l3_item_t items[HUI_MAX_L3_ROWS];
    int count = hui_l3_sheet_get_items(st, st->l3_sheet, items, HUI_MAX_L3_ROWS);
    if (count <= 0) return;

    /* Outer flush architectural table frame over #09090B */
    hui_rect_t first_r = hui_layout_l3_card(0, count);
    hui_rect_t table_box = {first_r.x, first_r.y, first_r.w, first_r.h * count};
    hui_draw_panel(s, table_box, 2, pal->bg_chrome, pal->border, 1.0f);

    for (int i = 0; i < count; ++i) {
        hui_rect_t r = hui_layout_l3_card(i, count);
        hui_rect_t ctrl = hui_layout_l3_ctrl_col(i, count);
        bool focused = (i == st->l3_focus);

        if (i > 0) {
            hui_hline(s, r.x + 1, r.y, r.w - 2, pal->border);
        }

        if (focused) {
            hui_rect_t row_bg = {r.x + 1, r.y + 1, r.w - 2, r.h - 2};
            hui_fill_rect(s, row_bg, pal->surface_focus);
            hui_rect_t lbar = {r.x, r.y, 2, r.h};
            hui_fill_rect(s, lbar, pal->accent);
        }

        /* Col 1: Parameter title + 1-line description */
        hui_rect_t col1_t = {r.x + 20, r.y + 10, 340, 22};
        hui_rect_t col1_d = {r.x + 20, r.y + 34, 340, 18};
        hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, col1_t, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          focused ? pal->text_primary : pal->text_primary, items[i].title, 0);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, col1_d, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              focused ? pal->text_second : pal->text_tertiary, items[i].desc, 0);

        /* Col 2 (inline control) + Col 3 (right-aligned tabular readout) */
        hui_rect_t col3 = {830, r.y, 160, r.h};

        if (items[i].kind == HUI_L3_ITEM_EXIT_STOCK) {
            hui_draw_panel(s, ctrl, 2, focused ? pal->accent : pal->accent_dim, pal->accent, 1.0f);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, ctrl, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->text_primary, "RETURN TO STOCK SONY UI", 2);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, col3, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                  pal->accent, "EXIT ›", 1);
        } else if (items[i].kind == HUI_L3_ITEM_POOL_BIT) {
            bool on = ((st->cam.auto_pool_mask & (1u << items[i].pool_bit)) != 0);
            hui_rect_t seg = {ctrl.x, ctrl.y, 180, ctrl.h};
            render_l3_segmented(s, seg, on ? 1 : 0, 2, HUI_SET_SUBJECT_REC, true, pal);
            hui_fill_circle(s, (float)(col3.x + col3.w - 72), (float)(r.y + r.h / 2), 3.0f,
                            on ? pal->green : pal->text_tertiary);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, col3, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                  on ? pal->text_primary : pal->text_tertiary,
                                  on ? "ACTIVE" : "MUTED", 1);
        } else if (items[i].kind == HUI_L3_ITEM_READONLY) {
            hui_hline(s, ctrl.x, ctrl.y + ctrl.h / 2, ctrl.w, pal->border_subtle);
            hui_fill_circle(s, (float)(col3.x + col3.w - 116), (float)(r.y + r.h / 2), 3.0f, pal->green);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, col3, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                  pal->green, items[i].ro_value ? items[i].ro_value : "SAFE", 1);
        } else {
            hui_setting_id_t sid = items[i].setting_id;
            int cnt = hui_setting_count(sid);
            int cur = hui_setting_get(st, sid);
            char vs[32];
            hui_setting_format_index(sid, cur, vs, (int)sizeof(vs));

            if (hui_setting_is_toggle(sid)) {
                hui_rect_t seg = {ctrl.x, ctrl.y, 180, ctrl.h};
                render_l3_segmented(s, seg, cur ? 1 : 0, 2, sid, true, pal);
                hui_draw_text_aligned(s, HUI_FONT_BODY, col3, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                      cur ? pal->text_primary : pal->text_tertiary, vs, 0);
            } else if (hui_setting_is_l3_fader(sid) || cnt > 4) {
                /* Inline SpaceTime Vernier Needle Fader */
                hui_draw_vernier_fader(s, ctrl, setting_norm01(st, sid), setting_is_bipolar(sid),
                                       cnt <= 13 ? cnt : 9, focused, pal);
                hui_draw_text_aligned(s, HUI_FONT_BODY, col3, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                      focused ? pal->accent : pal->text_primary, vs, 0);
            } else {
                /* Flush multi-segment hairline strip (2..4 options) */
                render_l3_segmented(s, ctrl, cur, cnt, sid, false, pal);
                hui_draw_text_aligned(s, HUI_FONT_BODY, col3, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                      pal->text_primary, vs, 0);
            }
        }
    }

    render_dial_legend(s, st, pal, 646);
}

/* ---- Quick Profiles Sheet (MR1-MR4 + Still/Movie Mode Strip) ---- */

static void render_profiles_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal, "BACK", false, "MODE & QUICK PROFILES",
                        "1-TAP STILL / MOVIE SWITCH & MEMORY RECALL (MR1–MR4)", false);

    const char *m_names[5] = {"M · MANUAL", "A · APERTURE", "S · SHUTTER", "P · PROGRAM", "MOVIE"};
    for (int i = 0; i < 5; ++i) {
        hui_rect_t mr = hui_layout_profile_mode_btn(i);
        bool active = ((int)st->cam.shoot_mode == i);
        hui_draw_panel(s, mr, 2, active ? pal->surface_focus : pal->surface,
                       active ? pal->border_bright : pal->border, 1.0f);
        if (active) {
            hui_rect_t fil = {mr.x, mr.y, mr.w, 2};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_aligned(s, HUI_FONT_LABEL, mr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, m_names[i], 1);
    }

    for (int i = 0; i < HUI_PROFILE_COUNT; ++i) {
        hui_rect_t r = hui_layout_profile_card(i);
        const hui_profile_info_t *pi = hui_profile_info(i);
        bool active  = (st->cam.active_profile == i);
        bool focused = (st->profile_focus == i);

        hui_draw_panel(s, r, 2,
                       active ? pal->surface_focus : (focused ? pal->surface_lift : pal->surface),
                       (active || focused) ? pal->border_bright : pal->border, 1.0f);
        if (active) {
            hui_rect_t fil = {r.x, r.y, r.w, 2};
            hui_fill_rect(s, fil, pal->accent);
        }

        hui_rect_t code_b = {r.x + 22, r.y + 20, 56, 24};
        hui_draw_panel(s, code_b, 2, active ? pal->accent : pal->surface_well,
                       active ? pal->accent : pal->border_bright, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, code_b, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, pi->code, 1);

        hui_rect_t cat_b = {r.x + 88, r.y + 20, 88, 24};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, cat_b, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, pi->badge, 1);

        if (active) {
            hui_fill_circle(s, (float)(r.x + r.w - 24), (float)(r.y + 32), 4.0f, pal->accent);
        }

        hui_rect_t name_r = {r.x + 22, r.y + 62, r.w - 44, 34};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, name_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, pi->name, 0);

        hui_rect_t sum_r = {r.x + 22, r.y + 114, r.w - 44, 32};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, sum_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, pi->summary, 0);
    }

    render_dial_legend(s, st, pal, 646);
}

/* ---- FIND Plain-English Quick-Jump Index (2px Optical Monolith Grid) ---- */

static void render_find_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, pal->bg_canvas);

    render_modal_header(s, pal, "BACK", false, "FIND — QUICK-JUMP INDEX",
                        "PLAIN-ENGLISH TASK DIRECTORY · ZERO SONY ABBREVIATIONS", false);

    for (int i = 0; i < HUI_FIND_CAT_COUNT; ++i) {
        hui_rect_t tr = hui_layout_find_cat_tab(i);
        bool active = ((int)st->find_cat == i);
        hui_draw_panel(s, tr, 2, active ? pal->surface_focus : pal->surface,
                       active ? pal->border_bright : pal->border, 1.0f);
        if (active) {
            hui_rect_t fil = {tr.x, tr.y + tr.h - 2, tr.w, 2};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_aligned(s, HUI_FONT_LABEL, tr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second,
                              hui_find_cat_name((hui_find_cat_t)i), 1);
    }

    hui_find_item_t items[HUI_MAX_FIND_ITEMS];
    int cnt = hui_find_get_items(st->find_cat, items, HUI_MAX_FIND_ITEMS);

    for (int i = 0; i < cnt; ++i) {
        hui_rect_t r = hui_layout_find_card(i);
        bool focused = (i == st->find_focus);
        bool is_exit = items[i].is_exit_stock;

        hui_draw_panel(s, r, 2,
                       is_exit ? pal->accent_dim : (focused ? pal->surface_focus : pal->surface),
                       (focused || is_exit) ? pal->border_bright : pal->border, 1.0f);
        if (focused || is_exit) {
            hui_rect_t fil = {r.x, r.y, r.w, 2};
            hui_fill_rect(s, fil, pal->accent);
        }

        hui_rect_t tb = {r.x + 20, r.y + 16, 86, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, tb, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, hui_tab_name(items[i].target_tab), 1);

        if (items[i].target_l3 != HUI_L3_NONE) {
            hui_fill_circle(s, (float)(r.x + 110), (float)(r.y + 26), 3.0f, pal->teal);
            hui_rect_t l3b = {r.x + 118, r.y + 16, 48, 20};
            hui_draw_text_aligned(s, HUI_FONT_LABEL, l3b, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                                  pal->teal, "L3 PRO", 0);
        }

        hui_rect_t title_r = {r.x + 20, r.y + 46, r.w - 60, 30};
        hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, title_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, items[i].title, 0);

        hui_rect_t sub_r = {r.x + 20, r.y + 86, r.w - 60, 22};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, sub_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              is_exit ? pal->text_primary : pal->text_second, items[i].subtitle, 0);

        hui_rect_t arr = {r.x + r.w - 38, r.y + r.h / 2 - 14, 24, 28};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, arr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              (focused || is_exit) ? pal->accent : pal->text_tertiary, "›", 0);
    }

    render_dial_legend(s, st, pal, 646);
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
        render_dial_legend(&surf, st, pal, 597);
        render_bottom_dock(&surf, st, pal);
    }

    render_toast(&surf, st, pal);
}
