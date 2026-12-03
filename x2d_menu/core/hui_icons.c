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
        /* 3 minimalist horizontal sliders with circular stops */
        float y0 = fcy - r * 0.55f;
        float y1 = fcy;
        float y2 = fcy + r * 0.55f;
        float lx = fcx - r * 0.85f;
        float rx = fcx + r * 0.85f;
        hui_draw_line_aa(s, lx, y0, rx, y0, sw, color);
        hui_draw_line_aa(s, lx, y1, rx, y1, sw, color);
        hui_draw_line_aa(s, lx, y2, rx, y2, sw, color);
        hui_fill_circle(s, fcx - r * 0.30f, y0, 2.6f, color);
        hui_fill_circle(s, fcx + r * 0.32f, y1, 2.6f, color);
        hui_fill_circle(s, fcx - r * 0.12f, y2, 2.6f, color);
        break;
    }

    case HUI_ICON_CAPTURE: {
        /* Minimalist camera body + lens ring */
        int bw = (int)(size * 0.92f);
        int bh = (int)(size * 0.66f);
        hui_rect_t body = {cx - bw / 2, cy - bh / 2 + 1, bw, bh};
        hui_stroke_round_rect(s, body, 3, sw, color);
        /* Top prism bump */
        hui_draw_line_aa(s, fcx - r * 0.32f, (float)body.y, fcx - r * 0.18f, (float)body.y - 3.0f, sw, color);
        hui_draw_line_aa(s, fcx - r * 0.18f, (float)body.y - 3.0f, fcx + r * 0.18f, (float)body.y - 3.0f, sw, color);
        hui_draw_line_aa(s, fcx + r * 0.18f, (float)body.y - 3.0f, fcx + r * 0.32f, (float)body.y, sw, color);
        /* Center lens circle */
        hui_stroke_circle(s, fcx, (float)(body.y + body.h / 2), r * 0.30f, sw, color);
        break;
    }

    case HUI_ICON_FOCUS: {
        /* 4 precision AF corner brackets + center reticle dot */
        float d = r * 0.82f;
        float arm = r * 0.38f;
        /* Top-left */
        hui_draw_line_aa(s, fcx - d, fcy - d, fcx - d + arm, fcy - d, sw, color);
        hui_draw_line_aa(s, fcx - d, fcy - d, fcx - d, fcy - d + arm, sw, color);
        /* Top-right */
        hui_draw_line_aa(s, fcx + d, fcy - d, fcx + d - arm, fcy - d, sw, color);
        hui_draw_line_aa(s, fcx + d, fcy - d, fcx + d, fcy - d + arm, sw, color);
        /* Bottom-left */
        hui_draw_line_aa(s, fcx - d, fcy + d, fcx - d + arm, fcy + d, sw, color);
        hui_draw_line_aa(s, fcx - d, fcy + d, fcx - d, fcy + d - arm, sw, color);
        /* Bottom-right */
        hui_draw_line_aa(s, fcx + d, fcy + d, fcx + d - arm, fcy + d, sw, color);
        hui_draw_line_aa(s, fcx + d, fcy + d, fcx + d, fcy + d - arm, sw, color);
        /* Center crosshair dot */
        hui_fill_circle(s, fcx, fcy, 2.0f, color);
        break;
    }

    case HUI_ICON_VIDEO: {
        /* Cinema camera body + right trapezoid lens hood */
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
        /* Swedish industrial precision hexagon + center bore */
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
        /* Precision shutter timer circle + index hand */
        hui_stroke_circle(s, fcx, fcy + 1.0f, r * 0.78f, sw, color);
        hui_draw_line_aa(s, fcx - r * 0.28f, fcy - r * 0.92f, fcx + r * 0.28f, fcy - r * 0.92f, sw, color);
        hui_draw_line_aa(s, fcx, fcy + 1.0f, fcx + r * 0.42f, fcy - r * 0.28f, sw, color);
        hui_fill_circle(s, fcx, fcy + 1.0f, 1.8f, color);
        break;
    }

    case HUI_ICON_APERTURE: {
        /* Optical iris ring + 6 tangent diaphragm blades */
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
        /* Clean sensor matrix / rounded frame with inner grid dots */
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
        /* Classic camera +/- diagonal EV badge */
        int sz = (int)(size * 0.86f);
        hui_rect_t box = {cx - sz / 2, cy - sz / 2, sz, sz};
        hui_stroke_round_rect(s, box, 3, sw, color);
        hui_draw_line_aa(s, (float)box.x + 2.5f, (float)(box.y + box.h) - 2.5f,
                         (float)(box.x + box.w) - 2.5f, (float)box.y + 2.5f, 1.3f, color);
        /* + top-left */
        hui_draw_line_aa(s, fcx - r * 0.50f, fcy - r * 0.30f, fcx - r * 0.14f, fcy - r * 0.30f, 1.3f, color);
        hui_draw_line_aa(s, fcx - r * 0.32f, fcy - r * 0.48f, fcx - r * 0.32f, fcy - r * 0.12f, 1.3f, color);
        /* - bottom-right */
        hui_draw_line_aa(s, fcx + r * 0.14f, fcy + r * 0.34f, fcx + r * 0.52f, fcy + r * 0.34f, 1.3f, color);
        break;
    }

    case HUI_ICON_WB: {
        /* Kelvin sun ring + 8 crisp rays */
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
        /* SteadyShot sensor box with twin stabilization motion lines */
        int bw = (int)(size * 0.56f);
        int bh = (int)(size * 0.50f);
        hui_rect_t box = {cx - bw / 2, cy - bh / 2, bw, bh};
        hui_stroke_round_rect(s, box, 2, sw, color);
        /* Left & right stabilization ticks */
        hui_draw_line_aa(s, fcx - r * 0.82f, fcy - r * 0.32f, fcx - r * 0.82f, fcy + r * 0.32f, 1.4f, color);
        hui_draw_line_aa(s, fcx + r * 0.82f, fcy - r * 0.32f, fcx + r * 0.82f, fcy + r * 0.32f, 1.4f, color);
        break;
    }

    case HUI_ICON_LOCK: {
        /* Padlock for read-only safety banner */
        int bw = (int)(size * 0.72f);
        int bh = (int)(size * 0.50f);
        hui_rect_t body = {cx - bw / 2, cy, bw, bh};
        hui_stroke_round_rect(s, body, 3, sw, color);
        /* Shackle arch clipped cleanly above body top */
        hui_rect_t saved = s->clip;
        hui_rect_t arch_clip = {cx - bw / 2, cy - size, bw, size};
        hui_set_clip(s, arch_clip);
        hui_stroke_circle(s, fcx, (float)body.y + 0.5f, r * 0.36f, sw, color);
        s->clip = saved;
        /* Keyhole dot */
        hui_fill_circle(s, fcx, (float)(body.y + bh / 2), 1.8f, color);
        break;
    }

    case HUI_ICON_EXIT: {
        /* Clean return-to-stock exit arrow + bracket */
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
        /* Crisp Swiss left chevron */
        hui_draw_line_aa(s, fcx + r * 0.32f, fcy - r * 0.65f,
                         fcx - r * 0.38f, fcy, sw + 0.2f, color);
        hui_draw_line_aa(s, fcx - r * 0.38f, fcy,
                         fcx + r * 0.32f, fcy + r * 0.65f, sw + 0.2f, color);
        break;
    }
    }
}

void hui_draw_battery_icon(hui_surface_t *s, int x, int y, int pct) {
    pct = hui_clampi(pct, 0, 100);
    hui_rect_t body = {x, y, 30, 16};
    hui_stroke_round_rect(s, body, 3, 1.4f, HUI_COL_TEXT_SECOND);
    /* Battery positive terminal */
    hui_rect_t nub = {x + 31, y + 4, 3, 8};
    hui_fill_round_rect(s, nub, 1, HUI_COL_TEXT_SECOND);

    /* Live fill level */
    uint32_t fill_col = HUI_COL_GREEN;
    if (pct <= 20) fill_col = HUI_COL_RED;
    else if (pct <= 35) fill_col = HUI_COL_AMBER;

    int max_w = 24;
    int fill_w = (max_w * pct + 50) / 100;
    if (fill_w < 2 && pct > 0) fill_w = 2;
    if (fill_w > 0) {
        hui_rect_t bar = {x + 3, y + 3, fill_w, 10};
        hui_fill_round_rect(s, bar, 1, fill_col);
    }
}

void hui_draw_card_badge(hui_surface_t *s, int x, int y, int slot_num, int rem_count, bool inserted) {
    /* Compact slot pill: [1] 412 */
    hui_rect_t slot_box = {x, y, 18, 18};
    uint32_t box_col = inserted ? HUI_COL_SURFACE_PRESS : HUI_COL_SURFACE_WELL;
    uint32_t txt_col = inserted ? HUI_COL_TEXT_PRIMARY : HUI_COL_TEXT_TERTIARY;
    hui_draw_panel(s, slot_box, 4, box_col, HUI_COL_BORDER_BRIGHT, 1.0f);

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
    hui_rect_t count_r = {x + 23, y, 42, 18};
    hui_draw_text_aligned(s, HUI_FONT_LABEL, count_r, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          inserted ? HUI_COL_TEXT_SECOND : HUI_COL_TEXT_TERTIARY, count_s, 0);
}

void hui_draw_toggle_pill(hui_surface_t *s, int x, int y, bool on) {
    hui_rect_t track = {x, y, 52, 28};
    uint32_t bg = on ? HUI_COL_ACCENT : HUI_COL_SURFACE_WELL;
    uint32_t bd = on ? HUI_COL_ACCENT : HUI_COL_BORDER_BRIGHT;
    hui_draw_panel(s, track, 14, bg, bd, 1.2f);
    float thumb_cx = on ? (float)(x + 52 - 14) : (float)(x + 14);
    float thumb_cy = (float)(y + 14);
    hui_fill_circle(s, thumb_cx, thumb_cy, 10.0f, HUI_COL_TEXT_PRIMARY);
}
