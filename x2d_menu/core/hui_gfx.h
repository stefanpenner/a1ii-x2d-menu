#ifndef HUI_GFX_H
#define HUI_GFX_H

#include "hui_types.h"
#include "hui_font_atlas.h"

#ifndef HUI_SURFACE_RGBA4444
#define HUI_SURFACE_RGBA4444 0
#endif

#if HUI_SURFACE_RGBA4444
typedef uint16_t hui_pixel_t;

static inline uint32_t hui_quant4_ch(uint32_t c) {
    uint32_t q = (c + 8u) >> 4;
    return (q > 15u) ? 15u : q;
}

static inline hui_pixel_t hui_pack_pixel(uint32_t argb) {
    return (uint16_t)((hui_quant4_ch((argb >> 16) & 0xFFu) << 12) |
                      (hui_quant4_ch((argb >> 8)  & 0xFFu) << 8)  |
                      (hui_quant4_ch( argb        & 0xFFu) << 4)  |
                       hui_quant4_ch((argb >> 24) & 0xFFu));
}
#else
typedef uint32_t hui_pixel_t;

static inline hui_pixel_t hui_pack_pixel(uint32_t argb) {
    return argb;
}
#endif

typedef struct {
    hui_pixel_t *pixels;
    int          width;
    int          height;
    int          stride; /* in pixels */
    hui_rect_t   clip;
} hui_surface_t;

typedef enum {
    HUI_ALIGN_LEFT = 0,
    HUI_ALIGN_CENTER,
    HUI_ALIGN_RIGHT
} hui_align_h_t;

typedef enum {
    HUI_VALIGN_TOP = 0,
    HUI_VALIGN_MIDDLE,
    HUI_VALIGN_BOTTOM
} hui_align_v_t;

/* Surface & Clipping */
void hui_gfx_prewarm_fonts(void);
void hui_surface_init(hui_surface_t *s, hui_pixel_t *pixels, int w, int h);
void hui_set_clip(hui_surface_t *s, hui_rect_t r);
void hui_reset_clip(hui_surface_t *s);
void hui_clear(hui_surface_t *s, uint32_t color);

/* Basic Primitives */
void hui_blend_pixel(hui_surface_t *s, int x, int y, uint32_t color, uint8_t coverage);
void hui_fill_rect(hui_surface_t *s, hui_rect_t r, uint32_t color);
void hui_hline(hui_surface_t *s, int x, int y, int w, uint32_t color);
void hui_vline(hui_surface_t *s, int x, int y, int h, uint32_t color);

/* Analytical SDF Anti-Aliased Primitives */
void hui_fill_round_rect(hui_surface_t *s, hui_rect_t r, int radius, uint32_t color);
void hui_stroke_round_rect(hui_surface_t *s, hui_rect_t r, int radius, float thickness, uint32_t color);
void hui_draw_panel(hui_surface_t *s, hui_rect_t r, int radius,
                    uint32_t fill_col, uint32_t border_col, float border_w);

void hui_fill_circle(hui_surface_t *s, float cx, float cy, float radius, uint32_t color);
void hui_stroke_circle(hui_surface_t *s, float cx, float cy, float radius, float thickness, uint32_t color);
void hui_draw_line_aa(hui_surface_t *s, float x0, float y0, float x1, float y1,
                      float thickness, uint32_t color);
void hui_fill_triangle_aa(hui_surface_t *s, float x0, float y0,
                          float x1, float y1, float x2, float y2, uint32_t color);

/* Optical Monolith Signature Primitives */
void hui_draw_spectral_filament(hui_surface_t *s, int x, int y, int w, int h,
                                uint8_t alpha, bool night_red);
void hui_draw_spectral_filament_pal(hui_surface_t *s, int x, int y, int w, int h,
                                    uint8_t alpha, const hui_theme_colors_t *pal);
void hui_draw_vernier_fader(hui_surface_t *s, hui_rect_t r, float norm01,
                            bool bipolar, int tick_count, bool active,
                            const hui_theme_colors_t *pal);
void hui_draw_histogram(hui_surface_t *s, hui_rect_t r, const uint8_t bins[48],
                        bool shadow_clip, bool highlight_clip, bool show_spectral,
                        const hui_theme_colors_t *pal);

/* Typography (UTF-8 + 8-bit antialiased Inter v4.1 atlas) */
int  hui_text_width(hui_font_id_t font_id, const char *text, int tracking);
int  hui_font_cap_height(hui_font_id_t font_id);
void hui_draw_text(hui_surface_t *s, hui_font_id_t font_id, int x, int baseline_y,
                   uint32_t color, const char *text, int tracking);
void hui_draw_text_aligned(hui_surface_t *s, hui_font_id_t font_id, hui_rect_t r,
                           hui_align_h_t ah, hui_align_v_t av,
                           uint32_t color, const char *text, int tracking);
void hui_draw_text_fit(hui_surface_t *s, hui_font_id_t primary, hui_font_id_t fallback,
                       hui_rect_t r, hui_align_h_t ah, hui_align_v_t av,
                       uint32_t color, const char *text, int tracking);

/* Utility string/rect helpers (freestanding, zero libc) */
bool hui_rect_contains(hui_rect_t r, int x, int y);
int  hui_clampi(int v, int lo, int hi);
float hui_sqrtf(float x);

#endif /* HUI_GFX_H */
