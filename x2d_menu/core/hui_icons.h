#ifndef HUI_ICONS_H
#define HUI_ICONS_H

#include "hui_gfx.h"

typedef enum {
    HUI_ICON_CONTROL = 0,
    HUI_ICON_CAPTURE,
    HUI_ICON_FOCUS,
    HUI_ICON_VIDEO,
    HUI_ICON_SYSTEM,
    HUI_ICON_SHUTTER,
    HUI_ICON_APERTURE,
    HUI_ICON_ISO,
    HUI_ICON_EV,
    HUI_ICON_WB,
    HUI_ICON_IBIS,
    HUI_ICON_LOCK,
    HUI_ICON_EXIT,
    HUI_ICON_CLOSE,
    HUI_ICON_CHECK,
    HUI_ICON_BACK,
    HUI_ICON_SEARCH,
    HUI_ICON_AUDIO,
    HUI_ICON_PROFILES
} hui_icon_id_t;

/* Draw a clean vector icon centered at (cx, cy) within size x size px */
void hui_draw_icon(hui_surface_t *s, hui_icon_id_t id, int cx, int cy, int size, uint32_t color);

/* Dedicated telemetry vector widgets (palette-aware + default wrappers) */
void hui_draw_battery_icon_pal(hui_surface_t *s, int x, int y, int pct, const hui_theme_colors_t *pal);
void hui_draw_card_badge_pal(hui_surface_t *s, int x, int y, int slot_num, int rem_count,
                             bool inserted, const hui_theme_colors_t *pal);
void hui_draw_toggle_pill_pal(hui_surface_t *s, int x, int y, bool on, const hui_theme_colors_t *pal);

void hui_draw_battery_icon(hui_surface_t *s, int x, int y, int pct);
void hui_draw_card_badge(hui_surface_t *s, int x, int y, int slot_num, int rem_count, bool inserted);
void hui_draw_toggle_pill(hui_surface_t *s, int x, int y, bool on);

#endif /* HUI_ICONS_H */
