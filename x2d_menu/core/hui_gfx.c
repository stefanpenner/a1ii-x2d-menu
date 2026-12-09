#define HUI_FONT_ATLAS_IMPLEMENTATION
#include "hui_gfx.h"

/* ---- Freestanding math helpers (zero libm) ---- */

static inline float hui_fabsf(float x) {
    return x < 0.0f ? -x : x;
}

static inline float hui_maxf(float a, float b) {
    return a > b ? a : b;
}

static inline float hui_minf(float a, float b) {
    return a < b ? a : b;
}

static inline float hui_clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

int hui_clampi(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

bool hui_rect_contains(hui_rect_t r, int x, int y) {
    return x >= r.x && x < (r.x + r.w) && y >= r.y && y < (r.y + r.h);
}

/* Fast accurate IEEE-754 float sqrt (Newton-Raphson, zero libm) */
float hui_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    union {
        float    f;
        uint32_t u;
    } conv;
    conv.f = x;
    /* Good initial guess via exponent halving */
    conv.u = (conv.u >> 1) + 0x1FC00000u;
    float y = conv.f;
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    return y;
}

/* ---- Surface & Clipping ---- */

void hui_surface_init(hui_surface_t *s, uint32_t *pixels, int w, int h) {
    s->pixels = pixels;
    s->width  = w;
    s->height = h;
    s->stride = w;
    s->clip.x = 0;
    s->clip.y = 0;
    s->clip.w = w;
    s->clip.h = h;
}

void hui_set_clip(hui_surface_t *s, hui_rect_t r) {
    int x0 = hui_clampi(r.x, 0, s->width);
    int y0 = hui_clampi(r.y, 0, s->height);
    int x1 = hui_clampi(r.x + r.w, 0, s->width);
    int y1 = hui_clampi(r.y + r.h, 0, s->height);
    s->clip.x = x0;
    s->clip.y = y0;
    s->clip.w = x1 > x0 ? (x1 - x0) : 0;
    s->clip.h = y1 > y0 ? (y1 - y0) : 0;
}

void hui_reset_clip(hui_surface_t *s) {
    s->clip.x = 0;
    s->clip.y = 0;
    s->clip.w = s->width;
    s->clip.h = s->height;
}

void hui_clear(hui_surface_t *s, uint32_t color) {
    int count = s->width * s->height;
    uint32_t *p = s->pixels;
    for (int i = 0; i < count; ++i) {
        p[i] = color;
    }
}

/* ---- Pixel Blending ---- */

static inline uint32_t hui_div255(uint32_t v) {
    /* Exact for all v in 0..65535 with zero division instructions */
    uint32_t t = v + 128u;
    return (t + (t >> 8)) >> 8;
}

static inline uint32_t hui_blend_argb(uint32_t dst, uint32_t src, uint32_t a) {
    if (a == 0u) return dst;
    if (a >= 255u) return (src | 0xFF000000u);
    uint32_t inv = 255u - a;
    uint32_t sr = (src >> 16) & 0xFFu;
    uint32_t sg = (src >> 8)  & 0xFFu;
    uint32_t sb =  src        & 0xFFu;

    uint32_t dr = (dst >> 16) & 0xFFu;
    uint32_t dg = (dst >> 8)  & 0xFFu;
    uint32_t db =  dst        & 0xFFu;

    uint32_t r = hui_div255(sr * a + dr * inv);
    uint32_t g = hui_div255(sg * a + dg * inv);
    uint32_t b = hui_div255(sb * a + db * inv);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

void hui_blend_pixel(hui_surface_t *s, int x, int y, uint32_t color, uint8_t coverage) {
    if (x < s->clip.x || x >= s->clip.x + s->clip.w ||
        y < s->clip.y || y >= s->clip.y + s->clip.h) {
        return;
    }
    uint32_t src_a = (color >> 24) & 0xFFu;
    uint32_t a = (src_a * (uint32_t)coverage + 127u) / 255u;
    if (a == 0u) return;
    uint32_t *dst = &s->pixels[y * s->stride + x];
    *dst = hui_blend_argb(*dst, color, a);
}

void hui_fill_rect(hui_surface_t *s, hui_rect_t r, uint32_t color) {
    int x0 = hui_clampi(r.x, s->clip.x, s->clip.x + s->clip.w);
    int y0 = hui_clampi(r.y, s->clip.y, s->clip.y + s->clip.h);
    int x1 = hui_clampi(r.x + r.w, s->clip.x, s->clip.x + s->clip.w);
    int y1 = hui_clampi(r.y + r.h, s->clip.y, s->clip.y + s->clip.h);
    if (x1 <= x0 || y1 <= y0) return;

    uint32_t a = (color >> 24) & 0xFFu;
    if (a == 0u) return;

    if (a == 255u) {
        for (int y = y0; y < y1; ++y) {
            uint32_t *row = &s->pixels[y * s->stride + x0];
            for (int x = 0; x < (x1 - x0); ++x) {
                row[x] = color;
            }
        }
    } else {
        for (int y = y0; y < y1; ++y) {
            uint32_t *row = &s->pixels[y * s->stride + x0];
            for (int x = 0; x < (x1 - x0); ++x) {
                row[x] = hui_blend_argb(row[x], color, a);
            }
        }
    }
}

void hui_hline(hui_surface_t *s, int x, int y, int w, uint32_t color) {
    hui_rect_t r = {x, y, w, 1};
    hui_fill_rect(s, r, color);
}

void hui_vline(hui_surface_t *s, int x, int y, int h, uint32_t color) {
    hui_rect_t r = {x, y, 1, h};
    hui_fill_rect(s, r, color);
}

/* ---- Analytical SDF Anti-Aliased Rounded Rectangles ---- */

static inline float hui_sdf_round_box(float px, float py, float half_w, float half_h, float rad) {
    float qx = hui_fabsf(px) - (half_w - rad);
    float qy = hui_fabsf(py) - (half_h - rad);
    float ox = hui_maxf(qx, 0.0f);
    float oy = hui_maxf(qy, 0.0f);
    float outside = (ox > 0.0f && oy > 0.0f) ? hui_sqrtf(ox * ox + oy * oy) : (ox + oy);
    float inside = hui_minf(hui_maxf(qx, qy), 0.0f);
    return outside + inside - rad;
}

void hui_fill_round_rect(hui_surface_t *s, hui_rect_t r, int radius, uint32_t color) {
    if (r.w <= 0 || r.h <= 0) return;
    uint32_t src_a = (color >> 24) & 0xFFu;
    if (src_a == 0u) return;

    int max_r = (r.w < r.h ? r.w : r.h) / 2;
    if (radius > max_r) radius = max_r;
    if (radius <= 0) {
        hui_fill_rect(s, r, color);
        return;
    }

    int x0 = hui_clampi(r.x, s->clip.x, s->clip.x + s->clip.w);
    int y0 = hui_clampi(r.y, s->clip.y, s->clip.y + s->clip.h);
    int x1 = hui_clampi(r.x + r.w, s->clip.x, s->clip.x + s->clip.w);
    int y1 = hui_clampi(r.y + r.h, s->clip.y, s->clip.y + s->clip.h);
    if (x1 <= x0 || y1 <= y0) return;

    float cx = (float)r.x + 0.5f * (float)r.w;
    float cy = (float)r.y + 0.5f * (float)r.h;
    float hw = 0.5f * (float)r.w;
    float hh = 0.5f * (float)r.h;
    float rf = (float)radius;

    /* Fast path thresholds: rows strictly between top/bottom corner bands */
    int corner_top_end = r.y + radius + 1;
    int corner_bot_beg = r.y + r.h - radius - 1;

    for (int y = y0; y < y1; ++y) {
        uint32_t *row = &s->pixels[y * s->stride];
        if (y >= corner_top_end && y < corner_bot_beg) {
            /* Straight interior scanline */
            if (src_a == 255u) {
                for (int x = x0; x < x1; ++x) row[x] = color;
            } else {
                for (int x = x0; x < x1; ++x) row[x] = hui_blend_argb(row[x], color, src_a);
            }
            continue;
        }

        float py = ((float)y + 0.5f) - cy;
        int left_band_end = r.x + radius + 1;
        int right_band_beg = r.x + r.w - radius - 1;

        for (int x = x0; x < x1; ++x) {
            if (x >= left_band_end && x < right_band_beg && y >= r.y + 1 && y < r.y + r.h - 1) {
                row[x] = (src_a == 255u) ? color : hui_blend_argb(row[x], color, src_a);
                continue;
            }
            float px = ((float)x + 0.5f) - cx;
            float d = hui_sdf_round_box(px, py, hw, hh, rf);
            float cov = hui_clampf(0.5f - d, 0.0f, 1.0f);
            if (cov > 0.0f) {
                uint32_t a = (uint32_t)(cov * (float)src_a + 0.5f);
                row[x] = hui_blend_argb(row[x], color, a);
            }
        }
    }
}

void hui_stroke_round_rect(hui_surface_t *s, hui_rect_t r, int radius, float thickness, uint32_t color) {
    if (r.w <= 0 || r.h <= 0 || thickness <= 0.0f) return;
    uint32_t src_a = (color >> 24) & 0xFFu;
    if (src_a == 0u) return;

    int max_r = (r.w < r.h ? r.w : r.h) / 2;
    if (radius > max_r) radius = max_r;
    if (radius < 0) radius = 0;

    int x0 = hui_clampi(r.x - 1, s->clip.x, s->clip.x + s->clip.w);
    int y0 = hui_clampi(r.y - 1, s->clip.y, s->clip.y + s->clip.h);
    int x1 = hui_clampi(r.x + r.w + 1, s->clip.x, s->clip.x + s->clip.w);
    int y1 = hui_clampi(r.y + r.h + 1, s->clip.y, s->clip.y + s->clip.h);
    if (x1 <= x0 || y1 <= y0) return;

    float cx = (float)r.x + 0.5f * (float)r.w;
    float cy = (float)r.y + 0.5f * (float)r.h;
    float hw = 0.5f * (float)r.w;
    float hh = 0.5f * (float)r.h;
    float rf = (float)radius;

    /* Skip inner hollow region for speed */
    int pad = radius + (int)thickness + 2;
    int ix0 = r.x + pad;
    int ix1 = r.x + r.w - pad;
    int iy0 = r.y + pad;
    int iy1 = r.y + r.h - pad;

    for (int y = y0; y < y1; ++y) {
        float py = ((float)y + 0.5f) - cy;
        uint32_t *row = &s->pixels[y * s->stride];
        bool mid_row = (y >= iy0 && y < iy1 && ix1 > ix0);

        for (int x = x0; x < x1; ++x) {
            if (mid_row && x == ix0) {
                x = ix1 - 1;
                continue;
            }
            float px = ((float)x + 0.5f) - cx;
            /* Outer edge at d = 0, inner edge at d = -thickness */
            float d = hui_sdf_round_box(px, py, hw, hh, rf);
            float cov_out = hui_clampf(0.5f - d, 0.0f, 1.0f);
            float cov_in  = hui_clampf(0.5f - (-d - thickness), 0.0f, 1.0f);
            float cov = cov_out * cov_in;
            if (cov > 0.002f) {
                uint32_t a = (uint32_t)(cov * (float)src_a + 0.5f);
                if (a > 0u) row[x] = hui_blend_argb(row[x], color, a);
            }
        }
    }
}

void hui_draw_panel(hui_surface_t *s, hui_rect_t r, int radius,
                    uint32_t fill_col, uint32_t border_col, float border_w) {
    /* Fast pure-integer path for architectural 0..2px panels: zero software-float SDF/sqrt
     * under -mgeneral-regs-only, and razor-sharp 1-2px borders on 640x480 OSD! */
    if (radius <= 2) {
        hui_fill_rect(s, r, fill_col);
        if (border_w > 0.0f && ((border_col >> 24) & 0xFFu) > 0u && r.w > 1 && r.h > 1) {
            int bw = (border_w >= 1.5f) ? 2 : 1;
            hui_rect_t top = {r.x, r.y, r.w, bw};
            hui_rect_t bot = {r.x, r.y + r.h - bw, r.w, bw};
            hui_rect_t lft = {r.x, r.y + bw, bw, r.h - 2 * bw};
            hui_rect_t rgt = {r.x + r.w - bw, r.y + bw, bw, r.h - 2 * bw};
            hui_fill_rect(s, top, border_col);
            hui_fill_rect(s, bot, border_col);
            hui_fill_rect(s, lft, border_col);
            hui_fill_rect(s, rgt, border_col);
        }
        return;
    }
    hui_fill_round_rect(s, r, radius, fill_col);
    if (border_w > 0.0f && ((border_col >> 24) & 0xFFu) > 0u) {
        hui_stroke_round_rect(s, r, radius, border_w, border_col);
    }
}

/* ---- Anti-Aliased Circle, Ring, Line, Triangle ---- */

void hui_fill_circle(hui_surface_t *s, float cx, float cy, float radius, uint32_t color) {
    if (radius <= 0.0f) return;
    uint32_t src_a = (color >> 24) & 0xFFu;
    if (src_a == 0u) return;

    int x0 = hui_clampi((int)(cx - radius - 2.0f), s->clip.x, s->clip.x + s->clip.w);
    int y0 = hui_clampi((int)(cy - radius - 2.0f), s->clip.y, s->clip.y + s->clip.h);
    int x1 = hui_clampi((int)(cx + radius + 2.5f), s->clip.x, s->clip.x + s->clip.w);
    int y1 = hui_clampi((int)(cy + radius + 2.5f), s->clip.y, s->clip.y + s->clip.h);

    for (int y = y0; y < y1; ++y) {
        float dy = ((float)y + 0.5f) - cy;
        uint32_t *row = &s->pixels[y * s->stride];
        for (int x = x0; x < x1; ++x) {
            float dx = ((float)x + 0.5f) - cx;
            float dist = hui_sqrtf(dx * dx + dy * dy) - radius;
            float cov = hui_clampf(0.5f - dist, 0.0f, 1.0f);
            if (cov > 0.002f) {
                uint32_t a = (uint32_t)(cov * (float)src_a + 0.5f);
                row[x] = hui_blend_argb(row[x], color, a);
            }
        }
    }
}

void hui_stroke_circle(hui_surface_t *s, float cx, float cy, float radius, float thickness, uint32_t color) {
    if (radius <= 0.0f || thickness <= 0.0f) return;
    uint32_t src_a = (color >> 24) & 0xFFu;
    if (src_a == 0u) return;

    float half_t = 0.5f * thickness;
    int x0 = hui_clampi((int)(cx - radius - half_t - 2.0f), s->clip.x, s->clip.x + s->clip.w);
    int y0 = hui_clampi((int)(cy - radius - half_t - 2.0f), s->clip.y, s->clip.y + s->clip.h);
    int x1 = hui_clampi((int)(cx + radius + half_t + 2.5f), s->clip.x, s->clip.x + s->clip.w);
    int y1 = hui_clampi((int)(cy + radius + half_t + 2.5f), s->clip.y, s->clip.y + s->clip.h);

    for (int y = y0; y < y1; ++y) {
        float dy = ((float)y + 0.5f) - cy;
        uint32_t *row = &s->pixels[y * s->stride];
        for (int x = x0; x < x1; ++x) {
            float dx = ((float)x + 0.5f) - cx;
            float dist = hui_fabsf(hui_sqrtf(dx * dx + dy * dy) - radius) - half_t;
            float cov = hui_clampf(0.5f - dist, 0.0f, 1.0f);
            if (cov > 0.002f) {
                uint32_t a = (uint32_t)(cov * (float)src_a + 0.5f);
                row[x] = hui_blend_argb(row[x], color, a);
            }
        }
    }
}

void hui_draw_line_aa(hui_surface_t *s, float x0, float y0, float x1, float y1,
                      float thickness, uint32_t color) {
    uint32_t src_a = (color >> 24) & 0xFFu;
    if (src_a == 0u || thickness <= 0.0f) return;

    float half_t = 0.5f * thickness;
    float minx = hui_minf(x0, x1) - half_t - 2.0f;
    float maxx = hui_maxf(x0, x1) + half_t + 2.0f;
    float miny = hui_minf(y0, y1) - half_t - 2.0f;
    float maxy = hui_maxf(y0, y1) + half_t + 2.0f;

    int ix0 = hui_clampi((int)minx, s->clip.x, s->clip.x + s->clip.w);
    int iy0 = hui_clampi((int)miny, s->clip.y, s->clip.y + s->clip.h);
    int ix1 = hui_clampi((int)(maxx + 1.0f), s->clip.x, s->clip.x + s->clip.w);
    int iy1 = hui_clampi((int)(maxy + 1.0f), s->clip.y, s->clip.y + s->clip.h);

    float vx = x1 - x0;
    float vy = y1 - y0;
    float len2 = vx * vx + vy * vy;

    for (int y = iy0; y < iy1; ++y) {
        float py = (float)y + 0.5f;
        uint32_t *row = &s->pixels[y * s->stride];
        for (int x = ix0; x < ix1; ++x) {
            float px = (float)x + 0.5f;
            float t = 0.0f;
            if (len2 > 1e-6f) {
                t = ((px - x0) * vx + (py - y0) * vy) / len2;
                t = hui_clampf(t, 0.0f, 1.0f);
            }
            float dx = px - (x0 + t * vx);
            float dy = py - (y0 + t * vy);
            float dist = hui_sqrtf(dx * dx + dy * dy) - half_t;
            float cov = hui_clampf(0.5f - dist, 0.0f, 1.0f);
            if (cov > 0.002f) {
                uint32_t a = (uint32_t)(cov * (float)src_a + 0.5f);
                row[x] = hui_blend_argb(row[x], color, a);
            }
        }
    }
}

static inline float hui_edge_fn(float ax, float ay, float bx, float by, float px, float py) {
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

void hui_fill_triangle_aa(hui_surface_t *s, float x0, float y0,
                          float x1, float y1, float x2, float y2, uint32_t color) {
    uint32_t src_a = (color >> 24) & 0xFFu;
    if (src_a == 0u) return;

    float area = hui_edge_fn(x0, y0, x1, y1, x2, y2);
    if (hui_fabsf(area) < 1e-4f) return;
    if (area < 0.0f) {
        /* Swap (x1,y1) and (x2,y2) to keep consistent winding */
        float tx = x1; x1 = x2; x2 = tx;
        float ty = y1; y1 = y2; y2 = ty;
    }

    float l0 = hui_sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
    float l1 = hui_sqrtf((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1));
    float l2 = hui_sqrtf((x0 - x2) * (x0 - x2) + (y0 - y2) * (y0 - y2));
    if (l0 < 1e-4f || l1 < 1e-4f || l2 < 1e-4f) return;

    int ix0 = hui_clampi((int)(hui_minf(x0, hui_minf(x1, x2)) - 2.0f), s->clip.x, s->clip.x + s->clip.w);
    int iy0 = hui_clampi((int)(hui_minf(y0, hui_minf(y1, y2)) - 2.0f), s->clip.y, s->clip.y + s->clip.h);
    int ix1 = hui_clampi((int)(hui_maxf(x0, hui_maxf(x1, x2)) + 2.5f), s->clip.x, s->clip.x + s->clip.w);
    int iy1 = hui_clampi((int)(hui_maxf(y0, hui_maxf(y1, y2)) + 2.5f), s->clip.y, s->clip.y + s->clip.h);

    for (int y = iy0; y < iy1; ++y) {
        float py = (float)y + 0.5f;
        uint32_t *row = &s->pixels[y * s->stride];
        for (int x = ix0; x < ix1; ++x) {
            float px = (float)x + 0.5f;
            /* Signed distances inside each edge */
            float d0 = hui_edge_fn(x0, y0, x1, y1, px, py) / l0;
            float d1 = hui_edge_fn(x1, y1, x2, y2, px, py) / l1;
            float d2 = hui_edge_fn(x2, y2, x0, y0, px, py) / l2;
            float dmin = hui_minf(d0, hui_minf(d1, d2));
            float cov = hui_clampf(dmin + 0.5f, 0.0f, 1.0f);
            if (cov > 0.002f) {
                uint32_t a = (uint32_t)(cov * (float)src_a + 0.5f);
                row[x] = hui_blend_argb(row[x], color, a);
            }
        }
    }
}

/* ---- UTF-8 Typography Engine ---- */

static uint32_t hui_next_codepoint(const char **p) {
    const uint8_t *s = (const uint8_t *)(*p);
    if (!s || !*s) return 0u;
    uint8_t c0 = s[0];
    if (c0 < 0x80u) {
        *p += 1;
        return (uint32_t)c0;
    } else if ((c0 & 0xE0u) == 0xC0u && s[1]) {
        uint32_t cp = ((uint32_t)(c0 & 0x1Fu) << 6) | (uint32_t)(s[1] & 0x3Fu);
        *p += 2;
        return cp;
    } else if ((c0 & 0xF0u) == 0xE0u && s[1] && s[2]) {
        uint32_t cp = ((uint32_t)(c0 & 0x0Fu) << 12) |
                      ((uint32_t)(s[1] & 0x3Fu) << 6) |
                       (uint32_t)(s[2] & 0x3Fu);
        *p += 3;
        return cp;
    }
    *p += 1;
    return '?';
}

static int hui_cp_to_glyph_idx(uint32_t cp) {
    if (cp >= 32u && cp <= 126u) {
        return (int)(cp - 32u);
    }
    int extra_count = HUI_FONT_GLYPH_COUNT - 95;
    for (int i = 0; i < extra_count; ++i) {
        if ((uint32_t)hui_extra_codepoints[i] == cp) {
            return 95 + i;
        }
    }
    return (int)('?' - 32);
}

int hui_font_cap_height(hui_font_id_t font_id) {
    if ((int)font_id < 0 || (int)font_id >= HUI_FONT_COUNT) font_id = HUI_FONT_BODY;
    /* Visual cap height of Avenir Next is ~72% of ascent */
    return (hui_fonts[font_id].ascent * 74 + 50) / 100;
}

int hui_text_width(hui_font_id_t font_id, const char *text, int tracking) {
    if (!text || !*text) return 0;
    if ((int)font_id < 0 || (int)font_id >= HUI_FONT_COUNT) font_id = HUI_FONT_BODY;
    const hui_font_t *f = &hui_fonts[font_id];

    int width = 0;
    int count = 0;
    const char *p = text;
    while (*p) {
        uint32_t cp = hui_next_codepoint(&p);
        int idx = hui_cp_to_glyph_idx(cp);
        width += (int)f->glyphs[idx].advance;
        if (count > 0) width += tracking;
        count++;
    }
    return width;
}

void hui_draw_text(hui_surface_t *s, hui_font_id_t font_id, int x, int baseline_y,
                   uint32_t color, const char *text, int tracking) {
    if (!text || !*text) return;
    if ((int)font_id < 0 || (int)font_id >= HUI_FONT_COUNT) font_id = HUI_FONT_BODY;
    uint32_t src_a = (color >> 24) & 0xFFu;
    if (src_a == 0u) return;

    const hui_font_t *f = &hui_fonts[font_id];
    int pen_x = x;
    const char *p = text;

    int cx0 = s->clip.x;
    int cy0 = s->clip.y;
    int cx1 = s->clip.x + s->clip.w;
    int cy1 = s->clip.y + s->clip.h;

    while (*p) {
        uint32_t cp = hui_next_codepoint(&p);
        int idx = hui_cp_to_glyph_idx(cp);
        const hui_glyph_t *g = &f->glyphs[idx];

        if (g->w > 0 && g->h > 0) {
            int gx = pen_x + (int)g->xoff;
            int gy = baseline_y + (int)g->yoff;
            const uint8_t *bmp = &f->bitmap[g->offset];

            int rx0 = gx < cx0 ? cx0 - gx : 0;
            int ry0 = gy < cy0 ? cy0 - gy : 0;
            int rx1 = (gx + g->w > cx1) ? (cx1 - gx) : g->w;
            int ry1 = (gy + g->h > cy1) ? (cy1 - gy) : g->h;

            for (int row = ry0; row < ry1; ++row) {
                uint32_t *dst_row = &s->pixels[(gy + row) * s->stride + gx];
                const uint8_t *src_row = &bmp[row * g->w];
                for (int col = rx0; col < rx1; ++col) {
                    uint32_t ga = src_row[col];
                    if (ga == 0u) continue;
                    uint32_t a = (src_a == 255u) ? ga : ((ga * src_a + 127u) / 255u);
                    dst_row[col] = hui_blend_argb(dst_row[col], color, a);
                }
            }
        }
        pen_x += (int)g->advance + tracking;
    }
}

void hui_draw_text_aligned(hui_surface_t *s, hui_font_id_t font_id, hui_rect_t r,
                           hui_align_h_t ah, hui_align_v_t av,
                           uint32_t color, const char *text, int tracking) {
    if (!text || !*text) return;
    int tw = hui_text_width(font_id, text, tracking);
    int cap_h = hui_font_cap_height(font_id);

    int x = r.x;
    if (ah == HUI_ALIGN_CENTER) {
        x = r.x + (r.w - tw) / 2;
    } else if (ah == HUI_ALIGN_RIGHT) {
        x = r.x + r.w - tw;
    }

    int baseline_y;
    if (av == HUI_VALIGN_TOP) {
        baseline_y = r.y + cap_h;
    } else if (av == HUI_VALIGN_BOTTOM) {
        baseline_y = r.y + r.h;
    } else {
        baseline_y = r.y + (r.h + cap_h) / 2;
    }

    hui_draw_text(s, font_id, x, baseline_y, color, text, tracking);
}

void hui_draw_text_fit(hui_surface_t *s, hui_font_id_t primary, hui_font_id_t fallback,
                       hui_rect_t r, hui_align_h_t ah, hui_align_v_t av,
                       uint32_t color, const char *text, int tracking) {
    hui_font_id_t chosen = primary;
    if (hui_text_width(chosen, text, tracking) > r.w) {
        chosen = fallback;
        if (hui_text_width(chosen, text, tracking) > r.w && fallback != HUI_FONT_BODY) {
            chosen = HUI_FONT_BODY;
        }
        if (hui_text_width(chosen, text, tracking) > r.w) {
            chosen = HUI_FONT_LABEL;
        }
    }
    hui_draw_text_aligned(s, chosen, r, ah, av, color, text, tracking);
}

/* ---- Optical Monolith Signature Primitives ---- */

static inline uint32_t hui_lerp_col(uint32_t c0, uint32_t c1, float t, uint8_t alpha) {
    t = hui_clampf(t, 0.0f, 1.0f);
    float r0 = (float)((c0 >> 16) & 0xFFu), g0 = (float)((c0 >> 8) & 0xFFu), b0 = (float)(c0 & 0xFFu);
    float r1 = (float)((c1 >> 16) & 0xFFu), g1 = (float)((c1 >> 8) & 0xFFu), b1 = (float)(c1 & 0xFFu);
    uint32_t r = (uint32_t)(r0 + (r1 - r0) * t + 0.5f);
    uint32_t g = (uint32_t)(g0 + (g1 - g0) * t + 0.5f);
    uint32_t b = (uint32_t)(b0 + (b1 - b0) * t + 0.5f);
    return ((uint32_t)alpha << 24) | (r << 16) | (g << 8) | b;
}

void hui_draw_spectral_filament(hui_surface_t *s, int x, int y, int w, int h,
                                uint8_t alpha, bool night_red) {
    if (w <= 0 || h <= 0 || alpha == 0u) return;

    /* SpaceTime 5-stop chromatic dispersion: #7AA2F0 -> #B48CF0 -> #F08AB8 -> #F0D070 -> #6ECFB0 */
    static const uint32_t k_spec[5] = {
        0x007AA2F0u, 0x00B48CF0u, 0x00F08AB8u, 0x00F0D070u, 0x006ECFB0u
    };
    /* Night Red dark-adapted optical filament (zero blue/green emission) */
    static const uint32_t k_night[5] = {
        0x007A1C19u, 0x00B52B26u, 0x00FF3B30u, 0x00D94A38u, 0x008A1E1Bu
    };
    const uint32_t *stops = night_red ? k_night : k_spec;

    int x0 = hui_clampi(x, s->clip.x, s->clip.x + s->clip.w);
    int x1 = hui_clampi(x + w, s->clip.x, s->clip.x + s->clip.w);
    int y0 = hui_clampi(y, s->clip.y, s->clip.y + s->clip.h);
    int y1 = hui_clampi(y + h, s->clip.y, s->clip.y + s->clip.h);
    if (x1 <= x0 || y1 <= y0) return;

    float inv_w = (w > 1) ? (1.0f / (float)(w - 1)) : 0.0f;
    for (int px = x0; px < x1; ++px) {
        float u = (float)(px - x) * inv_w * 4.0f;
        int idx = (int)u;
        if (idx < 0) idx = 0;
        if (idx > 3) idx = 3;
        float frac = u - (float)idx;
        uint32_t col = hui_lerp_col(stops[idx], stops[idx + 1], frac, alpha);
        for (int py = y0; py < y1; ++py) {
            uint32_t *dst = &s->pixels[py * s->stride + px];
            *dst = hui_blend_argb(*dst, col, alpha);
        }
    }
}

void hui_draw_vernier_fader(hui_surface_t *s, hui_rect_t r, float norm01,
                            bool bipolar, int tick_count, bool active,
                            const hui_theme_colors_t *pal) {
    if (r.w < 16 || r.h < 8) return;
    norm01 = hui_clampf(norm01, 0.0f, 1.0f);

    uint32_t col_rail   = pal ? pal->border_bright : HUI_COL_BORDER_BRIGHT;
    uint32_t col_tick   = pal ? pal->border_bright : HUI_COL_BORDER_BRIGHT;
    uint32_t col_zero   = pal ? pal->text_second   : HUI_COL_TEXT_SECOND;
    uint32_t col_accent = pal ? pal->accent        : HUI_COL_ACCENT;
    uint32_t col_needle = active ? col_accent : (pal ? pal->text_primary : HUI_COL_TEXT_PRIMARY);
    uint32_t col_span   = active ? ((col_accent & 0x00FFFFFFu) | 0x88000000u)
                                 : ((col_zero   & 0x00FFFFFFu) | 0x55000000u);

    int pad = 4;
    int tx0 = r.x + pad;
    int tw  = r.w - pad * 2;
    int cy  = r.y + r.h / 2;

    /* 2px hairline rail */
    hui_rect_t rail = {tx0, cy - 1, tw, 2};
    hui_fill_rect(s, rail, col_rail);

    /* Subtle reference ticks (7px tall) + 9px zero-center tick for bipolar */
    if (tick_count >= 2) {
        int steps = tick_count - 1;
        for (int i = 0; i <= steps; ++i) {
            int kx = tx0 + (tw * i) / steps;
            bool is_zero = bipolar && (i * 2 == steps);
            int th = is_zero ? 11 : 7;
            hui_rect_t tk = {kx, cy - th / 2, 1, th};
            hui_fill_rect(s, tk, is_zero ? col_zero : col_tick);
        }
    } else if (bipolar) {
        hui_rect_t z = {tx0 + tw / 2, cy - 5, 1, 11};
        hui_fill_rect(s, z, col_zero);
    }

    /* Illuminated active span */
    int nx = tx0 + (int)((float)tw * norm01 + 0.5f);
    int ox = bipolar ? (tx0 + tw / 2) : tx0;
    if (nx != ox) {
        int sx0 = nx < ox ? nx : ox;
        int sx1 = nx > ox ? nx : ox;
        hui_rect_t span = {sx0, cy - 1, sx1 - sx0, 2};
        hui_fill_rect(s, span, col_span);
    }

    /* Razor-sharp 2px x 14px illuminated vernier needle (zero rounded pill thumb!) */
    hui_rect_t needle = {nx - 1, cy - 7, 2, 14};
    hui_fill_rect(s, needle, col_needle);
}

void hui_draw_histogram(hui_surface_t *s, hui_rect_t r, const uint8_t bins[48],
                        bool shadow_clip, bool highlight_clip, bool show_spectral,
                        const hui_theme_colors_t *pal) {
    if (r.w < 48 || r.h < 24 || !bins) return;

    uint32_t bg_well = pal ? pal->bg_hist : HUI_COL_BG_HIST;
    uint32_t bd      = pal ? pal->border  : HUI_COL_BORDER;
    uint32_t q_line  = pal ? pal->border_subtle : HUI_COL_BORDER_SUBTLE;
    uint32_t ink_rgb  = (pal ? pal->text_primary : HUI_COL_TEXT_PRIMARY) & 0x00FFFFFFu;
    uint32_t fill_c   = ink_rgb | 0x36000000u;
    uint32_t stroke_c = ink_rgb | 0xCC000000u;

    hui_draw_panel(s, r, 2, bg_well, bd, 1.0f);

    if (show_spectral) {
        hui_draw_spectral_filament(s, r.x + 1, r.y, r.w - 2, 1, 0xCCu,
                                   pal ? pal->is_night_red : false);
    }

    /* Vertical quartile hairlines (25% / 50% / 75%) */
    int ix = r.x + 4;
    int iw = r.w - 8;
    int iy = r.y + 6;
    int ih = r.h - 10;
    for (int q = 1; q <= 3; ++q) {
        hui_vline(s, ix + (iw * q) / 4, r.y + 3, r.h - 6, q_line);
    }

    /* Smoothly interpolate 48 bins across every pixel column */
    int prev_y = -1;
    int bot_y = iy + ih;
    for (int col = 0; col < iw; ++col) {
        float pos = (iw > 1) ? ((float)col / (float)(iw - 1)) * 47.0f : 0.0f;
        int b0 = (int)pos;
        int b1 = b0 < 47 ? (b0 + 1) : 47;
        float frac = pos - (float)b0;
        float val = ((float)bins[b0] * (1.0f - frac) + (float)bins[b1] * frac) / 255.0f;
        int top_y = bot_y - (int)(val * (float)ih + 0.5f);
        top_y = hui_clampi(top_y, iy, bot_y);

        /* Filled translucent area below curve */
        if (bot_y > top_y) {
            hui_vline(s, ix + col, top_y, bot_y - top_y, fill_c);
        }

        /* Crisp 1px AA upper curve stroke */
        if (prev_y >= 0) {
            hui_draw_line_aa(s, (float)(ix + col - 1), (float)prev_y,
                             (float)(ix + col), (float)top_y, 1.15f, stroke_c);
        } else {
            hui_blend_pixel(s, ix + col, top_y, stroke_c, 255);
        }
        prev_y = top_y;
    }

    /* Subtle 6px shadow / highlight clip warning dots */
    if (shadow_clip) {
        hui_fill_circle(s, (float)(r.x + 9), (float)(r.y + 9), 3.0f,
                        pal ? pal->teal : HUI_COL_TEAL);
    }
    if (highlight_clip) {
        hui_fill_circle(s, (float)(r.x + r.w - 9), (float)(r.y + 9), 3.0f,
                        pal ? pal->red : HUI_COL_RED);
    }
}
