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

    /* Verify every writable setting clamps cleanly at 0 and count-1 */
    for (int id = 0; id < HUI_SET_COUNT; ++id) {
        if (id == HUI_SET_STORAGE_INFO) {
            ASSERT_TRUE(!hui_setting_set(&st, (hui_setting_id_t)id, 1));
            ASSERT_TRUE(!hui_setting_step(&st, (hui_setting_id_t)id, 1));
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

    /* Check canonical boundary formatting */
    char buf[40];
    hui_setting_format_index(HUI_SET_SHUTTER, 0, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "30\"");
    hui_setting_format_index(HUI_SET_SHUTTER, hui_setting_count(HUI_SET_SHUTTER) - 1, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "1/32000");

    hui_setting_format_index(HUI_SET_APERTURE, 0, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "f/1.2");
    hui_setting_format_index(HUI_SET_APERTURE, hui_setting_count(HUI_SET_APERTURE) - 1, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "f/22");

    hui_setting_format_index(HUI_SET_ISO, 0, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "AUTO");
    hui_setting_format_index(HUI_SET_ISO, hui_setting_count(HUI_SET_ISO) - 1, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "102400");

    hui_setting_format_index(HUI_SET_WB_KELVIN, 0, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "2500K");
    hui_setting_format_index(HUI_SET_WB_KELVIN, 31, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "5600K");
    hui_setting_format_index(HUI_SET_WB_KELVIN, hui_setting_count(HUI_SET_WB_KELVIN) - 1, buf, (int)sizeof(buf));
    ASSERT_STR_EQ(buf, "9900K");
}

static void test_overlay_consumption(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    ASSERT_TRUE(st.overlay_open);

    /* Close via MENU */
    hui_event_t menu = {HUI_EVT_BTN_MENU, 0, 0};
    ASSERT_TRUE(hui_handle_event(&st, menu));
    ASSERT_TRUE(!st.overlay_open);
    ASSERT_EQ(m.toggle_calls, 1);
    ASSERT_TRUE(!m.last_open);

    /* When closed, other buttons/dials/touch must NOT be consumed */
    hui_event_t right = {HUI_EVT_BTN_RIGHT, 0, 0};
    hui_event_t dial  = {HUI_EVT_DIAL_FRONT_CW, 0, 0};
    hui_event_t touch = {HUI_EVT_TOUCH_DOWN, 100, 150};
    ASSERT_TRUE(!hui_handle_event(&st, right));
    ASSERT_TRUE(!hui_handle_event(&st, dial));
    ASSERT_TRUE(!hui_handle_event(&st, touch));

    /* MENU re-opens and IS consumed */
    ASSERT_TRUE(hui_handle_event(&st, menu));
    ASSERT_TRUE(st.overlay_open);
    ASSERT_EQ(m.toggle_calls, 2);
    ASSERT_TRUE(m.last_open);

    /* When open, buttons are consumed */
    ASSERT_TRUE(hui_handle_event(&st, right));
    ASSERT_EQ(st.focused_tile, 1);
}

static void test_dials_and_tabs(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    /* Tile 0 on CONTROL is Shutter (default 45 = 1/1000) */
    ASSERT_EQ(st.cam.shutter_idx, 45);
    hui_event_t f_cw  = {HUI_EVT_DIAL_FRONT_CW, 0, 0};
    hui_event_t f_ccw = {HUI_EVT_DIAL_FRONT_CCW, 0, 0};
    hui_handle_event(&st, f_cw);
    ASSERT_EQ(st.cam.shutter_idx, 46);
    hui_handle_event(&st, f_ccw);
    hui_handle_event(&st, f_ccw);
    ASSERT_EQ(st.cam.shutter_idx, 44);

    /* Rear dial cycles through all 5 tabs and wraps */
    hui_event_t r_cw  = {HUI_EVT_DIAL_REAR_CW, 0, 0};
    hui_event_t r_ccw = {HUI_EVT_DIAL_REAR_CCW, 0, 0};
    ASSERT_EQ(st.active_tab, HUI_TAB_CONTROL);
    hui_handle_event(&st, r_cw);
    ASSERT_EQ(st.active_tab, HUI_TAB_CAPTURE);
    hui_handle_event(&st, r_cw);
    ASSERT_EQ(st.active_tab, HUI_TAB_FOCUS);
    hui_handle_event(&st, r_cw);
    ASSERT_EQ(st.active_tab, HUI_TAB_VIDEO);
    hui_handle_event(&st, r_cw);
    ASSERT_EQ(st.active_tab, HUI_TAB_SYSTEM);
    hui_handle_event(&st, r_cw);
    ASSERT_EQ(st.active_tab, HUI_TAB_CONTROL);
    hui_handle_event(&st, r_ccw);
    ASSERT_EQ(st.active_tab, HUI_TAB_SYSTEM);

    /* C1..C4 direct jumps */
    hui_event_t c1 = {HUI_EVT_BTN_C1, 0, 0};
    hui_event_t c2 = {HUI_EVT_BTN_C2, 0, 0};
    hui_event_t c3 = {HUI_EVT_BTN_C3, 0, 0};
    hui_event_t c4 = {HUI_EVT_BTN_C4, 0, 0};
    hui_handle_event(&st, c1); ASSERT_EQ(st.active_tab, HUI_TAB_FOCUS);
    hui_handle_event(&st, c2); ASSERT_EQ(st.active_tab, HUI_TAB_CAPTURE);
    hui_handle_event(&st, c3); ASSERT_EQ(st.active_tab, HUI_TAB_VIDEO);
    hui_handle_event(&st, c4); ASSERT_EQ(st.active_tab, HUI_TAB_SYSTEM);
}

static void test_pickers_and_touch(void) {
    mock_ctx_t m;
    hui_camera_backend_t b = make_backend(&m);
    hui_state_t st;
    hui_state_init(&st, &b);

    /* Tap tile 0 (Shutter) -> opens scale picker */
    hui_rect_t t0 = hui_layout_tile(HUI_TAB_CONTROL, 0);
    hui_event_t down = {HUI_EVT_TOUCH_DOWN, t0.x + 40, t0.y + 40};
    hui_event_t up   = {HUI_EVT_TOUCH_UP,   t0.x + 40, t0.y + 40};
    hui_handle_event(&st, down);
    hui_handle_event(&st, up);
    ASSERT_EQ(st.modal, HUI_MODAL_PICKER_SCALE);
    ASSERT_EQ(st.picker_setting, HUI_SET_SHUTTER);

    /* Tap '+' button */
    hui_rect_t plus = hui_layout_picker_plus_btn();
    hui_event_t tap_plus = {HUI_EVT_TOUCH_DOWN, plus.x + 20, plus.y + 20};
    hui_handle_event(&st, tap_plus);
    ASSERT_EQ(st.cam.shutter_idx, 46);

    /* Drag scale track left by 2 steps -> increases shutter index by 2 */
    hui_rect_t trk = hui_layout_picker_scale_track();
    int step_px = hui_layout_scale_step_px(HUI_SET_SHUTTER);
    hui_event_t d0 = {HUI_EVT_TOUCH_DOWN, trk.x + 400, trk.y + 80};
    hui_event_t d1 = {HUI_EVT_TOUCH_MOVE, trk.x + 400 - 2 * step_px, trk.y + 80};
    hui_event_t d2 = {HUI_EVT_TOUCH_UP,   trk.x + 400 - 2 * step_px, trk.y + 80};
    hui_handle_event(&st, d0);
    hui_handle_event(&st, d1);
    hui_handle_event(&st, d2);
    ASSERT_EQ(st.cam.shutter_idx, 48);

    /* Tap preset 0 ("1/4000" -> idx 51) */
    hui_rect_t p0 = hui_layout_picker_preset_btn(0, 6);
    hui_event_t tap_p0 = {HUI_EVT_TOUCH_DOWN, p0.x + 15, p0.y + 15};
    hui_handle_event(&st, tap_p0);
    ASSERT_EQ(st.cam.shutter_idx, 51);

    /* Tap DONE to close */
    hui_rect_t done = hui_layout_picker_done_btn();
    hui_event_t tap_done = {HUI_EVT_TOUCH_DOWN, done.x + 20, done.y + 20};
    hui_handle_event(&st, tap_done);
    ASSERT_EQ(st.modal, HUI_MODAL_NONE);

    /* Test EV picker reset with TRASH */
    hui_open_setting_modal(&st, HUI_SET_EV_COMP);
    ASSERT_EQ(st.cam.ev_idx, 10); /* +0.3 */
    hui_event_t trash = {HUI_EVT_BTN_TRASH, 0, 0};
    hui_handle_event(&st, trash);
    ASSERT_EQ(st.cam.ev_idx, 9); /* ±0.0 */
    ASSERT_EQ(st.modal, HUI_MODAL_PICKER_SCALE);
    hui_handle_event(&st, trash);
    ASSERT_EQ(st.modal, HUI_MODAL_NONE);

    /* Test discrete option picker on FOCUS -> SUBJECT REC */
    hui_rect_t focus_tab = hui_layout_dock_tab(HUI_TAB_FOCUS);
    hui_event_t tap_focus = {HUI_EVT_TOUCH_DOWN, focus_tab.x + 50, focus_tab.y + 30};
    hui_handle_event(&st, tap_focus);
    ASSERT_EQ(st.active_tab, HUI_TAB_FOCUS);

    hui_open_setting_modal(&st, HUI_SET_SUBJECT_REC);
    ASSERT_EQ(st.modal, HUI_MODAL_PICKER_OPTIONS);
    hui_rect_t card3 = hui_layout_picker_option_card(3, 8); /* Bird */
    hui_event_t tap_bird = {HUI_EVT_TOUCH_DOWN, card3.x + 30, card3.y + 30};
    hui_handle_event(&st, tap_bird);
    ASSERT_EQ(st.cam.subject_rec_idx, 3);
    hui_close_modal(&st);

    /* Test SYSTEM toggles, Read-Only Storage modal, and Return to Stock */
    hui_switch_tab(&st, HUI_TAB_SYSTEM);
    /* Silent mode is tile 2 (default On=1) */
    hui_rect_t t2 = hui_layout_tile(HUI_TAB_SYSTEM, 2);
    hui_event_t sd = {HUI_EVT_TOUCH_DOWN, t2.x + 30, t2.y + 30};
    hui_event_t su = {HUI_EVT_TOUCH_UP,   t2.x + 30, t2.y + 30};
    hui_handle_event(&st, sd);
    hui_handle_event(&st, su);
    ASSERT_EQ(st.cam.silent_mode, 0);
    ASSERT_EQ(st.modal, HUI_MODAL_NONE); /* Instant toggle, no modal */

    /* Storage Media is tile 5 (Read-Only modal) */
    int applies_before = m.apply_calls;
    hui_rect_t t5 = hui_layout_tile(HUI_TAB_SYSTEM, 5);
    hui_event_t rd = {HUI_EVT_TOUCH_DOWN, t5.x + 30, t5.y + 30};
    hui_event_t ru = {HUI_EVT_TOUCH_UP,   t5.x + 30, t5.y + 30};
    hui_handle_event(&st, rd);
    hui_handle_event(&st, ru);
    ASSERT_EQ(st.modal, HUI_MODAL_STORAGE_RO);
    ASSERT_EQ(m.apply_calls, applies_before); /* Zero write calls */

    /* Dismiss storage modal */
    hui_handle_event(&st, tap_done);
    ASSERT_EQ(st.modal, HUI_MODAL_NONE);

    /* Trigger Return to Stock Sony UI via D-pad Down -> Center */
    st.focused_tile = 4;
    hui_event_t btn_down   = {HUI_EVT_BTN_DOWN, 0, 0};
    hui_event_t btn_center = {HUI_EVT_BTN_CENTER, 0, 0};
    hui_handle_event(&st, btn_down);
    ASSERT_EQ(st.focused_tile, 6);
    hui_handle_event(&st, btn_center);
    ASSERT_TRUE(!st.overlay_open);
    ASSERT_EQ(m.exit_stock_calls, 1);
}

static void test_render_smoke(void) {
    static uint32_t fb[HUI_WIDTH * HUI_HEIGHT];
    hui_state_t st;
    hui_state_init(&st, NULL);

    /* Render every tab and modal and verify framebuffer writes */
    for (int t = 0; t < HUI_TAB_COUNT; ++t) {
        hui_switch_tab(&st, (hui_tab_t)t);
        hui_render(&st, fb);
        ASSERT_EQ((int)(fb[0] >> 24), 0xFF);
        ASSERT_EQ((int)(fb[HUI_WIDTH * 200 + 200] >> 24), 0xFF);
    }

    hui_open_setting_modal(&st, HUI_SET_SHUTTER);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 300 + 512] >> 24), 0xFF);

    hui_open_setting_modal(&st, HUI_SET_SUBJECT_REC);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 300 + 512] >> 24), 0xFF);

    hui_open_setting_modal(&st, HUI_SET_STORAGE_INFO);
    hui_render(&st, fb);
    ASSERT_EQ((int)(fb[HUI_WIDTH * 300 + 512] >> 24), 0xFF);

    /* When closed, hardware OSD buffer clears to transparent 0x00000000 */
    hui_state_set_overlay(&st, false);
    hui_render(&st, fb);
    ASSERT_EQ((int)fb[0], 0);
    ASSERT_EQ((int)fb[HUI_WIDTH * 340 + 512], 0);
}

int main(void) {
    test_ranges_and_clamping();
    test_overlay_consumption();
    test_dials_and_tabs();
    test_pickers_and_touch();
    test_render_smoke();

    printf("HUI Core Unit Tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
