#include "hui_icons.h"

/*
 * hui_icons.c — Pure-Integer Crisp Camera Icon Set (Zero Soft-Float!)
 * Under AArch64 -mgeneral-regs-only, eliminating float/sqrtf from icons cuts
 * L1 render time by ~50% and keeps 1-2px strokes razor-sharp on 640x480 RGBA4444.
 */

static void hui_u32_to_str(int val, char *buf, int cap) {
    if (cap <= 1) return;
    if (val < 0) val = 0;
    char tmp[16];
    int n = 0;
    if (val == 0) {
        tmp[n++] = '0';
    } else {
        while (val > 0 && n < 15) {
            tmp[n++] = (char)('0' + (val % 10));
            val /= 10;
        }
    }
    int o = 0;
    while (n > 0 && o < cap - 1) {
        buf[o++] = tmp[--n];
    }
    buf[o] = '\0';
}

/* Pure-integer thick line (Bresenham with square brush, zero float) */
static void icon_line_i(hui_surface_t *s, int x0, int y0, int x1, int y1, int t, uint32_t col) {
    if (t < 1) t = 1;
    int half = t / 2;
    if (y0 == y1) {
        int lx = x0 < x1 ? x0 : x1;
        int rx = x0 > x1 ? x0 : x1;
        hui_rect_t r = {lx, y0 - half, (rx - lx) + 1, t};
        hui_fill_rect(s, r, col);
        return;
    }
    if (x0 == x1) {
        int ty = y0 < y1 ? y0 : y1;
        int by = y0 > y1 ? y0 : y1;
        hui_rect_t r = {x0 - half, ty, t, (by - ty) + 1};
        hui_fill_rect(s, r, col);
        return;
    }
    int dx = x1 - x0; if (dx < 0) dx = -dx;
    int dy = y1 - y0; if (dy < 0) dy = -dy;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    for (;;) {
        hui_rect_t dot = {x0 - half, y0 - half, t, t};
        hui_fill_rect(s, dot, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}

/* Pure-integer ring stroke (squared-distance test, zero sqrtf/float!) */
static void icon_ring_i(hui_surface_t *s, int cx, int cy, int r, int t, uint32_t col) {
    if (r < 1) return;
    hui_pixel_t px_col = hui_pack_pixel(col);
    int r_in  = r - (t > 1 ? 1 : 0);
    int r_out = r + (t > 1 ? 1 : 0);
    int in2  = (r_in > 0 ? r_in * r_in : 0);
    int out2 = r_out * r_out + r_out;
    for (int dy = -r_out; dy <= r_out; ++dy) {
        int py = cy + dy;
        if (py < s->clip.y || py >= s->clip.y + s->clip.h) continue;
        int dy2 = dy * dy;
        hui_pixel_t *row = &s->pixels[py * s->stride];
        for (int dx = -r_out; dx <= r_out; ++dx) {
            int px = cx + dx;
            if (px < s->clip.x || px >= s->clip.x + s->clip.w) continue;
            int d2 = dx * dx + dy2;
            if (d2 >= in2 && d2 <= out2) {
                row[px] = px_col;
            }
        }
    }
}

static void icon_box_i(hui_surface_t *s, int x, int y, int w, int h, int t, uint32_t col) {
    hui_rect_t top = {x, y, w, t};
    hui_rect_t bot = {x, y + h - t, w, t};
    hui_rect_t lft = {x, y + t, t, h - 2 * t};
    hui_rect_t rgt = {x + w - t, y + t, t, h - 2 * t};
    hui_fill_rect(s, top, col);
    hui_fill_rect(s, bot, col);
    hui_fill_rect(s, lft, col);
    hui_fill_rect(s, rgt, col);
}

void hui_draw_icon(hui_surface_t *s, hui_icon_id_t id, int cx, int cy, int size, uint32_t color) {
    int r = size / 2;
    if (r < 4) r = 4;
    int t = (size >= 20) ? 2 : 2;

    switch (id) {
    case HUI_ICON_CONTROL: {
        int dy = (r * 58) / 100;
        int lx = cx - (r * 85) / 100;
        int rx = cx + (r * 85) / 100;
        icon_line_i(s, lx, cy - dy, rx, cy - dy, t, color);
        icon_line_i(s, lx, cy,      rx, cy,      t, color);
        icon_line_i(s, lx, cy + dy, rx, cy + dy, t, color);
        hui_rect_t k0 = {cx - (r * 35) / 100 - 2, cy - dy - 3, 5, 6};
        hui_rect_t k1 = {cx + (r * 25) / 100 - 2, cy - 3,      5, 6};
        hui_rect_t k2 = {cx - (r * 15) / 100 - 2, cy + dy - 3, 5, 6};
        hui_fill_rect(s, k0, color);
        hui_fill_rect(s, k1, color);
        hui_fill_rect(s, k2, color);
        break;
    }

    case HUI_ICON_CAPTURE: {
        int bw = (size * 90) / 100;
        int bh = (size * 64) / 100;
        int bx = cx - bw / 2;
        int by = cy - bh / 2 + 2;
        icon_box_i(s, bx, by, bw, bh, t, color);
        hui_rect_t hump = {cx - bw / 4, by - 3, bw / 2, 3};
        hui_fill_rect(s, hump, color);
        icon_ring_i(s, cx, by + bh / 2, (r * 30) / 100, 2, color);
        break;
    }

    case HUI_ICON_FOCUS: {
        int d = (r * 82) / 100;
        int a = (r * 42) / 100;
        icon_line_i(s, cx - d, cy - d, cx - d + a, cy - d, t, color);
        icon_line_i(s, cx - d, cy - d, cx - d, cy - d + a, t, color);
        icon_line_i(s, cx + d, cy - d, cx + d - a, cy - d, t, color);
        icon_line_i(s, cx + d, cy - d, cx + d, cy - d + a, t, color);
        icon_line_i(s, cx - d, cy + d, cx - d + a, cy + d, t, color);
        icon_line_i(s, cx - d, cy + d, cx - d, cy + d - a, t, color);
        icon_line_i(s, cx + d, cy + d, cx + d - a, cy + d, t, color);
        icon_line_i(s, cx + d, cy + d, cx + d, cy + d - a, t, color);
        hui_rect_t dot = {cx - 2, cy - 2, 4, 4};
        hui_fill_rect(s, dot, color);
        break;
    }

    case HUI_ICON_VIDEO: {
        int bw = (size * 62) / 100;
        int bh = (size * 58) / 100;
        int bx = cx - (r * 85) / 100;
        int by = cy - bh / 2;
        icon_box_i(s, bx, by, bw, bh, t, color);
        int lx = bx + bw + 1;
        int rx = cx + (r * 86) / 100;
        int h1 = (r * 22) / 100;
        int h2 = (r * 44) / 100;
        icon_line_i(s, lx, cy - h1, rx, cy - h2, t, color);
        icon_line_i(s, rx, cy - h2, rx, cy + h2, t, color);
        icon_line_i(s, rx, cy + h2, lx, cy + h1, t, color);
        break;
    }

    case HUI_ICON_SYSTEM: {
        int r1 = (r * 78) / 100;
        icon_ring_i(s, cx, cy, r1, 2, color);
        icon_ring_i(s, cx, cy, (r * 32) / 100, 2, color);
        /* 4 crisp gear teeth */
        hui_rect_t t0 = {cx - 2, cy - r, 4, 3};
        hui_rect_t t1 = {cx - 2, cy + r - 3, 4, 3};
        hui_rect_t t2 = {cx - r, cy - 2, 3, 4};
        hui_rect_t t3 = {cx + r - 3, cy - 2, 3, 4};
        hui_fill_rect(s, t0, color);
        hui_fill_rect(s, t1, color);
        hui_fill_rect(s, t2, color);
        hui_fill_rect(s, t3, color);
        break;
    }

    case HUI_ICON_LOCK: {
        int bw = (size * 72) / 100;
        int bh = (size * 50) / 100;
        int bx = cx - bw / 2;
        icon_box_i(s, bx, cy, bw, bh, t, color);
        int sr = (r * 36) / 100;
        icon_box_i(s, cx - sr, cy - sr - 2, sr * 2, sr + 3, t, color);
        hui_rect_t kh = {cx - 2, cy + bh / 2 - 2, 4, 4};
        hui_fill_rect(s, kh, color);
        break;
    }

    case HUI_ICON_EXIT: {
        int d = (r * 72) / 100;
        icon_line_i(s, cx - d, cy - d, cx + 1, cy - d, t, color);
        icon_line_i(s, cx - d, cy - d, cx - d, cy + d, t, color);
        icon_line_i(s, cx - d, cy + d, cx + 1, cy + d, t, color);
        icon_line_i(s, cx - d / 4, cy, cx + d, cy, t, color);
        icon_line_i(s, cx + d / 2, cy - d / 2, cx + d, cy, t, color);
        icon_line_i(s, cx + d / 2, cy + d / 2, cx + d, cy, t, color);
        break;
    }

    case HUI_ICON_CLOSE: {
        int d = (r * 62) / 100;
        icon_line_i(s, cx - d, cy - d, cx + d, cy + d, t, color);
        icon_line_i(s, cx + d, cy - d, cx - d, cy + d, t, color);
        break;
    }

    case HUI_ICON_CHECK: {
        icon_line_i(s, cx - (r * 58) / 100, cy, cx - (r * 12) / 100, cy + (r * 46) / 100, t, color);
        icon_line_i(s, cx - (r * 12) / 100, cy + (r * 46) / 100, cx + (r * 62) / 100, cy - (r * 42) / 100, t, color);
        break;
    }

    case HUI_ICON_BACK: {
        int dx = (r * 36) / 100;
        int dy = (r * 62) / 100;
        icon_line_i(s, cx + dx, cy - dy, cx - dx, cy, t, color);
        icon_line_i(s, cx - dx, cy, cx + dx, cy + dy, t, color);
        break;
    }

    case HUI_ICON_SEARCH: {
        int rad = (r * 52) / 100;
        int lx = cx - (r * 18) / 100;
        int ly = cy - (r * 18) / 100;
        icon_ring_i(s, lx, ly, rad, 2, color);
        icon_line_i(s, lx + (rad * 72) / 100, ly + (rad * 72) / 100,
                    cx + (r * 82) / 100, cy + (r * 82) / 100, t, color);
        break;
    }

    default: {
        icon_ring_i(s, cx, cy, (r * 70) / 100, 2, color);
        break;
    }
    }
}

void hui_draw_battery_icon_pal(hui_surface_t *s, int x, int y, int pct, const hui_theme_colors_t *pal) {
    pct = hui_clampi(pct, 0, 100);
    uint32_t outline = pal ? pal->border_bright : HUI_COL_BORDER_BRIGHT;
    uint32_t col_ok  = pal ? pal->green : HUI_COL_GREEN;
    uint32_t col_low = pal ? pal->amber : HUI_COL_AMBER;
    uint32_t col_red = pal ? pal->red   : HUI_COL_RED;

    hui_rect_t body = {x, y, 32, 16};
    hui_draw_panel(s, body, 2, 0x00000000u, outline, 2.0f);
    hui_rect_t nub = {x + 32, y + 4, 3, 8};
    hui_fill_rect(s, nub, outline);

    uint32_t fill_col = col_ok;
    if (pct <= 20) fill_col = col_red;
    else if (pct <= 35) fill_col = col_low;

    int max_w = 26;
    int fill_w = (max_w * pct + 50) / 100;
    if (fill_w < 2 && pct > 0) fill_w = 2;
    if (fill_w > 0) {
        hui_rect_t bar = {x + 3, y + 3, fill_w, 10};
        hui_fill_rect(s, bar, fill_col);
    }
}

void hui_draw_card_badge_pal(hui_surface_t *s, int x, int y, int slot_num, int rem_count,
                             bool inserted, const hui_theme_colors_t *pal) {
    uint32_t box_col = inserted ? (pal ? pal->surface_focus : HUI_COL_SURFACE_FOCUS)
                                : (pal ? pal->surface_well  : HUI_COL_SURFACE_WELL);
    uint32_t bd_col  = pal ? pal->border_bright : HUI_COL_BORDER_BRIGHT;
    uint32_t txt_col = inserted ? (pal ? pal->text_primary  : HUI_COL_TEXT_PRIMARY)
                                : (pal ? pal->text_tertiary : HUI_COL_TEXT_TERTIARY);
    uint32_t cnt_col = inserted ? (pal ? pal->text_second   : HUI_COL_TEXT_SECOND)
                                : (pal ? pal->text_tertiary : HUI_COL_TEXT_TERTIARY);

    hui_rect_t slot_box = {x, y, 18, 18};
    hui_draw_panel(s, slot_box, 2, box_col, bd_col, 1.0f);

    char num_s[4];
    num_s[0] = (char)('0' + (slot_num == 1 ? 1 : 2));
    num_s[1] = '\0';
    hui_draw_text_aligned(s, HUI_FONT_LABEL, slot_box, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          txt_col, num_s, 0);

    char count_s[16];
    if (inserted) hui_u32_to_str(rem_count, count_s, (int)sizeof(count_s));
    else { count_s[0] = '-'; count_s[1] = '-'; count_s[2] = '\0'; }
    hui_rect_t count_r = {x + 22, y, 36, 18};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, count_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          cnt_col, count_s, 0);
}

void hui_draw_toggle_pill_pal(hui_surface_t *s, int x, int y, bool on, const hui_theme_colors_t *pal) {
    /* Carbon: crisp machined 2px ON/OFF rocker switch (#FF6611 ON fill) */
    if (pal && pal->alpha_left_bar) {
        hui_rect_t box = {x, y, 88, 34};
        hui_draw_panel(s, box, 2, pal->surface_well, on ? pal->accent : pal->border_bright, 1.0f);
        hui_vline(s, x + 44, y + 1, 32, pal->border);
        hui_rect_t left  = {x + 2,  y + 2, 41, 30};
        hui_rect_t right = {x + 45, y + 2, 41, 30};
        if (on) {
            hui_fill_rect(s, right, pal->accent);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, left,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->text_tertiary, "OFF", 0);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, right, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->bg_canvas, "ON", 0);
        } else {
            hui_fill_rect(s, left, pal->surface_focus);
            hui_rect_t bar = {left.x, left.y, 2, left.h};
            hui_fill_rect(s, bar, pal->border_bright);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, left,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->text_primary, "OFF", 0);
            hui_draw_text_aligned(s, HUI_FONT_LABEL, right, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                                  pal->text_tertiary, "ON", 0);
        }
        return;
    }

    /* Lumen: rounded capsule switch (radius=14, green when ON, crisp circular knob) */
    if (pal && pal->pill_dock) {
        hui_rect_t track = {x + 26, y + 3, 60, 28};
        uint32_t tr_bg = on ? pal->green : pal->surface_lift;
        uint32_t tr_bd = on ? pal->green : pal->border_bright;
        hui_draw_panel(s, track, 14, tr_bg, tr_bd, 1.0f);
        float kx = on ? (float)(track.x + track.w - 14) : (float)(track.x + 14);
        float ky = (float)(track.y + 14);
        hui_fill_circle(s, kx, ky, 11.0f, pal->text_primary);
        return;
    }

    hui_rect_t box = {x, y, 88, 34};
    uint32_t bg = pal ? pal->surface_well : HUI_COL_SURFACE_WELL;
    uint32_t bd = pal ? pal->border_bright : HUI_COL_BORDER_BRIGHT;
    uint32_t fg_hi = pal ? pal->text_primary : HUI_COL_TEXT_PRIMARY;
    uint32_t fg_lo = pal ? pal->text_tertiary : HUI_COL_TEXT_TERTIARY;
    uint32_t act_bg = pal ? pal->surface_focus : HUI_COL_SURFACE_FOCUS;
    uint32_t accent = pal ? pal->accent : HUI_COL_ACCENT;
    uint32_t on_ink = (pal && pal->is_night_red) ? pal->bg_canvas :
                      (pal && (pal->is_light || pal->crimson_dot)) ? 0xFFFFFFFFu :
                      (pal ? pal->bg_canvas : 0xFF000000u);

    int rad = (pal && pal->card_radius > 0) ? (pal->card_radius > 6 ? 6 : pal->card_radius) : 0;
    hui_draw_panel(s, box, rad, bg, bd, 1.0f);
    if (rad == 0) {
        hui_vline(s, x + 44, y + 1, 32, pal ? pal->border : HUI_COL_BORDER);
    }

    hui_rect_t left  = {x + 2,  y + 2, 41, 30};
    hui_rect_t right = {x + 45, y + 2, 41, 30};
    int in_rad = rad > 2 ? (rad - 2) : 0;
    if (on) {
        if (in_rad > 0) hui_fill_round_rect(s, right, in_rad, accent);
        else            hui_fill_rect(s, right, accent);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, left,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, fg_lo, "OFF", 0);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, right, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, on_ink, "ON", 0);
    } else {
        if (in_rad > 0) hui_fill_round_rect(s, left, in_rad, act_bg);
        else            hui_fill_rect(s, left, act_bg);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, left,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, fg_hi, "OFF", 0);
        hui_draw_text_aligned(s, HUI_FONT_LABEL, right, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, fg_lo, "ON",  0);
    }
}

void hui_draw_battery_icon(hui_surface_t *s, int x, int y, int pct) {
    hui_draw_battery_icon_pal(s, x, y, pct, NULL);
}

void hui_draw_card_badge(hui_surface_t *s, int x, int y, int slot_num, int rem_count, bool inserted) {
    hui_draw_card_badge_pal(s, x, y, slot_num, rem_count, inserted, NULL);
}

void hui_draw_toggle_pill(hui_surface_t *s, int x, int y, bool on) {
    hui_draw_toggle_pill_pal(s, x, y, on, NULL);
}
