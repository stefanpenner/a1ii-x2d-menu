#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "hui_types.h"
#include "hui_backend.h"
#include "hui_state.h"
#include "hui_render.h"
#include "hui_input.h"

static int g_pass = 0;
static int g_fail = 0;

#define ASSERT_TRUE(cond) do { \
    if (cond) { g_pass++; } \
    else { \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); \
        g_fail++; \
    } \
} while (0)

#define ASSERT_EQ(a, b) do { \
    int _a = (int)(a), _b = (int)(b); \
    if (_a == _b) { g_pass++; } \
    else { \
        fprintf(stderr, "FAIL [%s:%d]: %s (%d) != %s (%d)\n", __FILE__, __LINE__, #a, _a, #b, _b); \
        g_fail++; \
    } \
} while (0)

#define ASSERT_STR_EQ(a, b) do { \
    if (strcmp((a), (b)) == 0) { g_pass++; } \
    else { \
        fprintf(stderr, "FAIL [%s:%d]: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); \
        g_fail++; \
    } \
} while (0)

typedef struct {
    int  sync_calls;
    int  apply_calls;
    hui_setting_id_t last_setting;
    int  last_value;
    int  toggle_calls;
    bool last_open;
    int  exit_stock_calls;
} mock_ctx_t;

static void mock_sync(void *ctx, hui_camera_state_t *out) {
    mock_ctx_t *m = (mock_ctx_t *)ctx;
    m->sync_calls++;
    (void)out;
}

static bool mock_apply(void *ctx, hui_setting_id_t id, int val) {
    mock_ctx_t *m = (mock_ctx_t *)ctx;
    m->apply_calls++;
    m->last_setting = id;
    m->last_value = val;
    return true;
}

static void mock_toggle(void *ctx, bool open) {
    mock_ctx_t *m = (mock_ctx_t *)ctx;
    m->toggle_calls++;
    m->last_open = open;
}

static void mock_exit_stock(void *ctx) {
    mock_ctx_t *m = (mock_ctx_t *)ctx;
    m->exit_stock_calls++;
}

static hui_camera_backend_t make_backend(mock_ctx_t *m) {
    memset(m, 0, sizeof(*m));
    hui_camera_backend_t b = {m, mock_sync, mock_apply, mock_toggle, mock_exit_stock};
    return b;
}

static void test_ranges_and_clamping(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    ASSERT_EQ(m.sync_calls, 1);

    for (int id = 0; id < HUI_SET_COUNT; ++id) {
        if (id == HUI_SET_STORAGE_INFO ||
            id == HUI_SET_PROFILES_MR ||
            id == HUI_SET_CONTROLS_DIALS ||
            id == HUI_SET_CONNECTIVITY ||
            id == HUI_SET_CAMERA_SAFETY) {
            ASSERT_TRUE(!hui_setting_set(&st, (hui_setting_id_t)id, 1));
            continue;
        }
        int cnt = hui_setting_count((hui_setting_id_t)id);
        ASSERT_TRUE(cnt >= 2);
        hui_setting_set(&st, (hui_setting_id_t)id, -999);
        ASSERT_EQ(hui_setting_get(&st, (hui_setting_id_t)id), 0);
        hui_setting_set(&st, (hui_setting_id_t)id, 99999);
        ASSERT_EQ(hui_setting_get(&st, (hui_setting_id_t)id), cnt - 1);

        char buf[40];
        hui_setting_format_value(&st, (hui_setting_id_t)id, buf, (int)sizeof(buf));
        ASSERT_TRUE(buf[0] != '\0');
    }

    char buf[40];
    hui_setting_format_index(HUI_SET_SHUTTER, 0, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "30\"");
    hui_setting_format_index(HUI_SET_SHUTTER, hui_setting_count(HUI_SET_SHUTTER) - 1, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "1/32000");

    ASSERT_EQ(hui_setting_count(HUI_SET_EV_COMP), 31);
    hui_setting_format_index(HUI_SET_EV_COMP, 0, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "-5.0");
    hui_setting_format_index(HUI_SET_EV_COMP, 15, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "±0.0");
    hui_setting_format_index(HUI_SET_EV_COMP, 30, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "+5.0");

    hui_setting_format_index(HUI_SET_SUBJECT_REC, 0, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "Auto");
    hui_setting_format_index(HUI_SET_AF_MODE, 2, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "AF-A");
}

static void test_l0_modes_speed_edit_and_unwind(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    /* Close to L0 Live View */
    hui_event_t menu = {HUI_EVT_BTN_MENU, 0, 0};
    ASSERT_TRUE(hui_handle_event(&st, menu));
    ASSERT_TRUE(!st.overlay_open);
    ASSERT_EQ(st.l0_mode, HUI_L0_FULL);

    /* Center live-view touch & D-pad UP must pass through untouched */
    hui_event_t mid_touch = {HUI_EVT_TOUCH_DOWN, 512, 340};
    hui_event_t btn_up    = {HUI_EVT_BTN_UP, 0, 0};
    ASSERT_TRUE(!hui_handle_event(&st, mid_touch));
    ASSERT_TRUE(!hui_handle_event(&st, btn_up));

    /* Cycle L0 HUD Mode: Full -> Minimal -> Clean -> Full */
    hui_event_t disp = {HUI_EVT_BTN_DISP, 0, 0};
    ASSERT_TRUE(hui_handle_event(&st, disp));
    ASSERT_EQ(st.l0_mode, HUI_L0_MINIMAL);
    ASSERT_TRUE(hui_handle_event(&st, disp));
    ASSERT_EQ(st.l0_mode, HUI_L0_CLEAN);
    /* In CLEAN mode even top/bottom touches pass through to Touch-AF */
    hui_event_t top_t = {HUI_EVT_TOUCH_DOWN, 40, 15};
    ASSERT_TRUE(!hui_handle_event(&st, top_t));
    ASSERT_TRUE(hui_handle_event(&st, disp));
    ASSERT_EQ(st.l0_mode, HUI_L0_FULL);

    /* Zero-Chrome Speed-Edit Plate via E trigger + Front Dial + Vernier Touch + Auto-dismiss */
    int orig_ev = st.cam.ev_idx;
    hui_event_t sp_ev = {HUI_EVT_SPEED_EV, 0, 0};
    ASSERT_TRUE(hui_handle_event(&st, sp_ev));
    ASSERT_TRUE(st.speed_edit_active);
    ASSERT_EQ(st.speed_edit_setting, HUI_SET_EV_COMP);
    ASSERT_TRUE(!st.overlay_open);

    hui_event_t dial_cw = {HUI_EVT_DIAL_FRONT_CW, 0, 0};
    ASSERT_TRUE(hui_handle_event(&st, dial_cw));
    ASSERT_EQ(st.cam.ev_idx, orig_ev + 1);

    /* Drag Speed-Edit vernier fader to right edge (+5.0 EV) */
    hui_rect_t fr = hui_layout_l0_speed_fader();
    hui_event_t fd_dn = {HUI_EVT_TOUCH_DOWN, fr.x + fr.w - 4, fr.y + 8};
    hui_event_t fd_up = {HUI_EVT_TOUCH_UP,   fr.x + fr.w - 4, fr.y + 8};
    ASSERT_TRUE(hui_handle_event(&st, fd_dn));
    ASSERT_TRUE(hui_handle_event(&st, fd_up));
    ASSERT_EQ(st.cam.ev_idx, 30);

    /* Esc / Trash dismisses Speed-Edit Plate immediately */
    hui_event_t esc = {HUI_EVT_BTN_TRASH, 0, 0};
    ASSERT_TRUE(hui_handle_event(&st, esc));
    ASSERT_TRUE(!st.speed_edit_active);

    /* Dial turn in Clean mode pops Speed-Edit Plate and auto-dismisses on timer */
    st.l0_mode = HUI_L0_CLEAN;
    int orig_sh = st.cam.shutter_idx;
    ASSERT_TRUE(hui_handle_event(&st, dial_cw));
    ASSERT_TRUE(st.speed_edit_active);
    ASSERT_EQ(st.speed_edit_setting, HUI_SET_SHUTTER);
    ASSERT_EQ(st.cam.shutter_idx, orig_sh + 1);
    for (int t = 0; t < 150; ++t) hui_tick_timers(&st);
    ASSERT_TRUE(!st.speed_edit_active);

    /* Restore Full mode and tap L0 bottom Shutter cell -> direct L2 -> DONE -> back to L0 */
    st.l0_mode = HUI_L0_FULL;
    hui_rect_t sh_pill = hui_layout_l0_ribbon_pill(0);
    hui_event_t tap_sh = {HUI_EVT_TOUCH_DOWN, sh_pill.x + 20, sh_pill.y + 20};
    ASSERT_TRUE(hui_handle_event(&st, tap_sh));
    ASSERT_TRUE(st.overlay_open);
    ASSERT_TRUE(st.direct_from_l0);
    ASSERT_EQ(st.modal, HUI_MODAL_PICKER_SCALE);
    ASSERT_EQ(st.picker_setting, HUI_SET_SHUTTER);

    /* Deterministic Esc unwind chain from L3 -> L2 -> L1 -> L0 */
    hui_state_set_overlay(&st, true);
    hui_switch_tab(&st, HUI_TAB_FOCUS);
    hui_open_setting_modal(&st, HUI_SET_SUBJECT_REC);
    hui_open_l3_sheet(&st, HUI_L3_AUTO_SUBJECT_POOL, true);
    ASSERT_EQ(st.modal, HUI_MODAL_L3_SHEET);

    ASSERT_TRUE(hui_handle_event(&st, esc)); /* L3 -> L2 */
    ASSERT_EQ(st.modal, HUI_MODAL_PICKER_OPTIONS);
    ASSERT_TRUE(hui_handle_event(&st, esc)); /* L2 -> L1 */
    ASSERT_EQ(st.modal, HUI_MODAL_NONE);
    ASSERT_TRUE(st.overlay_open);
    ASSERT_TRUE(hui_handle_event(&st, esc)); /* L1 -> L0 */
    ASSERT_TRUE(!st.overlay_open);
}

static void test_histogram_shifts_with_ev(void) {
    hui_state_t st;
    hui_state_init(&st, NULL);

    uint8_t b_dark[48], b_bright[48];
    bool sc_d = false, hc_d = false, sc_b = false, hc_b = false;

    /* Very dark exposure (-4.0 EV): shadow clip lights up, mass on left */
    hui_setting_set(&st, HUI_SET_EV_COMP, 3);
    hui_compute_histogram(&st, b_dark, &sc_d, &hc_d);
    ASSERT_TRUE(sc_d);
    ASSERT_TRUE(!hc_d);

    /* Very bright exposure (+4.0 EV): highlight clip lights up, mass shifts right */
    hui_setting_set(&st, HUI_SET_EV_COMP, 27);
    hui_compute_histogram(&st, b_bright, &sc_b, &hc_b);
    ASSERT_TRUE(!sc_b);
    ASSERT_TRUE(hc_b);

    int sum_left_dark = 0, sum_left_bright = 0;
    for (int i = 0; i < 16; ++i) {
        sum_left_dark += b_dark[i];
        sum_left_bright += b_bright[i];
    }
    ASSERT_TRUE(sum_left_dark > sum_left_bright);
}

static void test_l3_swiss_table_controls(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    /* Open L3 Video Log & Optics (row 0 = 3-seg Log Exposure Mode, row 1 = toggle Gamma Assist, row 2 = vernier De-Squeeze) */
    hui_open_l3_sheet(&st, HUI_L3_VIDEO_LOG_OPTICS, false);
    ASSERT_EQ(st.modal, HUI_MODAL_L3_SHEET);

    /* Click segment 2 ("Cine EI Quick") directly in row 0 */
    hui_rect_t ctrl0 = hui_layout_l3_ctrl_col(0, 6);
    hui_event_t tap_seg2 = {HUI_EVT_TOUCH_DOWN, ctrl0.x + (ctrl0.w * 5) / 6, ctrl0.y + 15};
    hui_handle_event(&st, tap_seg2);
    ASSERT_EQ(st.cam.cine_ei_mode_idx, 2);

    /* Click OFF side of row 1 toggle (Gamma Display Assist, default 1) */
    hui_rect_t ctrl1 = hui_layout_l3_ctrl_col(1, 6);
    hui_event_t tap_off = {HUI_EVT_TOUCH_DOWN, ctrl1.x + 20, ctrl1.y + 15};
    hui_handle_event(&st, tap_off);
    ASSERT_EQ(st.cam.gamma_disp_assist, 0);

    /* Drag row 2 inline vernier fader (Anamorphic De-Squeeze 0..5) to right edge */
    hui_rect_t ctrl2 = hui_layout_l3_ctrl_col(2, 6);
    hui_event_t tap_f = {HUI_EVT_TOUCH_DOWN, ctrl2.x + ctrl2.w - 6, ctrl2.y + 15};
    hui_event_t rel_f = {HUI_EVT_TOUCH_UP,   ctrl2.x + ctrl2.w - 6, ctrl2.y + 15};
    hui_handle_event(&st, tap_f);
    hui_handle_event(&st, rel_f);
    ASSERT_EQ(st.cam.desqueeze_idx, 5); /* 2.0x */

    /* Test Auto-Subject Pool bit toggle & non-empty guard */
    hui_open_l3_sheet(&st, HUI_L3_AUTO_SUBJECT_POOL, true);
    ASSERT_EQ(hui_auto_pool_active_count(&st), 7);
    hui_rect_t p0 = hui_layout_l3_ctrl_col(0, 8);
    hui_event_t mute_human = {HUI_EVT_TOUCH_DOWN, p0.x + 20, p0.y + 15}; /* OFF half */
    hui_handle_event(&st, mute_human);
    ASSERT_EQ(hui_auto_pool_active_count(&st), 6);
    for (int bit = 1; bit < 7; ++bit) hui_toggle_auto_pool_bit(&st, bit);
    ASSERT_EQ(hui_auto_pool_active_count(&st), 1);
}

static void test_still_movie_profiles_wb_conflicts_find_ro(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    /* Adaptive Control Still vs Movie */
    ASSERT_EQ(hui_tab_tile_setting_ex(&st, HUI_TAB_CONTROL, 3), HUI_SET_EV_COMP);
    hui_apply_profile(&st, 2); /* MR3 Open Gate 24p */
    ASSERT_EQ(st.cam.shoot_mode, HUI_MODE_MOVIE);
    ASSERT_EQ(hui_tab_tile_setting_ex(&st, HUI_TAB_CONTROL, 3), HUI_SET_AUDIO_GAIN);
    ASSERT_TRUE(st.toast_ticks > 0);

    /* WB 2D Tint Pad */
    hui_open_setting_modal(&st, HUI_SET_WHITE_BALANCE);
    hui_rect_t pad = hui_layout_wb_tint_pad();
    hui_event_t p_dn = {HUI_EVT_TOUCH_DOWN, pad.x + pad.w - 20, pad.y + 20};
    hui_handle_event(&st, p_dn);
    ASSERT_TRUE(st.cam.wb_shift_ab > 0);
    ASSERT_TRUE(st.cam.wb_shift_gm > 0);
    hui_rect_t rst = hui_layout_wb_tint_reset_btn();
    hui_event_t tap_rst = {HUI_EVT_TOUCH_DOWN, rst.x + 10, rst.y + 10};
    hui_handle_event(&st, tap_rst);
    ASSERT_EQ(st.cam.wb_shift_ab, 0);
    ASSERT_EQ(st.cam.wb_shift_gm, 0);

    /* Conflict dimming & 1-tap safe resolution */
    st.cam.video_res_idx = 2; /* Open Gate */
    st.cam.video_fps_idx = 0; /* 24p */
    char why[32];
    ASSERT_TRUE(hui_option_conflict(&st, HUI_SET_VIDEO_FPS, 3, why, (int)sizeof(why)));
    ASSERT_STR_EQ(why, "Locked by Open Gate");
    ASSERT_TRUE(hui_resolve_option_conflict(&st, HUI_SET_VIDEO_FPS, 3));
    ASSERT_EQ(st.cam.video_res_idx, 1); /* 4K */
    ASSERT_EQ(st.cam.video_fps_idx, 3); /* 60p */

    /* FIND -> Hardware -> Return to Stock Sony UI */
    hui_open_find(&st, HUI_FIND_HARDWARE);
    hui_rect_t exit_card = hui_layout_find_card(5);
    hui_event_t tap_exit = {HUI_EVT_TOUCH_DOWN, exit_card.x + 20, exit_card.y + 20};
    hui_handle_event(&st, tap_exit);
    ASSERT_TRUE(!st.overlay_open);
    ASSERT_EQ(m.exit_stock_calls, 1);

    /* Read-Only Storage safety */
    hui_state_set_overlay(&st, true);
    int applies_before = m.apply_calls;
    hui_open_setting_modal(&st, HUI_SET_STORAGE_INFO);
    ASSERT_EQ(st.modal, HUI_MODAL_STORAGE_RO);
    ASSERT_EQ(m.apply_calls, applies_before);
    ASSERT_TRUE(!hui_setting_set(&st, HUI_SET_STORAGE_INFO, 1));
}

static void test_themes_and_render_smoke(void) {
    static uint32_t fb[HUI_WIDTH * HUI_HEIGHT];
    hui_state_t st;
    hui_state_init(&st, NULL);

    const hui_theme_colors_t *p0 = hui_theme_palette(HUI_THEME_OBSIDIAN);
    const hui_theme_colors_t *p1 = hui_theme_palette(HUI_THEME_SUNLIGHT);
    const hui_theme_colors_t *p2 = hui_theme_palette(HUI_THEME_NIGHT_RED);
    ASSERT_EQ((int)p0->bg_canvas, (int)0xFF040406u);
    ASSERT_EQ((int)p0->bg_chrome, (int)0xFF121318u);
    ASSERT_TRUE(p0->bg_canvas != p1->bg_canvas);
    ASSERT_TRUE(p2->is_night_red);
    ASSERT_TRUE(!p0->is_night_red);

    for (int th = 0; th < HUI_THEME_COUNT; ++th) {
        hui_setting_set(&st, HUI_SET_THEME, th);
        for (int t = 0; t < HUI_TAB_COUNT; ++t) {
            hui_switch_tab(&st, (hui_tab_t)t);
            hui_render(&st, fb);
            ASSERT_EQ((int)(fb[0] >> 24), 0xFF);
        }
    }

    /* Smoke render EV Histogram, WB Spectral Pad, L3 Swiss Table, L0 Full/Minimal/Clean + Speed-Edit */
    hui_open_setting_modal(&st, HUI_SET_EV_COMP);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 120 + (HUI_WIDTH * 3) / 4] >> 24), 0xFF);

    hui_open_setting_modal(&st, HUI_SET_WHITE_BALANCE);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 200 + (HUI_WIDTH * 4) / 5] >> 24), 0xFF);

    hui_open_l3_sheet(&st, HUI_L3_VIDEO_LOG_OPTICS, false);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 240 + (HUI_WIDTH / 2)] >> 24), 0xFF);

    hui_state_set_overlay(&st, false);
    hui_render(&st, fb);
    ASSERT_EQ((int)fb[0], 0);
    st.l0_mode = HUI_L0_FULL;
    hui_trigger_speed_edit(&st, HUI_SET_EV_COMP);
    hui_render_l0_hud(&st, fb);
    hui_rect_t sp = hui_layout_l0_speed_plate();
    ASSERT_EQ((int)(fb[HUI_WIDTH * (sp.y + sp.h / 2) + (sp.x + sp.w / 2)] >> 24), 0xFF);
}

int main(void) {
    test_ranges_and_clamping();
    test_l0_modes_speed_edit_and_unwind();
    test_histogram_shifts_with_ev();
    test_l3_swiss_table_controls();
    test_still_movie_profiles_wb_conflicts_find_ro();
    test_themes_and_render_smoke();

    printf("HUI Optical Monolith Unit Tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
