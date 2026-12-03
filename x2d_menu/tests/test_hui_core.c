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

    /* -5.0 to +5.0 EV range (31 steps, index 15 = ±0.0) */
    ASSERT_EQ(hui_setting_count(HUI_SET_EV_COMP), 31);
    hui_setting_format_index(HUI_SET_EV_COMP, 0, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "-5.0");
    hui_setting_format_index(HUI_SET_EV_COMP, 15, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "±0.0");
    hui_setting_format_index(HUI_SET_EV_COMP, 30, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "+5.0");

    /* Subject Rec has AUTO FIRST */
    hui_setting_format_index(HUI_SET_SUBJECT_REC, 0, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "Auto");
    /* AF Mode includes AF-A */
    hui_setting_format_index(HUI_SET_AF_MODE, 2, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "AF-A");
}

static void test_l0_liveview_and_direct_picker(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    /* Close to L0 Live View */
    hui_event_t menu = {HUI_EVT_BTN_MENU, 0, 0};
    ASSERT_TRUE(hui_handle_event(&st, menu));
    ASSERT_TRUE(!st.overlay_open);

    /* Physical dials & center live-view touch MUST pass through untouched */
    hui_event_t dial = {HUI_EVT_DIAL_FRONT_CW, 0, 0};
    hui_event_t mid_touch = {HUI_EVT_TOUCH_DOWN, 512, 340};
    ASSERT_TRUE(!hui_handle_event(&st, dial));
    ASSERT_TRUE(!hui_handle_event(&st, mid_touch));
    ASSERT_TRUE(!st.overlay_open);

    /* Tap L0 bottom Shutter pill -> opens ONLY Shutter L2 picker directly */
    hui_rect_t sh_pill = hui_layout_l0_ribbon_pill(0);
    hui_event_t tap_sh = {HUI_EVT_TOUCH_DOWN, sh_pill.x + 20, sh_pill.y + 20};
    ASSERT_TRUE(hui_handle_event(&st, tap_sh));
    ASSERT_TRUE(st.overlay_open);
    ASSERT_TRUE(st.direct_from_l0);
    ASSERT_EQ(st.modal, HUI_MODAL_PICKER_SCALE);
    ASSERT_EQ(st.picker_setting, HUI_SET_SHUTTER);

    /* Tap DONE -> returns straight back to L0 Live View! */
    hui_rect_t done = hui_layout_picker_done_btn();
    hui_event_t tap_done = {HUI_EVT_TOUCH_DOWN, done.x + 20, done.y + 20};
    ASSERT_TRUE(hui_handle_event(&st, tap_done));
    ASSERT_TRUE(!st.overlay_open);
    ASSERT_TRUE(!st.direct_from_l0);

    /* Tap L0 top [Mode/MR] pill -> opens Quick Profiles directly */
    hui_rect_t mr_btn = hui_layout_mode_mr_btn(&st);
    hui_event_t tap_mr = {HUI_EVT_TOUCH_DOWN, mr_btn.x + 10, mr_btn.y + 10};
    ASSERT_TRUE(hui_handle_event(&st, tap_mr));
    ASSERT_TRUE(st.overlay_open);
    ASSERT_EQ(st.modal, HUI_MODAL_PROFILES);

    /* Tap MENU button from anywhere -> instant return to L0 Live View */
    ASSERT_TRUE(hui_handle_event(&st, menu));
    ASSERT_TRUE(!st.overlay_open);
}

static void test_still_movie_adaptive_and_profiles(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    /* Still Mode: Control tile 3 = EV Comp */
    ASSERT_EQ(hui_tab_tile_setting_ex(&st, HUI_TAB_CONTROL, 3), HUI_SET_EV_COMP);

    /* Recall MR3 Open Gate 24p -> switches to MOVIE mode, toast shown, tile 3 = Audio dB */
    hui_open_profiles(&st);
    hui_rect_t c2 = hui_layout_profile_card(2);
    hui_event_t tap_mr3 = {HUI_EVT_TOUCH_DOWN, c2.x + 30, c2.y + 30};
    hui_handle_event(&st, tap_mr3);

    ASSERT_EQ(st.cam.shoot_mode, HUI_MODE_MOVIE);
    ASSERT_EQ(st.cam.active_profile, 2);
    ASSERT_EQ(st.cam.video_res_idx, 2); /* Open Gate 3x3 */
    ASSERT_EQ(st.cam.video_fps_idx, 0); /* 24p */
    ASSERT_EQ(hui_tab_tile_setting_ex(&st, HUI_TAB_CONTROL, 3), HUI_SET_AUDIO_GAIN);
    ASSERT_TRUE(st.toast_ticks > 0);
    ASSERT_TRUE(st.toast_text[0] != '\0');

    /* Tick toast down to 0 */
    for (int i = 0; i < 120; ++i) hui_tick_toast(&st);
    ASSERT_EQ(st.toast_ticks, 0);
    ASSERT_EQ(st.toast_text[0], '\0');

    /* Recall MR1 Birds 30fps */
    hui_apply_profile(&st, 0);
    ASSERT_EQ(st.cam.shoot_mode, HUI_MODE_M);
    ASSERT_EQ(st.cam.drive_mode_idx, 3);    /* 30 fps */
    ASSERT_EQ(st.cam.precapture_on, 1);     /* Pre-Cap On */
    ASSERT_EQ(st.cam.subject_rec_idx, 3);   /* Bird */
}

static void test_l2_coupled_controls_and_wb_pad(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    /* L2 ISO: verify inline ISO Min, ISO Max, Auto ISO Min Shutter */
    hui_open_setting_modal(&st, HUI_SET_ISO);
    int old_min_ss = st.cam.auto_iso_min_ss_idx;
    hui_rect_t inl2 = hui_layout_picker_inline_btn(2, 3);
    hui_event_t tap_min_ss = {HUI_EVT_TOUCH_DOWN, inl2.x + 20, inl2.y + 20};
    hui_handle_event(&st, tap_min_ss);
    ASSERT_EQ(st.cam.auto_iso_min_ss_idx, (old_min_ss + 1) % 8);
    hui_close_modal(&st);

    /* L2 WB: drag 2D A-B / G-M Tint Pad -> updates ab/gm; tap RESET -> zeros */
    hui_open_setting_modal(&st, HUI_SET_WHITE_BALANCE);
    hui_rect_t pad = hui_layout_wb_tint_pad();
    hui_event_t p_dn = {HUI_EVT_TOUCH_DOWN, pad.x + pad.w - 20, pad.y + 20}; /* Top-right: +A, +G */
    hui_handle_event(&st, p_dn);
    ASSERT_TRUE(st.cam.wb_shift_ab > 0);
    ASSERT_TRUE(st.cam.wb_shift_gm > 0);
    hui_event_t p_up = {HUI_EVT_TOUCH_UP, pad.x + pad.w - 20, pad.y + 20};
    hui_handle_event(&st, p_up);

    char sh[24];
    hui_format_wb_shift(&st, sh, (int)sizeof(sh));
    ASSERT_TRUE(sh[0] == 'A');

    hui_rect_t rst = hui_layout_wb_tint_reset_btn();
    hui_event_t tap_rst = {HUI_EVT_TOUCH_DOWN, rst.x + 10, rst.y + 10};
    hui_handle_event(&st, tap_rst);
    ASSERT_EQ(st.cam.wb_shift_ab, 0);
    ASSERT_EQ(st.cam.wb_shift_gm, 0);

    /* AWB Priority button */
    hui_rect_t awb1 = hui_layout_wb_awb_prio_btn(1);
    hui_event_t tap_awb1 = {HUI_EVT_TOUCH_DOWN, awb1.x + 15, awb1.y + 15};
    hui_handle_event(&st, tap_awb1);
    ASSERT_EQ(st.cam.awb_priority_idx, 1); /* Ambience */
}

static void test_l3_sheets_find_conflicts_and_ro_storage(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    /* L2 Subject Rec -> tap MORE › -> L3 Auto-Subject Pool -> toggle bit -> breadcrumb back to L2 */
    hui_open_setting_modal(&st, HUI_SET_SUBJECT_REC);
    hui_rect_t more = hui_layout_picker_more_btn();
    hui_event_t tap_more = {HUI_EVT_TOUCH_DOWN, more.x + 20, more.y + 20};
    hui_handle_event(&st, tap_more);
    ASSERT_EQ(st.modal, HUI_MODAL_L3_SHEET);
    ASSERT_EQ(st.l3_sheet, HUI_L3_AUTO_SUBJECT_POOL);
    ASSERT_EQ(hui_auto_pool_active_count(&st), 7);

    /* Toggle bit 0 off via card 0 tap */
    hui_rect_t c0 = hui_layout_l3_card(0, 8);
    hui_event_t tap_c0 = {HUI_EVT_TOUCH_DOWN, c0.x + 20, c0.y + 20};
    hui_handle_event(&st, tap_c0);
    ASSERT_EQ(hui_auto_pool_active_count(&st), 6);

    /* Guard: cannot disable all 7 bits */
    for (int bit = 1; bit < 7; ++bit) hui_toggle_auto_pool_bit(&st, bit);
    ASSERT_EQ(hui_auto_pool_active_count(&st), 1);

    /* Tap breadcrumb -> returns to L2 Subject Rec */
    hui_rect_t bc = hui_layout_l3_breadcrumb_btn();
    hui_event_t tap_bc = {HUI_EVT_TOUCH_DOWN, bc.x + 20, bc.y + 20};
    hui_handle_event(&st, tap_bc);
    ASSERT_EQ(st.modal, HUI_MODAL_PICKER_OPTIONS);
    ASSERT_EQ(st.picker_setting, HUI_SET_SUBJECT_REC);

    /* Calm Conflict Detection & 1-Tap Resolution */
    st.cam.video_res_idx = 2; /* Open Gate 3x3 */
    st.cam.video_fps_idx = 0; /* 24p */
    char why[32];
    ASSERT_TRUE(hui_option_conflict(&st, HUI_SET_VIDEO_FPS, 3, why, (int)sizeof(why))); /* 60p locked */
    ASSERT_STR_EQ(why, "Locked by Open Gate");
    ASSERT_TRUE(hui_resolve_option_conflict(&st, HUI_SET_VIDEO_FPS, 3));
    ASSERT_EQ(st.cam.video_res_idx, 1); /* Safely switched to 4K */
    ASSERT_EQ(st.cam.video_fps_idx, 3); /* 60p enabled */

    /* Active-Risk Pills */
    st.cam.precapture_on = 1;
    st.cam.apsc_crop = 1;
    st.cam.video_res_idx = 2;
    hui_risk_pill_t pills[4];
    int pcnt = hui_get_active_risk_pills(&st, pills, 4);
    ASSERT_TRUE(pcnt >= 3);

    /* FIND Plain-English Quick-Jump Index */
    hui_rect_t fbtn = hui_layout_find_btn();
    hui_event_t tap_find = {HUI_EVT_TOUCH_DOWN, fbtn.x + 15, fbtn.y + 10};
    hui_handle_event(&st, tap_find);
    ASSERT_EQ(st.modal, HUI_MODAL_FIND);

    /* Jump to Hardware category -> card 5 = Return to Stock Sony UI */
    hui_rect_t hw_tab = hui_layout_find_cat_tab(HUI_FIND_HARDWARE);
    hui_event_t tap_hw = {HUI_EVT_TOUCH_DOWN, hw_tab.x + 20, hw_tab.y + 20};
    hui_handle_event(&st, tap_hw);
    ASSERT_EQ(st.find_cat, HUI_FIND_HARDWARE);

    hui_rect_t exit_card = hui_layout_find_card(5);
    hui_event_t tap_exit = {HUI_EVT_TOUCH_DOWN, exit_card.x + 20, exit_card.y + 20};
    hui_handle_event(&st, tap_exit);
    ASSERT_TRUE(!st.overlay_open);
    ASSERT_EQ(m.exit_stock_calls, 1);

    /* Read-Only Storage safety: cannot mutate HUI_SET_STORAGE_INFO */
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

    /* Verify all 3 themes have distinct canvas/accent palettes and render cleanly */
    const hui_theme_colors_t *p0 = hui_theme_palette(HUI_THEME_OBSIDIAN);
    const hui_theme_colors_t *p1 = hui_theme_palette(HUI_THEME_SUNLIGHT);
    const hui_theme_colors_t *p2 = hui_theme_palette(HUI_THEME_NIGHT_RED);
    ASSERT_TRUE(p0->bg_canvas != p1->bg_canvas);
    ASSERT_TRUE(p0->accent != p2->accent);
    ASSERT_TRUE(p2->text_primary != p1->text_primary);

    for (int th = 0; th < HUI_THEME_COUNT; ++th) {
        hui_setting_set(&st, HUI_SET_THEME, th);
        for (int t = 0; t < HUI_TAB_COUNT; ++t) {
            hui_switch_tab(&st, (hui_tab_t)t);
            hui_render(&st, fb);
            ASSERT_EQ((int)(fb[0] >> 24), 0xFF);
        }
    }

    /* Smoke render every modal & L0 HUD */
    hui_open_setting_modal(&st, HUI_SET_WHITE_BALANCE);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 300 + 800] >> 24), 0xFF);

    hui_open_l3_sheet(&st, HUI_L3_AUTO_SUBJECT_POOL, false);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 300 + 512] >> 24), 0xFF);

    hui_open_profiles(&st);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 300 + 512] >> 24), 0xFF);

    hui_open_find(&st, HUI_FIND_VIDEO);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 300 + 512] >> 24), 0xFF);

    hui_state_set_overlay(&st, false);
    hui_render(&st, fb);
    ASSERT_EQ((int)fb[0], 0); /* Hardware transparent clear when closed */
    hui_render_l0_hud(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * (HUI_DOCK_Y + 20) + 50] >> 24), 0xFF);
}

int main(void) {
    test_ranges_and_clamping();
    test_l0_liveview_and_direct_picker();
    test_still_movie_adaptive_and_profiles();
    test_l2_coupled_controls_and_wb_pad();
    test_l3_sheets_find_conflicts_and_ro_storage();
    test_themes_and_render_smoke();

    printf("HUI Core 2026 Unit Tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
