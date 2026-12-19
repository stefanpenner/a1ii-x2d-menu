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

void hui_surface_init(hui_surface_t *s, hui_pixel_t *pixels, int w, int h) {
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
#if HUI_SURFACE_RGBA4444
    uint16_t px = hui_pack_pixel(color);
    uint64_t quad = (uint64_t)px | ((uint64_t)px << 16) | ((uint64_t)px << 32) | ((uint64_t)px << 48);
    uint64_t *p64 = (uint64_t *)s->pixels;
    int quads = count >> 2;
    for (int i = 0; i < quads; ++i) {
        p64[i] = quad;
    }
    for (int i = quads << 2; i < count; ++i) {
        s->pixels[i] = px;
    }
#else
    uint32_t *p = s->pixels;
    uint64_t pair = ((uint64_t)color << 32) | (uint64_t)color;
    uint64_t *p64 = (uint64_t *)p;
    int pairs = count >> 1;
    for (int i = 0; i < pairs; ++i) {
        p64[i] = pair;
    }
    if (count & 1) p[count - 1] = color;
#endif
}

/* ---- Pixel Blending ---- */

static inline uint32_t hui_div255(uint32_t v) {
    /* Exact for all v in 0..65535 with zero division instructions */
    uint32_t t = v + 128u;
    return (t + (t >> 8)) >> 8;
}

#if HUI_SURFACE_RGBA4444
static inline hui_pixel_t hui_blend_px(hui_pixel_t dst, uint32_t src, uint32_t a) {
    if (a == 0u) return dst;
    if (a >= 255u) return hui_pack_pixel(src | 0xFF000000u);
    uint32_t a4 = (a + 8u) >> 4;
    if (a4 == 0u) return dst;
    if (a4 >= 15u) return hui_pack_pixel(src | 0xFF000000u);
    uint32_t inv = 15u - a4;
    uint32_t sr = hui_quant4_ch((src >> 16) & 0xFFu);
    uint32_t sg = hui_quant4_ch((src >> 8)  & 0xFFu);
    uint32_t sb = hui_quant4_ch( src        & 0xFFu);
    uint32_t dr = (dst >> 12) & 0xFu;
    uint32_t dg = (dst >> 8)  & 0xFu;
    uint32_t db = (dst >> 4)  & 0xFu;
    uint32_t r = ((sr * a4 + dr * inv) * 17u + 128u) >> 8;
    uint32_t g = ((sg * a4 + dg * inv) * 17u + 128u) >> 8;
    uint32_t b = ((sb * a4 + db * inv) * 17u + 128u) >> 8;
    return (uint16_t)((r << 12) | (g << 8) | (b << 4) | 0xFu);
}
#else
static inline hui_pixel_t hui_blend_px(hui_pixel_t dst, uint32_t src, uint32_t a) {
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
#endif

void hui_blend_pixel(hui_surface_t *s, int x, int y, uint32_t color, uint8_t coverage) {
    if (x < s->clip.x || x >= s->clip.x + s->clip.w ||
        y < s->clip.y || y >= s->clip.y + s->clip.h) {
        return;
    }
    uint32_t src_a = (color >> 24) & 0xFFu;
    uint32_t a = hui_div255(src_a * (uint32_t)coverage);
    if (a == 0u) return;
    hui_pixel_t *dst = &s->pixels[y * s->stride + x];
    *dst = hui_blend_px(*dst, color, a);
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
        int span = x1 - x0;
#if HUI_SURFACE_RGBA4444
        uint16_t px = hui_pack_pixel(color);
        uint64_t quad = (uint64_t)px | ((uint64_t)px << 16) | ((uint64_t)px << 32) | ((uint64_t)px << 48);
        for (int y = y0; y < y1; ++y) {
            uint16_t *row = &s->pixels[y * s->stride + x0];
            int x = 0;
            while (((uintptr_t)(row + x) & 7u) != 0u && x < span) {
                row[x++] = px;
            }
            uint64_t *row64 = (uint64_t *)(row + x);
            int quads = (span - x) >> 2;
            for (int p = 0; p < quads; ++p) {
                row64[p] = quad;
            }
            x += quads << 2;
            while (x < span) row[x++] = px;
        }
#else
        uint64_t pair = ((uint64_t)color << 32) | (uint64_t)color;
        for (int y = y0; y < y1; ++y) {
            uint32_t *row = &s->pixels[y * s->stride + x0];
            int x = 0;
            if (((uintptr_t)row & 7u) != 0u && x < span) {
                row[x++] = color;
            }
            uint64_t *row64 = (uint64_t *)(row + x);
            int pairs = (span - x) >> 1;
            for (int p = 0; p < pairs; ++p) {
                row64[p] = pair;
            }
            x += pairs << 1;
            if (x < span) row[x] = color;
        }
#endif
    } else {
        for (int y = y0; y < y1; ++y) {
            hui_pixel_t *row = &s->pixels[y * s->stride + x0];
            for (int x = 0; x < (x1 - x0); ++x) {
                row[x] = hui_blend_px(row[x], color, a);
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

/* ---- Pure-Integer Anti-Aliased Rounded Rectangles (zero soft-float / zero sqrt) ---- */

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

    /* Fast 64-bit interior fill for the straight middle body */
    int mid_h = r.h - 2 * radius;
    if (mid_h > 0) {
        hui_rect_t mid = {r.x, r.y + radius, r.w, mid_h};
        hui_fill_rect(s, mid, color);
    }
    /* Straight top & bottom strips between the corner quadrants */
    int mid_w = r.w - 2 * radius;
    if (mid_w > 0) {
        hui_rect_t top_mid = {r.x + radius, r.y, mid_w, radius};
        hui_rect_t bot_mid = {r.x + radius, r.y + r.h - radius, mid_w, radius};
        hui_fill_rect(s, top_mid, color);
        hui_fill_rect(s, bot_mid, color);
    }

    /* 4 corner quadrants in half-pixel integer units (exact 1px AA rim, zero sqrt/float) */
    int r2     = radius * 2;
    int r_in   = r2 - 1;
    int r_out  = r2 + 1;
    int r_in2  = r_in * r_in;
    int r_out2 = r_out * r_out;
    int span   = r_out2 - r_in2;
    hui_pixel_t solid = hui_pack_pixel(color | 0xFF000000u);

    int clip_x0 = s->clip.x, clip_x1 = s->clip.x + s->clip.w;
    int clip_y0 = s->clip.y, clip_y1 = s->clip.y + s->clip.h;

    int cx_l = (r.x + radius) * 2;
    int cx_r = (r.x + r.w - radius) * 2;
    int cy_t = (r.y + radius) * 2;
    int cy_b = (r.y + r.h - radius) * 2;

    for (int side_y = 0; side_y < 2; ++side_y) {
        int qy0 = side_y == 0 ? r.y : (r.y + r.h - radius);
        int qy1 = qy0 + radius;
        int cy2 = side_y == 0 ? cy_t : cy_b;
        int y0 = hui_clampi(qy0, clip_y0, clip_y1);
        int y1 = hui_clampi(qy1, clip_y0, clip_y1);
        for (int y = y0; y < y1; ++y) {
            int dy = (y * 2 + 1) - cy2;
            int dy2 = dy * dy;
            hui_pixel_t *row = &s->pixels[y * s->stride];
            for (int side_x = 0; side_x < 2; ++side_x) {
                int qx0 = side_x == 0 ? r.x : (r.x + r.w - radius);
                int qx1 = qx0 + radius;
                int cx2 = side_x == 0 ? cx_l : cx_r;
                int x0 = hui_clampi(qx0, clip_x0, clip_x1);
                int x1 = hui_clampi(qx1, clip_x0, clip_x1);
                for (int x = x0; x < x1; ++x) {
                    int dx = (x * 2 + 1) - cx2;
                    int d2 = dx * dx + dy2;
                    if (d2 >= r_out2) continue;
                    if (d2 <= r_in2) {
                        row[x] = (src_a == 255u) ? solid : hui_blend_px(row[x], color, src_a);
                    } else {
                        uint32_t a = (uint32_t)(((r_out2 - d2) * (int)src_a) / span);
                        if (a > 0u) row[x] = hui_blend_px(row[x], color, a);
                    }
                }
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

    int bw = (int)(thickness + 0.5f);
    if (bw < 1) bw = 1;

    if (radius <= 1) {
        hui_rect_t top = {r.x, r.y, r.w, bw};
        hui_rect_t bot = {r.x, r.y + r.h - bw, r.w, bw};
        hui_rect_t lft = {r.x, r.y + bw, bw, r.h - 2 * bw};
        hui_rect_t rgt = {r.x + r.w - bw, r.y + bw, bw, r.h - 2 * bw};
        hui_fill_rect(s, top, color);
        hui_fill_rect(s, bot, color);
        if (r.h > 2 * bw) {
            hui_fill_rect(s, lft, color);
            hui_fill_rect(s, rgt, color);
        }
        return;
    }

    /* Straight edge spans between corner quadrants */
    int mid_w = r.w - 2 * radius;
    int mid_h = r.h - 2 * radius;
    if (mid_w > 0) {
        hui_rect_t top = {r.x + radius, r.y, mid_w, bw};
        hui_rect_t bot = {r.x + radius, r.y + r.h - bw, mid_w, bw};
        hui_fill_rect(s, top, color);
        hui_fill_rect(s, bot, color);
    }
    if (mid_h > 0) {
        hui_rect_t lft = {r.x, r.y + radius, bw, mid_h};
        hui_rect_t rgt = {r.x + r.w - bw, r.y + radius, bw, mid_h};
        hui_fill_rect(s, lft, color);
        hui_fill_rect(s, rgt, color);
    }

    /* Pure-integer AA ring arcs in the 4 corner quadrants */
    int ro2    = radius * 2;
    int ri2    = (radius > bw) ? (radius - bw) * 2 : 0;
    int ro_in2  = (ro2 - 1) * (ro2 - 1);
    int ro_out2 = (ro2 + 1) * (ro2 + 1);
    int ro_span = ro_out2 - ro_in2;
    int ri_in2  = (ri2 > 1) ? (ri2 - 1) * (ri2 - 1) : 0;
    int ri_out2 = (ri2 + 1) * (ri2 + 1);
    int ri_span = (ri_out2 > ri_in2) ? (ri_out2 - ri_in2) : 1;

    int clip_x0 = s->clip.x, clip_x1 = s->clip.x + s->clip.w;
    int clip_y0 = s->clip.y, clip_y1 = s->clip.y + s->clip.h;
    int cx_l = (r.x + radius) * 2;
    int cx_r = (r.x + r.w - radius) * 2;
    int cy_t = (r.y + radius) * 2;
    int cy_b = (r.y + r.h - radius) * 2;

    for (int side_y = 0; side_y < 2; ++side_y) {
        int qy0 = side_y == 0 ? r.y : (r.y + r.h - radius);
        int qy1 = qy0 + radius;
        int cy2 = side_y == 0 ? cy_t : cy_b;
        int y0 = hui_clampi(qy0, clip_y0, clip_y1);
        int y1 = hui_clampi(qy1, clip_y0, clip_y1);
        for (int y = y0; y < y1; ++y) {
            int dy = (y * 2 + 1) - cy2;
            int dy2 = dy * dy;
            hui_pixel_t *row = &s->pixels[y * s->stride];
            for (int side_x = 0; side_x < 2; ++side_x) {
                int qx0 = side_x == 0 ? r.x : (r.x + r.w - radius);
                int qx1 = qx0 + radius;
                int cx2 = side_x == 0 ? cx_l : cx_r;
                int x0 = hui_clampi(qx0, clip_x0, clip_x1);
                int x1 = hui_clampi(qx1, clip_x0, clip_x1);
                for (int x = x0; x < x1; ++x) {
                    int dx = (x * 2 + 1) - cx2;
                    int d2 = dx * dx + dy2;
                    if (d2 >= ro_out2 || (ri2 > 0 && d2 <= ri_in2)) continue;
                    int cov_out = (d2 <= ro_in2) ? 255 : ((ro_out2 - d2) * 255) / ro_span;
                    int cov_in  = (ri2 == 0 || d2 >= ri_out2) ? 255 : ((d2 - ri_in2) * 255) / ri_span;
                    int cov = (cov_out < cov_in) ? cov_out : cov_in;
                    uint32_t a = hui_div255((uint32_t)cov * src_a);
                    if (a > 0u) row[x] = hui_blend_px(row[x], color, a);
                }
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

    /* Pure-integer half-pixel AA circle rasterizer (zero soft-float sqrt under -mgeneral-regs-only) */
    int r2_q = (int)(radius * 2.0f + 0.5f);
    int cx2  = (int)(cx * 2.0f + 0.5f);
    int cy2  = (int)(cy * 2.0f + 0.5f);
    int r_in  = (r2_q > 1) ? (r2_q - 1) : 0;
    int r_out = r2_q + 1;
    int r_in2  = r_in * r_in;
    int r_out2 = r_out * r_out;
    int span = (r_out2 > r_in2) ? (r_out2 - r_in2) : 1;
    hui_pixel_t solid = hui_pack_pixel(color | 0xFF000000u);

    int pad = (r2_q >> 1) + 2;
    int x0 = hui_clampi((cx2 >> 1) - pad, s->clip.x, s->clip.x + s->clip.w);
    int y0 = hui_clampi((cy2 >> 1) - pad, s->clip.y, s->clip.y + s->clip.h);
    int x1 = hui_clampi((cx2 >> 1) + pad + 1, s->clip.x, s->clip.x + s->clip.w);
    int y1 = hui_clampi((cy2 >> 1) + pad + 1, s->clip.y, s->clip.y + s->clip.h);

    for (int y = y0; y < y1; ++y) {
        int dy = (y * 2 + 1) - cy2;
        int dy2 = dy * dy;
        hui_pixel_t *row = &s->pixels[y * s->stride];
        for (int x = x0; x < x1; ++x) {
            int dx = (x * 2 + 1) - cx2;
            int d2 = dx * dx + dy2;
            if (d2 >= r_out2) continue;
            if (d2 <= r_in2) {
                row[x] = (src_a == 255u) ? solid : hui_blend_px(row[x], color, src_a);
            } else {
                uint32_t a = (uint32_t)(((r_out2 - d2) * (int)src_a) / span);
                if (a > 0u) row[x] = hui_blend_px(row[x], color, a);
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
        hui_pixel_t *row = &s->pixels[y * s->stride];
        for (int x = x0; x < x1; ++x) {
            float dx = ((float)x + 0.5f) - cx;
            float dist = hui_fabsf(hui_sqrtf(dx * dx + dy * dy) - radius) - half_t;
            float cov = hui_clampf(0.5f - dist, 0.0f, 1.0f);
            if (cov > 0.002f) {
                uint32_t a = (uint32_t)(cov * (float)src_a + 0.5f);
                row[x] = hui_blend_px(row[x], color, a);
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
        hui_pixel_t *row = &s->pixels[y * s->stride];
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
                row[x] = hui_blend_px(row[x], color, a);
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
        hui_pixel_t *row = &s->pixels[y * s->stride];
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
                row[x] = hui_blend_px(row[x], color, a);
            }
        }
    }
}

/* ---- UTF-8 Typography Engine ---- */

static uint8_t s_font_ram[HUI_FONT_RAW_TOTAL];
static bool    s_font_ready = false;

static void hui_ensure_fonts(void) {
    if (s_font_ready) return;
    uint32_t out = 0;
    uint32_t in  = 0;
    while (out < (uint32_t)HUI_FONT_RAW_TOTAL && in < (uint32_t)HUI_FONT_LZSS_SIZE) {
        uint8_t flags = hui_font_lzss[in++];
        for (int bit = 0; bit < 8 && out < (uint32_t)HUI_FONT_RAW_TOTAL && in < (uint32_t)HUI_FONT_LZSS_SIZE; ++bit) {
            if (flags & (1u << bit)) {
                uint32_t b0 = hui_font_lzss[in++];
                uint32_t b1 = hui_font_lzss[in++];
                uint32_t dist = ((b0 << 4) | (b1 >> 4)) + 1u;
                uint32_t len  = (b1 & 0x0Fu) + 3u;
                for (uint32_t k = 0; k < len && out < (uint32_t)HUI_FONT_RAW_TOTAL; ++k) {
                    s_font_ram[out] = s_font_ram[out - dist];
                    out++;
                }
            } else {
                s_font_ram[out++] = hui_font_lzss[in++];
            }
        }
    }
    s_font_ready = true;
}

void hui_gfx_prewarm_fonts(void) {
    hui_ensure_fonts();
}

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

    hui_ensure_fonts();
    const hui_font_t *f = &hui_fonts[font_id];
    const uint8_t *face_bmp = &s_font_ram[f->bmp_off];
    int pen_x = x;
    const char *p = text;

    int cx0 = s->clip.x;
    int cy0 = s->clip.y;
    int cx1 = s->clip.x + s->clip.w;
    int cy1 = s->clip.y + s->clip.h;
    const bool opaque = (src_a == 255u);
    const hui_pixel_t fg_px = hui_pack_pixel(color | 0xFF000000u);

#if HUI_SURFACE_RGBA4444
    /* Precompute 16-entry RGBA4444 alpha LUTs for #000000 (0x000F) and #111111 (0x111F) backgrounds:
     * covers 99% of all text pixels on True Void with ONE table load and ZERO blending arithmetic! */
    uint16_t lut0[16], lut1[16];
    if (opaque) {
        uint32_t sr = hui_quant4_ch((color >> 16) & 0xFFu);
        uint32_t sg = hui_quant4_ch((color >> 8)  & 0xFFu);
        uint32_t sb = hui_quant4_ch( color        & 0xFFu);
        for (uint32_t a4 = 0; a4 < 16u; ++a4) {
            uint32_t inv = 15u - a4;
            uint32_t r0 = ((sr * a4) * 17u + 128u) >> 8;
            uint32_t g0 = ((sg * a4) * 17u + 128u) >> 8;
            uint32_t b0 = ((sb * a4) * 17u + 128u) >> 8;
            lut0[a4] = (uint16_t)((r0 << 12) | (g0 << 8) | (b0 << 4) | 0xFu);
            uint32_t r1 = ((sr * a4 + inv) * 17u + 128u) >> 8;
            uint32_t g1 = ((sg * a4 + inv) * 17u + 128u) >> 8;
            uint32_t b1 = ((sb * a4 + inv) * 17u + 128u) >> 8;
            lut1[a4] = (uint16_t)((r1 << 12) | (g1 << 8) | (b1 << 4) | 0xFu);
        }
    }
#endif

    while (*p) {
        uint32_t cp = hui_next_codepoint(&p);
        int idx = hui_cp_to_glyph_idx(cp);
        const hui_glyph_t *g = &f->glyphs[idx];

        if (g->w > 0 && g->h > 0) {
            int gx = pen_x + (int)g->xoff;
            int gy = baseline_y + (int)g->yoff;
            const uint8_t *bmp = &face_bmp[g->offset];

            int rx0 = gx < cx0 ? cx0 - gx : 0;
            int ry0 = gy < cy0 ? cy0 - gy : 0;
            int rx1 = (gx + g->w > cx1) ? (cx1 - gx) : g->w;
            int ry1 = (gy + g->h > cy1) ? (cy1 - gy) : g->h;

            int row_bytes = (g->w + 1) >> 1;
            for (int row = ry0; row < ry1; ++row) {
                hui_pixel_t *dst_row = &s->pixels[(gy + row) * s->stride + gx];
                const uint8_t *src_row = &bmp[row * row_bytes];
                int col = rx0;
                if ((col & 1) && col < rx1) {
                    uint32_t ga4 = src_row[col >> 1] & 0x0Fu;
                    if (ga4 != 0u) {
                        if (ga4 == 15u && opaque) dst_row[col] = fg_px;
#if HUI_SURFACE_RGBA4444
                        else if (opaque && dst_row[col] == 0x000Fu) dst_row[col] = lut0[ga4];
                        else if (opaque && dst_row[col] == 0x111Fu) dst_row[col] = lut1[ga4];
#endif
                        else {
                            uint32_t ga = (ga4 << 4) | ga4;
                            uint32_t a = opaque ? ga : hui_div255(ga * src_a);
                            dst_row[col] = hui_blend_px(dst_row[col], color, a);
                        }
                    }
                    col++;
                }
                for (; col + 1 < rx1; col += 2) {
                    uint8_t byte = src_row[col >> 1];
                    if (byte == 0u) continue;
                    if (byte == 0xFFu && opaque) {
                        dst_row[col]     = fg_px;
                        dst_row[col + 1] = fg_px;
                        continue;
                    }
                    uint32_t hi = byte >> 4;
                    if (hi != 0u) {
                        if (hi == 15u && opaque) dst_row[col] = fg_px;
#if HUI_SURFACE_RGBA4444
                        else if (opaque && dst_row[col] == 0x000Fu) dst_row[col] = lut0[hi];
                        else if (opaque && dst_row[col] == 0x111Fu) dst_row[col] = lut1[hi];
#endif
                        else {
                            uint32_t ga = (hi << 4) | hi;
                            uint32_t a = opaque ? ga : hui_div255(ga * src_a);
                            dst_row[col] = hui_blend_px(dst_row[col], color, a);
                        }
                    }
                    uint32_t lo = byte & 0x0Fu;
                    if (lo != 0u) {
                        if (lo == 15u && opaque) dst_row[col + 1] = fg_px;
#if HUI_SURFACE_RGBA4444
                        else if (opaque && dst_row[col + 1] == 0x000Fu) dst_row[col + 1] = lut0[lo];
                        else if (opaque && dst_row[col + 1] == 0x111Fu) dst_row[col + 1] = lut1[lo];
#endif
                        else {
                            uint32_t ga = (lo << 4) | lo;
                            uint32_t a = opaque ? ga : hui_div255(ga * src_a);
                            dst_row[col + 1] = hui_blend_px(dst_row[col + 1], color, a);
                        }
                    }
                }
                if (col < rx1) {
                    uint32_t ga4 = src_row[col >> 1] >> 4;
                    if (ga4 != 0u) {
                        if (ga4 == 15u && opaque) dst_row[col] = fg_px;
#if HUI_SURFACE_RGBA4444
                        else if (opaque && dst_row[col] == 0x000Fu) dst_row[col] = lut0[ga4];
                        else if (opaque && dst_row[col] == 0x111Fu) dst_row[col] = lut1[ga4];
#endif
                        else {
                            uint32_t ga = (ga4 << 4) | ga4;
                            uint32_t a = opaque ? ga : hui_div255(ga * src_a);
                            dst_row[col] = hui_blend_px(dst_row[col], color, a);
                        }
                    }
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

/* ---- Pure-Integer Signature Primitives (Zero Soft-Float in Render Loops!) ---- */

static inline uint32_t hui_lerp_col_i(uint32_t c0, uint32_t c1, uint32_t frac256, uint8_t alpha) {
    uint32_t inv = 256u - frac256;
    uint32_t r = ((((c0 >> 16) & 0xFFu) * inv) + (((c1 >> 16) & 0xFFu) * frac256) + 128u) >> 8;
    uint32_t g = ((((c0 >> 8)  & 0xFFu) * inv) + (((c1 >> 8)  & 0xFFu) * frac256) + 128u) >> 8;
    uint32_t b = ((( c0        & 0xFFu) * inv) + (( c1        & 0xFFu) * frac256) + 128u) >> 8;
    return ((uint32_t)alpha << 24) | (r << 16) | (g << 8) | b;
}

static void hui_draw_spectral_filament_impl(hui_surface_t *s, int x, int y, int w, int h,
                                            uint8_t alpha, bool night_red, bool is_light) {
    if (w <= 0 || h <= 0 || alpha == 0u) return;

    static const uint32_t k_spec[5] = {
        0x00333333u, 0x00777777u, 0x00CCCCCCu, 0x00777777u, 0x00333333u
    };
    /* Strictly ruby safelight: G <= 0x22, B <= 0x11 at every stop */
    static const uint32_t k_night[5] = {
        0x00550000u, 0x00991100u, 0x00FF2211u, 0x00BB1111u, 0x00660000u
    };
    /* Daylight matte Paper: dark-silver filament visible on #EEEEEE / #FFFFFF */
    static const uint32_t k_light[5] = {
        0x00CCCCCCu, 0x00888888u, 0x00555555u, 0x00888888u, 0x00CCCCCCu
    };
    const uint32_t *stops = night_red ? k_night : (is_light ? k_light : k_spec);

    int x0 = hui_clampi(x, s->clip.x, s->clip.x + s->clip.w);
    int x1 = hui_clampi(x + w, s->clip.x, s->clip.x + s->clip.w);
    int y0 = hui_clampi(y, s->clip.y, s->clip.y + s->clip.h);
    int y1 = hui_clampi(y + h, s->clip.y, s->clip.y + s->clip.h);
    if (x1 <= x0 || y1 <= y0) return;

    int denom = (w > 1) ? (w - 1) : 1;
    for (int px = x0; px < x1; ++px) {
        uint32_t pos = (uint32_t)(((px - x) * 1024) / denom); /* 0..1024 across 4 intervals */
        uint32_t idx = pos >> 8;
        if (idx > 3u) idx = 3u;
        uint32_t frac = pos - (idx << 8);
        if (frac > 256u) frac = 256u;
        uint32_t col = hui_lerp_col_i(stops[idx], stops[idx + 1], frac, alpha);
        hui_pixel_t col_px = hui_pack_pixel(col);
        for (int py = y0; py < y1; ++py) {
            hui_pixel_t *dst = &s->pixels[py * s->stride + px];
            *dst = (alpha == 255u) ? col_px : hui_blend_px(*dst, col, alpha);
        }
    }
}

void hui_draw_spectral_filament(hui_surface_t *s, int x, int y, int w, int h,
                                uint8_t alpha, bool night_red) {
    hui_draw_spectral_filament_impl(s, x, y, w, h, alpha, night_red, false);
}

void hui_draw_spectral_filament_pal(hui_surface_t *s, int x, int y, int w, int h,
                                    uint8_t alpha, const hui_theme_colors_t *pal) {
    hui_draw_spectral_filament_impl(s, x, y, w, h, alpha,
                                    pal ? pal->is_night_red : false,
                                    pal ? pal->is_light     : false);
}

void hui_draw_vernier_fader(hui_surface_t *s, hui_rect_t r, float norm01,
                            bool bipolar, int tick_count, bool active,
                            const hui_theme_colors_t *pal) {
    if (r.w < 16 || r.h < 8) return;
    int norm_q = (int)(hui_clampf(norm01, 0.0f, 1.0f) * 1024.0f + 0.5f);

    uint32_t col_rail   = pal ? pal->border_bright : HUI_COL_BORDER_BRIGHT;
    uint32_t col_tick   = pal ? pal->border_bright : HUI_COL_BORDER_BRIGHT;
    uint32_t col_zero   = pal ? pal->text_second   : HUI_COL_TEXT_SECOND;
    uint32_t col_accent = pal ? pal->accent        : HUI_COL_ACCENT;
    uint32_t col_needle = active ? col_accent : (pal ? pal->text_primary : HUI_COL_TEXT_PRIMARY);
    uint32_t col_span   = active ? col_accent : col_zero;

    int pad = 6;
    int tx0 = r.x + pad;
    int tw  = r.w - pad * 2;
    int cy  = r.y + r.h / 2;

    /* Crisp 4px rail track for clear legibility on 3.2" LCD */
    hui_rect_t rail = {tx0, cy - 2, tw, 4};
    hui_fill_rect(s, rail, col_rail);

    /* Reference ticks (10px tall, 14px zero-center tick for bipolar) */
    if (tick_count >= 2) {
        int steps = tick_count - 1;
        for (int i = 0; i <= steps; ++i) {
            int kx = tx0 + (tw * i) / steps;
            bool is_zero = bipolar && (i * 2 == steps);
            int th = is_zero ? 14 : 10;
            int tk_w = is_zero ? 2 : 1;
            hui_rect_t tk = {kx - tk_w / 2, cy - th / 2, tk_w, th};
            hui_fill_rect(s, tk, is_zero ? col_zero : col_tick);
        }
    } else if (bipolar) {
        hui_rect_t z = {tx0 + tw / 2 - 1, cy - 7, 2, 14};
        hui_fill_rect(s, z, col_zero);
    }

    /* Illuminated active span (4px thick) */
    int nx = tx0 + ((tw * norm_q + 512) >> 10);
    int ox = bipolar ? (tx0 + tw / 2) : tx0;
    if (nx != ox) {
        int sx0 = nx < ox ? nx : ox;
        int sx1 = nx > ox ? nx : ox;
        hui_rect_t span = {sx0, cy - 2, sx1 - sx0, 4};
        hui_fill_rect(s, span, col_span);
    }

    if (pal && pal->pill_dock) {
        /* Lumen style: circular tactile slider thumb */
        hui_fill_circle(s, (float)nx, (float)cy, 7.0f, active ? col_accent : (pal->text_primary));
        hui_fill_circle(s, (float)nx, (float)cy, 3.0f, pal->bg_canvas);
    } else if (pal && pal->reticle_focus) {
        /* Void / Darkroom style: crisp high-contrast optical vernier block */
        hui_rect_t needle = {nx - 3, cy - 10, 6, 20};
        hui_fill_rect(s, needle, col_needle);
    } else if (pal && pal->alpha_left_bar) {
        /* Carbon: machined 5px vertical orange cursor with dark center notch */
        hui_rect_t needle = {nx - 2, cy - 10, 5, 20};
        hui_fill_rect(s, needle, col_needle);
        hui_rect_t notch = {nx, cy - 5, 1, 10};
        hui_fill_rect(s, notch, pal->bg_canvas);
    } else {
        /* Bold 4px x 20px thumb-readable vernier needle */
        hui_rect_t needle = {nx - 2, cy - 10, 4, 20};
        hui_fill_rect(s, needle, col_needle);
    }
}

void hui_draw_histogram(hui_surface_t *s, hui_rect_t r, const uint8_t bins[48],
                        bool shadow_clip, bool highlight_clip, bool show_spectral,
                        const hui_theme_colors_t *pal) {
    if (r.w < 48 || r.h < 24 || !bins) return;

    bool is_light    = (pal && pal->is_light);
    uint32_t bg_well = pal ? pal->bg_hist : HUI_COL_BG_HIST;
    uint32_t bd      = pal ? pal->border  : HUI_COL_BORDER;
    uint32_t q_line  = is_light ? pal->border : (pal ? pal->border_subtle : HUI_COL_BORDER_SUBTLE);
    uint32_t ink_rgb  = (pal ? pal->text_primary : HUI_COL_TEXT_PRIMARY) & 0x00FFFFFFu;
    uint32_t fill_a   = is_light ? 0xDDu : 0x44u;
    uint32_t fill_c   = is_light ? ((pal->border_bright & 0x00FFFFFFu) | (fill_a << 24))
                                 : (ink_rgb | 0x44000000u);
    uint32_t stroke_c = ink_rgb | 0xFF000000u;

    int rad = pal ? pal->card_radius : 2;
    if (rad > 8) rad = 8;
    hui_draw_panel(s, r, rad, bg_well, bd, 1.0f);

    if (show_spectral) {
        int ins = rad > 1 ? rad : 1;
        hui_draw_spectral_filament_pal(s, r.x + ins, r.y, r.w - ins * 2, 2, 0xCCu, pal);
    }

    /* Vertical quartile hairlines (25% / 50% / 75%) */
    int ix = r.x + 4;
    int iw = r.w - 8;
    int iy = r.y + 6;
    int ih = r.h - 10;
    for (int q = 1; q <= 3; ++q) {
        hui_vline(s, ix + (iw * q) / 4, r.y + 3, r.h - 6, q_line);
    }

    /* Pure-integer 48-bin luminance curve (zero soft-float, fast-path pre-blended fill on bg_well!) */
    int prev_y = -1;
    int bot_y = iy + ih;
    int denom = (iw > 1) ? (iw - 1) : 1;
    hui_pixel_t bg_px      = hui_pack_pixel(bg_well);
    hui_pixel_t fill_on_bg = hui_blend_px(bg_px, fill_c, fill_a);
    hui_pixel_t stroke_px  = hui_pack_pixel(stroke_c);
    int clip_x0 = s->clip.x, clip_x1 = s->clip.x + s->clip.w;
    int clip_y0 = s->clip.y, clip_y1 = s->clip.y + s->clip.h;
    int cy_bot  = (bot_y < clip_y1) ? bot_y : clip_y1;

    for (int col = 0; col < iw; ++col) {
        int px = ix + col;
        int pos_q = (col * 47 * 256) / denom;
        int b0 = pos_q >> 8;
        if (b0 > 47) b0 = 47;
        int b1 = (b0 < 47) ? (b0 + 1) : 47;
        int frac = pos_q & 255;
        int val255 = (((int)bins[b0] * (256 - frac)) + ((int)bins[b1] * frac) + 128) >> 8;
        int top_y = bot_y - ((val255 * ih + 127) / 255);
        top_y = hui_clampi(top_y, iy, bot_y);

        if (px >= clip_x0 && px < clip_x1) {
            int fy0 = (top_y > clip_y0) ? top_y : clip_y0;
            for (int y = fy0; y < cy_bot; ++y) {
                hui_pixel_t *dst = &s->pixels[y * s->stride + px];
                *dst = (*dst == bg_px) ? fill_on_bg : hui_blend_px(*dst, fill_c, fill_a);
            }

            /* Crisp 2px integer connected upper stroke */
            int y_lo, y_hi;
            if (prev_y >= 0) {
                y_lo = (prev_y < top_y) ? prev_y : top_y;
                y_hi = ((prev_y > top_y) ? prev_y : top_y) + 2;
            } else {
                y_lo = top_y;
                y_hi = top_y + 2;
            }
            if (y_lo < clip_y0) y_lo = clip_y0;
            if (y_hi > cy_bot)  y_hi = cy_bot;
            for (int y = y_lo; y < y_hi; ++y) {
                s->pixels[y * s->stride + px] = stroke_px;
            }
        }
        prev_y = top_y;
    }

    if (shadow_clip) {
        hui_fill_circle(s, (float)(r.x + 10), (float)(r.y + 10), 4.0f,
                        pal ? pal->teal : HUI_COL_TEAL);
    }
    if (highlight_clip) {
        hui_fill_circle(s, (float)(r.x + r.w - 10), (float)(r.y + 10), 4.0f,
                        pal ? pal->red : HUI_COL_RED);
    }
}
