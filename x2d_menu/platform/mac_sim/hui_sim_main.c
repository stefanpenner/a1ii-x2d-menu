#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "hui_types.h"
#include "hui_backend.h"
#include "hui_gfx.h"
#include "hui_icons.h"
#include "hui_state.h"
#include "hui_render.h"
#include "hui_input.h"
#include "hui_png.h"

/* Static 1024x682 ARGB8888 framebuffers (zero malloc in render path) */
static uint32_t g_fb_live[HUI_WIDTH * HUI_HEIGHT];
static uint32_t g_fb_hui[HUI_WIDTH * HUI_HEIGHT];
static uint32_t g_fb_comp[HUI_WIDTH * HUI_HEIGHT];

/* ---- Simulated Sony A1 II Live-View Photographic Scene ---- */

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

    /* Nordic twilight architectural/fjord sky gradient */
    int horizon = 420;
    for (int y = 0; y < HUI_HEIGHT; ++y) {
        uint32_t row_col;
        if (y < 230) {
            row_col = lerp_rgb(0xFF0E1826u, 0xFF1F3147u, y, 230);
        } else if (y < horizon) {
            row_col = lerp_rgb(0xFF1F3147u, 0xFF6B4E44u, y - 230, horizon - 230);
        } else {
            row_col = lerp_rgb(0xFF171D26u, 0xFF0A0D12u, y - horizon, HUI_HEIGHT - horizon);
        }
        uint32_t *row = &fb[y * HUI_WIDTH];
        for (int x = 0; x < HUI_WIDTH; ++x) {
            row[x] = row_col;
        }
    }

    /* Soft layered golden-hour atmospheric glow clipped cleanly above horizon */
    hui_rect_t sky_clip = {0, 0, HUI_WIDTH, horizon};
    hui_set_clip(&s, sky_clip);
    hui_fill_circle(&s, 680.0f, 412.0f, 260.0f, 0x0EF28A3Eu);
    hui_fill_circle(&s, 680.0f, 412.0f, 185.0f, 0x14F28A3Eu);
    hui_fill_circle(&s, 680.0f, 412.0f, 120.0f, 0x1CF5A558u);
    hui_fill_circle(&s, 680.0f, 412.0f, 68.0f,  0x28F7C47Cu);
    hui_reset_clip(&s);

    /* Distant mountain ridge silhouettes */
    for (int x = 0; x < HUI_WIDTH; ++x) {
        /* Far ridge */
        int ridge1 = 395 - (int)(45.0f * (1.0f - ((float)((x - 280) * (x - 280)) / 180000.0f)));
        if (ridge1 > 418) ridge1 = 418;
        int ridge2 = 382 - (int)(58.0f * (1.0f - ((float)((x - 760) * (x - 760)) / 210000.0f)));
        if (ridge2 > 418) ridge2 = 418;
        int top = ridge1 < ridge2 ? ridge1 : ridge2;
        if (top < 310) top = 310;
        for (int y = top; y < horizon; ++y) {
            fb[y * HUI_WIDTH + x] = 0xFF151C26u;
        }
        /* Foreground dark coastal ridge */
        int fg = 436 - (int)(26.0f * (1.0f - ((float)((x - 160) * (x - 160)) / 95000.0f)));
        if (fg < 428) {
            for (int y = fg; y < 448; ++y) {
                fb[y * HUI_WIDTH + x] = 0xFF0D1117u;
            }
        }
    }

    /* Subtle water reflection shimmer */
    for (int i = 0; i < 16; ++i) {
        int ry = 432 + i * 11;
        int rw = 140 - i * 6;
        if (rw < 20) rw = 20;
        hui_rect_t ref = {680 - rw / 2 + ((i % 3) - 1) * 14, ry, rw, 2};
        hui_fill_rect(&s, ref, 0x28F2A666u);
    }

    /* Soft photographic bokeh circles */
    hui_fill_circle(&s, 220.0f, 220.0f, 26.0f, 0x10FFFFFFu);
    hui_fill_circle(&s, 840.0f, 180.0f, 34.0f, 0x0EFFFFFFu);

    /* Respect camera Grid Lines setting */
    if (st->cam.grid_lines_idx == 1 || st->cam.grid_lines_idx == 3) {
        /* Rule of thirds */
        hui_vline(&s, HUI_WIDTH / 3, 0, HUI_HEIGHT, 0x30FFFFFFu);
        hui_vline(&s, (HUI_WIDTH * 2) / 3, 0, HUI_HEIGHT, 0x30FFFFFFu);
        hui_hline(&s, 0, HUI_HEIGHT / 3, HUI_WIDTH, 0x30FFFFFFu);
        hui_hline(&s, 0, (HUI_HEIGHT * 2) / 3, HUI_WIDTH, 0x30FFFFFFu);
    } else if (st->cam.grid_lines_idx == 2) {
        for (int i = 1; i < 6; ++i) hui_vline(&s, (HUI_WIDTH * i) / 6, 0, HUI_HEIGHT, 0x24FFFFFFu);
        for (int j = 1; j < 4; ++j) hui_hline(&s, 0, (HUI_HEIGHT * j) / 4, HUI_WIDTH, 0x24FFFFFFu);
    }

    /* Subtle AF tracking reticle over horizon subject */
    hui_rect_t af_box = {638, 368, 84, 84};
    hui_stroke_round_rect(&s, af_box, 4, 1.5f, 0xCC38C172u);

    /* Minimal Sony Live View Top Strip */
    hui_rect_t top_pill = {24, 18, 90, 28};
    hui_draw_panel(&s, top_pill, 6, 0xAA0B0C0Eu, 0x55FFFFFFu, 1.0f);
    hui_draw_text_aligned(&s, HUI_FONT_LABEL, top_pill, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, "α1 II LIVE", 1);

    /* Hint pill to open Hasselblad HUI overlay */
    hui_rect_t hint = {(HUI_WIDTH - 460) / 2, 18, 460, 32};
    hui_draw_panel(&s, hint, 16, 0xCC0E0F11u, HUI_COL_ACCENT, 1.2f);
    hui_draw_text_aligned(&s, HUI_FONT_LABEL, hint, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, "PRESS  M  OR  MENU  TO OPEN HASSELBLAD HUI OVERLAY", 1);

    /* Battery on top-right */
    hui_draw_battery_icon(&s, 922, 24, st->cam.battery_pct);
    char b_s[12];
    hui_int_to_str(st->cam.battery_pct, b_s, (int)sizeof(b_s));
    hui_str_cat(b_s, (int)sizeof(b_s), "%");
    hui_rect_t br = {962, 18, 44, 28};
    hui_draw_text_aligned(&s, HUI_FONT_LABEL, br, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, b_s, 0);

    /* Minimal Live View Bottom Exposure HUD Strip */
    hui_rect_t hud = {0, HUI_HEIGHT - 54, HUI_WIDTH, 54};
    hui_fill_rect(&s, hud, 0xCC0A0B0Du);
    hui_hline(&s, 0, HUI_HEIGHT - 54, HUI_WIDTH, 0x33FFFFFFu);

    char sh_s[20], ap_s[20], ev_s[20], iso_s[20], wb_s[20];
    hui_setting_format_value(st, HUI_SET_SHUTTER, sh_s, (int)sizeof(sh_s));
    hui_setting_format_value(st, HUI_SET_APERTURE, ap_s, (int)sizeof(ap_s));
    hui_setting_format_value(st, HUI_SET_EV_COMP, ev_s, (int)sizeof(ev_s));
    hui_setting_format_value(st, HUI_SET_ISO, iso_s, (int)sizeof(iso_s));
    hui_setting_format_value(st, HUI_SET_WHITE_BALANCE, wb_s, (int)sizeof(wb_s));

    hui_rect_t r_mode = {28,  HUI_HEIGHT - 44, 52,  34};
    hui_rect_t r_sh   = {110, HUI_HEIGHT - 44, 140, 34};
    hui_rect_t r_ap   = {270, HUI_HEIGHT - 44, 120, 34};
    hui_rect_t r_ev   = {420, HUI_HEIGHT - 44, 140, 34};
    hui_rect_t r_iso  = {590, HUI_HEIGHT - 44, 160, 34};
    hui_rect_t r_wb   = {790, HUI_HEIGHT - 44, 180, 34};

    hui_draw_panel(&s, r_mode, 6, HUI_COL_SURFACE_PRESS, HUI_COL_BORDER_BRIGHT, 1.0f);
    hui_draw_text_aligned(&s, HUI_FONT_BODY, r_mode, HUI_ALIGN_CENTER, HUI_VALIGN_MIDDLE,
                          HUI_COL_TEXT_PRIMARY, hui_shoot_mode_str(st->cam.shoot_mode), 0);
    hui_draw_text_aligned(&s, HUI_FONT_BODY, r_sh,  HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE, HUI_COL_TEXT_PRIMARY, sh_s, 0);
    hui_draw_text_aligned(&s, HUI_FONT_BODY, r_ap,  HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE, HUI_COL_TEXT_PRIMARY, ap_s, 0);
    hui_draw_text_aligned(&s, HUI_FONT_BODY, r_ev,  HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE, HUI_COL_ACCENT,       ev_s, 0);

    char iso_full[32];
    hui_str_copy(iso_full, (int)sizeof(iso_full), "ISO ");
    hui_str_cat(iso_full, (int)sizeof(iso_full), iso_s);
    hui_draw_text_aligned(&s, HUI_FONT_BODY, r_iso, HUI_ALIGN_LEFT, HUI_VALIGN_MIDDLE, HUI_COL_TEXT_PRIMARY, iso_full, 0);
    hui_draw_text_aligned(&s, HUI_FONT_BODY, r_wb,  HUI_ALIGN_RIGHT, HUI_VALIGN_MIDDLE, HUI_COL_TEXT_SECOND, wb_s, 0);
}

static void composite_frame(const hui_state_t *st, uint32_t *out_fb) {
    if (!st->overlay_open) {
        render_simulated_liveview(st, out_fb);
        return;
    }
    hui_render(st, g_fb_hui);
    memcpy(out_fb, g_fb_hui, sizeof(g_fb_hui));
}

/* ---- Mock Camera Backend Callbacks ---- */

typedef struct {
    bool verbose;
    int  apply_count;
} sim_backend_ctx_t;

static bool sim_apply_setting(void *ctx, hui_setting_id_t id, int value) {
    sim_backend_ctx_t *b = (sim_backend_ctx_t *)ctx;
    if (b) {
        b->apply_count++;
        if (b->verbose) {
            char val_s[32];
            hui_setting_format_index(id, value, val_s, (int)sizeof(val_s));
            printf("[HUI->CAM] %s = %s (idx=%d)\n", hui_setting_title(id), val_s, value);
        }
    }
    return true;
}

static void sim_overlay_toggle(void *ctx, bool open) {
    sim_backend_ctx_t *b = (sim_backend_ctx_t *)ctx;
    if (b && b->verbose) {
        printf("[HUI] Overlay %s\n", open ? "OPEN" : "CLOSED (Live View)");
    }
}

static void sim_exit_to_stock(void *ctx) {
    sim_backend_ctx_t *b = (sim_backend_ctx_t *)ctx;
    if (b && b->verbose) {
        printf("[HUI] Returned to Stock Sony UI\n");
    }
}

/* ---- Headless --dump-all-screens Mode ---- */

static int dump_one(const hui_state_t *st, const char *dir, const char *name) {
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    composite_frame(st, g_fb_comp);
    if (!hui_write_png_argb8888(path, g_fb_comp, HUI_WIDTH, HUI_HEIGHT)) {
        fprintf(stderr, "ERROR: Failed writing %s\n", path);
        return 1;
    }
    printf("Saved %s\n", path);
    return 0;
}

static int run_dump_all_screens(const char *out_dir) {
    mkdir(out_dir, 0755);

    sim_backend_ctx_t bctx = {false, 0};
    hui_camera_backend_t backend = {
        &bctx, NULL, sim_apply_setting, sim_overlay_toggle, sim_exit_to_stock
    };
    hui_state_t st;
    hui_state_init(&st, &backend);

    int err = 0;

    /* 01: Live View (overlay closed) */
    hui_state_set_overlay(&st, false);
    err |= dump_one(&st, out_dir, "01_liveview_closed.png");

    /* 02: CONTROL home dashboard */
    hui_state_set_overlay(&st, true);
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    st.focused_tile = 0;
    err |= dump_one(&st, out_dir, "02_control.png");

    /* 03: Precision Scale Picker — SHUTTER */
    hui_open_setting_modal(&st, HUI_SET_SHUTTER);
    err |= dump_one(&st, out_dir, "03_picker_shutter.png");

    /* 04: Precision Scale Picker — ISO */
    hui_open_setting_modal(&st, HUI_SET_ISO);
    err |= dump_one(&st, out_dir, "04_picker_iso.png");

    /* 05: CAPTURE screen */
    hui_switch_tab(&st, HUI_TAB_CAPTURE);
    st.focused_tile = 2;
    err |= dump_one(&st, out_dir, "05_capture.png");

    /* 06: FOCUS screen */
    hui_switch_tab(&st, HUI_TAB_FOCUS);
    st.focused_tile = 1;
    err |= dump_one(&st, out_dir, "06_focus.png");

    /* 07: VIDEO screen */
    hui_switch_tab(&st, HUI_TAB_VIDEO);
    st.focused_tile = 0;
    err |= dump_one(&st, out_dir, "07_video.png");

    /* 08: SYSTEM screen */
    hui_switch_tab(&st, HUI_TAB_SYSTEM);
    st.focused_tile = 0;
    err |= dump_one(&st, out_dir, "08_system.png");

    /* 09: Read-Only Storage Media modal */
    hui_open_setting_modal(&st, HUI_SET_STORAGE_INFO);
    err |= dump_one(&st, out_dir, "09_storage_readonly.png");

    /* 10: Discrete Option Card Picker (Subject Recognition — 8 cards) */
    hui_switch_tab(&st, HUI_TAB_FOCUS);
    hui_open_setting_modal(&st, HUI_SET_SUBJECT_REC);
    err |= dump_one(&st, out_dir, "10_picker_options.png");

    /* 11: White Balance unified Kelvin + Mode picker */
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    hui_open_setting_modal(&st, HUI_SET_WHITE_BALANCE);
    err |= dump_one(&st, out_dir, "11_picker_wb.png");

    return err;
}

/* ---- Interactive macOS SDL2 Simulator ---- */

int main(int argc, char **argv) {
    if (argc >= 3 && strcmp(argv[1], "--dump-all-screens") == 0) {
        return run_dump_all_screens(argv[2]);
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow(
        "Sony α1 II — Hasselblad X2D II (HUI) Menu Simulator (1024×682)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        HUI_WIDTH, HUI_HEIGHT,
        SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI
    );
    if (!win) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) {
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }
    SDL_RenderSetLogicalSize(ren, HUI_WIDTH, HUI_HEIGHT);

    SDL_Texture *tex = SDL_CreateTexture(
        ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
        HUI_WIDTH, HUI_HEIGHT
    );

    sim_backend_ctx_t bctx = {true, 0};
    hui_camera_backend_t backend = {
        &bctx, NULL, sim_apply_setting, sim_overlay_toggle, sim_exit_to_stock
    };
    hui_state_t st;
    hui_state_init(&st, &backend);
    (void)g_fb_live;

    printf("Hasselblad X2D II (HUI) Simulator Ready (1024x682)\n");
    printf("  Mouse: Touch & Drag | Arrows/Enter/Backspace: D-pad\n");
    printf("  [/]: Front Dial | -/=: Rear Dial | 1-5: Tabs | M/Esc: Toggle Overlay | P: Save PNG\n");

    bool running = true;
    bool mouse_down = false;

    while (running) {
        SDL_Event sev;
        while (SDL_PollEvent(&sev)) {
            hui_event_t hev = {HUI_EVT_NONE, 0, 0};
            if (sev.type == SDL_QUIT) {
                running = false;
            } else if (sev.type == SDL_MOUSEBUTTONDOWN && sev.button.button == SDL_BUTTON_LEFT) {
                mouse_down = true;
                hev.type = HUI_EVT_TOUCH_DOWN;
                hev.x = sev.button.x;
                hev.y = sev.button.y;
                hui_handle_event(&st, hev);
            } else if (sev.type == SDL_MOUSEMOTION && mouse_down) {
                hev.type = HUI_EVT_TOUCH_MOVE;
                hev.x = sev.motion.x;
                hev.y = sev.motion.y;
                hui_handle_event(&st, hev);
            } else if (sev.type == SDL_MOUSEBUTTONUP && sev.button.button == SDL_BUTTON_LEFT) {
                mouse_down = false;
                hev.type = HUI_EVT_TOUCH_UP;
                hev.x = sev.button.x;
                hev.y = sev.button.y;
                hui_handle_event(&st, hev);
            } else if (sev.type == SDL_KEYDOWN) {
                switch (sev.key.keysym.sym) {
                case SDLK_m:
                case SDLK_ESCAPE:    hev.type = HUI_EVT_BTN_MENU; break;
                case SDLK_UP:        hev.type = HUI_EVT_BTN_UP; break;
                case SDLK_DOWN:      hev.type = HUI_EVT_BTN_DOWN; break;
                case SDLK_LEFT:      hev.type = HUI_EVT_BTN_LEFT; break;
                case SDLK_RIGHT:     hev.type = HUI_EVT_BTN_RIGHT; break;
                case SDLK_RETURN:
                case SDLK_KP_ENTER:  hev.type = HUI_EVT_BTN_CENTER; break;
                case SDLK_BACKSPACE: hev.type = HUI_EVT_BTN_TRASH; break;
                case SDLK_LEFTBRACKET:  hev.type = HUI_EVT_DIAL_FRONT_CCW; break;
                case SDLK_RIGHTBRACKET: hev.type = HUI_EVT_DIAL_FRONT_CW; break;
                case SDLK_MINUS:        hev.type = HUI_EVT_DIAL_REAR_CCW; break;
                case SDLK_EQUALS:       hev.type = HUI_EVT_DIAL_REAR_CW; break;
                case SDLK_1: hui_switch_tab(&st, HUI_TAB_CONTROL); break;
                case SDLK_2: hui_switch_tab(&st, HUI_TAB_CAPTURE); break;
                case SDLK_3: hui_switch_tab(&st, HUI_TAB_FOCUS); break;
                case SDLK_4: hui_switch_tab(&st, HUI_TAB_VIDEO); break;
                case SDLK_5: hui_switch_tab(&st, HUI_TAB_SYSTEM); break;
                case SDLK_f: hev.type = HUI_EVT_BTN_FN; break;
                case SDLK_p:
                    composite_frame(&st, g_fb_comp);
                    if (hui_write_png_argb8888("hui_capture.png", g_fb_comp, HUI_WIDTH, HUI_HEIGHT)) {
                        printf("Saved hui_capture.png\n");
                    }
                    break;
                case SDLK_q:
                    if (sev.key.keysym.mod & (KMOD_GUI | KMOD_CTRL)) running = false;
                    break;
                default: break;
                }
                if (hev.type != HUI_EVT_NONE) {
                    hui_handle_event(&st, hev);
                }
            }
        }

        if (st.dirty) {
            composite_frame(&st, g_fb_comp);
            SDL_UpdateTexture(tex, NULL, g_fb_comp, HUI_WIDTH * (int)sizeof(uint32_t));
            st.dirty = false;
        }

        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        SDL_Delay(8);
    }

    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
