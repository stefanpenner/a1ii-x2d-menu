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

    /* Nordic twilight architectural/fjord sky gradient (native 640x480) */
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

    /* Soft layered golden-hour atmospheric glow clipped cleanly above horizon */
    hui_rect_t sky_clip = {0, 0, HUI_WIDTH, horizon};
    hui_set_clip(&s, sky_clip);
    hui_fill_circle(&s, 430.0f, 294.0f, 180.0f, 0x0EF28A3Eu);
    hui_fill_circle(&s, 430.0f, 294.0f, 130.0f, 0x14F28A3Eu);
    hui_fill_circle(&s, 430.0f, 294.0f, 84.0f,  0x1CF5A558u);
    hui_fill_circle(&s, 430.0f, 294.0f, 48.0f,  0x28F7C47Cu);
    hui_reset_clip(&s);

    /* Distant mountain ridge silhouettes */
    for (int x = 0; x < HUI_WIDTH; ++x) {
        int ridge1 = 282 - (int)(32.0f * (1.0f - ((float)((x - 180) * (x - 180)) / 70000.0f)));
        if (ridge1 > 298) ridge1 = 298;
        int ridge2 = 272 - (int)(42.0f * (1.0f - ((float)((x - 480) * (x - 480)) / 85000.0f)));
        if (ridge2 > 298) ridge2 = 298;
        int top = ridge1 < ridge2 ? ridge1 : ridge2;
        if (top < 220) top = 220;
        for (int y = top; y < horizon; ++y) {
            fb[y * HUI_WIDTH + x] = 0xFF151C26u;
        }
        int fg = 312 - (int)(18.0f * (1.0f - ((float)((x - 100) * (x - 100)) / 40000.0f)));
        if (fg < 306) {
            for (int y = fg; y < 322; ++y) {
                fb[y * HUI_WIDTH + x] = 0xFF0D1117u;
            }
        }
    }

    /* Subtle water reflection shimmer */
    for (int i = 0; i < 12; ++i) {
        int ry = 310 + i * 9;
        int rw = 96 - i * 5;
        if (rw < 16) rw = 16;
        hui_rect_t ref = {430 - rw / 2 + ((i % 3) - 1) * 10, ry, rw, 2};
        hui_fill_rect(&s, ref, 0x28F2A666u);
    }

    /* Soft photographic bokeh circles */
    hui_fill_circle(&s, 140.0f, 155.0f, 18.0f, 0x10FFFFFFu);
    hui_fill_circle(&s, 520.0f, 128.0f, 24.0f, 0x0EFFFFFFu);

    /* Respect L0 mode: in CLEAN mode keep 100% unobstructed viewfinder */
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

        /* Crisp 2px Real-time Recognition AF+ tracking reticle */
        hui_rect_t af_box = {398, 248, 64, 64};
        hui_stroke_round_rect(&s, af_box, 2, 1.4f, 0xCC55DDAAu);
    }

    /* Composite L0 Interactive HUD + Speed-Edit Plate directly on top of live view */
    hui_render_l0_hud(st, fb);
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
        printf("[HUI] Overlay %s\n", open ? "OPEN" : "L0 LIVE VIEW");
    }
}

static void sim_exit_to_stock(void *ctx) {
    sim_backend_ctx_t *b = (sim_backend_ctx_t *)ctx;
    if (b && b->verbose) {
        printf("[HUI] Returned to Stock Sony UI\n");
    }
}

/* ---- Headless --dump-all-screens Mode (All 15 Optical Monolith Screens) ---- */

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

    /* 01: L0 Full HUD with flush 42px top bar, semantic dots, live histogram, spectral seam & ribbon */
    hui_state_set_overlay(&st, false);
    st.l0_mode = HUI_L0_FULL;
    err |= dump_one(&st, out_dir, "01_l0_full_hud_hist.png");

    /* 02: L0 Minimal HUD + Zero-Chrome Speed-Edit Plate adjusting EV Comp with vernier needle */
    st.l0_mode = HUI_L0_MINIMAL;
    hui_setting_set(&st, HUI_SET_EV_COMP, 17); /* +0.7 EV */
    hui_trigger_speed_edit(&st, HUI_SET_EV_COMP);
    err |= dump_one(&st, out_dir, "02_l0_minimal_speed_edit.png");

    /* Reset defaults for L1-L3 screenshots */
    hui_state_init(&st, &backend);

    /* 03: L1 Control Still flush hairline matrix, 2px orange top-filament focus, vernier EV bar */
    hui_state_set_overlay(&st, true);
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    st.focused_tile = 0;
    err |= dump_one(&st, out_dir, "03_l1_control_still.png");

    /* 04: L1 Control Movie adaptive layout with 180° shutter, Base ISO, hairline Audio L/R VU */
    hui_apply_profile(&st, 2); /* MR3 Open Gate 24p */
    st.toast_ticks = 0; st.toast_text[0] = '\0';
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    st.focused_tile = 3;
    err |= dump_one(&st, out_dir, "04_l1_control_movie.png");

    /* 05: L2 Exposure Comp with Live Luminance Histogram Curve + clip indicators + vernier scale */
    hui_state_init(&st, &backend);
    hui_setting_set(&st, HUI_SET_EV_COMP, 21); /* +2.0 EV (shows right-shifted curve & highlight clip dot!) */
    hui_open_setting_modal(&st, HUI_SET_EV_COMP);
    err |= dump_one(&st, out_dir, "05_l2_ev_histogram.png");

    /* 06: L2 Subject Rec with Auto first + Eye Priority + 2px architectural grid */
    hui_state_init(&st, &backend);
    hui_switch_tab(&st, HUI_TAB_FOCUS);
    hui_open_setting_modal(&st, HUI_SET_SUBJECT_REC);
    err |= dump_one(&st, out_dir, "06_l2_subject_auto.png");

    /* 07: L2 ISO with S-Log3 Base markers + inline ISO Min / Max / Auto Min SS */
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    hui_setting_set(&st, HUI_SET_ISO, 0); /* AUTO */
    hui_open_setting_modal(&st, HUI_SET_ISO);
    err |= dump_one(&st, out_dir, "07_l2_iso_automin.png");

    /* 08: L2 Drive & Speed with Pre-Capture + Buffer + C5 Speed Boost */
    hui_switch_tab(&st, HUI_TAB_CAPTURE);
    hui_open_setting_modal(&st, HUI_SET_DRIVE_MODE);
    err |= dump_one(&st, out_dir, "08_l2_drive_precapture.png");

    /* 09: L2 WB Kelvin Temp view (56px Kelvin + 616x138 prismatic vernier + 4 giant presets) */
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    hui_set_wb_shift(&st, 3, 1); /* A1.5 G0.5 */
    hui_open_setting_modal(&st, HUI_SET_WHITE_BALANCE);
    st.wb_tint_view = false;
    err |= dump_one(&st, out_dir, "09_l2_wb_temp.png");

    /* 09b: L2 WB Giant 2D Tint Pad view (384x384 pad + giant Reset / AWB Priority / Back) */
    st.wb_tint_view = true;
    err |= dump_one(&st, out_dir, "09b_l2_wb_tintpad.png");
    st.wb_tint_view = false;

    /* 10: L3 Pro Drill-In Sheet as 3-Column Swiss Typographic Table (Log, Anamorphic & Optics) */
    hui_switch_tab(&st, HUI_TAB_VIDEO);
    hui_setting_set(&st, HUI_SET_DESQUEEZE, 2); /* 1.5x so vernier fader span shines! */
    hui_open_setting_modal(&st, HUI_SET_PICTURE_PROFILE);
    hui_open_l3_sheet(&st, HUI_L3_VIDEO_LOG_OPTICS, true);
    st.l3_focus = 2; /* Anamorphic De-Squeeze vernier fader focused! */
    err |= dump_one(&st, out_dir, "10_l3_swiss_table.png");

    /* 11: FIND Plain-English Quick-Jump Index in 2px Optical Monolith style */
    hui_open_find(&st, HUI_FIND_ACTION);
    err |= dump_one(&st, out_dir, "11_find_index.png");

    /* 12: MR1-MR4 Quick Profiles Drawer + razor-clean 2px toast */
    hui_open_profiles(&st);
    hui_apply_profile(&st, 0); /* MR1 Birds 30fps */
    err |= dump_one(&st, out_dir, "12_profiles_mr.png");

    /* 13: Video Frame Rate showing calm 2px conflict dimming + warm semantic dot */
    hui_state_init(&st, &backend);
    hui_switch_tab(&st, HUI_TAB_VIDEO);
    hui_open_setting_modal(&st, HUI_SET_VIDEO_FPS);
    err |= dump_one(&st, out_dir, "13_video_conflicts.png");

    /* 14: Sunlight Boost high-contrast theme */
    hui_state_init(&st, &backend);
    hui_setting_set(&st, HUI_SET_THEME, HUI_THEME_SUNLIGHT);
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    st.focused_tile = 0;
    err |= dump_one(&st, out_dir, "14_theme_sunlight.png");

    /* 15: Night Red dark-adapted theme */
    hui_setting_set(&st, HUI_SET_THEME, HUI_THEME_NIGHT_RED);
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    st.focused_tile = 0;
    err |= dump_one(&st, out_dir, "15_theme_night_red.png");

    /* 16: Hasselblad X2D II 2x2 Category Hub (CAPTURE / FOCUS / VIDEO / SYSTEM) */
    hui_state_init(&st, &backend);
    hui_open_hub(&st);
    err |= dump_one(&st, out_dir, "16_hub_sections.png");

    /* 17: Storage Read-Only Telemetry Modal */
    hui_switch_tab(&st, HUI_TAB_SYSTEM);
    hui_open_setting_modal(&st, HUI_SET_STORAGE_INFO);
    err |= dump_one(&st, out_dir, "17_l2_storage_ro.png");

    return err;
}

/* ---- Deterministic Scripted Demo Walkthrough (--record-demo <dir>) ---- */

typedef struct {
    const char *dir;
    int         frame_idx;
} demo_rec_t;

static int demo_emit(demo_rec_t *rec, hui_state_t *st, int repeat_frames) {
    char path[512];
    for (int i = 0; i < repeat_frames; ++i) {
        st->cam.audio_level_l = 52 + ((rec->frame_idx * 7) % 28);
        st->cam.audio_level_r = 48 + ((rec->frame_idx * 11) % 26);

        composite_frame(st, g_fb_comp);
        snprintf(path, sizeof(path), "%s/frame_%04d.png", rec->dir, rec->frame_idx);
        if (!hui_write_png_argb8888(path, g_fb_comp, HUI_WIDTH, HUI_HEIGHT)) {
            fprintf(stderr, "ERROR: Failed writing %s\n", path);
            return 1;
        }
        rec->frame_idx++;
        hui_tick_timers(st);
    }
    return 0;
}

static int run_record_demo(const char *out_dir) {
    mkdir(out_dir, 0755);

    sim_backend_ctx_t bctx = {false, 0};
    hui_camera_backend_t backend = {
        &bctx, NULL, sim_apply_setting, sim_overlay_toggle, sim_exit_to_stock
    };
    hui_state_t st;
    hui_state_init(&st, &backend);

    demo_rec_t rec = {out_dir, 0};
    int err = 0;

    /* Beat 1: L0 Full HUD w/ Live Histogram -> Minimal Mode -> Zero-Chrome Speed-Edit EV scrub */
    hui_state_set_overlay(&st, false);
    st.l0_mode = HUI_L0_FULL;
    err |= demo_emit(&rec, &st, 10);

    hui_event_t disp = {HUI_EVT_BTN_DISP, 0, 0};
    hui_handle_event(&st, disp); /* Minimal */
    err |= demo_emit(&rec, &st, 6);

    hui_event_t sp_ev = {HUI_EVT_SPEED_EV, 0, 0};
    hui_handle_event(&st, sp_ev);
    for (int k = 0; k < 6; ++k) {
        hui_event_t cw = {HUI_EVT_DIAL_FRONT_CW, 0, 0};
        hui_handle_event(&st, cw);
        err |= demo_emit(&rec, &st, 2);
    }
    hui_event_t esc = {HUI_EVT_BTN_TRASH, 0, 0};
    hui_handle_event(&st, esc); /* Dismiss Speed-Edit Plate */
    st.l0_mode = HUI_L0_FULL;
    err |= demo_emit(&rec, &st, 4);

    /* Beat 2: L1 Control Still -> L2 EV Live Histogram Scrub -> Hasselblad 2x2 Hub -> Subject Rec -> L3 Paginated Table */
    hui_state_set_overlay(&st, true);
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    st.focused_tile = 3; /* EV Comp */
    err |= demo_emit(&rec, &st, 6);

    hui_open_setting_modal(&st, HUI_SET_EV_COMP);
    for (int k = 0; k < 6; ++k) {
        hui_event_t ccw = {HUI_EVT_DIAL_FRONT_CCW, 0, 0};
        hui_handle_event(&st, ccw);
        err |= demo_emit(&rec, &st, 2);
    }

    hui_open_hub(&st);
    st.hub_focus = 1; /* FOCUS card highlighted */
    err |= demo_emit(&rec, &st, 8);

    hui_switch_tab(&st, HUI_TAB_FOCUS);
    hui_open_setting_modal(&st, HUI_SET_SUBJECT_REC);
    err |= demo_emit(&rec, &st, 6);

    hui_open_l3_sheet(&st, HUI_L3_AUTO_SUBJECT_POOL, true);
    err |= demo_emit(&rec, &st, 6);
    hui_toggle_auto_pool_bit(&st, 0);
    err |= demo_emit(&rec, &st, 5);
    hui_toggle_auto_pool_bit(&st, 0);

    /* Beat 3: Quick Profiles -> MR3 Open Gate 24p -> Adaptive Movie Control + L3 Log/Optics Swiss Table */
    hui_open_profiles(&st);
    err |= demo_emit(&rec, &st, 6);
    hui_apply_profile(&st, 2);
    err |= demo_emit(&rec, &st, 6);
    hui_switch_tab(&st, HUI_TAB_CONTROL);
    st.focused_tile = 3;
    err |= demo_emit(&rec, &st, 8);

    hui_open_l3_sheet(&st, HUI_L3_VIDEO_LOG_OPTICS, true);
    st.l3_focus = 2;
    err |= demo_emit(&rec, &st, 8);

    /* Beat 4: WB Picker w/ Spectral Filament -> 2D Tint Pad View + Drag */
    hui_state_init(&st, &backend);
    hui_open_setting_modal(&st, HUI_SET_WHITE_BALANCE);
    err |= demo_emit(&rec, &st, 4);
    st.wb_tint_view = true;
    err |= demo_emit(&rec, &st, 3);
    hui_rect_t pad = hui_layout_wb_tint_pad();
    int pcx = pad.x + pad.w / 2;
    int pcy = pad.y + pad.h / 2;
    hui_event_t p_dn = {HUI_EVT_TOUCH_DOWN, pcx, pcy};
    hui_handle_event(&st, p_dn);
    for (int k = 1; k <= 8; ++k) {
        hui_event_t p_mv = {HUI_EVT_TOUCH_MOVE, pcx + k * 7, pcy - k * 4};
        hui_handle_event(&st, p_mv);
        err |= demo_emit(&rec, &st, 1);
    }
    hui_event_t p_up = {HUI_EVT_TOUCH_UP, pcx + 56, pcy - 32};
    hui_handle_event(&st, p_up);
    err |= demo_emit(&rec, &st, 4);

    /* Beat 5: FIND Index -> Themes (Sunlight -> Night Red -> Obsidian) */
    hui_open_find(&st, HUI_FIND_ACTION);
    err |= demo_emit(&rec, &st, 6);
    st.find_cat = HUI_FIND_VIDEO;
    err |= demo_emit(&rec, &st, 6);

    hui_switch_tab(&st, HUI_TAB_CONTROL);
    st.focused_tile = 0;
    hui_setting_set(&st, HUI_SET_THEME, HUI_THEME_SUNLIGHT);
    hui_show_toast(&st, "THEME: SUNLIGHT BOOST");
    err |= demo_emit(&rec, &st, 8);

    hui_setting_set(&st, HUI_SET_THEME, HUI_THEME_NIGHT_RED);
    hui_show_toast(&st, "THEME: NIGHT RED");
    err |= demo_emit(&rec, &st, 8);

    hui_setting_set(&st, HUI_SET_THEME, HUI_THEME_OBSIDIAN);
    hui_show_toast(&st, "THEME: OBSIDIAN MONOLITH");
    err |= demo_emit(&rec, &st, 8);

    printf("Recorded %d demo frames to %s\n", rec.frame_idx, out_dir);
    return err;
}

/* ---- Interactive macOS SDL2 Simulator ---- */

int main(int argc, char **argv) {
    if (argc >= 3 && strcmp(argv[1], "--dump-all-screens") == 0) {
        return run_dump_all_screens(argv[2]);
    }
    if (argc >= 3 && strcmp(argv[1], "--record-demo") == 0) {
        return run_record_demo(argv[2]);
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow(
        "Sony α1 II — Optical Monolith × Hasselblad HUI Simulator (1024×682)",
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

    printf("Optical Monolith x Hasselblad HUI Simulator Ready (1024x682)\n");
    printf("  M: Toggle L1/L0 | Esc/Backspace: Deterministic Unwind | I: L0 Full/Minimal/Clean\n");
    printf("  In L0: S/A/E/W = Speed-Edit Shutter/Aperture/EV/WB | [/]: Front Dial | -/=: Rear Dial\n");
    printf("  1-5: Tabs | G: FIND | R: Profiles | T: Theme | P: Save PNG\n");

    bool running = true;
    bool mouse_down = false;
    uint32_t tick = 0;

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
                case SDLK_m:            hev.type = HUI_EVT_BTN_MENU; break;
                case SDLK_ESCAPE:
                case SDLK_BACKSPACE:    hev.type = HUI_EVT_BTN_TRASH; break; /* Deterministic unwind */
                case SDLK_i:            hev.type = HUI_EVT_BTN_DISP; break;  /* L0 Full/Minimal/Clean */
                case SDLK_s:            if (!st.overlay_open) hev.type = HUI_EVT_SPEED_SHUTTER; break;
                case SDLK_a:            if (!st.overlay_open) hev.type = HUI_EVT_SPEED_APERTURE; break;
                case SDLK_e:            if (!st.overlay_open) hev.type = HUI_EVT_SPEED_EV; break;
                case SDLK_w:            if (!st.overlay_open) hev.type = HUI_EVT_SPEED_WB; break;
                case SDLK_UP:           hev.type = HUI_EVT_BTN_UP; break;
                case SDLK_DOWN:         hev.type = HUI_EVT_BTN_DOWN; break;
                case SDLK_LEFT:         hev.type = HUI_EVT_BTN_LEFT; break;
                case SDLK_RIGHT:        hev.type = HUI_EVT_BTN_RIGHT; break;
                case SDLK_RETURN:
                case SDLK_KP_ENTER:     hev.type = HUI_EVT_BTN_CENTER; break;
                case SDLK_LEFTBRACKET:  hev.type = HUI_EVT_DIAL_FRONT_CCW; break;
                case SDLK_RIGHTBRACKET: hev.type = HUI_EVT_DIAL_FRONT_CW; break;
                case SDLK_MINUS:        hev.type = HUI_EVT_DIAL_REAR_CCW; break;
                case SDLK_EQUALS:       hev.type = HUI_EVT_DIAL_REAR_CW; break;
                case SDLK_1: hui_state_set_overlay(&st, true); hui_switch_tab(&st, HUI_TAB_CONTROL); break;
                case SDLK_2: hui_state_set_overlay(&st, true); hui_switch_tab(&st, HUI_TAB_CAPTURE); break;
                case SDLK_3: hui_state_set_overlay(&st, true); hui_switch_tab(&st, HUI_TAB_FOCUS); break;
                case SDLK_4: hui_state_set_overlay(&st, true); hui_switch_tab(&st, HUI_TAB_VIDEO); break;
                case SDLK_5: hui_state_set_overlay(&st, true); hui_switch_tab(&st, HUI_TAB_SYSTEM); break;
                case SDLK_g: hui_state_set_overlay(&st, true); hui_open_find(&st, st.find_cat); break;
                case SDLK_r: hui_state_set_overlay(&st, true); hui_open_profiles(&st); break;
                case SDLK_t:
                    hui_setting_cycle(&st, HUI_SET_THEME);
                    {
                        char ts[24], msg[48];
                        hui_setting_format_index(HUI_SET_THEME, st.cam.theme_idx, ts, (int)sizeof(ts));
                        hui_str_copy(msg, (int)sizeof(msg), "THEME: ");
                        hui_str_cat(msg, (int)sizeof(msg), ts);
                        hui_show_toast(&st, msg);
                    }
                    break;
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

        hui_tick_timers(&st);
        tick++;
        if ((tick % 10u) == 0u && st.cam.shoot_mode == HUI_MODE_MOVIE) {
            st.cam.audio_level_l = 52 + (int)((tick / 10u * 7u) % 28u);
            st.cam.audio_level_r = 46 + (int)((tick / 10u * 11u) % 26u);
            st.dirty = true;
        }

        if (st.dirty) {
            composite_frame(&st, g_fb_comp);
            SDL_UpdateTexture(tex, NULL, g_fb_comp, HUI_WIDTH * (int)sizeof(uint32_t));
            st.dirty = false;
        }

        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
