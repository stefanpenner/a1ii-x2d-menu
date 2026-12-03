#ifndef HUI_STATE_H
#define HUI_STATE_H

#include "hui_types.h"
#include "hui_backend.h"

/* Maximum number of quick presets in a scale picker */
#define HUI_MAX_PRESETS 6

/* UI runtime state (zero heap allocation — static or caller-owned struct) */
typedef struct {
    bool                 overlay_open;
    bool                 dirty;         /* Framebuffer needs re-render */

    hui_tab_t            active_tab;
    int                  focused_tile;  /* 0..5 for tiles, 6 = System "Return to Stock" button */
    int                  pressed_tile;  /* -1 if none */

    /* Active modal / picker state */
    hui_modal_t          modal;
    hui_setting_id_t     picker_setting;
    int                  picker_focus;  /* Focused option index inside option picker */
    bool                 dragging_scale;
    int                  drag_start_x;
    int                  drag_start_val;
    int                  drag_px_accum; /* Sub-step pixel offset for smooth scale feel */

    /* Camera settings & telemetry */
    hui_camera_state_t   cam;

    /* Backend hooks */
    hui_camera_backend_t backend;
} hui_state_t;

typedef struct {
    const char *title;
    const char *desc;
} hui_option_item_t;

typedef struct {
    const char *label;
    int         value_idx;
} hui_preset_item_t;

/* Lifecycle */
void hui_state_init(hui_state_t *st, const hui_camera_backend_t *backend);
void hui_state_sync_from_backend(hui_state_t *st);
void hui_state_set_overlay(hui_state_t *st, bool open);

/* Layout & tab mapping */
hui_setting_id_t hui_tab_tile_setting(hui_tab_t tab, int tile_idx);
const char      *hui_tab_name(hui_tab_t tab);
const char      *hui_setting_title(hui_setting_id_t id);
const char      *hui_setting_short_hint(hui_setting_id_t id);
bool             hui_setting_is_scale(hui_setting_id_t id);
bool             hui_setting_is_toggle(hui_setting_id_t id);

/* Value accessors & mutation (automatically notifies backend) */
int  hui_setting_count(hui_setting_id_t id);
int  hui_setting_get(const hui_state_t *st, hui_setting_id_t id);
bool hui_setting_set(hui_state_t *st, hui_setting_id_t id, int value);
bool hui_setting_step(hui_state_t *st, hui_setting_id_t id, int delta);

/* Formatting helpers (freestanding, safe bounded output) */
void hui_setting_format_value(const hui_state_t *st, hui_setting_id_t id, char *out, int cap);
void hui_setting_format_sublabel(const hui_state_t *st, hui_setting_id_t id, char *out, int cap);
void hui_setting_format_index(hui_setting_id_t id, int idx, char *out, int cap);

/* Option list & preset metadata for pickers */
int  hui_setting_get_options(hui_setting_id_t id, hui_option_item_t *out_items, int max_items);
int  hui_setting_get_presets(hui_setting_id_t id, hui_preset_item_t *out_presets, int max_presets);
int  hui_setting_major_stride(hui_setting_id_t id);

/* Shoot mode string */
const char *hui_shoot_mode_str(hui_shoot_mode_t m);

/* Safe freestanding string utilities */
void hui_str_copy(char *dst, int cap, const char *src);
void hui_str_cat(char *dst, int cap, const char *src);
void hui_int_to_str(int val, char *out, int cap);

#endif /* HUI_STATE_H */
