#include "hui_render.h"
#include "hui_icons.h"

/* ---- Shared Layout Geometry ---- */

hui_rect_t hui_layout_close_btn(void) {
    hui_rect_t r = {964, 12, 36, 32};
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
        int top_y = 74;
        int gap_y = 16;
        int tile_h = 216;
        hui_rect_t r = {
            pad_x + col * (tile_w + gap_x),
            top_y + row * (tile_h + gap_y),
            tile_w,
            tile_h
        };
        return r;
    } else {
        int top_y = 76;
        int gap_y = 16;
        int tile_h = 251; /* 2*251 + 16 = 518 -> ends at 594 */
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
    hui_rect_t r = {688, 545, 300, 42};
    return r;
}

hui_rect_t hui_layout_picker_back_btn(void) {
    hui_rect_t r = {24, 70, 128, 42};
    return r;
}

hui_rect_t hui_layout_picker_done_btn(void) {
    hui_rect_t r = {872, 70, 128, 42};
    return r;
}

hui_rect_t hui_layout_picker_scale_track(void) {
    hui_rect_t r = {44, 244, 936, 168};
    return r;
}

hui_rect_t hui_layout_picker_minus_btn(void) {
    hui_rect_t r = {44, 438, 84, 58};
    return r;
}

hui_rect_t hui_layout_picker_plus_btn(void) {
    hui_rect_t r = {896, 438, 84, 58};
    return r;
}

hui_rect_t hui_layout_picker_preset_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 144;
    int area_w = 736; /* 144..880 */
    int gap = 12;
    int btn_w = (area_w - gap * (count - 1)) / count;
    int total_w = btn_w * count + gap * (count - 1);
    int start_x = area_x + (area_w - total_w) / 2;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 438, btn_w, 58};
    return r;
}

hui_rect_t hui_layout_picker_wb_mode_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 44;
    int area_w = 936;
    int gap = 10;
    int btn_w = (area_w - gap * (count - 1)) / count;
    int total_w = btn_w * count + gap * (count - 1);
    int start_x = area_x + (area_w - total_w) / 2;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 558, btn_w, 52};
    return r;
}

hui_rect_t hui_layout_picker_option_card(int idx, int count) {
    int cols = (count <= 4) ? 2 : 3;
    int rows = (count + cols - 1) / cols;
    int area_x = 44;
    int area_y = 156;
    int area_w = 936;
    int area_h = 464;
    int gap_x = 18;
    int gap_y = 18;

    int card_w = (area_w - gap_x * (cols - 1)) / cols;
    int card_h = (rows <= 2) ? 168 : 136;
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

int hui_layout_scale_step_px(hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_TRACKING_SENS:
    case HUI_SET_BRIGHTNESS:
        return 120;
    case HUI_SET_EV_COMP:
        return 36;
    case HUI_SET_WB_KELVIN:
    case HUI_SET_WHITE_BALANCE:
        return 22;
    default:
        return 32; /* Shutter, Aperture, ISO: 96px per full stop */
    }
}

/* ---- Icon Mapping for Tiles ---- */

static hui_icon_id_t tile_icon_for_setting(hui_setting_id_t id) {
    switch (id) {
    case HUI_SET_SHUTTER:         return HUI_ICON_SHUTTER;
    case HUI_SET_APERTURE:        return HUI_ICON_APERTURE;
    case HUI_SET_ISO:             return HUI_ICON_ISO;
    case HUI_SET_EV_COMP:         return HUI_ICON_EV;
    case HUI_SET_WHITE_BALANCE:   return HUI_ICON_WB;
    case HUI_SET_AF_MODE:
    case HUI_SET_SUBJECT_REC:
    case HUI_SET_FOCUS_AREA:
    case HUI_SET_TRACKING_SENS:
    case HUI_SET_PEAKING_LEVEL:
    case HUI_SET_PEAKING_COLOR:   return HUI_ICON_FOCUS;
    case HUI_SET_VIDEO_RES:
    case HUI_SET_VIDEO_FPS:
    case HUI_SET_VIDEO_CODEC:
    case HUI_SET_PICTURE_PROFILE:
    case HUI_SET_DESQUEEZE:       return HUI_ICON_VIDEO;
    case HUI_SET_STEADYSHOT:      return HUI_ICON_IBIS;
    case HUI_SET_STORAGE_INFO:    return HUI_ICON_LOCK;
    case HUI_SET_BRIGHTNESS:
    case HUI_SET_FINDER_MONITOR:
    case HUI_SET_GRID_LINES:      return HUI_ICON_SYSTEM;
    default:                      return HUI_ICON_CAPTURE;
    }
}

/* ---- Top Status Bar ---- */

static void render_top_bar(hui_surface_t *s, const hui_state_t *st) {
    hui_rect_t bar = {0, 0, HUI_WIDTH, HUI_TOPBAR_H};
    hui_fill_rect(s, bar, HUI_COL_BG_CHROME);
    hui_hline(s, 0, HUI_TOPBAR_H - 1, HUI_WIDTH, HUI_COL_BORDER_SUBTLE);

    /* Left: Shooting Mode pill */
    const char *mode_s = hui_shoot_mode_str(st->cam.shoot_mode);
    int mode_w = (st->cam.shoot_mode == HUI_MODE_MOVIE) ? 72 : 36;
    hui_rect_t mode_pill = {24, 14, mode_w, 28};
    hui_draw_panel(s, mode_pill, 6, HUI_COL_SURFACE_PRESS, HUI_COL_BORDER_BRIGHT, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_BODY, mode_pill, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, mode_s, 0);

    /* Status summary string: AF-C · 20 fps · HUMAN */
    char af_s[16], drv_s[20], sub_s[20], summary[80];
    hui_setting_format_index(HUI_SET_AF_MODE, st->cam.af_mode_idx, af_s, (int)sizeof(af_s));
    hui_setting_format_index(HUI_SET_DRIVE_MODE, st->cam.drive_mode_idx, drv_s, (int)sizeof(drv_s));
    hui_setting_format_index(HUI_SET_SUBJECT_REC, st->cam.subject_rec_idx, sub_s, (int)sizeof(sub_s));

    hui_str_copy(summary, (int)sizeof(summary), af_s);
    hui_str_cat(summary, (int)sizeof(summary), "  ·  ");
    hui_str_cat(summary, (int)sizeof(summary), drv_s);
    if (st->cam.subject_rec_idx != 0) {
        hui_str_cat(summary, (int)sizeof(summary), "  ·  ");
        hui_str_cat(summary, (int)sizeof(summary), sub_s);
    }

    int sum_x = mode_pill.x + mode_pill.w + 16;
    int sum_w = hui_text_width(HUI_FONT_LABEL, summary, 1);
    hui_rect_t sum_r = {sum_x, 14, sum_w + 8, 28};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, sum_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_SECOND, summary, 1);

    /* Open Gate 3:2 badge when Open Gate 3x3 selected */
    if (st->cam.video_res_idx == 2) {
        int og_x = sum_x + sum_w + 18;
        if (og_x < 520) {
            hui_rect_t og = {og_x, 15, 72, 26};
            hui_draw_panel(s, og, 6, HUI_COL_TEAL_BG, HUI_COL_TEAL, 1.0f);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, og, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  HUI_COL_TEAL, "OG 3:2", 1);
        }
    }

    /* Right telemetry strip */
    /* SteadyShot badge */
    bool ibis_on = (st->cam.steadyshot_idx != 0);
    hui_rect_t ibis_pill = {620, 15, 74, 26};
    hui_draw_panel(s, ibis_pill, 6,
                   ibis_on ? HUI_COL_SURFACE : HUI_COL_SURFACE_WELL,
                   ibis_on ? HUI_COL_BORDER_BRIGHT : HUI_COL_BORDER_SUBTLE, 1.0f);
    hui_draw_icon(s, HUI_ICON_IBIS, ibis_pill.x + 15, ibis_pill.y + 13, 14,
                  ibis_on ? HUI_COL_TEXT_PRIMARY : HUI_COL_TEXT_TERTIARY);
    hui_rect_t ibis_txt = {ibis_pill.x + 27, ibis_pill.y, 44, ibis_pill.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, ibis_txt, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          ibis_on ? HUI_COL_TEXT_SECOND : HUI_COL_TEXT_TERTIARY,
                          ibis_on ? "IBIS" : "OFF", 0);

    /* Dual card badges */
    hui_draw_card_badge(s, 710, 19, 1, st->cam.slot[0].rem_stills, st->cam.slot[0].inserted);
    hui_draw_card_badge(s, 784, 19, 2, st->cam.slot[1].rem_stills, st->cam.slot[1].inserted);

    /* Battery icon + percentage */
    hui_draw_battery_icon(s, 864, 20, st->cam.battery_pct);
    char batt_s[12];
    hui_int_to_str(st->cam.battery_pct, batt_s, (int)sizeof(batt_s));
    hui_str_cat(batt_s, (int)sizeof(batt_s), "%");
    hui_rect_t batt_r = {904, 14, 48, 28};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, batt_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          st->cam.battery_pct <= 25 ? HUI_COL_AMBER : HUI_COL_TEXT_PRIMARY,
                          batt_s, 0);

    /* Close / LiveView touch pill */
    hui_rect_t close_r = hui_layout_close_btn();
    hui_draw_panel(s, close_r, 8, HUI_COL_SURFACE, HUI_COL_BORDER, 1.0f);
    hui_draw_icon(s, HUI_ICON_CLOSE, close_r.x + close_r.w / 2, close_r.y + close_r.h / 2,
                  14, HUI_COL_TEXT_SECOND);
}

/* ---- Bottom Navigation Dock ---- */

static void render_bottom_dock(hui_surface_t *s, const hui_state_t *st) {
    hui_rect_t dock = {0, HUI_DOCK_Y, HUI_WIDTH, HUI_DOCK_H};
    hui_fill_rect(s, dock, HUI_COL_BG_CHROME);
    hui_hline(s, 0, HUI_DOCK_Y, HUI_WIDTH, HUI_COL_BORDER_SUBTLE);

    static const hui_icon_id_t tab_icons[HUI_TAB_COUNT] = {
        HUI_ICON_CONTROL, HUI_ICON_CAPTURE, HUI_ICON_FOCUS, HUI_ICON_VIDEO, HUI_ICON_SYSTEM
    };

    for (int i = 0; i < HUI_TAB_COUNT; ++i) {
        hui_rect_t tr = hui_layout_dock_tab(i);
        bool active = (st->active_tab == (hui_tab_t)i);

        if (active) {
            /* Signature Hasselblad Orange top bar indicator */
            hui_rect_t ind = {tr.x + (tr.w - 76) / 2, HUI_DOCK_Y, 76, 3};
            hui_fill_round_rect(s, ind, 1, HUI_COL_ACCENT);
        }

        uint32_t icon_col = active ? HUI_COL_ACCENT : HUI_COL_TEXT_TERTIARY;
        uint32_t text_col = active ? HUI_COL_TEXT_PRIMARY : HUI_COL_TEXT_SECOND;

        hui_draw_icon(s, tab_icons[i], tr.x + tr.w / 2, tr.y + 24, 19, icon_col);

        hui_rect_t lbl_r = {tr.x, tr.y + 42, tr.w, 18};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, lbl_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              text_col, hui_tab_name((hui_tab_t)i), 2);
    }
}

/* ---- Inline Tile Micro-Visualizations ---- */

static void render_tile_ev_meter(hui_surface_t *s, hui_rect_t tile, int ev_idx) {
    /* Mini -3 .. 0 .. +3 scale bar inside Exposure Comp tile */
    int bx = tile.x + 22;
    int bw = tile.w - 44;
    int by = tile.y + 148;

    /* Baseline rail */
    hui_hline(s, bx, by + 12, bw, HUI_COL_BORDER_BRIGHT);

    /* 19 ticks (-3.0 to +3.0 in 1/3 EV) */
    int steps = 18;
    int center_x = bx + (bw * 9) / steps;
    int cur_x = bx + (bw * hui_clampi(ev_idx, 0, steps)) / steps;

    /* Orange active fill segment from 0 to current EV */
    if (ev_idx != 9) {
        int fx0 = cur_x < center_x ? cur_x : center_x;
        int fx1 = cur_x > center_x ? cur_x : center_x;
        hui_rect_t fill = {fx0, by + 10, fx1 - fx0, 5};
        hui_fill_round_rect(s, fill, 2, HUI_COL_ACCENT);
    }

    for (int i = 0; i <= steps; ++i) {
        int tx = bx + (bw * i) / steps;
        bool major = (i % 3 == 0);
        int th = major ? 12 : 6;
        int ty = by + 12 - th / 2;
        uint32_t col = (i == 9) ? HUI_COL_TEXT_PRIMARY :
                       major ? HUI_COL_TEXT_SECOND : HUI_COL_TEXT_TERTIARY;
        hui_rect_t tick = {tx, ty, major ? 2 : 1, th};
        hui_fill_rect(s, tick, col);
    }

    /* Active Hasselblad Orange needle pip */
    hui_fill_circle(s, (float)cur_x + 0.5f, (float)(by + 12), 5.0f, HUI_COL_ACCENT);
    hui_fill_circle(s, (float)cur_x + 0.5f, (float)(by + 12), 2.0f, HUI_COL_TEXT_PRIMARY);

    /* Scale end & center labels */
    hui_rect_t l_min = {bx - 2, by + 22, 32, 16};
    hui_rect_t l_mid = {center_x - 16, by + 22, 32, 16};
    hui_rect_t l_max = {bx + bw - 30, by + 22, 32, 16};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, l_min, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_TERTIARY, "-3", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, l_mid, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_SECOND, "0", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, l_max, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_TERTIARY, "+3", 0);
}

static void render_tile_segmented_bar(hui_surface_t *s, hui_rect_t tile, int idx, int count, bool single_active) {
    int bx = tile.x + 22;
    int bw = tile.w - 44;
    int by = tile.y + (tile.h > 230 ? 156 : 134);
    int gap = 8;
    int seg_w = (bw - gap * (count - 1)) / count;

    for (int i = 0; i < count; ++i) {
        hui_rect_t seg = {bx + i * (seg_w + gap), by, seg_w, 10};
        bool lit = single_active ? (i == idx) : (i <= idx);
        uint32_t col = lit ? HUI_COL_ACCENT : HUI_COL_BORDER_BRIGHT;
        hui_fill_round_rect(s, seg, 4, col);
    }
}

/* ---- Standard Tile Renderer ---- */

static void render_tile(hui_surface_t *s, const hui_state_t *st, hui_tab_t tab, int tile_idx) {
    hui_rect_t r = hui_layout_tile(tab, tile_idx);
    hui_setting_id_t id = hui_tab_tile_setting(tab, tile_idx);

    bool focused = (st->focused_tile == tile_idx);
    bool pressed = (st->pressed_tile == tile_idx);

    uint32_t bg = pressed ? HUI_COL_SURFACE_PRESS :
                  focused ? HUI_COL_SURFACE_FOCUS : HUI_COL_SURFACE;
    uint32_t bd = focused ? HUI_COL_ACCENT : HUI_COL_BORDER;
    float bw = focused ? 2.0f : 1.0f;

    hui_draw_panel(s, r, 14, bg, bd, bw);

    /* Subtle orange top-left accent bar on focused tile */
    if (focused) {
        hui_rect_t bar = {r.x + 22, r.y + 10, 32, 3};
        hui_fill_round_rect(s, bar, 1, HUI_COL_ACCENT);
    }

    /* Header label */
    hui_rect_t title_r = {r.x + 22, r.y + 22, r.w - 86, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, title_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          focused ? HUI_COL_TEXT_PRIMARY : HUI_COL_TEXT_SECOND,
                          hui_setting_title(id), 1);

    /* Top-right widget: toggle pill or vector icon */
    if (hui_setting_is_toggle(id)) {
        bool on = (hui_setting_get(st, id) != 0);
        hui_draw_toggle_pill(s, r.x + r.w - 22 - 52, r.y + 18, on);
    } else {
        hui_draw_icon(s, tile_icon_for_setting(id), r.x + r.w - 32, r.y + 32, 18,
                      focused ? HUI_COL_ACCENT : HUI_COL_TEXT_TERTIARY);
    }

    /* Value text */
    char val_s[40];
    hui_setting_format_value(st, id, val_s, (int)sizeof(val_s));

    bool has_micro_vis = (id == HUI_SET_EV_COMP ||
                          id == HUI_SET_TRACKING_SENS ||
                          id == HUI_SET_BRIGHTNESS);

    int val_y = has_micro_vis ? (r.y + (r.h > 230 ? 66 : 56))
                              : (r.y + (r.h > 230 ? 86 : 74));
    int val_h = has_micro_vis ? 54 : 68;
    hui_rect_t val_r = {r.x + 22, val_y, r.w - 44, val_h};

    uint32_t val_col = HUI_COL_TEXT_PRIMARY;
    if (hui_setting_is_toggle(id) && hui_setting_get(st, id) == 0) {
        val_col = HUI_COL_TEXT_SECOND;
    }

    /* Peaking color swatch dot */
    if (id == HUI_SET_PEAKING_COLOR) {
        static const uint32_t peak_cols[4] = {
            HUI_COL_RED, 0xFFF2C94Cu, HUI_COL_TEAL, HUI_COL_TEXT_PRIMARY
        };
        int cidx = hui_clampi(st->cam.peaking_color_idx, 0, 3);
        hui_fill_circle(s, (float)(r.x + 32), (float)(val_r.y + val_r.h / 2), 8.0f, peak_cols[cidx]);
        val_r.x += 26;
        val_r.w -= 26;
    }

    hui_draw_text_fit(s, HUI_FONT_VALUE_LG, HUI_FONT_VALUE_MD,
                      val_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                      val_col, val_s, 0);

    /* Micro-visualizations */
    if (id == HUI_SET_EV_COMP) {
        render_tile_ev_meter(s, r, st->cam.ev_idx);
    } else if (id == HUI_SET_TRACKING_SENS) {
        render_tile_segmented_bar(s, r, st->cam.tracking_sens_idx, 5, false);
    } else if (id == HUI_SET_BRIGHTNESS) {
        render_tile_segmented_bar(s, r, st->cam.brightness_idx, 5, true);
    }

    /* Footer sublabel */
    char sub_s[48];
    hui_setting_format_sublabel(st, id, sub_s, (int)sizeof(sub_s));
    int sub_w = (focused && id != HUI_SET_STORAGE_INFO) ? (r.w - 98) : (r.w - 44);
    hui_rect_t sub_r = {r.x + 22, r.y + r.h - 36, sub_w, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, sub_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_TERTIARY, sub_s, 0);

    /* Subtle DIAL cue pill on focused scrubbable tiles */
    if (focused && id != HUI_SET_STORAGE_INFO) {
        hui_rect_t cue = {r.x + r.w - 68, r.y + r.h - 36, 48, 20};
        hui_draw_panel(s, cue, 5, HUI_COL_ACCENT_DIM, HUI_COL_ACCENT, 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, cue, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              HUI_COL_ACCENT, hui_setting_is_toggle(id) ? "TAP" : "DIAL", 0);
    }
}

/* ---- System Bottom Return-to-Stock Action Strip ---- */

static void render_system_action_strip(hui_surface_t *s, const hui_state_t *st) {
    hui_rect_t strip = {24, 536, 976, 60};
    bool focused = (st->focused_tile == 6);
    hui_draw_panel(s, strip, 12,
                   focused ? HUI_COL_SURFACE_FOCUS : HUI_COL_SURFACE_WELL,
                   focused ? HUI_COL_ACCENT : HUI_COL_BORDER,
                   focused ? 2.0f : 1.0f);

    /* Left metadata */
    hui_rect_t meta = {44, 548, 420, 36};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, meta, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_SECOND, "SONY α1 II  ·  HUI OVERLAY", 1);

    /* Read-only safe pill */
    hui_rect_t safe_pill = {284, 553, 140, 26};
    hui_draw_panel(s, safe_pill, 6, HUI_COL_GREEN_BG, HUI_COL_GREEN, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, safe_pill, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_GREEN, "STORAGE RO SAFE", 0);

    /* Right action button: RETURN TO STOCK SONY UI */
    hui_rect_t btn = hui_layout_system_exit_btn();
    hui_draw_panel(s, btn, 9,
                   focused ? HUI_COL_ACCENT : HUI_COL_SURFACE_PRESS,
                   focused ? HUI_COL_ACCENT : HUI_COL_BORDER_BRIGHT,
                   1.2f);
    hui_draw_icon(s, HUI_ICON_EXIT, btn.x + 22, btn.y + btn.h / 2, 16, HUI_COL_TEXT_PRIMARY);
    hui_rect_t lbl = {btn.x + 38, btn.y, btn.w - 46, btn.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lbl, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, "RETURN TO STOCK SONY UI", 1);
}

/* ---- Modal Header (Shared by Pickers & Read-Only Storage Modal) ---- */

static void render_modal_header(hui_surface_t *s, const char *title, const char *subtitle) {
    hui_rect_t hdr = {0, HUI_CANVAS_Y, HUI_WIDTH, 72};
    hui_fill_rect(s, hdr, HUI_COL_BG_CHROME);
    hui_hline(s, 0, HUI_CANVAS_Y + 72, HUI_WIDTH, HUI_COL_BORDER_SUBTLE);

    /* Back button with crisp vector chevron */
    hui_rect_t back = hui_layout_picker_back_btn();
    hui_draw_panel(s, back, 10, HUI_COL_SURFACE, HUI_COL_BORDER_BRIGHT, 1.0f);
    hui_draw_icon(s, HUI_ICON_BACK, back.x + 28, back.y + back.h / 2, 13, HUI_COL_TEXT_PRIMARY);
    hui_rect_t back_lbl = {back.x + 34, back.y, back.w - 44, back.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, back_lbl, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, "BACK", 2);

    /* Center title & subtitle */
    hui_rect_t tr = {200, HUI_CANVAS_Y + 12, HUI_WIDTH - 400, 24};
    hui_draw_text_aligned(s, HUI_FONT_BODY, tr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, title, 2);

    if (subtitle && *subtitle) {
        hui_rect_t sr = {200, HUI_CANVAS_Y + 40, HUI_WIDTH - 400, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, sr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              HUI_COL_TEXT_TERTIARY, subtitle, 1);
    }

    /* Done button */
    hui_rect_t done = hui_layout_picker_done_btn();
    hui_draw_panel(s, done, 10, HUI_COL_ACCENT, HUI_COL_ACCENT, 0.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, done, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, "DONE", 2);
}

/* ---- Precision Scale / Wheel Picker ---- */

static void render_picker_scale(hui_surface_t *s, const hui_state_t *st) {
    /* Full canvas below Top Status Bar */
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, HUI_COL_BG_CANVAS);

    hui_setting_id_t setting = st->picker_setting;
    /* When editing WHITE BALANCE, the scale always tunes Kelvin directly */
    hui_setting_id_t scale_id = (setting == HUI_SET_WHITE_BALANCE) ? HUI_SET_WB_KELVIN : setting;

    render_modal_header(s, hui_setting_title(setting), hui_setting_short_hint(setting));

    /* Hero Value Readout */
    char val_s[40];
    hui_setting_format_value(st, setting, val_s, (int)sizeof(val_s));
    hui_rect_t hero_r = {100, 146, HUI_WIDTH - 200, 68};
    hui_draw_text_aligned(s, HUI_FONT_VALUE_LG, hero_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, val_s, 1);

    /* Crisp Hasselblad orange accent underline beneath hero value */
    hui_rect_t underline = {(HUI_WIDTH - 52) / 2, 220, 52, 3};
    hui_fill_round_rect(s, underline, 1, HUI_COL_ACCENT);

    /* Precision Horizontal Scale Well */
    hui_rect_t track = hui_layout_picker_scale_track();
    hui_draw_panel(s, track, 16, HUI_COL_SURFACE_WELL, HUI_COL_BORDER, 1.0f);

    int count = hui_setting_count(scale_id);
    int cur_val = hui_setting_get(st, scale_id);
    int step_px = hui_layout_scale_step_px(scale_id);
    int stride = hui_setting_major_stride(scale_id);
    int center_x = track.x + track.w / 2;
    int sub_px = st->dragging_scale ? st->drag_px_accum : 0;

    /* Clip ruler ticks inside track */
    hui_rect_t clip_r = {track.x + 10, track.y + 4, track.w - 20, track.h - 8};
    hui_set_clip(s, clip_r);

    /* Subtle horizontal center baseline */
    hui_hline(s, track.x + 20, track.y + 106, track.w - 40, HUI_COL_BORDER_SUBTLE);

    for (int i = 0; i < count; ++i) {
        int tx = center_x + (i - cur_val) * step_px + sub_px;
        if (tx < track.x - 60 || tx > track.x + track.w + 60) continue;

        bool is_cur = (i == cur_val);
        bool is_major = (i % stride == 0) || (i == 0) || (i == count - 1);
        /* For ISO: label AUTO (idx 0) and full stops starting at 100 (idx 4, 7, 10...) */
        if (scale_id == HUI_SET_ISO) {
            is_major = (i == 0) || (i >= 4 && (i - 4) % 3 == 0);
        }

        int th = is_major ? 50 : 26;
        int ty = track.y + 106 - th;
        uint32_t col = is_cur ? HUI_COL_ACCENT :
                       is_major ? HUI_COL_TEXT_PRIMARY : HUI_COL_TEXT_TERTIARY;
        int tw = is_cur ? 3 : (is_major ? 2 : 1);

        hui_rect_t tick = {tx - tw / 2, ty, tw, th};
        hui_fill_round_rect(s, tick, 1, col);

        if (is_major && tx >= track.x + 54 && tx <= track.x + track.w - 54) {
            char lbl[16];
            hui_setting_format_index(scale_id, i, lbl, (int)sizeof(lbl));
            hui_rect_t lr = {tx - 44, track.y + 120, 88, 28};
            hui_draw_text_aligned(s, HUI_FONT_LABEL, lr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  is_cur ? HUI_COL_ACCENT : HUI_COL_TEXT_SECOND, lbl, 0);
        }
    }

    hui_reset_clip(s);

    /* Fixed center Hasselblad Orange precision cursor */
    hui_rect_t needle = {center_x - 1, track.y + 20, 3, 92};
    hui_fill_round_rect(s, needle, 1, HUI_COL_ACCENT);
    /* Top inverted triangle pointer */
    hui_fill_triangle_aa(s,
                         (float)(center_x - 9), (float)(track.y + 8),
                         (float)(center_x + 9), (float)(track.y + 8),
                         (float)center_x,       (float)(track.y + 20),
                         HUI_COL_ACCENT);

    /* Minus & Plus tactile step buttons */
    hui_rect_t minus_r = hui_layout_picker_minus_btn();
    hui_rect_t plus_r  = hui_layout_picker_plus_btn();
    hui_draw_panel(s, minus_r, 12, HUI_COL_SURFACE, HUI_COL_BORDER_BRIGHT, 1.0f);
    hui_draw_panel(s, plus_r,  12, HUI_COL_SURFACE, HUI_COL_BORDER_BRIGHT, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, minus_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, "–", 0);
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, plus_r,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, "+", 0);

    /* Quick-jump preset pills */
    hui_preset_item_t presets[HUI_MAX_PRESETS];
    int pcount = hui_setting_get_presets(scale_id, presets, HUI_MAX_PRESETS);
    for (int i = 0; i < pcount; ++i) {
        hui_rect_t pr = hui_layout_picker_preset_btn(i, pcount);
        bool active = (cur_val == presets[i].value_idx) &&
                      !(setting == HUI_SET_WHITE_BALANCE && st->cam.wb_mode_idx != 6);
        hui_draw_panel(s, pr, 12,
                       active ? HUI_COL_ACCENT_DIM : HUI_COL_SURFACE,
                       active ? HUI_COL_ACCENT : HUI_COL_BORDER,
                       active ? 2.0f : 1.0f);
        hui_draw_text_aligned(s, HUI_FONT_BODY, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? HUI_COL_TEXT_PRIMARY : HUI_COL_TEXT_SECOND,
                              presets[i].label, 0);
    }

    /* Footer: WB mode bar for White Balance, or clean guidance strip */
    if (setting == HUI_SET_WHITE_BALANCE) {
        hui_rect_t lbl = {44, 524, 300, 22};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, lbl, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              HUI_COL_TEXT_TERTIARY, "WHITE BALANCE MODE", 1);

        hui_option_item_t modes[8];
        int mcnt = hui_setting_get_options(HUI_SET_WHITE_BALANCE, modes, 8);
        for (int i = 0; i < mcnt; ++i) {
            hui_rect_t mr = hui_layout_picker_wb_mode_btn(i, mcnt);
            bool active = (st->cam.wb_mode_idx == i);
            hui_draw_panel(s, mr, 10,
                           active ? HUI_COL_ACCENT_DIM : HUI_COL_SURFACE,
                           active ? HUI_COL_ACCENT : HUI_COL_BORDER,
                           active ? 1.8f : 1.0f);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, mr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  active ? HUI_COL_TEXT_PRIMARY : HUI_COL_TEXT_SECOND,
                                  modes[i].title, 0);
        }
    } else {
        const char *hint = (setting == HUI_SET_EV_COMP)
            ? "DRAG SCALE  ·  FRONT DIAL  ·  TAP ±0.0 OR TRASH TO RESET"
            : "DRAG SCALE  ·  FRONT / REAR DIAL  ·  TAP PRESET FOR INSTANT JUMP";
        hui_rect_t hr = {44, 566, 936, 28};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, hr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              HUI_COL_TEXT_TERTIARY, hint, 1);
    }
}

/* ---- Discrete Option Card Picker ---- */

static void render_picker_options(hui_surface_t *s, const hui_state_t *st) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, HUI_COL_BG_CANVAS);

    hui_setting_id_t setting = st->picker_setting;
    render_modal_header(s, hui_setting_title(setting), "TAP OR USE D-PAD / DIAL TO SELECT");

    hui_option_item_t items[10];
    int count = hui_setting_get_options(setting, items, 10);
    int cur = hui_setting_get(st, setting);

    for (int i = 0; i < count; ++i) {
        hui_rect_t r = hui_layout_picker_option_card(i, count);
        bool selected = (i == cur);
        bool focused  = (i == st->picker_focus);

        uint32_t fill = selected ? HUI_COL_ACCENT_DIM :
                        focused  ? HUI_COL_SURFACE_FOCUS : HUI_COL_SURFACE;
        uint32_t bd   = selected ? HUI_COL_ACCENT :
                        focused  ? HUI_COL_BORDER_BRIGHT : HUI_COL_BORDER;
        float bw = (selected || focused) ? 2.0f : 1.0f;

        hui_draw_panel(s, r, 14, fill, bd, bw);

        /* Selected orange check badge */
        if (selected) {
            hui_fill_circle(s, (float)(r.x + r.w - 30), (float)(r.y + 30), 12.0f, HUI_COL_ACCENT);
            hui_draw_icon(s, HUI_ICON_CHECK, r.x + r.w - 30, r.y + 30, 12, HUI_COL_TEXT_PRIMARY);
        }

        /* Title */
        hui_rect_t tr = {r.x + 24, r.y + r.h / 2 - 30, r.w - 72, 34};
        hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY,
                          tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, items[i].title, 0);

        /* Description */
        hui_rect_t dr = {r.x + 24, r.y + r.h / 2 + 12, r.w - 48, 22};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, dr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              selected ? HUI_COL_TEXT_PRIMARY : HUI_COL_TEXT_SECOND,
                              items[i].desc, 0);
    }
}

/* ---- Read-Only Storage Media Telemetry Modal ---- */

static void render_slot_card(hui_surface_t *s, hui_rect_t r, int slot_num, const hui_card_slot_t *slot) {
    hui_draw_panel(s, r, 16, HUI_COL_SURFACE, HUI_COL_BORDER, 1.0f);

    /* Header row: SLOT 1 / SLOT 2 + READY badge */
    char hdr[16];
    hui_str_copy(hdr, (int)sizeof(hdr), slot_num == 1 ? "SLOT 1" : "SLOT 2");
    hui_rect_t hr = {r.x + 24, r.y + 22, 140, 22};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, hr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_SECOND, hdr, 2);

    hui_rect_t badge = {r.x + r.w - 106, r.y + 20, 82, 26};
    bool ok = slot->inserted && slot->healthy;
    hui_draw_panel(s, badge, 6, ok ? HUI_COL_GREEN_BG : HUI_COL_AMBER_BG,
                   ok ? HUI_COL_GREEN : HUI_COL_AMBER, 1.0f);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, badge, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          ok ? HUI_COL_GREEN : HUI_COL_AMBER,
                          slot->inserted ? (slot->healthy ? "READY" : "CHECK") : "EMPTY", 1);

    /* Media type */
    hui_rect_t mt = {r.x + 24, r.y + 62, r.w - 48, 36};
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, mt, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY,
                          slot->inserted ? slot->media_type : "No Card Inserted", 0);

    /* Capacity line: 160 GB · 72% FREE */
    char cap_s[48], pct_s[12];
    hui_int_to_str(slot->free_pct, pct_s, (int)sizeof(pct_s));
    hui_str_copy(cap_s, (int)sizeof(cap_s), slot->capacity_gb);
    hui_str_cat(cap_s, (int)sizeof(cap_s), "  ·  ");
    hui_str_cat(cap_s, (int)sizeof(cap_s), pct_s);
    hui_str_cat(cap_s, (int)sizeof(cap_s), "% FREE");
    hui_rect_t cr = {r.x + 24, r.y + 106, r.w - 48, 22};
    hui_draw_text_aligned(s, HUI_FONT_BODY, cr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_SECOND, cap_s, 0);

    /* Capacity usage bar */
    int bar_w = r.w - 48;
    hui_rect_t bar_bg = {r.x + 24, r.y + 146, bar_w, 12};
    hui_fill_round_rect(s, bar_bg, 6, HUI_COL_SURFACE_WELL);
    int used_pct = 100 - hui_clampi(slot->free_pct, 0, 100);
    int fill_w = (bar_w * used_pct) / 100;
    if (fill_w < 12 && used_pct > 0) fill_w = 12;
    if (fill_w > 0) {
        hui_rect_t bar_fg = {r.x + 24, r.y + 146, fill_w, 12};
        hui_fill_round_rect(s, bar_fg, 6, used_pct > 85 ? HUI_COL_AMBER : HUI_COL_ACCENT);
    }

    /* Divider */
    hui_hline(s, r.x + 24, r.y + 184, r.w - 48, HUI_COL_BORDER_SUBTLE);

    /* Metric rows */
    char stills_s[32], vid_s[32];
    hui_int_to_str(slot->rem_stills, stills_s, (int)sizeof(stills_s));
    hui_str_cat(stills_s, (int)sizeof(stills_s), " RAW");

    hui_int_to_str(slot->rem_video_min, vid_s, (int)sizeof(vid_s));
    hui_str_cat(vid_s, (int)sizeof(vid_s), " MIN");

    hui_rect_t m1_l = {r.x + 24, r.y + 204, 210, 26};
    hui_rect_t m1_v = {r.x + r.w - 184, r.y + 204, 160, 26};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, m1_l, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_TERTIARY, "STILLS REMAINING", 1);
    hui_draw_text_aligned(s, HUI_FONT_BODY, m1_v, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, stills_s, 0);

    hui_rect_t m2_l = {r.x + 24, r.y + 248, 210, 26};
    hui_rect_t m2_v = {r.x + r.w - 184, r.y + 248, 160, 26};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, m2_l, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_TERTIARY, "VIDEO REMAINING", 1);
    hui_draw_text_aligned(s, HUI_FONT_BODY, m2_v, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, vid_s, 0);
}

static void render_storage_readonly_modal(hui_surface_t *s, const hui_state_t *st) {
    hui_rect_t bg = {0, HUI_CANVAS_Y, HUI_WIDTH, HUI_HEIGHT - HUI_CANVAS_Y};
    hui_fill_rect(s, bg, HUI_COL_BG_CANVAS);

    render_modal_header(s, "STORAGE MEDIA", "READ-ONLY TELEMETRY · ZERO WRITE ACCESS");

    hui_rect_t c1 = {44,  156, 456, 304};
    hui_rect_t c2 = {524, 156, 456, 304};
    render_slot_card(s, c1, 1, &st->cam.slot[0]);
    render_slot_card(s, c2, 2, &st->cam.slot[1]);

    /* Prominent Read-Only Safety Banner (no format action exists anywhere in HUI) */
    hui_rect_t banner = {44, 492, 936, 128};
    hui_draw_panel(s, banner, 14, HUI_COL_AMBER_BG, HUI_COL_AMBER, 1.2f);

    hui_draw_icon(s, HUI_ICON_LOCK, banner.x + 44, banner.y + 64, 28, HUI_COL_AMBER);

    hui_rect_t b_title = {banner.x + 84, banner.y + 26, banner.w - 110, 30};
    hui_draw_text_aligned(s, HUI_FONT_BODY, b_title, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_AMBER, "READ-ONLY CARD STATUS — FORMAT VIA SONY STOCK MENU", 0);

    hui_rect_t b_sub1 = {banner.x + 84, banner.y + 62, banner.w - 110, 22};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, b_sub1, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY,
                          "Card formatting and partition tools are strictly disabled inside HUI for camera safety.", 0);

    hui_rect_t b_sub2 = {banner.x + 84, banner.y + 88, banner.w - 110, 22};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, b_sub2, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_SECOND,
                          "Use SYSTEM -> RETURN TO STOCK SONY UI to format cards through Sony's native firmware.", 0);
}

/* ---- Main Frame Render Entrypoint ---- */

void hui_render(const hui_state_t *st, uint32_t *fb_argb8888) {
    if (!st || !fb_argb8888) return;

    hui_surface_t surf;
    hui_surface_init(&surf, fb_argb8888, HUI_WIDTH, HUI_HEIGHT);

    if (!st->overlay_open) {
        /* Transparent clear when closed so hardware OSD shows live view */
        hui_clear(&surf, 0x00000000u);
        return;
    }

    /* Full matte obsidian backdrop */
    hui_clear(&surf, HUI_COL_BG_CANVAS);

    /* Persistent Top Status Bar */
    render_top_bar(&surf, st);

    if (st->modal == HUI_MODAL_PICKER_SCALE) {
        render_picker_scale(&surf, st);
    } else if (st->modal == HUI_MODAL_PICKER_OPTIONS) {
        render_picker_options(&surf, st);
    } else if (st->modal == HUI_MODAL_STORAGE_RO) {
        render_storage_readonly_modal(&surf, st);
    } else {
        /* Active 5-screen dashboard */
        for (int i = 0; i < 6; ++i) {
            render_tile(&surf, st, st->active_tab, i);
        }
        if (st->active_tab == HUI_TAB_SYSTEM) {
            render_system_action_strip(&surf, st);
        }
        render_bottom_dock(&surf, st);
    }
}
