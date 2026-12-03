/*
 * hui_a1m2_overlay.c — Sony A1 II (ILCE-1M2, fw 4.00) RAM-Only HUI Overlay Runtime
 *
 * Compiled together with x2d_menu/core/ sources into /tmp_wbshd/libHuiOverlay.so
 * (staged in RAM disk, loaded with RTLD_NOW | RTLD_GLOBAL | RTLD_NODELETE by
 * libJit_a1m2_hui_install.so).
 *
 * SAFETY (AGENTS.md):
 *   - Strictly RAM-only. Zero writes to flash, /etc, /setting, Backup.bin, or media.
 *   - NEVER calls Backup_write* or any card format/partition tool.
 *   - Live camera setting writes are gated behind HUI_ENABLE_LIVE_WRITES (default 0)
 *     until the read-only recon probe confirms exact live enum values on hardware.
 *   - Cleanly detaches OSD lock and hides overlay when hui_a1m2_shutdown() is called.
 */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "../../include/a1m2_400_hui_addrs.h"
#include "../../core/hui_types.h"
#include "../../core/hui_backend.h"
#include "../../core/hui_state.h"
#include "../../core/hui_input.h"
#include "../../core/hui_render.h"

#ifndef HUI_ENABLE_LIVE_WRITES
#define HUI_ENABLE_LIVE_WRITES 0
#endif

/* Dynamic symbol resolution (provided by libdl in host im.elf process) */
extern void *dlsym(void *handle, const char *symbol);

/* ------------------------------------------------------------------ libObj.so GRM & GraphicsEngine API */
typedef int32_t  (*pfn_grm_get_on_bmp)(void **out_bmp);
typedef int32_t  (*pfn_grm_lock_swap)(void);
typedef int32_t  (*pfn_grm_unlock_swap)(void);
typedef int32_t  (*pfn_grm_bmp_get_fmt)(void *bmp, int32_t *out_fmt);
typedef int32_t  (*pfn_grm_bmp_get_size)(void *bmp, size_t *out_sz);
typedef int32_t  (*pfn_grm_bmp_get_rowpx)(void *bmp, int16_t *out_rowpx);
typedef int32_t  (*pfn_grm_bmp_get_rect)(void *bmp, void **out_rect);
typedef int32_t  (*pfn_grm_bmp_wlock)(void *bmp, int32_t flags, void **out_ptr);
typedef int32_t  (*pfn_grm_bmp_wunlock)(void *bmp);
typedef void    *(*pfn_gfx_get_inst)(void);
typedef uint16_t (*pfn_gfx_get_u16)(void *self);
typedef void     (*pfn_gfx_draw_fb)(void *self);

/* appFw.so read-only getter prototypes */
typedef uint32_t *(*pfn_sysmode_acc)(void);
typedef uint32_t  (*pfn_u32_void)(void);
typedef uint32_t  (*pfn_u32_u32)(uint32_t);
#if HUI_ENABLE_LIVE_WRITES
typedef void      (*pfn_void_u32)(uint32_t);
#endif

typedef struct {
    bool     initialized;
    bool     shutting_down;
    uint64_t appfw_base;
    bool     appfw_guards_ok;

    /* Resolved libObj.so GRM/GraphicsEngine pointers */
    pfn_grm_get_on_bmp    grm_get_on_bmp;
    pfn_grm_lock_swap     grm_lock_swap;
    pfn_grm_unlock_swap   grm_unlock_swap;
    pfn_grm_bmp_get_fmt   grm_bmp_get_fmt;
    pfn_grm_bmp_get_size  grm_bmp_get_size;
    pfn_grm_bmp_get_rowpx grm_bmp_get_rowpx;
    pfn_grm_bmp_get_rect  grm_bmp_get_rect;
    pfn_grm_bmp_wlock     grm_bmp_wlock;
    pfn_grm_bmp_wunlock   grm_bmp_wunlock;
    pfn_gfx_get_inst      gfx_get_inst;
    pfn_gfx_get_u16       gfx_get_w;
    pfn_gfx_get_u16       gfx_get_h;
    pfn_gfx_draw_fb       gfx_draw_fb;

    /* Live detected OSD dimensions (updated on blit, defaults to 1024x682) */
    int osd_w;
    int osd_h;
} a1m2_runtime_t;

/* Static zero-malloc buffers (2.79 MB ARGB8888 framebuffer in BSS) */
static uint32_t       g_fb[HUI_WIDTH * HUI_HEIGHT];
static hui_state_t    g_hui;
static a1m2_runtime_t g_rt;

/* ------------------------------------------------------------------ OSD Blit via libObj.so GRM */
static void a1m2_resolve_grm(a1m2_runtime_t *rt)
{
    rt->grm_get_on_bmp    = (pfn_grm_get_on_bmp)   dlsym(NULL, "GRM_screenGetOnBitmap");
    rt->grm_lock_swap     = (pfn_grm_lock_swap)    dlsym(NULL, "GRM_fbrmLockSwap");
    rt->grm_unlock_swap   = (pfn_grm_unlock_swap)  dlsym(NULL, "GRM_fbrmUnlockSwap");
    rt->grm_bmp_get_fmt   = (pfn_grm_bmp_get_fmt)  dlsym(NULL, "GRM_bitmapGetFormat");
    rt->grm_bmp_get_size  = (pfn_grm_bmp_get_size) dlsym(NULL, "GRM_bitmapGetSize");
    rt->grm_bmp_get_rowpx = (pfn_grm_bmp_get_rowpx)dlsym(NULL, "GRM_bitmapGetRowPixelCount");
    rt->grm_bmp_get_rect  = (pfn_grm_bmp_get_rect) dlsym(NULL, "GRM_bitmapGetRectangle");
    rt->grm_bmp_wlock     = (pfn_grm_bmp_wlock)    dlsym(NULL, "GRM_bitmapWriteLockBits");
    rt->grm_bmp_wunlock   = (pfn_grm_bmp_wunlock)  dlsym(NULL, "GRM_bitmapWriteUnlockBits");
    rt->gfx_get_inst      = (pfn_gfx_get_inst)     dlsym(NULL, "_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv");
    rt->gfx_get_w         = (pfn_gfx_get_u16)      dlsym(NULL, "_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv");
    rt->gfx_get_h         = (pfn_gfx_get_u16)      dlsym(NULL, "_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv");
    rt->gfx_draw_fb       = (pfn_gfx_draw_fb)      dlsym(NULL, "_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv");
    rt->osd_w = HUI_WIDTH;
    rt->osd_h = HUI_HEIGHT;
}

static void a1m2_blit_fb(a1m2_runtime_t *rt, const uint32_t *src_argb)
{
    if (!rt->grm_get_on_bmp || !rt->grm_bmp_wlock || !rt->grm_bmp_wunlock) return;

    void *bmp = NULL;
    if (rt->grm_get_on_bmp(&bmp) != 0 || !bmp) return;

    int dst_w = HUI_WIDTH;
    int dst_h = HUI_HEIGHT;
    int stride_px = HUI_WIDTH;
    size_t bmp_bytes = 0;

    if (rt->gfx_get_inst && rt->gfx_get_w && rt->gfx_get_h) {
        void *eng = rt->gfx_get_inst();
        if (eng) {
            uint16_t fw = rt->gfx_get_w(eng);
            uint16_t fh = rt->gfx_get_h(eng);
            if (fw >= 320 && fw <= 2048 && fh >= 240 && fh <= 1200) {
                dst_w = (int)fw;
                dst_h = (int)fh;
            }
        }
    }
    if (rt->grm_bmp_get_rowpx) {
        int16_t rp = 0;
        if (rt->grm_bmp_get_rowpx(bmp, &rp) == 0 && rp >= dst_w && rp <= 2048) {
            stride_px = (int)rp;
        }
    }
    if (rt->grm_bmp_get_size) {
        rt->grm_bmp_get_size(bmp, &bmp_bytes);
    }

    rt->osd_w = dst_w;
    rt->osd_h = dst_h;

    /* Only blit directly into 32bpp OSD bitmaps (guard against buffer overrun) */
    size_t needed = (size_t)stride_px * (size_t)dst_h * 4u;
    if (bmp_bytes != 0 && bmp_bytes < needed) return;

    if (rt->grm_lock_swap) rt->grm_lock_swap();

    void *dst_raw = NULL;
    if (rt->grm_bmp_wlock(bmp, 0, &dst_raw) == 0 && dst_raw) {
        uint32_t *dst = (uint32_t *)dst_raw;
        if (dst_w == HUI_WIDTH && dst_h == HUI_HEIGHT && stride_px == HUI_WIDTH) {
            for (int i = 0; i < HUI_WIDTH * HUI_HEIGHT; i++) {
                dst[i] = src_argb[i];
            }
        } else {
            /* Clean fixed-point nearest-neighbor resample for scaled OSD planes (e.g. 640x480) */
            for (int y = 0; y < dst_h; y++) {
                int sy = (y * HUI_HEIGHT) / dst_h;
                const uint32_t *srow = src_argb + sy * HUI_WIDTH;
                uint32_t *drow = dst + y * stride_px;
                for (int x = 0; x < dst_w; x++) {
                    int sx = (x * HUI_WIDTH) / dst_w;
                    drow[x] = srow[sx];
                }
            }
        }
        rt->grm_bmp_wunlock(bmp);
    }

    if (rt->grm_unlock_swap) rt->grm_unlock_swap();
    if (rt->gfx_get_inst && rt->gfx_draw_fb) {
        void *eng = rt->gfx_get_inst();
        if (eng) rt->gfx_draw_fb(eng);
    }
}

/* ------------------------------------------------------------------ appFw.so Backend Callbacks */
static void a1m2_sync_from_camera(void *ctx, hui_camera_state_t *out)
{
    a1m2_runtime_t *rt = (a1m2_runtime_t *)ctx;
    if (!rt || !rt->appfw_base || !rt->appfw_guards_ok || !out) return;

    /* System mode (Stills vs Movie) */
    pfn_sysmode_acc fn_sm = (pfn_sysmode_acc)(rt->appfw_base + A1M2_APPFW_SYSTEM_MODE_ACC);
    uint32_t *pmode = fn_sm();
    if (pmode) {
        if (*pmode == A1M2_SYSMODE_MOVIE) out->shoot_mode = HUI_MODE_MOVIE;
        else if (out->shoot_mode == HUI_MODE_MOVIE) out->shoot_mode = HUI_MODE_M;
    }

    /* White balance color temperature (2500..9900K in 100K steps) */
    pfn_u32_void fn_wbt = (pfn_u32_void)(rt->appfw_base + A1M2_APPFW_GET_WB_TEMP);
    uint32_t wb_k = fn_wbt();
    if (wb_k >= 2500u && wb_k <= 9900u) {
        out->wb_kelvin_idx = (int)((wb_k - 2500u + 50u) / 100u);
    }
}

static bool a1m2_apply_setting(void *ctx, hui_setting_id_t setting_id, int value)
{
    a1m2_runtime_t *rt = (a1m2_runtime_t *)ctx;
    if (!rt) return false;

    /* STRICT SAFETY (AGENTS.md): Never invoke storage/format operations from hardware code. */
    if (setting_id == HUI_SET_STORAGE_INFO) return false;

#if HUI_ENABLE_LIVE_WRITES
    if (rt->appfw_base && rt->appfw_guards_ok) {
        switch (setting_id) {
            case HUI_SET_WB_KELVIN: {
                uint32_t kelvin = (uint32_t)(2500 + value * 100);
                pfn_void_u32 fn = (pfn_void_u32)(rt->appfw_base + A1M2_APPFW_SET_WB_TEMP);
                fn(kelvin);
                return true;
            }
            case HUI_SET_CREATIVE_LOOK: {
                pfn_void_u32 fn = (pfn_void_u32)(rt->appfw_base + A1M2_APPFW_SET_CREATIVE_LOOK);
                fn((uint32_t)value);
                return true;
            }
            default:
                break;
        }
    }
#else
    (void)value;
#endif
    return true; /* Shadow state accepted */
}

static void a1m2_on_overlay_toggle(void *ctx, bool open)
{
    a1m2_runtime_t *rt = (a1m2_runtime_t *)ctx;
    if (!rt) return;
    if (!open && rt->gfx_get_inst && rt->gfx_draw_fb) {
        /* Prompt Sony's GraphicsEngine to repaint stock UI when HUI closes */
        void *eng = rt->gfx_get_inst();
        if (eng) rt->gfx_draw_fb(eng);
    }
}

static void a1m2_on_exit_to_stock(void *ctx)
{
    a1m2_on_overlay_toggle(ctx, false);
}

/* ------------------------------------------------------------------ Runtime Initialization */
__attribute__((visibility("default")))
void hui_a1m2_init(uint64_t appfw_base)
{
    if (g_rt.initialized) return;
    g_rt.appfw_base = appfw_base;
    g_rt.shutting_down = false;
    g_rt.appfw_guards_ok = false;

    if (appfw_base != 0) {
        const volatile uint32_t *g = (const volatile uint32_t *)(appfw_base + A1M2_APPFW_GET_ISO_SENSITIVITY);
        if (g[0] == A1M2_APPFW_GET_ISO_GUARD_W0 && g[1] == A1M2_APPFW_GET_ISO_GUARD_W1 &&
            g[2] == A1M2_APPFW_GET_ISO_GUARD_W2 && g[3] == A1M2_APPFW_GET_ISO_GUARD_W3) {
            g_rt.appfw_guards_ok = true;
        }
    }

    a1m2_resolve_grm(&g_rt);

    hui_camera_backend_t be;
    be.ctx               = &g_rt;
    be.sync_from_camera  = a1m2_sync_from_camera;
    be.apply_setting     = a1m2_apply_setting;
    be.on_overlay_toggle = a1m2_on_overlay_toggle;
    be.on_exit_to_stock  = a1m2_on_exit_to_stock;

    hui_state_init(&g_hui, &be);
    g_hui.overlay_open = false;
    g_rt.initialized = true;
}

__attribute__((visibility("default")))
void hui_a1m2_shutdown(void)
{
    g_rt.shutting_down = true;
    if (g_rt.initialized && g_hui.overlay_open) {
        hui_state_set_overlay(&g_hui, false);
    }
}

/* ------------------------------------------------------------------ Input Event Entry (called from cave trampoline) */
static hui_event_t translate_ds_event(const uint8_t *raw)
{
    hui_event_t ev;
    ev.type = HUI_EVT_NONE;
    ev.x = 0;
    ev.y = 0;

    uint32_t code = *(const uint32_t *)(raw + A1M2_DSEVENT_OFF_EVENT_ID);
    int32_t tx = *(const int32_t *)(raw + A1M2_DSEVENT_OFF_TOUCH_X);
    int32_t ty = *(const int32_t *)(raw + A1M2_DSEVENT_OFF_TOUCH_Y);

    /* Scale touch coordinates if OSD plane differs from 1024x682 */
    if (g_rt.osd_w > 0 && g_rt.osd_h > 0 && (g_rt.osd_w != HUI_WIDTH || g_rt.osd_h != HUI_HEIGHT)) {
        tx = (tx * HUI_WIDTH) / g_rt.osd_w;
        ty = (ty * HUI_HEIGHT) / g_rt.osd_h;
    }

    switch (code) {
        case A1M2_EV_TOUCH_PRESS:      ev.type = HUI_EVT_TOUCH_DOWN; ev.x = tx; ev.y = ty; break;
        case A1M2_EV_TOUCH_MOVE:       ev.type = HUI_EVT_TOUCH_MOVE; ev.x = tx; ev.y = ty; break;
        case A1M2_EV_TOUCH_RELEASE:    ev.type = HUI_EVT_TOUCH_UP;   ev.x = tx; ev.y = ty; break;

        case A1M2_EV_KEY_MENU_ON:      ev.type = HUI_EVT_BTN_MENU;   break;
        case A1M2_EV_KEY_UP_ON:
        case A1M2_EV_KEY_UP_REPEAT:
        case A1M2_EV_JOY_UP_ON:        ev.type = HUI_EVT_BTN_UP;     break;
        case A1M2_EV_KEY_DOWN_ON:
        case A1M2_EV_KEY_DOWN_REPEAT:
        case A1M2_EV_JOY_DOWN_ON:      ev.type = HUI_EVT_BTN_DOWN;   break;
        case A1M2_EV_KEY_LEFT_ON:
        case A1M2_EV_KEY_LEFT_REPEAT:
        case A1M2_EV_JOY_LEFT_ON:      ev.type = HUI_EVT_BTN_LEFT;   break;
        case A1M2_EV_KEY_RIGHT_ON:
        case A1M2_EV_KEY_RIGHT_REPEAT:
        case A1M2_EV_JOY_RIGHT_ON:     ev.type = HUI_EVT_BTN_RIGHT;  break;
        case A1M2_EV_KEY_ENTER_ON:
        case A1M2_EV_JOY_ENTER_ON:     ev.type = HUI_EVT_BTN_CENTER; break;
        case A1M2_EV_KEY_FN_ON:        ev.type = HUI_EVT_BTN_FN;     break;
        case A1M2_EV_KEY_DELETE_ON:    ev.type = HUI_EVT_BTN_TRASH;  break;
        case A1M2_EV_KEY_C1_ON:        ev.type = HUI_EVT_BTN_C1;     break;
        case A1M2_EV_KEY_C2_ON:        ev.type = HUI_EVT_BTN_C2;     break;
        case A1M2_EV_KEY_C3_ON:        ev.type = HUI_EVT_BTN_C3;     break;
        case A1M2_EV_KEY_C4_ON:        ev.type = HUI_EVT_BTN_C4;     break;

        case A1M2_EV_FRONT_DIAL_RIGHT:
        case A1M2_EV_WHEEL_RIGHT:      ev.type = HUI_EVT_DIAL_FRONT_CW;  break;
        case A1M2_EV_FRONT_DIAL_LEFT:
        case A1M2_EV_WHEEL_LEFT:       ev.type = HUI_EVT_DIAL_FRONT_CCW; break;
        case A1M2_EV_REAR_DIAL_RIGHT:
        case A1M2_EV_REAR_DIAL_L_RIGHT:ev.type = HUI_EVT_DIAL_REAR_CW;   break;
        case A1M2_EV_REAR_DIAL_LEFT:
        case A1M2_EV_REAR_DIAL_L_LEFT: ev.type = HUI_EVT_DIAL_REAR_CCW;  break;
        default: break;
    }
    return ev;
}

/*
 * Called by the appFw.so cave trampoline on every process_input_event().
 * Returns 1 if HUI consumed the event (trampoline overwrites ds_event+8 with NOOP),
 * or 0 to pass through untouched to Sony's stock firmware.
 */
__attribute__((visibility("default")))
int hui_a1m2_on_input_event(void *ds_event)
{
    if (!ds_event || g_rt.shutting_down) return 0;
    if (!g_rt.initialized) hui_a1m2_init(0);

    hui_event_t ev = translate_ds_event((const uint8_t *)ds_event);
    if (ev.type == HUI_EVT_NONE) {
        /* When overlay is open, still swallow unrecognized key/touch noise so stock UI never moves */
        return g_hui.overlay_open ? 1 : 0;
    }

    bool consumed = hui_handle_event(&g_hui, ev);
    if (consumed && g_hui.overlay_open && g_hui.dirty) {
        hui_render(&g_hui, g_fb);
        g_hui.dirty = false;
        a1m2_blit_fb(&g_rt, g_fb);
    }
    return consumed ? 1 : 0;
}
