#ifndef HUI_RENDER_H
#define HUI_RENDER_H

#include "hui_state.h"
#include "hui_gfx.h"

/* Render complete HUI frame into caller-supplied 640x480 framebuffer (ARGB8888 or RGBA4444) */
void hui_render(const hui_state_t *st, hui_pixel_t *fb);

/* Render only the portion of the HUI frame intersecting dirty_r (bit-exact with full hui_render) */
void hui_render_clipped(const hui_state_t *st, hui_pixel_t *fb, hui_rect_t dirty_r);

/* Render L0 Live View HUD overlay (Full / Minimal / Clean + Zero-Chrome Speed-Edit Plate) */
void hui_render_l0_hud(const hui_state_t *st, hui_pixel_t *fb);

/* Shared Persistent 42px Flush Top Command Bar Geometry */
hui_rect_t hui_layout_mode_mr_btn(const hui_state_t *st);
hui_rect_t hui_layout_risk_pill(const hui_state_t *st, int idx);
hui_rect_t hui_layout_find_btn(void);
hui_rect_t hui_layout_ibis_btn(void);
hui_rect_t hui_layout_cards_btn(void);
hui_rect_t hui_layout_close_btn(void);

/* L0 Bottom Interactive Exposure Ribbon (0..5 = exposure cells, 6 = MENU cell) */
hui_rect_t hui_layout_l0_ribbon_pill(int idx);
hui_rect_t hui_layout_l0_speed_plate(void);
hui_rect_t hui_layout_l0_speed_fader(void);

/* L1 Top Calm Context Bar & Permanent 5-Tab Bottom Spatial Rail */
hui_rect_t hui_layout_dock_tab(int tab_idx); /* 0=Control, 1=Capture, 2=Focus, 3=Video, 4=System */
hui_rect_t hui_layout_hub_card(int idx);     /* Legacy 2x2 hub helper */
hui_rect_t hui_layout_tile(hui_tab_t tab, int tile_idx);
hui_rect_t hui_layout_system_exit_btn(void);

/* L2 Picker Header & Scale Geometry */
hui_rect_t hui_layout_picker_back_btn(void);
hui_rect_t hui_layout_picker_more_btn(void);
hui_rect_t hui_layout_picker_done_btn(void);
hui_rect_t hui_layout_picker_scale_track(void);
hui_rect_t hui_layout_picker_minus_btn(void);
hui_rect_t hui_layout_picker_plus_btn(void);
hui_rect_t hui_layout_picker_preset_btn(int idx, int count);
hui_rect_t hui_layout_picker_inline_btn(int idx, int count);

/* L2 White Balance Split 2-View (TEMP | Giant 2D TINT) Geometry */
hui_rect_t hui_layout_wb_scale_track(void);
hui_rect_t hui_layout_wb_minus_btn(void);
hui_rect_t hui_layout_wb_plus_btn(void);
hui_rect_t hui_layout_wb_preset_btn(int idx, int count);
hui_rect_t hui_layout_wb_mode_card(void);
hui_rect_t hui_layout_wb_tint_card(void);
hui_rect_t hui_layout_wb_tint_pad(void);
hui_rect_t hui_layout_wb_tint_reset_btn(void);
hui_rect_t hui_layout_wb_tint_awb_btn(void);
hui_rect_t hui_layout_wb_tint_back_btn(void);
hui_rect_t hui_layout_picker_wb_mode_btn(int idx, int count);
hui_rect_t hui_layout_wb_awb_prio_btn(int idx);

/* L2 Option Grid & Read-Only Storage Geometry */
hui_rect_t hui_layout_picker_option_card(int idx, int count, bool has_inline);
hui_rect_t hui_layout_storage_routing_btn(void);

/* L3 Pro Drill-In 3-Column Swiss Typographic Table Geometry */
hui_rect_t hui_layout_l3_breadcrumb_btn(void);
hui_rect_t hui_layout_l3_card(int idx, int count);
hui_rect_t hui_layout_l3_ctrl_col(int idx, int count);
bool       hui_l3_use_segmented(hui_setting_id_t sid, int box_w);

/* Quick Profiles (MR1-MR4) Geometry */
hui_rect_t hui_layout_profile_mode_btn(int idx);
hui_rect_t hui_layout_profile_card(int idx);

/* FIND Plain-English Quick-Jump Index Geometry */
hui_rect_t hui_layout_find_cat_tab(int idx);
hui_rect_t hui_layout_find_card(int idx);

/* Pixel spacing between ticks in scale picker */
int hui_layout_scale_step_px(hui_setting_id_t id);

#endif /* HUI_RENDER_H */
