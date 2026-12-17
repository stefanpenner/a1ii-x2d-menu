/*
 * hui_web_wasm.c — Freestanding WebAssembly bridge for the HUI menu core.
 *
 * Compiles x2d_menu/core sources directly to wasm32-freestanding with zero libc
 * dependencies. Exposes a 640x480 RGBA8888 framebuffer directly in WASM linear
 * memory for zero-copy HTML5 Canvas rendering.
 */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "hui_types.h"
#include "hui_backend.h"
#include "hui_gfx.h"
#include "hui_icons.h"
#include "hui_state.h"
#include "hui_render.h"
#include "hui_input.h"

#define WASM_EXPORT __attribute__((visibility("default")))

/* Compiler-emitted freestanding memory primitives */
void *memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
    return dst;
}

void *memset(void *dst, int c, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    uint8_t v = (uint8_t)c;
    for (size_t i = 0; i < n; ++i) d[i] = v;
    return dst;
}

/* Framebuffers: internal ARGB8888 + canvas-ready RGBA8888 */
static uint32_t g_fb_argb[HUI_WIDTH * HUI_HEIGHT];
static uint8_t  g_fb_rgba[HUI_WIDTH * HUI_HEIGHT * 4];

/* Runtime state */
static hui_state_t          g_st;
static hui_camera_backend_t g_backend;
static uint32_t             g_tick = 0;
static bool                 g_rgba4444_preview = false;

/* Last backend log message (null-terminated ASCII) */
static char     g_last_log[128];
static uint32_t g_log_seq = 0;

static void set_log_str(const char *s) {
    hui_str_copy(g_last_log, (int)sizeof(g_last_log), s);
    g_log_seq++;
}

static bool web_apply_setting(void *ctx, hui_setting_id_t id, int value) {
    (void)ctx;
    char val_s[32];
    char buf[128];
    hui_setting_format_index(id, value, val_s, (int)sizeof(val_s));
    hui_str_copy(buf, (int)sizeof(buf), hui_setting_title(id));
    hui_str_cat(buf, (int)sizeof(buf), " = ");
    hui_str_cat(buf, (int)sizeof(buf), val_s);
    set_log_str(buf);
    return true;
}

static void web_overlay_toggle(void *ctx, bool open) {
    (void)ctx;
    set_log_str(open ? "Menu opened" : "Live View (L0)");
}

static void web_exit_to_stock(void *ctx) {
    (void)ctx;
    set_log_str("Returned to Sony stock UI (simulated)");
}

/* ---- Simulated Live View Backdrop (matches mac_sim/hui_sim_main.c) ---- */

static inline uint32_t lerp_rgb(uint32_t c0, uint32_t c1, int num, int den) {
    if (den <= 0) return c0;
    if (num < 0) num = 0;
    if (num > den) num = den;
    int r0 = (int)((c0 >> 16) & 0xFFu), g0 = (int)((c0 >> 8) & 0xFFu), b0 = (int)(c0 & 0xFFu);
    int r1 = (int)((c1 >> 16) & 0xFFu), g1 = (int)((c1 >> 8) & 0xFFu), b1 = (int)(c1 & 0xFFu);
    uint32_t r = (uint32_t)(r0 + ((r1 - r0) * num) / den);
    uint32_t g = (uint32_t)(g0 + ((g1 - g0) * num) / den);
    uint32_t b = (uint32_t)(b0 + ((b1 - b0) * num) / den);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static void render_simulated_liveview(const hui_state_t *st, uint32_t *fb) {
    hui_surface_t s;
    hui_surface_init(&s, fb, HUI_WIDTH, HUI_HEIGHT);

    int horizon = 300;
    for (int y = 0; y < HUI_HEIGHT; ++y) {
        uint32_t row_col;
        if (y < 165) {
            row_col = lerp_rgb(0xFF0E1826u, 0xFF1F3147u, y, 165);
        } else if (y < horizon) {
            row_col = lerp_rgb(0xFF1F3147u, 0xFF6B4E44u, y - 165, horizon - 165);
        } else {
            row_col = lerp_rgb(0xFF171D26u, 0xFF0A0D12u, y - horizon, HUI_HEIGHT - horizon);
        }
        uint32_t *row = &fb[y * HUI_WIDTH];
        for (int x = 0; x < HUI_WIDTH; ++x) {
            row[x] = row_col;
        }
    }

    hui_rect_t sky_clip = {0, 0, HUI_WIDTH, horizon};
    hui_set_clip(&s, sky_clip);
    hui_fill_circle(&s, 430.0f, 294.0f, 180.0f, 0x0EF28A3Eu);
    hui_fill_circle(&s, 430.0f, 294.0f, 130.0f, 0x14F28A3Eu);
    hui_fill_circle(&s, 430.0f, 294.0f, 84.0f,  0x1CF5A558u);
    hui_fill_circle(&s, 430.0f, 294.0f, 48.0f,  0x28F7C47Cu);
    hui_reset_clip(&s);

    for (int x = 0; x < HUI_WIDTH; ++x) {
        int dx1 = x - 180;
        int ridge1 = 282 - (int)(32.0f * (1.0f - ((float)(dx1 * dx1) / 70000.0f)));
        if (ridge1 > 298) ridge1 = 298;
        int dx2 = x - 480;
        int ridge2 = 272 - (int)(42.0f * (1.0f - ((float)(dx2 * dx2) / 85000.0f)));
        if (ridge2 > 298) ridge2 = 298;
        int top = ridge1 < ridge2 ? ridge1 : ridge2;
        if (top < 220) top = 220;
        for (int y = top; y < horizon; ++y) {
            fb[y * HUI_WIDTH + x] = 0xFF151C26u;
        }
        int dx3 = x - 100;
        int fg = 312 - (int)(18.0f * (1.0f - ((float)(dx3 * dx3) / 40000.0f)));
        if (fg < 306) {
            for (int y = fg; y < 322; ++y) {
                fb[y * HUI_WIDTH + x] = 0xFF0D1117u;
            }
        }
    }

    for (int i = 0; i < 12; ++i) {
        int ry = 310 + i * 9;
        int rw = 96 - i * 5;
        if (rw < 16) rw = 16;
        hui_rect_t ref = {430 - rw / 2 + ((i % 3) - 1) * 10, ry, rw, 2};
        hui_fill_rect(&s, ref, 0x28F2A666u);
    }

    hui_fill_circle(&s, 140.0f, 155.0f, 18.0f, 0x10FFFFFFu);
    hui_fill_circle(&s, 520.0f, 128.0f, 24.0f, 0x0EFFFFFFu);

    if (st->l0_mode != HUI_L0_CLEAN) {
        int g_top = (st->l0_mode == HUI_L0_FULL) ? HUI_TOPBAR_H : 0;
        int g_bot = (st->l0_mode == HUI_L0_FULL) ? (HUI_HEIGHT - 64) : (HUI_HEIGHT - 54);
        if (st->cam.grid_lines_idx == 1 || st->cam.grid_lines_idx == 3) {
            hui_vline(&s, HUI_WIDTH / 3, g_top, g_bot - g_top, 0x24FFFFFFu);
            hui_vline(&s, (HUI_WIDTH * 2) / 3, g_top, g_bot - g_top, 0x24FFFFFFu);
            hui_hline(&s, 0, HUI_HEIGHT / 3, HUI_WIDTH, 0x24FFFFFFu);
            hui_hline(&s, 0, (HUI_HEIGHT * 2) / 3, HUI_WIDTH, 0x24FFFFFFu);
        } else if (st->cam.grid_lines_idx == 2) {
            for (int i = 1; i < 6; ++i) hui_vline(&s, (HUI_WIDTH * i) / 6, g_top, g_bot - g_top, 0x1EFFFFFFu);
            for (int j = 1; j < 4; ++j) hui_hline(&s, 0, (HUI_HEIGHT * j) / 4, HUI_WIDTH, 0x1EFFFFFFu);
        }

        if (st->cam.level_on && st->l0_mode == HUI_L0_FULL) {
            hui_hline(&s, HUI_WIDTH / 2 - 36, HUI_HEIGHT / 2, 24, 0x7755DDAAu);
            hui_hline(&s, HUI_WIDTH / 2 + 12, HUI_HEIGHT / 2, 24, 0x7755DDAAu);
        }

        hui_rect_t af_box = {398, 248, 64, 64};
        hui_stroke_round_rect(&s, af_box, 2, 1.4f, 0xCC55DDAAu);
    }

    hui_render_l0_hud(st, fb);
}

static void convert_argb_to_rgba(const uint32_t *src, uint8_t *dst, bool quant_4444) {
    const int n = HUI_WIDTH * HUI_HEIGHT;
    if (!quant_4444) {
        for (int i = 0; i < n; ++i) {
            uint32_t p = src[i];
            dst[i * 4 + 0] = (uint8_t)((p >> 16) & 0xFFu);
            dst[i * 4 + 1] = (uint8_t)((p >>  8) & 0xFFu);
            dst[i * 4 + 2] = (uint8_t)( p        & 0xFFu);
            dst[i * 4 + 3] = 0xFFu;
        }
    } else {
        for (int i = 0; i < n; ++i) {
            uint32_t p = src[i];
            uint8_t r = (uint8_t)((p >> 16) & 0xF0u);
            uint8_t g = (uint8_t)((p >>  8) & 0xF0u);
            uint8_t b = (uint8_t)( p        & 0xF0u);
            dst[i * 4 + 0] = (uint8_t)(r | (r >> 4));
            dst[i * 4 + 1] = (uint8_t)(g | (g >> 4));
            dst[i * 4 + 2] = (uint8_t)(b | (b >> 4));
            dst[i * 4 + 3] = 0xFFu;
        }
    }
}

/* ---- Exported WASM API ---- */

WASM_EXPORT void hui_web_init(void) {
    g_backend.ctx = NULL;
    g_backend.sync_from_camera = NULL;
    g_backend.apply_setting = web_apply_setting;
    g_backend.on_overlay_toggle = web_overlay_toggle;
    g_backend.on_exit_to_stock = web_exit_to_stock;
    g_tick = 0;
    g_rgba4444_preview = false;
    g_last_log[0] = '\0';
    g_log_seq = 0;
    hui_state_init(&g_st, &g_backend);
}

WASM_EXPORT int hui_web_width(void)  { return HUI_WIDTH; }
WASM_EXPORT int hui_web_height(void) { return HUI_HEIGHT; }
WASM_EXPORT uint8_t *hui_web_fb_ptr(void) { return g_fb_rgba; }
WASM_EXPORT const char *hui_web_last_log_ptr(void) { return g_last_log; }
WASM_EXPORT uint32_t hui_web_log_seq(void) { return g_log_seq; }
WASM_EXPORT int hui_web_is_open(void) { return g_st.overlay_open ? 1 : 0; }

WASM_EXPORT void hui_web_set_rgba4444_preview(int enabled) {
    bool v = (enabled != 0);
    if (g_rgba4444_preview != v) {
        g_rgba4444_preview = v;
        g_st.dirty = true;
    }
}

WASM_EXPORT int hui_web_render(void) {
    if (!g_st.dirty) return 0;
    if (!g_st.overlay_open) {
        render_simulated_liveview(&g_st, g_fb_argb);
    } else {
        hui_render(&g_st, g_fb_argb);
    }
    convert_argb_to_rgba(g_fb_argb, g_fb_rgba, g_rgba4444_preview);
    g_st.dirty = false;
    return 1;
}

WASM_EXPORT int hui_web_tick(void) {
    hui_tick_timers(&g_st);
    g_tick++;
    if ((g_tick % 10u) == 0u && g_st.cam.shoot_mode == HUI_MODE_MOVIE) {
        g_st.cam.audio_level_l = 52 + (int)((g_tick / 10u * 7u) % 28u);
        g_st.cam.audio_level_r = 46 + (int)((g_tick / 10u * 11u) % 26u);
        g_st.dirty = true;
    }
    return g_st.dirty ? 1 : 0;
}

WASM_EXPORT void hui_web_touch(int kind, int x, int y) {
    hui_event_t ev;
    ev.x = x;
    ev.y = y;
    if (kind == 0)      ev.type = HUI_EVT_TOUCH_DOWN;
    else if (kind == 1) ev.type = HUI_EVT_TOUCH_MOVE;
    else                ev.type = HUI_EVT_TOUCH_UP;
    hui_handle_event(&g_st, ev);
}

WASM_EXPORT void hui_web_event(int evt_type) {
    if (evt_type <= HUI_EVT_NONE || evt_type > HUI_EVT_SPEED_WB) return;
    hui_event_t ev;
    ev.type = (hui_event_type_t)evt_type;
    ev.x = 0;
    ev.y = 0;
    hui_handle_event(&g_st, ev);
}

WASM_EXPORT void hui_web_jump_tab(int tab) {
    if (tab < 0 || tab >= HUI_TAB_COUNT) return;
    hui_state_set_overlay(&g_st, true);
    hui_switch_tab(&g_st, (hui_tab_t)tab);
}

WASM_EXPORT void hui_web_open_find(void) {
    hui_state_set_overlay(&g_st, true);
    hui_open_find(&g_st, g_st.find_cat);
}

WASM_EXPORT void hui_web_open_profiles(void) {
    hui_state_set_overlay(&g_st, true);
    hui_open_profiles(&g_st);
}

WASM_EXPORT void hui_web_open_hub(void) {
    hui_state_set_overlay(&g_st, true);
    hui_open_hub(&g_st);
}

WASM_EXPORT void hui_web_cycle_theme(void) {
    hui_setting_cycle(&g_st, HUI_SET_THEME);
    char ts[24], msg[48];
    hui_setting_format_index(HUI_SET_THEME, g_st.cam.theme_idx, ts, (int)sizeof(ts));
    hui_str_copy(msg, (int)sizeof(msg), "THEME: ");
    hui_str_cat(msg, (int)sizeof(msg), ts);
    hui_show_toast(&g_st, msg);
}
