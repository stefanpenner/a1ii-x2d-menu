#ifndef HUI_BACKEND_H
#define HUI_BACKEND_H

#include "hui_types.h"

/*
 * Camera Backend Interface
 *
 * Implemented by:
 *   1. Native macOS simulator (mock camera state + debug logging)
 *   2. Sony A1 II AArch64 runtime bridge (reads/writes camera properties safely)
 *
 * All callbacks are optional (NULL checks are performed by HUI core).
 */
typedef struct {
    void *ctx;

    /* Pull latest camera telemetry & settings into HUI state (called on open/sync). */
    void (*sync_from_camera)(void *ctx, hui_camera_state_t *out_state);

    /* Apply a single modified setting to the camera. Returns true if accepted. */
    bool (*apply_setting)(void *ctx, hui_setting_id_t setting_id, int value);

    /* Notify backend when HUI overlay is opened (true) or closed (false). */
    void (*on_overlay_toggle)(void *ctx, bool open);

    /* Called when user explicitly activates "RETURN TO STOCK SONY UI". */
    void (*on_exit_to_stock)(void *ctx);
} hui_camera_backend_t;

#endif /* HUI_BACKEND_H */
