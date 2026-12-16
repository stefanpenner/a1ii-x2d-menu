#include "hui_render.h"
#include "hui_icons.h"

/*
 * hui_render.c — Sony a1 II (3.2" 67.6x45.1 mm LCD, 640x480 RGBA4444 OSD)
 *
 * Hasselblad X2D II x Apple WatchOS/CarPlay "Zero Sub-7mm" Architecture:
 *   - Every primary touch target >= 72px tall (>= 6.8-7.1mm) & >= 118px wide (>= 12.5mm).
 *   - L1 Control Screen: Pure 2x3 giant exposure tiles (202x190px = 21.3x17.9mm, 56px numerals)
 *     + ONE single 76px bottom thumb bar (4 giant 160x76px targets). ZERO top chrome bar!
 *   - Hasselblad 2x2 Category Hub: 4 giant 304x192px (32x18mm) cards with live status summaries.
 *   - Unified 72px single modal header with Fitts corner-anchored BACK & DONE.
 *   - Dial-first Scale Pickers: 4 giant 148x74px presets (no tiny -/+ clutter).
 *   - Split 2-View White Balance: spacious KELVIN view + giant 384x384px 2D TINT view.
 *   - Paginated 4-Row L3 Pro Sheets: giant 94px (8.8mm) rows & 60px switches, 1/2 page pill.
 */

/* ---- L0-Only Top Bar Geometry (L1 uses ZERO top chrome bar!) ---- */

hui_rect_t hui_layout_mode_mr_btn(const hui_state_t *st) {
    if (st && st->overlay_open && st->modal == HUI_MODAL_NONE) {
        return hui_layout_dock_tab(0); /* L1 Mode/MR lives in giant bottom-left thumb slot */
    }
    bool is_movie = (st && st->cam.shoot_mode == HUI_MODE_MOVIE);
    bool has_mr   = (st && st->cam.active_profile >= 0 && st->cam.active_profile < HUI_PROFILE_COUNT);
    int w = is_movie ? (has_mr ? 156 : 96) : (has_mr ? 118 : 72);
    hui_rect_t r = {0, 0, w, HUI_TOPBAR_H};
    return r;
}

static int compute_risk_start_x(const hui_state_t *st) {
    bool is_movie = (st && st->cam.shoot_mode == HUI_MODE_MOVIE);
    bool has_mr   = (st && st->cam.active_profile >= 0 && st->cam.active_profile < HUI_PROFILE_COUNT);
    int w = is_movie ? (has_mr ? 156 : 96) : (has_mr ? 118 : 72);
    return w + 8;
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
        int pw = 16 + hui_text_width(HUI_FONT_LABEL, pills[i].label, 0) + 10;
        if (pw < 60) pw = 60;
        if (x + pw > 384) {
            hui_rect_t empty = {0, 0, 0, 0};
            return empty;
        }
        if (i == idx) {
            hui_rect_t r = {x, 6, pw, 44};
            return r;
        }
        x += pw + 6;
    }
    hui_rect_t empty = {0, 0, 0, 0};
    return empty;
}

hui_rect_t hui_layout_find_btn(void) {
    return hui_layout_dock_tab(2); /* Giant 160x76 bottom thumb slot */
}

hui_rect_t hui_layout_ibis_btn(void) {
    hui_rect_t r = {0, 0, 0, 0};
    return r;
}

hui_rect_t hui_layout_cards_btn(void) {
    hui_rect_t r = {0, 0, 0, 0};
    return r;
}

hui_rect_t hui_layout_close_btn(void) {
    return hui_layout_dock_tab(3); /* Giant 160x76 bottom-right Fitts corner slot */
}

/* ---- L0 Live View Ribbon & Zero-Chrome Speed-Edit Plate ---- */

hui_rect_t hui_layout_l0_ribbon_pill(int idx) {
    int y = HUI_HEIGHT - 72;
    int h = 72;
    if (idx == 6) {
        hui_rect_t menu = {HUI_WIDTH - 100, y, 100, h};
        return menu;
    }
    int cell_w = (HUI_WIDTH - 100) / 6; /* 90px x 6 = 540 */
    hui_rect_t r = {idx * cell_w, y, cell_w, h};
    return r;
}

hui_rect_t hui_layout_l0_speed_plate(void) {
    hui_rect_t r = {(HUI_WIDTH - 380) / 2, HUI_HEIGHT - 158, 380, 76};
    return r;
}

hui_rect_t hui_layout_l0_speed_fader(void) {
    hui_rect_t p = hui_layout_l0_speed_plate();
    hui_rect_t f = {p.x + 16, p.y + 44, p.w - 32, 24};
    return f;
}

/* ---- L1 Single 76px Bottom Thumb Bar (4 Giant 160x76px = 16.9x7.1mm Targets!) ---- */

hui_rect_t hui_layout_dock_tab(int idx) {
    int slot = hui_clampi(idx, 0, 3);
    hui_rect_t r = {slot * 160, HUI_DOCK_Y, 160, HUI_DOCK_H};
    return r;
}

/* ---- Hasselblad 2x2 Giant Category Hub (304x192px = 32.1x18.0mm Cards!) ---- */

hui_rect_t hui_layout_hub_card(int idx) {
    int col = idx % 2;
    int row = idx / 2;
    int card_w = 304;
    int card_h = 192;
    int gap = 8;
    hui_rect_t r = {12 + col * (card_w + gap), 84 + row * (card_h + gap), card_w, card_h};
    return r;
}

/* ---- L1 Giant 2x3 Exposure Tile Matrix (y = 8..396, ZERO top chrome bar!) ---- */

hui_rect_t hui_layout_tile(hui_tab_t tab, int tile_idx) {
    int col = tile_idx % 3;
    int row = tile_idx / 3;
    int gap_x = 8;
    int tile_w = 202; /* 9 + 3*202 + 2*8 = 631 */
    int start_x = 9;
    int top_y = 8;
    int gap_y = 8;

    if (tab == HUI_TAB_SYSTEM) {
        int tile_h = 150; /* 8..158, 166..316; exit strip 324..396 (72px tall!) */
        hui_rect_t r = {
            start_x + col * (tile_w + gap_x),
            top_y + row * (tile_h + gap_y),
            tile_w,
            tile_h
        };
        return r;
    } else {
        int tile_h = 190; /* 8..198, 206..396 (21.3 x 17.9 mm!) */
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
    hui_rect_t r = {9, 324, 622, 72}; /* 65.7 x 6.8 mm */
    return r;
}

/* ---- Unified 72px Single Modal Header (Fitts Corner Anchoring!) ---- */

hui_rect_t hui_layout_picker_back_btn(void) {
    hui_rect_t r = {0, 0, 148, HUI_MODAL_HDR_H};
    return r;
}

hui_rect_t hui_layout_picker_more_btn(void) {
    hui_rect_t r = {382, 0, 120, HUI_MODAL_HDR_H};
    return r;
}

hui_rect_t hui_layout_picker_done_btn(void) {
    hui_rect_t r = {506, 0, 134, HUI_MODAL_HDR_H};
    return r;
}

/* ---- Dial-First L2 Scale Picker Geometry (y = 72..480, ZERO tiny -/+ buttons!) ---- */

hui_rect_t hui_layout_picker_scale_track(void) {
    hui_rect_t r = {12, 154, 616, 138};
    return r;
}

hui_rect_t hui_layout_picker_minus_btn(void) {
    hui_rect_t r = {0, 0, 0, 0}; /* Replaced by Front/Rear Dials + Tap-to-Jump Ruler */
    return r;
}

hui_rect_t hui_layout_picker_plus_btn(void) {
    hui_rect_t r = {0, 0, 0, 0};
    return r;
}

hui_rect_t hui_layout_picker_preset_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 12;
    int area_w = 616;
    int gap = 8;
    int btn_w = (area_w - gap * (count - 1)) / count;
    int total_w = btn_w * count + gap * (count - 1);
    int start_x = area_x + (area_w - total_w) / 2;
    hui_rect_t r = {start_x + idx * (btn_w + gap), 302, btn_w, 74}; /* 148x74px for 4 presets! */
    return r;
}

hui_rect_t hui_layout_picker_inline_btn(int idx, int count) {
    if (count <= 0) count = 1;
    int area_x = 12;
    int area_w = 616;
    int gap = 8;
    int btn_w = (area_w - gap * (count - 1)) / count;
    hui_rect_t r = {area_x + idx * (btn_w + gap), 386, btn_w, 86}; /* 8.1 mm tall! */
    return r;
}

/* ---- Split 2-View White Balance (TEMP View | Giant 384x384 TINT View) ---- */

hui_rect_t hui_layout_wb_scale_track(void) {
    return hui_layout_picker_scale_track(); /* Full-width 616x138 prismatic Kelvin ruler! */
}

hui_rect_t hui_layout_wb_minus_btn(void) {
    hui_rect_t r = {0, 0, 0, 0};
    return r;
}

hui_rect_t hui_layout_wb_plus_btn(void) {
    hui_rect_t r = {0, 0, 0, 0};
    return r;
}

hui_rect_t hui_layout_wb_preset_btn(int idx, int count) {
    return hui_layout_picker_preset_btn(idx, count); /* 4 giant 148x74px Kelvin presets! */
}

hui_rect_t hui_layout_wb_mode_card(void) {
    hui_rect_t r = {12, 386, 304, 86}; /* 32.1 x 8.1 mm */
    return r;
}

hui_rect_t hui_layout_wb_tint_card(void) {
    hui_rect_t r = {324, 386, 304, 86}; /* 32.1 x 8.1 mm */
    return r;
}

hui_rect_t hui_layout_wb_tint_pad(void) {
    hui_rect_t r = {12, 84, 384, 384}; /* GIANT 40.6 x 36.1 mm 2D color pad! */
    return r;
}

hui_rect_t hui_layout_wb_tint_reset_btn(void) {
    hui_rect_t r = {408, 180, 220, 88}; /* 23.2 x 8.3 mm */
    return r;
}

hui_rect_t hui_layout_wb_tint_awb_btn(void) {
    hui_rect_t r = {408, 280, 220, 96}; /* 23.2 x 9.0 mm */
    return r;
}

hui_rect_t hui_layout_wb_tint_back_btn(void) {
    hui_rect_t r = {408, 388, 220, 80}; /* 23.2 x 7.5 mm */
    return r;
}

hui_rect_t hui_layout_picker_wb_mode_btn(int idx, int count) {
    (void)idx; (void)count;
    return hui_layout_wb_mode_card();
}

hui_rect_t hui_layout_wb_awb_prio_btn(int idx) {
    (void)idx;
    return hui_layout_wb_tint_awb_btn();
}

/* ---- L2 Option Grid & Read-Only Storage (y = 72..480) ---- */

hui_rect_t hui_layout_picker_option_card(int idx, int count, bool has_inline) {
    int cols = (count <= 4) ? 2 : 3;
    int rows = (count + cols - 1) / cols;
    int area_x = 12;
    int area_y = 82;
    int area_w = 616;
    int area_h = has_inline ? 292 : 386;
    int gap_x = 8;
    int gap_y = 8;

    int card_w = (area_w - gap_x * (cols - 1)) / cols;
    int max_card_h = (area_h - gap_y * (rows - 1)) / rows;
    int card_h = max_card_h;
    if (card_h > 170) card_h = 170;
    if (card_h < 80)  card_h = 80;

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
    hui_rect_t r = {12, 308, 616, 74}; /* 65.1 x 7.0 mm */
    return r;
}

/* ---- Paginated 4-Row L3 Pro Sheet Geometry (ALWAYS 94px = 8.8mm per row!) ---- */

hui_rect_t hui_layout_l3_breadcrumb_btn(void) {
    return hui_layout_picker_back_btn();
}

hui_rect_t hui_layout_l3_card(int idx, int count) {
    int vis_count = (count > HUI_L3_PAGE_SIZE) ? HUI_L3_PAGE_SIZE : count;
    if (vis_count < 1) vis_count = 1;
    int row_in_page = idx % HUI_L3_PAGE_SIZE;
    int row_h = 94; /* 8.8 mm tall per row! 4 * 94 = 376 + 3*4 gaps = 388 */
    int gap = 4;
    int total_h = vis_count * row_h + (vis_count - 1) * gap;
    int avail_y = 82;
    int avail_h = 388;
    int start_y = avail_y + (avail_h - total_h) / 2;
    if (start_y < avail_y) start_y = avail_y;
    hui_rect_t r = {12, start_y + row_in_page * (row_h + gap), 616, row_h};
    return r;
}

hui_rect_t hui_layout_l3_ctrl_col(int idx, int count) {
    hui_rect_t row = hui_layout_l3_card(idx, count);
    int ch = 60; /* Bold 5.6mm visual control inside 8.8mm full-row touch target */
    hui_rect_t ctrl = {320, row.y + (row.h - ch) / 2, 296, ch};
    return ctrl;
}

/* ---- Quick Profiles (MR1-MR4) & FIND Geometry (y = 72..480) ---- */

hui_rect_t hui_layout_profile_mode_btn(int idx) {
    int area_x = 12;
    int area_w = 616;
    int gap = 6;
    int btn_w = (area_w - gap * 4) / 5; /* 118 x 72 px = 12.5 x 6.8 mm */
    hui_rect_t r = {area_x + idx * (btn_w + gap), 82, btn_w, 72};
    return r;
}

hui_rect_t hui_layout_profile_card(int idx) {
    int col = idx % 2;
    int row = idx / 2;
    int area_x = 12;
    int start_y = 166;
    int card_w = 304;
    int card_h = 148;
    int gap_x = 8;
    int gap_y = 8;
    hui_rect_t r = {
        area_x + col * (card_w + gap_x),
        start_y + row * (card_h + gap_y),
        card_w,
        card_h
    };
    return r;
}

hui_rect_t hui_layout_find_cat_tab(int idx) {
    int area_x = 12;
    int area_w = 616;
    int gap = 6;
    int btn_w = (area_w - gap * (HUI_FIND_CAT_COUNT - 1)) / HUI_FIND_CAT_COUNT; /* 118 x 72 px */
    hui_rect_t r = {area_x + idx * (btn_w + gap), 82, btn_w, 72};
    return r;
}

hui_rect_t hui_layout_find_card(int idx) {
    int col = idx % 2;
    int row = idx / 2;
    int area_x = 12;
    int start_y = 166;
    int card_w = 304;
    int card_h = 96;
    int gap_x = 8;
    int gap_y = 8;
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
        return 88;
    case HUI_SET_EV_COMP:
        return 32;
    case HUI_SET_WB_KELVIN:
    case HUI_SET_WHITE_BALANCE:
        return 28;
    case HUI_SET_AUDIO_GAIN:
        return 30;
    default:
        return 36;
    }
}

/* ---- Pure-Integer Normalized Vernier Helper (Zero Soft-Float!) ---- */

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

/* ---- L0-Only Top Bar (Read-Only Telemetry + Mode/FIND on Live View) ---- */

static void render_l0_top_bar(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t bar = {0, 0, HUI_WIDTH, HUI_TOPBAR_H};
    hui_fill_rect(s, bar, (pal->bg_chrome & 0x00FFFFFFu) | 0xDD000000u);
    hui_hline(s, 0, HUI_TOPBAR_H - 1, HUI_WIDTH, pal->border);

    hui_rect_t mode_hit = hui_layout_mode_mr_btn(st);
    hui_rect_t mode_vis = {mode_hit.x + 8, 8, mode_hit.w - 12, 40};
    char mode_lbl[24];
    hui_str_copy(mode_lbl, (int)sizeof(mode_lbl), hui_shoot_mode_str(st->cam.shoot_mode));
    if (st->cam.active_profile >= 0 && st->cam.active_profile < HUI_PROFILE_COUNT) {
        hui_str_cat(mode_lbl, (int)sizeof(mode_lbl), " · ");
        hui_str_cat(mode_lbl, (int)sizeof(mode_lbl), hui_profile_info(st->cam.active_profile)->code);
    }
    hui_fill_rect(s, mode_vis, pal->surface_focus);
    hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, mode_vis, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                      pal->text_primary, mode_lbl, 0);

    hui_risk_pill_t pills[4];
    int pcnt = hui_get_active_risk_pills(st, pills, 4);
    for (int i = 0; i < pcnt && i < 2; ++i) {
        hui_rect_t pr = hui_layout_risk_pill(st, i);
        if (pr.w <= 0) break;
        uint32_t dot_col = (pills[i].kind == HUI_RISK_PRECAP) ? pal->amber :
                           (pills[i].kind == HUI_RISK_S35) ? pal->red :
                           (pills[i].kind == HUI_RISK_OPENGATE) ? pal->teal : pal->text_tertiary;
        hui_fill_circle(s, (float)(pr.x + 6), (float)(pr.y + pr.h / 2), 4.0f, dot_col);
        hui_rect_t tr = {pr.x + 15, pr.y, pr.w - 15, pr.h};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, pills[i].label, 0);
    }

    hui_draw_battery_icon_pal(s, 542, 20, st->cam.battery_pct, pal);
    char batt_s[12];
    hui_int_to_str(st->cam.battery_pct, batt_s, (int)sizeof(batt_s));
    hui_str_cat(batt_s, (int)sizeof(batt_s), "%");
    hui_rect_t batt_r = {582, 8, 50, 40};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, batt_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          st->cam.battery_pct <= 25 ? pal->amber : pal->text_primary, batt_s, 0);
}

/* ---- On-Screen Feedback Toast ---- */

static void render_toast(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    if (!st || st->toast_ticks <= 0 || st->toast_text[0] == '\0') return;
    int tw = hui_text_width(HUI_FONT_LABEL, st->toast_text, 0);
    int w = tw + 48;
    if (w < 220) w = 220;
    if (w > 600) w = 600;
    int ty = (st->overlay_open && st->modal == HUI_MODAL_NONE) ? (HUI_DOCK_Y - 54) : (HUI_HEIGHT - 56);
    hui_rect_t box = {(HUI_WIDTH - w) / 2, ty, w, 44};
    hui_draw_panel(s, box, 2, pal->toast_bg, pal->border_bright, 1.0f);
    hui_rect_t fil = {box.x, box.y, box.w, 3};
    hui_fill_rect(s, fil, pal->accent);
    hui_fill_circle(s, (float)(box.x + 16), (float)(box.y + box.h / 2 + 1), 4.0f, pal->accent);
    hui_rect_t tr = {box.x + 28, box.y + 2, box.w - 36, box.h - 2};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, st->toast_text, 0);
}

/* ---- Zero-Chrome Speed-Edit Plate (Floating in L0) ---- */

static void render_speed_edit_plate(hui_surface_t *s, const hui_state_t *st,
                                    const hui_theme_colors_t *pal) {
    if (!st || !st->speed_edit_active) return;

    hui_rect_t p = hui_layout_l0_speed_plate();
    hui_draw_panel(s, p, 2, (pal->bg_chrome & 0x00FFFFFFu) | 0xEE000000u, pal->border_bright, 1.0f);

    if (st->speed_edit_setting == HUI_SET_WHITE_BALANCE) {
        hui_draw_spectral_filament(s, p.x + 1, p.y, p.w - 2, 3, 0xFFu, pal->is_night_red);
    } else {
        hui_rect_t top_fil = {p.x, p.y, p.w, 3};
        hui_fill_rect(s, top_fil, pal->accent);
    }

    hui_setting_id_t sid = st->speed_edit_setting;
    hui_rect_t lr = {p.x + 16, p.y + 10, 184, 28};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, hui_setting_title(sid), 0);

    char val_s[32];
    hui_setting_format_value(st, sid, val_s, (int)sizeof(val_s));
    hui_rect_t vr = {p.x + 202, p.y + 8, p.w - 218, 32};
    hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, vr, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                      pal->text_primary, val_s, 0);

    hui_rect_t fr = hui_layout_l0_speed_fader();
    hui_draw_vernier_fader(s, fr, setting_norm01(st, sid), setting_is_bipolar(sid),
                           11, true, pal);
}

/* ---- L0 Live View HUD Overlay ---- */

void hui_render_l0_hud(const hui_state_t *st, uint32_t *fb_argb8888) {
    if (!st || !fb_argb8888) return;
    hui_surface_t surf;
    hui_surface_init(&surf, fb_argb8888, HUI_WIDTH, HUI_HEIGHT);
    const hui_theme_colors_t *pal = hui_theme_palette((hui_theme_t)st->cam.theme_idx);

    if (st->l0_mode == HUI_L0_FULL) {
        render_l0_top_bar(&surf, st, pal);

        if (st->cam.histogram_on) {
            uint8_t bins[48];
            bool s_clip = false, h_clip = false;
            hui_compute_histogram(st, bins, &s_clip, &h_clip);
            hui_rect_t hr = {468, 336, 160, 60};
            hui_draw_histogram(&surf, hr, bins, s_clip, h_clip, true, pal);
        }

        hui_rect_t rib = {0, HUI_HEIGHT - 72, HUI_WIDTH, 72};
        hui_fill_rect(&surf, rib, (pal->bg_chrome & 0x00FFFFFFu) | 0xE4000000u);
        hui_draw_spectral_filament(&surf, 0, rib.y, HUI_WIDTH, 2, 0xCCu, pal->is_night_red);

        bool is_movie = (st->cam.shoot_mode == HUI_MODE_MOVIE);
        const char *labels[6] = {"SS", "F/", "ISO", is_movie ? "AUD" : "EV", "WB", "AF"};
        hui_setting_id_t ids[6] = {
            HUI_SET_SHUTTER, HUI_SET_APERTURE, HUI_SET_ISO,
            is_movie ? HUI_SET_AUDIO_GAIN : HUI_SET_EV_COMP,
            HUI_SET_WHITE_BALANCE, HUI_SET_AF_MODE
        };

        for (int i = 0; i < 6; ++i) {
            hui_rect_t pr = hui_layout_l0_ribbon_pill(i);
            if (i > 0) hui_vline(&surf, pr.x, pr.y + 12, pr.h - 24, pal->border);

            hui_rect_t lr = {pr.x + 6, pr.y + 10, pr.w - 12, 20};
            hui_draw_text_aligned(&surf, HUI_FONT_LABEL, lr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->text_tertiary, labels[i], 0);

            char val[32];
            if (i == 5) {
                hui_setting_format_index(HUI_SET_AF_MODE, st->cam.af_mode_idx, val, (int)sizeof(val));
            } else {
                hui_setting_format_value(st, ids[i], val, (int)sizeof(val));
            }
            hui_rect_t vr = {pr.x + 4, pr.y + 34, pr.w - 8, 28};
            uint32_t vcol = (i == 3 && !is_movie && st->cam.ev_idx != 15) ? pal->accent : pal->text_primary;
            hui_draw_text_fit(&surf, HUI_FONT_BODY, HUI_FONT_LABEL, vr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              vcol, val, 0);
        }

        hui_rect_t menu_r = hui_layout_l0_ribbon_pill(6);
        hui_fill_rect(&surf, menu_r, pal->surface_focus);
        hui_rect_t mfil = {menu_r.x, menu_r.y + 2, 3, menu_r.h - 2};
        hui_fill_rect(&surf, mfil, pal->accent);
        hui_draw_text_aligned(&surf, HUI_FONT_BODY, menu_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, "MENU", 0);
    } else if (st->l0_mode == HUI_L0_MINIMAL) {
        hui_rect_t rib = {0, HUI_HEIGHT - 60, HUI_WIDTH, 60};
        hui_fill_rect(&surf, rib, (pal->bg_chrome & 0x00FFFFFFu) | 0xDD000000u);
        hui_draw_spectral_filament(&surf, 0, rib.y, HUI_WIDTH, 1, 0xAAu, pal->is_night_red);

        bool is_movie = (st->cam.shoot_mode == HUI_MODE_MOVIE);
        hui_setting_id_t ids[6] = {
            HUI_SET_SHUTTER, HUI_SET_APERTURE, HUI_SET_ISO,
            is_movie ? HUI_SET_AUDIO_GAIN : HUI_SET_EV_COMP,
            HUI_SET_WHITE_BALANCE, HUI_SET_AF_MODE
        };
        for (int i = 0; i < 6; ++i) {
            hui_rect_t pr = {i * 90, rib.y, 90, rib.h};
            if (i > 0) hui_vline(&surf, pr.x, pr.y + 12, rib.h - 24, pal->border);
            char val[32];
            hui_setting_format_value(st, ids[i], val, (int)sizeof(val));
            uint32_t vcol = (i == 3 && !is_movie && st->cam.ev_idx != 15) ? pal->accent : pal->text_primary;
            hui_draw_text_fit(&surf, HUI_FONT_BODY, HUI_FONT_LABEL, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              vcol, val, 0);
        }
        hui_rect_t menu_r = {540, rib.y, 100, rib.h};
        hui_vline(&surf, menu_r.x, menu_r.y + 2, menu_r.h - 2, pal->accent);
        hui_draw_text_aligned(&surf, HUI_FONT_BODY, menu_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_second, "MENU", 0);
    }

    render_speed_edit_plate(&surf, st, pal);
    render_toast(&surf, st, pal);
}

/* ---- Single 76px (7.1mm) L1 Bottom Thumb Bar (4 Giant 160x76px Targets!) ---- */

static void render_l1_thumb_bar(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_rect_t dock = {0, HUI_DOCK_Y, HUI_WIDTH, HUI_DOCK_H};
    hui_fill_rect(s, dock, pal->bg_chrome);
    hui_hline(s, 0, HUI_DOCK_Y, HUI_WIDTH, pal->border);

    /* Slot 0: Mode / MR1 (on Control) OR "< CONTROL" (on sub-sections) */
    hui_rect_t b0 = hui_layout_dock_tab(0);
    if (st->active_tab == HUI_TAB_CONTROL) {
        char mode_lbl[24];
        hui_str_copy(mode_lbl, (int)sizeof(mode_lbl), hui_shoot_mode_str(st->cam.shoot_mode));
        if (st->cam.active_profile >= 0 && st->cam.active_profile < HUI_PROFILE_COUNT) {
            hui_str_cat(mode_lbl, (int)sizeof(mode_lbl), " · ");
            hui_str_cat(mode_lbl, (int)sizeof(mode_lbl), hui_profile_info(st->cam.active_profile)->code);
        }
        bool mr_lit = (st->cam.shoot_mode == HUI_MODE_MOVIE) || (st->cam.active_profile >= 0);
        if (mr_lit) {
            hui_fill_rect(s, b0, pal->surface_focus);
            hui_rect_t fil = {b0.x, b0.y, b0.w, 3};
            hui_fill_rect(s, fil, pal->accent);
        }
        /* Subtle risk dot top-right if Pre-Cap or Open Gate active */
        hui_risk_pill_t pills[2];
        int pcnt = hui_get_active_risk_pills(st, pills, 2);
        if (pcnt > 0) {
            uint32_t dc = (pills[0].kind == HUI_RISK_PRECAP) ? pal->amber :
                          (pills[0].kind == HUI_RISK_S35) ? pal->red : pal->teal;
            hui_fill_circle(s, (float)(b0.x + b0.w - 11), (float)(b0.y + 13), 3.5f, dc);
        }
        hui_rect_t t0 = {b0.x + 8, b0.y + 11, b0.w - (pcnt > 0 ? 24 : 16), 31};
        hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, t0, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, mode_lbl, 0);
        hui_rect_t s0 = {b0.x + 8, b0.y + 44, b0.w - 16, 22};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, s0, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, pcnt > 0 ? pills[0].label : "PROFILES", 0);
    } else {
        hui_draw_icon(s, HUI_ICON_BACK, b0.x + 26, b0.y + b0.h / 2, 16, pal->text_primary);
        hui_rect_t t0 = {b0.x + 38, b0.y, b0.w - 46, b0.h};
        hui_draw_text_aligned(s, HUI_FONT_BODY, t0, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, "CONTROL", 0);
    }

    /* Slot 1: SECTIONS Hub (highlights active section name!) */
    hui_rect_t b1 = hui_layout_dock_tab(1);
    hui_vline(s, b1.x, b1.y + 14, b1.h - 28, pal->border);
    bool in_sec = (st->active_tab != HUI_TAB_CONTROL);
    if (in_sec) {
        hui_fill_rect(s, b1, pal->surface_focus);
        hui_rect_t fil = {b1.x, b1.y, b1.w, 3};
        hui_fill_rect(s, fil, pal->accent);
    }
    hui_draw_icon(s, HUI_ICON_CONTROL, b1.x + b1.w / 2, b1.y + 24, 18,
                  in_sec ? pal->accent : pal->text_second);
    hui_rect_t t1 = {b1.x + 4, b1.y + 42, b1.w - 8, 24};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, t1, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          in_sec ? pal->text_primary : pal->text_second,
                          in_sec ? hui_tab_name(st->active_tab) : "SECTIONS", 0);

    /* Slot 2: FIND */
    hui_rect_t b2 = hui_layout_dock_tab(2);
    hui_vline(s, b2.x, b2.y + 14, b2.h - 28, pal->border);
    hui_draw_icon(s, HUI_ICON_SEARCH, b2.x + b2.w / 2, b2.y + 24, 18, pal->text_second);
    hui_rect_t t2 = {b2.x + 4, b2.y + 42, b2.w - 8, 24};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, t2, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_second, "FIND", 0);

    /* Slot 3: Battery % + Close X (Fitts bottom-right corner!) */
    hui_rect_t b3 = hui_layout_dock_tab(3);
    hui_vline(s, b3.x, b3.y + 14, b3.h - 28, pal->border);
    hui_draw_battery_icon_pal(s, b3.x + 18, b3.y + 16, st->cam.battery_pct, pal);
    char batt_s[12];
    hui_int_to_str(st->cam.battery_pct, batt_s, (int)sizeof(batt_s));
    hui_str_cat(batt_s, (int)sizeof(batt_s), "%");
    hui_rect_t bt = {b3.x + 14, b3.y + 42, 56, 24};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, bt, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          st->cam.battery_pct <= 25 ? pal->amber : pal->text_second, batt_s, 0);

    hui_rect_t x_box = {b3.x + 88, b3.y + 12, 58, 52};
    hui_fill_rect(s, x_box, pal->surface_lift);
    hui_draw_icon(s, HUI_ICON_CLOSE, x_box.x + x_box.w / 2, x_box.y + x_box.h / 2, 18, pal->text_primary);
}

/* ---- Inline Audio VU Meter ---- */

static void render_audio_meter_bars(hui_surface_t *s, int x, int y, int w, int lvl_l, int lvl_r,
                                    const hui_theme_colors_t *pal) {
    const char *ch[2] = {"L", "R"};
    int lvls[2] = { hui_clampi(lvl_l, 0, 100), hui_clampi(lvl_r, 0, 100) };
    int segs = 18;
    int bx = x + 18;
    int bw = w - 18;
    int gap = 2;
    int sw = (bw - gap * (segs - 1)) / segs;
    if (sw < 3) sw = 3;

    for (int row = 0; row < 2; ++row) {
        int ry = y + row * 16;
        hui_rect_t lr = {x, ry - 3, 14, 16};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, ch[row], 0);
        int lit_segs = (lvls[row] * segs + 50) / 100;
        for (int i = 0; i < segs; ++i) {
            hui_rect_t seg = {bx + i * (sw + gap), ry, sw, 9};
            uint32_t col = pal->surface_well;
            if (i < lit_segs) {
                if (i >= 15) col = pal->red;
                else if (i >= 12) col = pal->amber;
                else col = pal->green;
            }
            hui_fill_rect(s, seg, col);
        }
    }
}

/* ---- L1 Giant Matte Tile Renderer (56px Hero Numerals, Borderless Calm) ---- */

static void format_tile_context_hint(const hui_state_t *st, hui_setting_id_t id, char *out, int cap) {
    out[0] = '\0';
    switch (id) {
    case HUI_SET_SHUTTER:
        if (st->cam.shoot_mode == HUI_MODE_MOVIE) hui_str_copy(out, cap, "180° GUIDE");
        else hui_setting_format_index(HUI_SET_SHUTTER_TYPE, st->cam.shutter_type_idx, out, cap);
        break;
    case HUI_SET_ISO:
        if (st->cam.picture_prof_idx == 1 && (st->cam.iso_idx == 13 || st->cam.iso_idx == 18)) {
            hui_str_copy(out, cap, "S-LOG3 BASE");
        } else if (st->cam.iso_idx == 0) {
            char ms[16];
            hui_setting_format_index(HUI_SET_AUTO_ISO_MIN_SS, st->cam.auto_iso_min_ss_idx, ms, (int)sizeof(ms));
            hui_str_copy(out, cap, "MIN ");
            hui_str_cat(out, cap, ms);
        }
        break;
    case HUI_SET_AF_MODE:
        if (st->cam.subject_rec_idx == 0) hui_str_copy(out, cap, "AUTO+ AF");
        else if (st->cam.subject_rec_idx != 8) hui_setting_format_index(HUI_SET_SUBJECT_REC, st->cam.subject_rec_idx, out, cap);
        break;
    case HUI_SET_DRIVE_MODE:
        if (st->cam.precapture_on) {
            char bs[12];
            hui_setting_format_index(HUI_SET_PRECAPTURE_BUF, st->cam.precapture_buf_idx, bs, (int)sizeof(bs));
            hui_str_copy(out, cap, "PRE-CAP ");
            hui_str_cat(out, cap, bs);
        }
        break;
    case HUI_SET_WHITE_BALANCE:
        if (st->cam.wb_shift_ab != 0 || st->cam.wb_shift_gm != 0) hui_format_wb_shift(st, out, cap);
        break;
    default:
        break;
    }
}

static void render_tile(hui_surface_t *s, const hui_state_t *st, hui_tab_t tab,
                        int tile_idx, const hui_theme_colors_t *pal) {
    hui_rect_t r = hui_layout_tile(tab, tile_idx);
    hui_setting_id_t id = hui_tab_tile_setting_ex(st, tab, tile_idx);

    bool focused = (st->focused_tile == tile_idx);
    bool pressed = (st->pressed_tile == tile_idx);
    bool is_sun  = (st->cam.theme_idx == HUI_THEME_SUNLIGHT);

    uint32_t bg = pressed ? pal->surface_press :
                  focused ? pal->surface_focus : pal->surface;

    if (focused || pressed) {
        hui_draw_panel(s, r, 2, bg, pal->border_bright, 1.0f);
        hui_rect_t fil = {r.x, r.y, r.w, 3};
        hui_fill_rect(s, fil, pal->accent);
    } else if (is_sun) {
        hui_draw_panel(s, r, 2, bg, pal->border, 1.0f);
    } else {
        hui_fill_rect(s, r, bg);
    }

    const char *title = hui_setting_title(id);
    if (tab == HUI_TAB_CONTROL && id == HUI_SET_AF_MODE) title = "FOCUS";
    if (tab == HUI_TAB_CONTROL && id == HUI_SET_EV_COMP) title = "EXPOSURE";
    if (tab == HUI_TAB_CONTROL && id == HUI_SET_WHITE_BALANCE) title = "WHITE BAL";

    hui_rect_t title_r = {r.x + 14, r.y + 14, r.w - 28, 22};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, title_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          focused ? pal->text_primary : pal->text_second, title, 0);

    char val_s[40];
    if (id == HUI_SET_EV_COMP) {
        hui_setting_format_index(HUI_SET_EV_COMP, st->cam.ev_idx, val_s, (int)sizeof(val_s));
    } else {
        hui_setting_format_value(st, id, val_s, (int)sizeof(val_s));
    }

    bool has_micro = (id == HUI_SET_EV_COMP ||
                      id == HUI_SET_TRACKING_SENS ||
                      id == HUI_SET_BRIGHTNESS ||
                      id == HUI_SET_AUDIO_GAIN);

    int val_y = has_micro ? (r.y + 48) : (r.y + (r.h - 60) / 2 + 2);
    hui_rect_t val_r = {r.x + 12, val_y, r.w - 22, 60};
    uint32_t val_col = (id == HUI_SET_EV_COMP && st->cam.ev_idx != 15) ? pal->accent : pal->text_primary;
    int val_trk = (hui_text_width(HUI_FONT_VALUE_LG, val_s, 0) > val_r.w &&
                   hui_text_width(HUI_FONT_VALUE_LG, val_s, -2) <= val_r.w) ? -2 : 0;
    hui_draw_text_fit(s, HUI_FONT_VALUE_LG, HUI_FONT_VALUE_MD,
                      val_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                      val_col, val_s, val_trk);

    if (id == HUI_SET_EV_COMP) {
        hui_rect_t fr = {r.x + 14, r.y + r.h - 54, r.w - 28, 22};
        hui_draw_vernier_fader(s, fr, setting_norm01(st, HUI_SET_EV_COMP), true, 11,
                               focused || (st->cam.ev_idx != 15), pal);
        hui_rect_t l0 = {fr.x, fr.y + 24, 30, 18};
        hui_rect_t l1 = {fr.x + fr.w / 2 - 15, fr.y + 24, 30, 18};
        hui_rect_t l2 = {fr.x + fr.w - 30, fr.y + 24, 30, 18};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, l0, HUI_ALIGN_LEFT,   HUI_VALIGN_MIDDLE, pal->text_tertiary, "-5", 0);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, l1, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->text_second,   "0",  0);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, l2, HUI_ALIGN_RIGHT,  HUI_VALIGN_MIDDLE, pal->text_tertiary, "+5", 0);
    } else if (id == HUI_SET_AUDIO_GAIN) {
        render_audio_meter_bars(s, r.x + 14, r.y + r.h - 48, r.w - 28,
                                st->cam.audio_level_l, st->cam.audio_level_r, pal);
    } else if (id == HUI_SET_TRACKING_SENS) {
        hui_rect_t fr = {r.x + 14, r.y + r.h - 44, r.w - 28, 22};
        hui_draw_vernier_fader(s, fr, setting_norm01(st, HUI_SET_TRACKING_SENS), false, 5, true, pal);
    } else if (id == HUI_SET_BRIGHTNESS) {
        hui_rect_t fr = {r.x + 14, r.y + r.h - 38, r.w - 28, 22};
        hui_draw_vernier_fader(s, fr, setting_norm01(st, HUI_SET_BRIGHTNESS), true, 5, true, pal);
    } else {
        char hint[32];
        format_tile_context_hint(st, id, hint, (int)sizeof(hint));
        if (hint[0] != '\0') {
            hui_rect_t hr = {r.x + 14, r.y + r.h - 34, r.w - 28, 22};
            hui_draw_text_aligned(s, HUI_FONT_LABEL, hr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                                  pal->text_tertiary, hint, 0);
        }
    }
}

/* ---- System Tab Bottom Return-to-Stock Action Strip (72px = 6.8mm!) ---- */

static void render_system_action_strip(hui_surface_t *s, const hui_state_t *st,
                                       const hui_theme_colors_t *pal) {
    hui_rect_t strip = hui_layout_system_exit_btn();
    bool focused = (st->focused_tile == 6);
    hui_draw_panel(s, strip, 2,
                   focused ? pal->surface_focus : pal->surface,
                   focused ? pal->accent : pal->border_bright, focused ? 2.0f : 1.0f);
    if (focused) {
        hui_rect_t fil = {strip.x, strip.y, strip.w, 3};
        hui_fill_rect(s, fil, pal->accent);
    }
    hui_draw_text_aligned(s, HUI_FONT_BODY, strip, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, "RETURN TO STOCK SONY UI", 0);
}

/* ---- Single Unified 72px Modal Header (Fitts Corner Anchoring!) ---- */

static void render_modal_header(hui_surface_t *s, const hui_theme_colors_t *pal,
                                const char *back_label,
                                const char *title,
                                const char *aux_label) {
    hui_rect_t hdr = {0, 0, HUI_WIDTH, HUI_MODAL_HDR_H};
    hui_fill_rect(s, hdr, pal->bg_chrome);
    hui_hline(s, 0, HUI_MODAL_HDR_H - 1, HUI_WIDTH, pal->border);

    hui_rect_t back_hit = hui_layout_picker_back_btn();
    hui_rect_t back_vis = {back_hit.x + 8, 8, back_hit.w - 14, 56};
    hui_fill_rect(s, back_vis, pal->surface_lift);
    hui_draw_icon(s, HUI_ICON_BACK, back_vis.x + 20, back_vis.y + back_vis.h / 2, 15, pal->text_primary);
    hui_rect_t back_lbl = {back_vis.x + 32, back_vis.y, back_vis.w - 38, back_vis.h};
    hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, back_lbl,
                      HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                      pal->text_primary, back_label, 0);

    bool has_aux = (aux_label && aux_label[0] != '\0');
    int tx0 = back_hit.w + 4;
    int tx1 = has_aux ? 378 : 502;
    hui_rect_t tr = {tx0, 8, tx1 - tx0, 56};
    hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, tr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                      pal->text_primary, title, 0);

    if (has_aux) {
        hui_rect_t aux_hit = hui_layout_picker_more_btn();
        hui_rect_t aux_vis = {aux_hit.x + 4, 8, aux_hit.w - 8, 56};
        hui_fill_rect(s, aux_vis, pal->surface_lift);
        hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, aux_vis, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, aux_label, 0);
    }

    hui_rect_t done_hit = hui_layout_picker_done_btn();
    hui_rect_t done_vis = {done_hit.x + 2, 8, done_hit.w - 10, 56};
    hui_fill_rect(s, done_vis, pal->accent);
    hui_draw_text_aligned(s, HUI_FONT_BODY, done_vis, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->bg_canvas, "DONE", 0);
}

/* ---- Hasselblad 2x2 Giant Category Hub Modal ---- */

static void render_hub_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    render_modal_header(s, pal, "BACK", "SECTIONS", NULL);

    static const hui_tab_t k_hub_tabs[4] = {
        HUI_TAB_CAPTURE, HUI_TAB_FOCUS, HUI_TAB_VIDEO, HUI_TAB_SYSTEM
    };
    static const hui_icon_id_t k_hub_icons[4] = {
        HUI_ICON_CAPTURE, HUI_ICON_FOCUS, HUI_ICON_VIDEO, HUI_ICON_SYSTEM
    };

    for (int i = 0; i < 4; ++i) {
        hui_rect_t r = hui_layout_hub_card(i);
        bool focused = (st->hub_focus == i);
        bool active  = (st->active_tab == k_hub_tabs[i]);

        if (focused || active) {
            hui_draw_panel(s, r, 2, pal->surface_focus, pal->border_bright, 1.0f);
            hui_rect_t fil = {r.x, r.y, r.w, 3};
            hui_fill_rect(s, fil, pal->accent);
        } else {
            hui_fill_rect(s, r, pal->surface);
        }

        hui_draw_icon(s, k_hub_icons[i], r.x + 34, r.y + 38, 26,
                      (focused || active) ? pal->accent : pal->text_second);

        hui_rect_t title_r = {r.x + 62, r.y + 20, r.w - 92, 36};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, title_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, hui_tab_name(k_hub_tabs[i]), 0);

        hui_rect_t chev = {r.x + r.w - 34, r.y + 20, 22, 36};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, chev, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                              (focused || active) ? pal->accent : pal->text_tertiary, "›", 0);

        /* Live 2-item summary inside each giant card */
        char line1[48], line2[48], tmp[24];
        line1[0] = '\0'; line2[0] = '\0';
        if (i == 0) {
            hui_setting_format_value(st, HUI_SET_DRIVE_MODE, line1, (int)sizeof(line1));
            hui_str_cat(line1, (int)sizeof(line1), " · ");
            hui_setting_format_value(st, HUI_SET_FILE_FORMAT, tmp, (int)sizeof(tmp));
            hui_str_cat(line1, (int)sizeof(line1), tmp);
            hui_str_copy(line2, (int)sizeof(line2), st->cam.precapture_on ? "Pre-Capture ON" : "Drive · Shutter · Color");
        } else if (i == 1) {
            hui_setting_format_value(st, HUI_SET_AF_MODE, line1, (int)sizeof(line1));
            hui_str_cat(line1, (int)sizeof(line1), " · ");
            hui_setting_format_value(st, HUI_SET_SUBJECT_REC, tmp, (int)sizeof(tmp));
            hui_str_cat(line1, (int)sizeof(line1), tmp);
            hui_setting_format_value(st, HUI_SET_FOCUS_AREA, line2, (int)sizeof(line2));
        } else if (i == 2) {
            hui_setting_format_value(st, HUI_SET_VIDEO_RES, line1, (int)sizeof(line1));
            hui_str_cat(line1, (int)sizeof(line1), " · ");
            hui_setting_format_value(st, HUI_SET_VIDEO_FPS, tmp, (int)sizeof(tmp));
            hui_str_cat(line1, (int)sizeof(line1), tmp);
            hui_setting_format_value(st, HUI_SET_PICTURE_PROFILE, line2, (int)sizeof(line2));
        } else {
            hui_setting_format_index(HUI_SET_THEME, st->cam.theme_idx, line1, (int)sizeof(line1));
            hui_str_cat(line1, (int)sizeof(line1), " · ");
            hui_int_to_str(st->cam.battery_pct, tmp, (int)sizeof(tmp));
            hui_str_cat(line1, (int)sizeof(line1), tmp);
            hui_str_cat(line1, (int)sizeof(line1), "%");
            hui_str_copy(line2, (int)sizeof(line2), "Display · Storage · Stock UI");
        }

        hui_rect_t s1 = {r.x + 20, r.y + 92, r.w - 40, 32};
        hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, s1, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, line1, 0);
        hui_rect_t s2 = {r.x + 20, r.y + 132, r.w - 40, 26};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, s2, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_second, line2, 0);
    }
}

/* ---- Inline Sub-Controls Bar (86px = 8.1mm Tall Cards) ---- */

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

        hui_fill_rect(s, cr, lit ? pal->surface_focus : pal->surface);
        if (lit) {
            hui_rect_t fil = {cr.x, cr.y, cr.w, 3};
            hui_fill_rect(s, fil, pal->accent);
        }

        hui_rect_t lr = {cr.x + 14, cr.y + 12, cr.w - 28, 20};
        hui_draw_text_fit(s, HUI_FONT_LABEL, HUI_FONT_LABEL, lr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, ctrls[i].label, 0);

        if (is_tog) {
            hui_draw_toggle_pill_pal(s, cr.x + cr.w - 100, cr.y + 40, val != 0, pal);
            hui_rect_t vr = {cr.x + 14, cr.y + 40, cr.w - 118, 34};
            hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, vr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              val ? pal->text_primary : pal->text_second,
                              val ? "On" : "Off", 0);
        } else {
            char vs[32];
            hui_setting_format_index(sid, val, vs, (int)sizeof(vs));
            hui_rect_t vr = {cr.x + 14, cr.y + 40, cr.w - 44, 34};
            hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, vr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_primary, vs, 0);
            hui_rect_t ar = {cr.x + cr.w - 28, cr.y + 40, 18, 34};
            hui_draw_text_aligned(s, HUI_FONT_BODY, ar, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                  pal->accent, "›", 0);
        }
    }
}

/* ---- Precision Touch Vernier Scale Track ---- */

static void render_scale_ruler(hui_surface_t *s, const hui_state_t *st,
                               hui_setting_id_t scale_id, hui_rect_t track,
                               bool show_spectral, const hui_theme_colors_t *pal) {
    hui_draw_panel(s, track, 2, pal->surface, pal->border, 1.0f);
    if (show_spectral) {
        hui_draw_spectral_filament(s, track.x + 1, track.y, track.w - 2, 2, 0xFFu, pal->is_night_red);
    }

    int count = hui_setting_count(scale_id);
    int cur_val = hui_setting_get(st, scale_id);
    int step_px = hui_layout_scale_step_px(scale_id);
    int stride = hui_setting_major_stride(scale_id);
    int center_x = track.x + track.w / 2;
    int sub_px = st->dragging_scale ? st->drag_px_accum : 0;

    hui_rect_t clip_r = {track.x + 6, track.y + 4, track.w - 12, track.h - 8};
    hui_set_clip(s, clip_r);

    int base_y = track.y + track.h - 46;
    hui_hline(s, track.x + 10, base_y, track.w - 20, pal->border_bright);

    int min_lbl_gap = 72;
    int last_lbl_x = -9999;

    for (int i = 0; i < count; ++i) {
        int tx = center_x + (i - cur_val) * step_px + sub_px;
        if (tx < track.x - 44 || tx > track.x + track.w + 44) continue;

        bool is_cur = (i == cur_val);
        bool is_major = (i % stride == 0) || (i == 0) || (i == count - 1);
        if (scale_id == HUI_SET_ISO) {
            is_major = (i == 0) || (i >= 4 && (i - 4) % 3 == 0);
        }

        bool is_base_iso = (scale_id == HUI_SET_ISO &&
                            st->cam.picture_prof_idx == 1 &&
                            (i == 13 || i == 18));

        int th = is_major ? 42 : (is_base_iso ? 34 : 20);
        int ty = base_y - th;
        uint32_t col = is_cur ? pal->accent :
                       is_base_iso ? pal->teal :
                       is_major ? pal->text_second : pal->border_bright;
        int tw = (is_cur || is_major) ? 2 : 1;

        hui_rect_t tick = {tx - tw / 2, ty, tw, th};
        hui_fill_rect(s, tick, col);

        if (is_base_iso && tx >= track.x + 30 && tx <= track.x + track.w - 30) {
            hui_rect_t br = {tx - 26, track.y + 10, 52, 20};
            hui_draw_text_aligned(s, HUI_FONT_LABEL, br, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->teal, "BASE", 0);
        }

        if ((is_major || is_base_iso) && tx >= track.x + 36 && tx <= track.x + track.w - 36 &&
            (tx - last_lbl_x >= min_lbl_gap || is_cur)) {
            char lbl[16];
            hui_setting_format_index(scale_id, i, lbl, (int)sizeof(lbl));
            hui_rect_t lr = {tx - 44, base_y + 10, 88, 28};
            hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, lr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              is_cur ? pal->accent : (is_base_iso ? pal->teal : pal->text_second),
                              lbl, 0);
            last_lbl_x = tx;
        }
    }

    hui_reset_clip(s);

    int needle_top = track.y + 14;
    hui_rect_t needle = {center_x - 1, needle_top, 3, (base_y - needle_top) + 4};
    hui_fill_rect(s, needle, pal->accent);
    for (int row = 0; row < 10; ++row) {
        int half = 9 - row;
        if (half < 1) half = 1;
        hui_rect_t tri = {center_x - half, track.y + 4 + row, half * 2 + 1, 1};
        hui_fill_rect(s, tri, pal->accent);
    }
}

/* ---- Split 2-View White Balance (TEMP View | Giant 384x384 TINT View) ---- */

static void render_picker_wb(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    char shift_s[24];
    hui_format_wb_shift(st, shift_s, (int)sizeof(shift_s));
    bool shifted = (st->cam.wb_shift_ab != 0 || st->cam.wb_shift_gm != 0);

    if (st->wb_tint_view) {
        render_modal_header(s, pal, "BACK", "WB TINT PAD", "TEMP ‹");

        /* Left: GIANT 384x384px (40.6 x 36.1 mm) interactive 2D A-B / G-M pad */
        hui_rect_t pad = hui_layout_wb_tint_pad();
        hui_draw_panel(s, pad, 2, pal->surface_well, pal->border_bright, 1.0f);
        hui_draw_spectral_filament(s, pad.x + 1, pad.y, pad.w - 2, 3, 0xFFu, pal->is_night_red);

        if (!pal->is_night_red) {
            int hw = pad.w / 2, hh = pad.h / 2;
            hui_rect_t q_tl = {pad.x + 1,  pad.y + 3,  hw - 1, hh - 3};
            hui_rect_t q_tr = {pad.x + hw, pad.y + 3,  hw - 1, hh - 3};
            hui_rect_t q_bl = {pad.x + 1,  pad.y + hh, hw - 1, hh - 1};
            hui_rect_t q_br = {pad.x + hw, pad.y + hh, hw - 1, hh - 1};
            hui_fill_rect(s, q_tl, 0xFF112222u);
            hui_fill_rect(s, q_tr, 0xFF222211u);
            hui_fill_rect(s, q_bl, 0xFF111122u);
            hui_fill_rect(s, q_br, 0xFF221111u);
        }

        for (int i = 1; i < 4; ++i) {
            int gx = pad.x + (pad.w * i) / 4;
            int gy = pad.y + (pad.h * i) / 4;
            uint32_t gc = (i == 2) ? pal->border_bright : pal->border;
            hui_vline(s, gx, pad.y + 3, pad.h - 6, gc);
            hui_hline(s, pad.x + 3, gy, pad.w - 6, gc);
        }

        hui_rect_t lg = {pad.x + pad.w / 2 - 20, pad.y + 8, 40, 26};
        hui_rect_t lm = {pad.x + pad.w / 2 - 20, pad.y + pad.h - 34, 40, 26};
        hui_rect_t lb = {pad.x + 10, pad.y + pad.h / 2 - 13, 28, 26};
        hui_rect_t la = {pad.x + pad.w - 38, pad.y + pad.h / 2 - 13, 28, 26};
        hui_draw_text_aligned(s, HUI_FONT_BODY, lg, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->green, "G", 0);
        hui_draw_text_aligned(s, HUI_FONT_BODY, lm, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->red,   "M", 0);
        hui_draw_text_aligned(s, HUI_FONT_BODY, lb, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->teal,  "B", 0);
        hui_draw_text_aligned(s, HUI_FONT_BODY, la, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->amber, "A", 0);

        int dot_xi = pad.x + pad.w / 2 + (st->cam.wb_shift_ab * (pad.w * 44)) / (14 * 100);
        int dot_yi = pad.y + pad.h / 2 - (st->cam.wb_shift_gm * (pad.h * 44)) / (14 * 100);
        hui_hline(s, pad.x + 3, dot_yi, pad.w - 6, (pal->accent & 0x00FFFFFFu) | 0x77000000u);
        hui_vline(s, dot_xi, pad.y + 3, pad.h - 6, (pal->accent & 0x00FFFFFFu) | 0x77000000u);
        hui_fill_circle(s, (float)dot_xi, (float)dot_yi, 11.0f, pal->accent);
        hui_fill_circle(s, (float)dot_xi, (float)dot_yi, 4.0f, pal->text_primary);

        /* Right column: Giant 220px-wide readout + RESET + AWB PRIO + KELVIN */
        hui_rect_t read_c = {408, 84, 220, 84};
        hui_fill_rect(s, read_c, pal->surface);
        hui_rect_t rl = {read_c.x + 14, read_c.y + 12, read_c.w - 28, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, rl, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_second, "SHIFT", 0);
        hui_rect_t rv = {read_c.x + 14, read_c.y + 38, read_c.w - 28, 36};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, rv, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              shifted ? pal->accent : pal->text_primary, shift_s, 0);

        hui_rect_t rst = hui_layout_wb_tint_reset_btn();
        hui_fill_rect(s, rst, pal->surface_lift);
        hui_draw_text_aligned(s, HUI_FONT_BODY, rst, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              shifted ? pal->text_primary : pal->text_second, "RESET TINT", 0);

        hui_rect_t awb = hui_layout_wb_tint_awb_btn();
        hui_fill_rect(s, awb, pal->surface);
        hui_rect_t al = {awb.x + 14, awb.y + 14, awb.w - 28, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, al, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_second, "AWB PRIORITY", 0);
        char ap_s[24];
        hui_setting_format_index(HUI_SET_AWB_PRIORITY, st->cam.awb_priority_idx, ap_s, (int)sizeof(ap_s));
        hui_rect_t av = {awb.x + 14, awb.y + 44, awb.w - 40, 36};
        hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, av, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, ap_s, 0);
        hui_rect_t aa = {awb.x + awb.w - 28, awb.y + 44, 18, 36};
        hui_draw_text_aligned(s, HUI_FONT_BODY, aa, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->accent, "›", 0);

        hui_rect_t bkb = hui_layout_wb_tint_back_btn();
        hui_fill_rect(s, bkb, pal->surface_lift);
        hui_draw_text_aligned(s, HUI_FONT_BODY, bkb, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              pal->text_primary, "‹ KELVIN", 0);
        return;
    }

    /* TEMP View (Default): Huge 56px Kelvin + 616x138 Ruler + 4 Giant Presets + Mode/Tint Cards */
    render_modal_header(s, pal, "BACK", "WHITE BALANCE", "TINT ›");

    char val_s[32];
    hui_setting_format_value(st, HUI_SET_WHITE_BALANCE, val_s, (int)sizeof(val_s));
    hui_rect_t hero_r = {60, 76, HUI_WIDTH - 120, 64};
    hui_draw_text_fit(s, HUI_FONT_VALUE_LG, HUI_FONT_VALUE_MD, hero_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                      pal->text_primary, val_s, 0);
    hui_rect_t underline = {(HUI_WIDTH - 56) / 2, 144, 56, 3};
    hui_fill_rect(s, underline, pal->accent);

    render_scale_ruler(s, st, HUI_SET_WB_KELVIN, hui_layout_wb_scale_track(), true, pal);

    hui_preset_item_t presets[HUI_MAX_PRESETS];
    int pcnt = hui_setting_get_presets(HUI_SET_WB_KELVIN, presets, HUI_MAX_PRESETS);
    for (int i = 0; i < pcnt; ++i) {
        hui_rect_t pr = hui_layout_wb_preset_btn(i, pcnt);
        bool active = (st->cam.wb_mode_idx == 6 && st->cam.wb_kelvin_idx == presets[i].value_idx);
        hui_fill_rect(s, pr, active ? pal->surface_focus : pal->surface);
        if (active) {
            hui_rect_t fil = {pr.x, pr.y, pr.w, 3};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_aligned(s, HUI_FONT_BODY, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, presets[i].label, 0);
    }

    /* Bottom Row: 2 giant 304x86 cards (WB MODE cycler + 2D TINT PAD launcher) */
    hui_rect_t mc = hui_layout_wb_mode_card();
    hui_fill_rect(s, mc, pal->surface);
    hui_rect_t ml = {mc.x + 16, mc.y + 12, mc.w - 32, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, ml, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "WB MODE", 0);
    char wm_s[24];
    hui_setting_format_index(HUI_SET_WHITE_BALANCE, st->cam.wb_mode_idx, wm_s, (int)sizeof(wm_s));
    hui_rect_t mv = {mc.x + 16, mc.y + 40, mc.w - 48, 36};
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, mv, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, wm_s, 0);
    hui_rect_t ma = {mc.x + mc.w - 32, mc.y + 40, 20, 36};
    hui_draw_text_aligned(s, HUI_FONT_BODY, ma, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->accent, "›", 0);

    hui_rect_t tc = hui_layout_wb_tint_card();
    hui_fill_rect(s, tc, shifted ? pal->surface_focus : pal->surface);
    if (shifted) {
        hui_rect_t fil = {tc.x, tc.y, tc.w, 3};
        hui_fill_rect(s, fil, pal->accent);
    }
    hui_rect_t tl = {tc.x + 16, tc.y + 12, tc.w - 32, 20};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, tl, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "2D A–B / G–M TINT", 0);
    hui_rect_t tv = {tc.x + 16, tc.y + 40, tc.w - 48, 36};
    hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, tv, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          shifted ? pal->accent : pal->text_primary, shift_s, 0);
    hui_rect_t ta = {tc.x + tc.w - 32, tc.y + 40, 20, 36};
    hui_draw_text_aligned(s, HUI_FONT_BODY, ta, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->accent, "›", 0);
}

/* ---- Dial-First L2 Precision Scale Picker ---- */

static void render_picker_scale(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    if (st->picker_setting == HUI_SET_WHITE_BALANCE) {
        render_picker_wb(s, st, pal);
        return;
    }

    hui_setting_id_t setting = st->picker_setting;
    bool has_l3 = (hui_setting_l3_sheet(setting) != HUI_L3_NONE);

    render_modal_header(s, pal, "BACK", hui_setting_title(setting), has_l3 ? "MORE ›" : NULL);

    char val_s[40];
    hui_setting_format_value(st, setting, val_s, (int)sizeof(val_s));
    if (setting == HUI_SET_BRIGHTNESS) {
        hui_setting_format_index(HUI_SET_BRIGHTNESS, st->cam.brightness_idx, val_s, (int)sizeof(val_s));
    }

    if (setting == HUI_SET_EV_COMP) {
        hui_rect_t hero_r = {16, 78, 254, 66};
        hui_draw_text_fit(s, HUI_FONT_VALUE_LG, HUI_FONT_VALUE_MD, hero_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, val_s, 0);

        uint8_t bins[48];
        bool s_clip = false, h_clip = false;
        hui_compute_histogram(st, bins, &s_clip, &h_clip);

        hui_rect_t hist_r = {284, 78, 344, 68};
        hui_draw_histogram(s, hist_r, bins, s_clip, h_clip, true, pal);
    } else if (setting == HUI_SET_AUDIO_GAIN) {
        hui_rect_t hero_r = {16, 78, 210, 66};
        hui_draw_text_fit(s, HUI_FONT_VALUE_LG, HUI_FONT_VALUE_MD, hero_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, val_s, 0);
        render_audio_meter_bars(s, 236, 94, 392, st->cam.audio_level_l, st->cam.audio_level_r, pal);
    } else {
        hui_rect_t hero_r = {60, 76, HUI_WIDTH - 120, 64};
        hui_draw_text_fit(s, HUI_FONT_VALUE_LG, HUI_FONT_VALUE_MD, hero_r, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          pal->text_primary, val_s, 0);
        hui_rect_t underline = {(HUI_WIDTH - 56) / 2, 144, 56, 3};
        hui_fill_rect(s, underline, pal->accent);
    }

    render_scale_ruler(s, st, setting, hui_layout_picker_scale_track(), false, pal);

    /* 4 Giant Quick-Preset Buttons (148x74px = 15.6x7.0mm!) */
    hui_preset_item_t presets[HUI_MAX_PRESETS];
    int pcount = hui_setting_get_presets(setting, presets, HUI_MAX_PRESETS);
    int cur_val = hui_setting_get(st, setting);
    for (int i = 0; i < pcount; ++i) {
        hui_rect_t pr = hui_layout_picker_preset_btn(i, pcount);
        bool active = (cur_val == presets[i].value_idx);
        hui_fill_rect(s, pr, active ? pal->surface_focus : pal->surface);
        if (active) {
            hui_rect_t fil = {pr.x, pr.y, pr.w, 3};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, pr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          active ? pal->text_primary : pal->text_second, presets[i].label, 0);
    }

    render_inline_ctrls(s, st, setting, pal);
}

/* ---- L2 Discrete Option Grid ---- */

static void render_picker_options(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_setting_id_t setting = st->picker_setting;
    bool has_l3 = (hui_setting_l3_sheet(setting) != HUI_L3_NONE);

    hui_inline_ctrl_t inline_ctrls[HUI_MAX_INLINE];
    bool has_inline = (hui_setting_get_inline_ctrls(setting, inline_ctrls, HUI_MAX_INLINE) > 0);

    render_modal_header(s, pal, "BACK", hui_setting_title(setting), has_l3 ? "MORE ›" : NULL);

    hui_option_item_t items[10];
    int count = hui_setting_get_options(setting, items, 10);
    int cur = hui_setting_get(st, setting);
    bool is_sun = (st->cam.theme_idx == HUI_THEME_SUNLIGHT);

    for (int i = 0; i < count; ++i) {
        hui_rect_t r = hui_layout_picker_option_card(i, count, has_inline);
        bool selected = (i == cur);
        bool focused  = (i == st->picker_focus);

        char conflict_why[32];
        bool conflict = !selected && hui_option_conflict(st, setting, i, conflict_why, (int)sizeof(conflict_why));

        uint32_t fill = selected ? pal->surface_focus :
                        conflict ? pal->surface_well :
                        focused  ? pal->surface_lift : pal->surface;

        if (selected || focused) {
            hui_draw_panel(s, r, 2, fill, pal->border_bright, 1.0f);
        } else if (is_sun || conflict) {
            hui_draw_panel(s, r, 2, fill, pal->border, 1.0f);
        } else {
            hui_fill_rect(s, r, fill);
        }

        if (selected) {
            hui_rect_t fil = {r.x, r.y, r.w, 3};
            hui_fill_rect(s, fil, pal->accent);
            hui_fill_circle(s, (float)(r.x + r.w - 18), (float)(r.y + 20), 5.0f, pal->accent);
        } else if (conflict) {
            hui_fill_circle(s, (float)(r.x + 16), (float)(r.y + 18), 4.0f, pal->amber);
            hui_rect_t cb = {r.x + 26, r.y + 8, r.w - 34, 20};
            hui_draw_text_fit(s, HUI_FONT_LABEL, HUI_FONT_LABEL, cb, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->amber, conflict_why, 0);
        }

        bool show_desc = (count <= 6 && r.h >= 112);

        if (show_desc) {
            int top_off = conflict ? 34 : 24;
            hui_rect_t tr = {r.x + 16, r.y + top_off, r.w - 46, 36};
            hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY,
                              tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              conflict ? pal->text_tertiary : pal->text_primary,
                              items[i].title, 0);

            hui_rect_t dr = {r.x + 16, r.y + top_off + 40, r.w - 28, 22};
            hui_draw_text_fit(s, HUI_FONT_LABEL, HUI_FONT_LABEL,
                              dr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              conflict ? pal->text_tertiary : pal->text_second,
                              items[i].desc, 0);
        } else {
            hui_rect_t tr = {r.x + 14, r.y + 8, r.w - 36, r.h - 16};
            hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY,
                              tr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              conflict ? pal->text_tertiary : pal->text_primary,
                              items[i].title, 0);
        }
    }

    if (has_inline) {
        render_inline_ctrls(s, st, setting, pal);
    }
}

/* ---- L2 Read-Only Storage & Dual-Slot Routing Modal ---- */

static void render_slot_card(hui_surface_t *s, hui_rect_t r, int slot_num,
                             const hui_card_slot_t *slot, const hui_theme_colors_t *pal) {
    hui_fill_rect(s, r, pal->surface);

    hui_rect_t hr = {r.x + 16, r.y + 12, 100, 22};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, hr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, slot_num == 1 ? "SLOT 1" : "SLOT 2", 0);

    bool ok = slot->inserted && slot->healthy;
    hui_fill_circle(s, (float)(r.x + r.w - 86), (float)(r.y + 23), 4.0f, ok ? pal->green : pal->amber);
    hui_rect_t badge = {r.x + r.w - 76, r.y + 12, 64, 22};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, badge, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          ok ? pal->green : pal->amber,
                          slot->inserted ? (slot->healthy ? "READY" : "CHECK") : "EMPTY", 0);

    hui_rect_t mt = {r.x + 16, r.y + 40, r.w - 32, 32};
    hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, mt, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                      pal->text_primary, slot->inserted ? slot->media_type : "No Card", 0);

    char cap_s[48], pct_s[12];
    hui_int_to_str(slot->free_pct, pct_s, (int)sizeof(pct_s));
    hui_str_copy(cap_s, (int)sizeof(cap_s), slot->capacity_gb);
    hui_str_cat(cap_s, (int)sizeof(cap_s), " · ");
    hui_str_cat(cap_s, (int)sizeof(cap_s), pct_s);
    hui_str_cat(cap_s, (int)sizeof(cap_s), "% FREE");
    hui_rect_t cr = {r.x + 16, r.y + 76, r.w - 32, 22};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, cr, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, cap_s, 0);

    int bar_w = r.w - 32;
    hui_rect_t bar_bg = {r.x + 16, r.y + 106, bar_w, 8};
    hui_fill_rect(s, bar_bg, pal->surface_well);
    int used_pct = 100 - hui_clampi(slot->free_pct, 0, 100);
    int fill_w = (bar_w * used_pct) / 100;
    if (fill_w < 8 && used_pct > 0) fill_w = 8;
    if (fill_w > 0) {
        hui_rect_t bar_fg = {r.x + 16, r.y + 106, fill_w, 8};
        hui_fill_rect(s, bar_fg, used_pct > 85 ? pal->amber : pal->accent);
    }

    hui_hline(s, r.x + 16, r.y + 128, r.w - 32, pal->border);

    char stills_s[32], vid_s[32];
    hui_int_to_str(slot->rem_stills, stills_s, (int)sizeof(stills_s));
    hui_str_cat(stills_s, (int)sizeof(stills_s), " RAW");
    hui_int_to_str(slot->rem_video_min, vid_s, (int)sizeof(vid_s));
    hui_str_cat(vid_s, (int)sizeof(vid_s), " MIN");

    hui_rect_t m1_l = {r.x + 16, r.y + 140, 130, 26};
    hui_rect_t m1_v = {r.x + r.w - 136, r.y + 140, 120, 26};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, m1_l, HUI_ALIGN_LEFT,  HUI_VALIGN_MIDDLE, pal->text_tertiary, "STILLS", 0);
    hui_draw_text_aligned(s, HUI_FONT_BODY,  m1_v, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->text_primary, stills_s, 0);

    hui_rect_t m2_l = {r.x + 16, r.y + 174, 130, 26};
    hui_rect_t m2_v = {r.x + r.w - 136, r.y + 174, 120, 26};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, m2_l, HUI_ALIGN_LEFT,  HUI_VALIGN_MIDDLE, pal->text_tertiary, "VIDEO", 0);
    hui_draw_text_aligned(s, HUI_FONT_BODY,  m2_v, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, pal->text_primary, vid_s, 0);
}

static void render_storage_readonly_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    render_modal_header(s, pal, "BACK", "STORAGE & SLOTS", NULL);

    hui_rect_t c1 = {12,  82, 304, 216};
    hui_rect_t c2 = {324, 82, 304, 216};
    render_slot_card(s, c1, 1, &st->cam.slot[0], pal);
    render_slot_card(s, c2, 2, &st->cam.slot[1], pal);

    hui_rect_t rt = hui_layout_storage_routing_btn();
    hui_draw_panel(s, rt, 2, pal->surface_focus, pal->border_bright, 1.0f);
    hui_rect_t rl = {rt.x + 16, rt.y, 240, rt.h};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, rl, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "DUAL-SLOT ROUTING", 0);
    char route_s[32];
    hui_setting_format_index(HUI_SET_DUAL_SLOT_MODE, st->cam.dual_slot_mode_idx, route_s, (int)sizeof(route_s));
    hui_rect_t rv = {rt.x + 260, rt.y, rt.w - 300, rt.h};
    hui_draw_text_aligned(s, HUI_FONT_BODY, rv, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, route_s, 0);
    hui_rect_t ra = {rt.x + rt.w - 32, rt.y, 20, rt.h};
    hui_draw_text_aligned(s, HUI_FONT_BODY, ra, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, pal->accent, "›", 0);

    hui_rect_t banner = {12, 392, 616, 78};
    hui_fill_rect(s, banner, pal->amber_bg);
    hui_rect_t lfil = {banner.x, banner.y, 3, banner.h};
    hui_fill_rect(s, lfil, pal->amber);
    hui_draw_icon(s, HUI_ICON_LOCK, banner.x + 28, banner.y + banner.h / 2, 22, pal->amber);

    hui_rect_t b_title = {banner.x + 54, banner.y + 14, banner.w - 66, 24};
    hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, b_title, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                      pal->amber, "READ-ONLY TELEMETRY (ZERO FORMAT)", 0);
    hui_rect_t b_sub = {banner.x + 54, banner.y + 44, banner.w - 66, 22};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, b_sub, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_second, "Format cards via SYSTEM -> Return to Stock Sony UI.", 0);
}

/* ---- Paginated 4-Row L3 Pro Drill-In Sheet (Giant 94px = 8.8mm Rows!) ---- */

static void render_l3_segmented(hui_surface_t *s, hui_rect_t box, int cur, int cnt,
                                hui_setting_id_t sid, bool is_bool_labels,
                                const hui_theme_colors_t *pal) {
    if (cnt < 2) cnt = 2;
    hui_draw_panel(s, box, 2, pal->surface_well, pal->border_bright, 1.0f);
    int seg_w = box.w / cnt;

    for (int i = 0; i < cnt; ++i) {
        int sx = box.x + i * seg_w;
        int sw = (i == cnt - 1) ? (box.x + box.w - sx) : seg_w;
        hui_rect_t sr = {sx + 1, box.y + 1, sw - 2, box.h - 2};
        bool active = (i == cur);
        if (i > 0) hui_vline(s, sx, box.y + 2, box.h - 4, pal->border);

        uint32_t fg = active ? pal->text_primary : pal->text_tertiary;
        if (active) {
            if (is_bool_labels && i == 1) {
                hui_fill_rect(s, sr, pal->accent);
                fg = pal->bg_canvas;
            } else {
                hui_fill_rect(s, sr, pal->surface_focus);
                hui_rect_t fil = {sr.x, sr.y + sr.h - 3, sr.w, 3};
                hui_fill_rect(s, fil, (is_bool_labels && i == 0) ? pal->text_second : pal->accent);
            }
        }

        char lbl[24];
        if (is_bool_labels) {
            hui_str_copy(lbl, (int)sizeof(lbl), i ? "ON" : "OFF");
        } else {
            hui_setting_format_index(sid, i, lbl, (int)sizeof(lbl));
        }
        hui_set_clip(s, sr);
        hui_draw_text_fit(s, is_bool_labels ? HUI_FONT_BODY : HUI_FONT_LABEL, HUI_FONT_LABEL,
                          sr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, fg, lbl, 0);
        hui_reset_clip(s);
    }
}

static void render_l3_sheet(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    hui_l3_item_t items[HUI_MAX_L3_ROWS];
    int total = hui_l3_sheet_get_items(st, st->l3_sheet, items, HUI_MAX_L3_ROWS);
    int pages = (total + HUI_L3_PAGE_SIZE - 1) / HUI_L3_PAGE_SIZE;
    if (pages < 1) pages = 1;
    int page = hui_clampi(st->l3_page, 0, pages - 1);

    char page_lbl[16];
    page_lbl[0] = '\0';
    if (pages > 1) {
        char p1[4], p2[4];
        hui_int_to_str(page + 1, p1, (int)sizeof(p1));
        hui_int_to_str(pages, p2, (int)sizeof(p2));
        hui_str_copy(page_lbl, (int)sizeof(page_lbl), p1);
        hui_str_cat(page_lbl, (int)sizeof(page_lbl), " / ");
        hui_str_cat(page_lbl, (int)sizeof(page_lbl), p2);
        hui_str_cat(page_lbl, (int)sizeof(page_lbl), " ›");
    }

    render_modal_header(s, pal, "BACK", hui_l3_sheet_title(st->l3_sheet), pages > 1 ? page_lbl : NULL);

    if (total <= 0) return;

    int start_idx = page * HUI_L3_PAGE_SIZE;
    int vis_count = total - start_idx;
    if (vis_count > HUI_L3_PAGE_SIZE) vis_count = HUI_L3_PAGE_SIZE;

    for (int k = 0; k < vis_count; ++k) {
        int i = start_idx + k;
        hui_rect_t r = hui_layout_l3_card(k, vis_count);
        hui_rect_t ctrl = hui_layout_l3_ctrl_col(k, vis_count);
        bool focused = (i == st->l3_focus);

        if (focused) {
            hui_draw_panel(s, r, 2, pal->surface_focus, pal->border_bright, 1.0f);
            hui_rect_t lbar = {r.x, r.y, 3, r.h};
            hui_fill_rect(s, lbar, pal->accent);
        } else {
            hui_fill_rect(s, r, pal->surface);
        }

        int left_w = (ctrl.x - 14) - (r.x + 16);
        hui_rect_t left_clip = {r.x + 16, r.y + 4, left_w, r.h - 8};
        hui_set_clip(s, left_clip);

        hui_rect_t col1_t = {r.x + 16, r.y + 18, left_w, 28};
        hui_rect_t col1_d = {r.x + 16, r.y + 52, left_w, 22};
        hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, col1_t, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, items[i].title, 0);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, col1_d, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              focused ? pal->text_second : pal->text_tertiary, items[i].desc, 0);
        hui_reset_clip(s);

        if (items[i].kind == HUI_L3_ITEM_EXIT_STOCK) {
            hui_fill_rect(s, ctrl, focused ? pal->accent : pal->accent_dim);
            hui_draw_text_aligned(s, HUI_FONT_BODY, ctrl, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  focused ? pal->bg_canvas : pal->text_primary, "RETURN TO SONY ›", 0);
        } else if (items[i].kind == HUI_L3_ITEM_POOL_BIT) {
            bool on = ((st->cam.auto_pool_mask & (1u << items[i].pool_bit)) != 0);
            hui_rect_t seg = {ctrl.x + ctrl.w - 196, ctrl.y, 196, ctrl.h};
            render_l3_segmented(s, seg, on ? 1 : 0, 2, HUI_SET_SUBJECT_REC, true, pal);
        } else if (items[i].kind == HUI_L3_ITEM_READONLY) {
            const char *rv = items[i].ro_value ? items[i].ro_value : "SAFE";
            int rw = hui_text_width(HUI_FONT_BODY, rv, 0);
            hui_fill_circle(s, (float)(ctrl.x + ctrl.w - rw - 16), (float)(r.y + r.h / 2), 4.0f, pal->green);
            hui_draw_text_aligned(s, HUI_FONT_BODY, ctrl, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                  pal->green, rv, 0);
        } else {
            hui_setting_id_t sid = items[i].setting_id;
            int cnt = hui_setting_count(sid);
            int cur = hui_setting_get(st, sid);
            char vs[32];
            hui_setting_format_index(sid, cur, vs, (int)sizeof(vs));

            if (hui_setting_is_toggle(sid)) {
                hui_rect_t seg = {ctrl.x + ctrl.w - 196, ctrl.y, 196, ctrl.h};
                render_l3_segmented(s, seg, cur ? 1 : 0, 2, sid, true, pal);
            } else if (hui_setting_is_l3_fader(sid) || cnt > 4) {
                hui_rect_t fader_r = {ctrl.x, ctrl.y, ctrl.w - 82, ctrl.h};
                hui_rect_t val_r   = {ctrl.x + ctrl.w - 76, ctrl.y, 76, ctrl.h};
                hui_draw_vernier_fader(s, fader_r, setting_norm01(st, sid), setting_is_bipolar(sid),
                                       cnt <= 13 ? cnt : 9, focused, pal);
                hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, val_r, HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE,
                                  focused ? pal->accent : pal->text_primary, vs, 0);
            } else {
                render_l3_segmented(s, ctrl, cur, cnt, sid, false, pal);
            }
        }
    }
}

/* ---- Quick Profiles Sheet (MR1-MR4 + Still/Movie Mode Strip) ---- */

static void render_profiles_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    render_modal_header(s, pal, "BACK", "MODE & PROFILES", NULL);

    const char *m_names[5] = {"M", "A", "S", "P", "MOVIE"};
    for (int i = 0; i < 5; ++i) {
        hui_rect_t mr = hui_layout_profile_mode_btn(i);
        bool active = ((int)st->cam.shoot_mode == i);
        hui_fill_rect(s, mr, active ? pal->surface_focus : pal->surface);
        if (active) {
            hui_rect_t fil = {mr.x, mr.y, mr.w, 3};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_aligned(s, HUI_FONT_BODY, mr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, m_names[i], 0);
    }

    for (int i = 0; i < HUI_PROFILE_COUNT; ++i) {
        hui_rect_t r = hui_layout_profile_card(i);
        const hui_profile_info_t *pi = hui_profile_info(i);
        bool active  = (st->cam.active_profile == i);
        bool focused = (st->profile_focus == i);

        uint32_t bg_c = active ? pal->surface_focus : (focused ? pal->surface_lift : pal->surface);
        if (active || focused) {
            hui_draw_panel(s, r, 2, bg_c, pal->border_bright, 1.0f);
        } else {
            hui_fill_rect(s, r, bg_c);
        }
        if (active) {
            hui_rect_t fil = {r.x, r.y, r.w, 3};
            hui_fill_rect(s, fil, pal->accent);
        }

        hui_rect_t code_b = {r.x + 16, r.y + 16, 60, 28};
        hui_fill_rect(s, code_b, active ? pal->accent : pal->surface_well);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, code_b, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->bg_canvas : pal->text_primary, pi->code, 0);

        hui_rect_t cat_b = {r.x + 86, r.y + 16, 120, 28};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, cat_b, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, pi->badge, 0);

        if (active) {
            hui_fill_circle(s, (float)(r.x + r.w - 22), (float)(r.y + 30), 5.0f, pal->accent);
        }

        hui_rect_t name_r = {r.x + 16, r.y + 58, r.w - 32, 36};
        hui_draw_text_fit(s, HUI_FONT_VALUE_MD, HUI_FONT_BODY, name_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, pi->name, 0);

        hui_rect_t sum_r = {r.x + 16, r.y + 104, r.w - 32, 26};
        hui_set_clip(s, sum_r);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, sum_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second, pi->summary, 0);
        hui_reset_clip(s);
    }
}

/* ---- FIND Plain-English Quick-Jump Index ---- */

static void render_find_modal(hui_surface_t *s, const hui_state_t *st, const hui_theme_colors_t *pal) {
    render_modal_header(s, pal, "BACK", "FIND SETTING", NULL);

    for (int i = 0; i < HUI_FIND_CAT_COUNT; ++i) {
        hui_rect_t tr = hui_layout_find_cat_tab(i);
        bool active = ((int)st->find_cat == i);
        hui_fill_rect(s, tr, active ? pal->surface_focus : pal->surface);
        if (active) {
            hui_rect_t fil = {tr.x, tr.y + tr.h - 3, tr.w, 3};
            hui_fill_rect(s, fil, pal->accent);
        }
        hui_draw_text_aligned(s, HUI_FONT_LABEL, tr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              active ? pal->text_primary : pal->text_second,
                              hui_find_cat_name((hui_find_cat_t)i), 0);
    }

    hui_find_item_t items[HUI_MAX_FIND_ITEMS];
    int cnt = hui_find_get_items(st->find_cat, items, HUI_MAX_FIND_ITEMS);

    for (int i = 0; i < cnt; ++i) {
        hui_rect_t r = hui_layout_find_card(i);
        bool focused = (i == st->find_focus);
        bool is_exit = items[i].is_exit_stock;

        uint32_t bg_c = is_exit ? pal->accent_dim : (focused ? pal->surface_focus : pal->surface);
        if (focused || is_exit) {
            hui_draw_panel(s, r, 2, bg_c, pal->border_bright, 1.0f);
            hui_rect_t fil = {r.x, r.y, r.w, 3};
            hui_fill_rect(s, fil, pal->accent);
        } else {
            hui_fill_rect(s, r, bg_c);
        }

        hui_rect_t tb = {r.x + 14, r.y + 10, 92, 20};
        hui_draw_text_aligned(s, HUI_FONT_LABEL, tb, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              pal->text_tertiary, hui_tab_name(items[i].target_tab), 0);

        if (items[i].target_l3 != HUI_L3_NONE) {
            hui_fill_circle(s, (float)(r.x + 114), (float)(r.y + 20), 3.5f, pal->teal);
            hui_rect_t l3b = {r.x + 122, r.y + 10, 64, 20};
            hui_draw_text_aligned(s, HUI_FONT_LABEL, l3b, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                                  pal->teal, "PRO", 0);
        }

        hui_rect_t title_r = {r.x + 14, r.y + 34, r.w - 44, 28};
        hui_set_clip(s, title_r);
        hui_draw_text_fit(s, HUI_FONT_BODY, HUI_FONT_LABEL, title_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          pal->text_primary, items[i].title, 0);
        hui_reset_clip(s);

        hui_rect_t sub_r = {r.x + 14, r.y + 64, r.w - 44, 22};
        hui_set_clip(s, sub_r);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, sub_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                              is_exit ? pal->text_primary : pal->text_second, items[i].subtitle, 0);
        hui_reset_clip(s);

        hui_rect_t arr = {r.x + r.w - 30, r.y + r.h / 2 - 14, 20, 28};
        hui_draw_text_aligned(s, HUI_FONT_VALUE_MD, arr, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                              (focused || is_exit) ? pal->accent : pal->text_tertiary, "›", 0);
    }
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
    } else if (st->modal == HUI_MODAL_HUB) {
        render_hub_modal(&surf, st, pal);
    } else {
        for (int i = 0; i < 6; ++i) {
            render_tile(&surf, st, st->active_tab, i, pal);
        }
        if (st->active_tab == HUI_TAB_SYSTEM) {
            render_system_action_strip(&surf, st, pal);
        }
        render_l1_thumb_bar(&surf, st, pal);
    }

    render_toast(&surf, st, pal);
}
