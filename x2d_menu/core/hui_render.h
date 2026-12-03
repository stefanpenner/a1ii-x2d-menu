#ifndef HUI_RENDER_H
#define HUI_RENDER_H

#include "hui_state.h"
#include "hui_gfx.h"

/* Render complete HUI frame into caller-supplied 1024x682 ARGB8888 buffer */
void hui_render(const hui_state_t *st, uint32_t *fb_argb8888);

/* Shared layout geometry (used by both hui_render.c and hui_input.c) */
hui_rect_t hui_layout_close_btn(void);
hui_rect_t hui_layout_dock_tab(int tab_idx);
hui_rect_t hui_layout_tile(hui_tab_t tab, int tile_idx);
hui_rect_t hui_layout_system_exit_btn(void);

/* Picker layout geometry */
hui_rect_t hui_layout_picker_back_btn(void);
hui_rect_t hui_layout_picker_done_btn(void);
hui_rect_t hui_layout_picker_scale_track(void);
hui_rect_t hui_layout_picker_minus_btn(void);
hui_rect_t hui_layout_picker_plus_btn(void);
hui_rect_t hui_layout_picker_preset_btn(int idx, int count);
hui_rect_t hui_layout_picker_wb_mode_btn(int idx, int count);
hui_rect_t hui_layout_picker_option_card(int idx, int count);

/* Pixel spacing between ticks in scale picker */
int hui_layout_scale_step_px(hui_setting_id_t id);

#endif /* HUI_RENDER_H */
