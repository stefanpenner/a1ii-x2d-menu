#include "hui_icons.h"

/* Helper to format small non-negative integer into buffer (freestanding) */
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

void hui_draw_icon(hui_surface_t *s, hui_icon_id_t id, int cx, int cy, int size, uint32_t color) {
    float r = 0.5f * (float)size;
    float fcx = (float)cx;
    float fcy = (float)cy;
    float sw = size >= 20 ? 1.6f : 1.4f;

    switch (id) {
    case HUI_ICON_CONTROL: {
        float y0 = fcy - r * 0.55f;
        float y1 = fcy;
        float y2 = fcy + r * 0.55f;
        float lx = fcx - r * 0.85f;
        float rx = fcx + r * 0.85f;
        hui_draw_line_aa(s, lx, y0, rx, y0, sw, color);
        hui_draw_line_aa(s, lx, y1, rx, y1, sw, color);
        hui_draw_line_aa(s, lx, y2, rx, y2, sw, color);
        hui_fill_circle(s, fcx - r * 0.30f, y0, 2.5f, color);
        hui_fill_circle(s, fcx + r * 0.32f, y1, 2.5f, color);
        hui_fill_circle(s, fcx - r * 0.12f, y2, 2.5f, color);
        break;
    }

    case HUI_ICON_CAPTURE: {
        int bw = (int)(size * 0.92f);
        int bh = (int)(size * 0.66f);
        hui_rect_t body = {cx - bw / 2, cy - bh / 2 + 1, bw, bh};
        hui_stroke_round_rect(s, body, 3, sw, color);
        hui_draw_line_aa(s, fcx - r * 0.32f, (float)body.y, fcx - r * 0.18f, (float)body.y - 3.0f, sw, color);
        hui_draw_line_aa(s, fcx - r * 0.18f, (float)body.y - 3.0f, fcx + r * 0.18f, (float)body.y - 3.0f, sw, color);
        hui_draw_line_aa(s, fcx + r * 0.18f, (float)body.y - 3.0f, fcx + r * 0.32f, (float)body.y, sw, color);
        hui_stroke_circle(s, fcx, (float)(body.y + body.h / 2), r * 0.30f, sw, color);
        break;
    }

    case HUI_ICON_FOCUS: {
        float d = r * 0.82f;
        float arm = r * 0.38f;
        hui_draw_line_aa(s, fcx - d, fcy - d, fcx - d + arm, fcy - d, sw, color);
        hui_draw_line_aa(s, fcx - d, fcy - d, fcx - d, fcy - d + arm, sw, color);
        hui_draw_line_aa(s, fcx + d, fcy - d, fcx + d - arm, fcy - d, sw, color);
        hui_draw_line_aa(s, fcx + d, fcy - d, fcx + d, fcy - d + arm, sw, color);
        hui_draw_line_aa(s, fcx - d, fcy + d, fcx - d + arm, fcy + d, sw, color);
        hui_draw_line_aa(s, fcx - d, fcy + d, fcx - d, fcy + d - arm, sw, color);
        hui_draw_line_aa(s, fcx + d, fcy + d, fcx + d - arm, fcy + d, sw, color);
        hui_draw_line_aa(s, fcx + d, fcy + d, fcx + d, fcy + d - arm, sw, color);
        hui_fill_circle(s, fcx, fcy, 2.0f, color);
        break;
    }

    case HUI_ICON_VIDEO: {
        int bw = (int)(size * 0.64f);
        int bh = (int)(size * 0.60f);
        hui_rect_t body = {cx - (int)(r * 0.85f), cy - bh / 2, bw, bh};
        hui_stroke_round_rect(s, body, 3, sw, color);
        float lx = (float)(body.x + body.w) + 1.0f;
        float rx = fcx + r * 0.88f;
        hui_draw_line_aa(s, lx, fcy - r * 0.22f, rx, fcy - r * 0.44f, sw, color);
        hui_draw_line_aa(s, rx, fcy - r * 0.44f, rx, fcy + r * 0.44f, sw, color);
        hui_draw_line_aa(s, rx, fcy + r * 0.44f, lx, fcy + r * 0.22f, sw, color);
        break;
    }

    case HUI_ICON_SYSTEM: {
        const float hx[6] = { 0.88f,  0.44f, -0.44f, -0.88f, -0.44f,  0.44f };
        const float hy[6] = { 0.00f,  0.76f,  0.76f,  0.00f, -0.76f, -0.76f };
        for (int i = 0; i < 6; ++i) {
            int j = (i + 1) % 6;
            hui_draw_line_aa(s, fcx + hx[i] * r, fcy + hy[i] * r,
                             fcx + hx[j] * r, fcy + hy[j] * r, sw, color);
        }
        hui_stroke_circle(s, fcx, fcy, r * 0.34f, sw, color);
        break;
    }

    case HUI_ICON_SHUTTER: {
        hui_stroke_circle(s, fcx, fcy + 1.0f, r * 0.78f, sw, color);
        hui_draw_line_aa(s, fcx - r * 0.28f, fcy - r * 0.92f, fcx + r * 0.28f, fcy - r * 0.92f, sw, color);
        hui_draw_line_aa(s, fcx, fcy + 1.0f, fcx + r * 0.42f, fcy - r * 0.28f, sw, color);
        hui_fill_circle(s, fcx, fcy + 1.0f, 1.8f, color);
        break;
    }

    case HUI_ICON_APERTURE: {
        hui_stroke_circle(s, fcx, fcy, r * 0.85f, sw, color);
        hui_stroke_circle(s, fcx, fcy, r * 0.34f, 1.2f, color);
        const float dx[6] = { 0.82f, 0.41f, -0.41f, -0.82f, -0.41f, 0.41f };
        const float dy[6] = { 0.00f, 0.71f,  0.71f,  0.00f, -0.71f, -0.71f };
        for (int i = 0; i < 6; ++i) {
            int j = (i + 2) % 6;
            float sx = fcx + dx[i] * r * 0.38f;
            float sy = fcy + dy[i] * r * 0.38f;
            float ex = fcx + dx[j] * r * 0.82f;
            float ey = fcy + dy[j] * r * 0.82f;
            hui_draw_line_aa(s, sx, sy, ex, ey, 1.15f, color);
        }
        break;
    }

    case HUI_ICON_ISO: {
        int sz = (int)(size * 0.84f);
        hui_rect_t box = {cx - sz / 2, cy - sz / 2, sz, sz};
        hui_stroke_round_rect(s, box, 3, sw, color);
        float d = r * 0.32f;
        hui_fill_circle(s, fcx - d, fcy - d, 1.5f, color);
        hui_fill_circle(s, fcx + d, fcy - d, 1.5f, color);
        hui_fill_circle(s, fcx - d, fcy + d, 1.5f, color);
        hui_fill_circle(s, fcx + d, fcy + d, 1.5f, color);
        break;
    }

    case HUI_ICON_EV: {
        int sz = (int)(size * 0.86f);
        hui_rect_t box = {cx - sz / 2, cy - sz / 2, sz, sz};
        hui_stroke_round_rect(s, box, 3, sw, color);
        hui_draw_line_aa(s, (float)box.x + 2.5f, (float)(box.y + box.h) - 2.5f,
                         (float)(box.x + box.w) - 2.5f, (float)box.y + 2.5f, 1.3f, color);
        hui_draw_line_aa(s, fcx - r * 0.50f, fcy - r * 0.30f, fcx - r * 0.14f, fcy - r * 0.30f, 1.3f, color);
        hui_draw_line_aa(s, fcx - r * 0.32f, fcy - r * 0.48f, fcx - r * 0.32f, fcy - r * 0.12f, 1.3f, color);
        hui_draw_line_aa(s, fcx + r * 0.14f, fcy + r * 0.34f, fcx + r * 0.52f, fcy + r * 0.34f, 1.3f, color);
        break;
    }

    case HUI_ICON_WB: {
        hui_stroke_circle(s, fcx, fcy, r * 0.38f, sw, color);
        const float rx[8] = { 1.0f, 0.707f, 0.0f, -0.707f, -1.0f, -0.707f, 0.0f, 0.707f };
        const float ry[8] = { 0.0f, 0.707f, 1.0f,  0.707f,  0.0f, -0.707f, -1.0f, -0.707f };
        for (int i = 0; i < 8; ++i) {
            hui_draw_line_aa(s, fcx + rx[i] * r * 0.58f, fcy + ry[i] * r * 0.58f,
                             fcx + rx[i] * r * 0.88f, fcy + ry[i] * r * 0.88f, 1.3f, color);
        }
        break;
    }

    case HUI_ICON_IBIS: {
        int bw = (int)(size * 0.56f);
        int bh = (int)(size * 0.50f);
        hui_rect_t box = {cx - bw / 2, cy - bh / 2, bw, bh};
        hui_stroke_round_rect(s, box, 2, sw, color);
        hui_draw_line_aa(s, fcx - r * 0.82f, fcy - r * 0.32f, fcx - r * 0.82f, fcy + r * 0.32f, 1.4f, color);
        hui_draw_line_aa(s, fcx + r * 0.82f, fcy - r * 0.32f, fcx + r * 0.82f, fcy + r * 0.32f, 1.4f, color);
        break;
    }

    case HUI_ICON_LOCK: {
        int bw = (int)(size * 0.72f);
        int bh = (int)(size * 0.50f);
        hui_rect_t body = {cx - bw / 2, cy, bw, bh};
        hui_stroke_round_rect(s, body, 3, sw, color);
        hui_rect_t saved = s->clip;
        hui_rect_t arch_clip = {cx - bw / 2, cy - size, bw, size};
        hui_set_clip(s, arch_clip);
        hui_stroke_circle(s, fcx, (float)body.y + 0.5f, r * 0.36f, sw, color);
        s->clip = saved;
        hui_fill_circle(s, fcx, (float)(body.y + bh / 2), 1.8f, color);
        break;
    }

    case HUI_ICON_EXIT: {
        float d = r * 0.72f;
        hui_draw_line_aa(s, fcx - d, fcy - d, fcx + d * 0.1f, fcy - d, sw, color);
        hui_draw_line_aa(s, fcx - d, fcy - d, fcx - d, fcy + d, sw, color);
        hui_draw_line_aa(s, fcx - d, fcy + d, fcx + d * 0.1f, fcy + d, sw, color);
        hui_draw_line_aa(s, fcx - d * 0.25f, fcy, fcx + d * 0.85f, fcy, sw, color);
        hui_draw_line_aa(s, fcx + d * 0.40f, fcy - d * 0.45f, fcx + d * 0.85f, fcy, sw, color);
        hui_draw_line_aa(s, fcx + d * 0.40f, fcy + d * 0.45f, fcx + d * 0.85f, fcy, sw, color);
        break;
    }

    case HUI_ICON_CLOSE: {
        float d = r * 0.62f;
        hui_draw_line_aa(s, fcx - d, fcy - d, fcx + d, fcy + d, sw, color);
        hui_draw_line_aa(s, fcx + d, fcy - d, fcx - d, fcy + d, sw, color);
        break;
    }

    case HUI_ICON_CHECK: {
        hui_draw_line_aa(s, fcx - r * 0.58f, fcy + r * 0.04f,
                         fcx - r * 0.12f, fcy + r * 0.48f, sw + 0.4f, color);
        hui_draw_line_aa(s, fcx - r * 0.12f, fcy + r * 0.48f,
                         fcx + r * 0.65f, fcy - r * 0.44f, sw + 0.4f, color);
        break;
    }

    case HUI_ICON_BACK: {
        hui_draw_line_aa(s, fcx + r * 0.32f, fcy - r * 0.65f,
                         fcx - r * 0.38f, fcy, sw + 0.2f, color);
        hui_draw_line_aa(s, fcx - r * 0.38f, fcy,
                         fcx + r * 0.32f, fcy + r * 0.65f, sw + 0.2f, color);
        break;
    }

    case HUI_ICON_SEARCH: {
        /* Swiss minimalist magnifying glass */
        float lx = fcx - r * 0.16f;
        float ly = fcy - r * 0.16f;
        float rad = r * 0.56f;
        hui_stroke_circle(s, lx, ly, rad, sw, color);
        hui_draw_line_aa(s, lx + rad * 0.72f, ly + rad * 0.72f,
                         fcx + r * 0.82f, fcy + r * 0.82f, sw + 0.2f, color);
        break;
    }

    case HUI_ICON_AUDIO: {
        /* 5-bar precision audio waveform */
        const float hts[5] = { 0.35f, 0.75f, 0.95f, 0.62f, 0.35f };
        for (int i = 0; i < 5; ++i) {
            float x = fcx + (float)(i - 2) * (r * 0.40f);
            float hh = r * hts[i] * 0.85f;
            hui_draw_line_aa(s, x, fcy - hh, x, fcy + hh, sw + 0.2f, color);
        }
        break;
    }

    case HUI_ICON_PROFILES: {
        /* Layered precision memory recall cards */
        int bw = (int)(size * 0.76f);
        int bh = (int)(size * 0.64f);
        hui_rect_t back_c = {cx - bw / 2 - 2, cy - bh / 2 - 2, bw, bh};
        hui_rect_t front_c = {cx - bw / 2 + 2, cy - bh / 2 + 2, bw, bh};
        hui_stroke_round_rect(s, back_c, 2, 1.2f, color);
        hui_stroke_round_rect(s, front_c, 2, sw, color);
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

    hui_rect_t body = {x, y, 28, 14};
    hui_stroke_round_rect(s, body, 2, 1.0f, outline);
    hui_rect_t nub = {x + 29, y + 4, 2, 6};
    hui_fill_rect(s, nub, outline);

    uint32_t fill_col = col_ok;
    if (pct <= 20) fill_col = col_red;
    else if (pct <= 35) fill_col = col_low;

    int max_w = 24;
    int fill_w = (max_w * pct + 50) / 100;
    if (fill_w < 2 && pct > 0) fill_w = 2;
    if (fill_w > 0) {
        hui_rect_t bar = {x + 2, y + 2, fill_w, 10};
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

    hui_rect_t slot_box = {x, y, 16, 16};
    hui_draw_panel(s, slot_box, 2, box_col, bd_col, 1.0f);

    char num_s[4];
    num_s[0] = (char)('0' + (slot_num == 1 ? 1 : 2));
    num_s[1] = '\0';
    hui_draw_text_aligned(s, HUI_FONT_LABEL, slot_box, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          txt_col, num_s, 0);

    char count_s[16];
    if (inserted) {
        hui_u32_to_str(rem_count, count_s, (int)sizeof(count_s));
    } else {
        count_s[0] = '-';
        count_s[1] = '-';
        count_s[2] = '\0';
    }
    hui_rect_t count_r = {x + 20, y, 36, 16};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, count_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          cnt_col, count_s, 0);
}

void hui_draw_toggle_pill_pal(hui_surface_t *s, int x, int y, bool on, const hui_theme_colors_t *pal) {
    /* Architectural 2px-radius flush OFF|ON hairline switch (3.2" touch-sized) */
    hui_rect_t box = {x, y, 96, 34};
    uint32_t bg = pal ? pal->surface_well : HUI_COL_SURFACE_WELL;
    uint32_t bd = pal ? pal->border_bright : HUI_COL_BORDER_BRIGHT;
    uint32_t fg_hi = pal ? pal->text_primary : HUI_COL_TEXT_PRIMARY;
    uint32_t fg_lo = pal ? pal->text_tertiary : HUI_COL_TEXT_TERTIARY;
    uint32_t act_bg = pal ? pal->surface_focus : HUI_COL_SURFACE_FOCUS;
    uint32_t accent = pal ? pal->accent : HUI_COL_ACCENT;

    hui_draw_panel(s, box, 2, bg, bd, 1.0f);
    hui_vline(s, x + 48, y + 1, 32, pal ? pal->border : HUI_COL_BORDER);

    hui_rect_t left  = {x + 1,  y + 1, 47, 32};
    hui_rect_t right = {x + 49, y + 1, 46, 32};
    if (on) {
        hui_fill_rect(s, right, act_bg);
        hui_rect_t fil = {right.x, right.y + right.h - 3, right.w, 3};
        hui_fill_rect(s, fil, accent);
    } else {
        hui_fill_rect(s, left, act_bg);
        hui_rect_t fil = {left.x, left.y + left.h - 3, left.w, 3};
        hui_fill_rect(s, fil, pal ? pal->text_second : HUI_COL_TEXT_SECOND);
    }
    hui_draw_text_aligned(s, HUI_FONT_LABEL, left,  HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, on ? fg_lo : fg_hi, "OFF", 0);
    hui_draw_text_aligned(s, HUI_FONT_LABEL, right, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE, on ? fg_hi : fg_lo, "ON",  0);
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
