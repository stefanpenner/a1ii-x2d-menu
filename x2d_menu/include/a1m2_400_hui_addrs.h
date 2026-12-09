/*
 * a1m2_400_hui_addrs.h — Verified A1 II (ILCE-1M2) Firmware 4.00 Address & Event Map
 *
 * Every address, event ID, struct offset, and stock guard byte marked [VERIFIED_IN_ELF]
 * has been verified byte-for-byte against the extracted A1 II 4.00 firmware binaries:
 *   - nflasha15/lib/appFw.so  (94,665,016 bytes, SHA-256 d04cc70b41382a14...)
 *   - nflasha15/lib/libObj.so ( 2,893,088 bytes, SHA-256 9e5dd2479083304f...)
 *
 * Items marked [NEEDS_LIVE_RECON] must be confirmed by running the strictly read-only
 * libJit_a1m2_hui_recon.so probe on physical A1 II 4.00 hardware before enabling live writes.
 *
 * SAFETY (AGENTS.md):
 *   - RAM-only USB service mode ONLY.
 *   - NEVER touch flash, /etc/ld.so.preload, /setting/, Backup.bin, or format tools.
 *   - NEVER call Backup_write* from any camera-side code.
 */
#ifndef A1M2_400_HUI_ADDRS_H
#define A1M2_400_HUI_ADDRS_H

#include <stdint.h>

/* ============================================================================
 * 1. Binary Identity & Segment Geometry [VERIFIED_IN_ELF]
 * ========================================================================== */
#define A1M2_FW_VERSION_STR          "4.00"
#define A1M2_MODEL_STR               "ILCE-1M2"
#define A1M2_APPFW_SIZE              94665016UL
#define A1M2_APPFW_SHA256_PREFIX     "d04cc70b41382a14"
#define A1M2_LIBOBJ_SIZE             2893088UL
#define A1M2_LIBOBJ_SHA256_PREFIX    "9e5dd2479083304f"

/* appFw.so segment 0 (r-x) zero tail cave — 1,872 bytes available */
#define A1M2_APPFW_SEG0_END          0x04D0D8A5UL  /* p_filesz == p_memsz [VERIFIED_IN_ELF] */
#define A1M2_APPFW_CAVE_START        0x04D0D8B0UL  /* 16-byte aligned zero tail [VERIFIED_IN_ELF] */
#define A1M2_APPFW_CAVE_END          0x04D0E000UL  /* page end; seg1 starts at 0x4d0e780 */
#define A1M2_APPFW_CAVE_BYTES        (A1M2_APPFW_CAVE_END - A1M2_APPFW_CAVE_START) /* 1872 */
#define A1M2_APPFW_SEG1_DELTA        0x00010000UL  /* va - file_off for segment 1 */

/* ============================================================================
 * 2. Core Hook & Trampoline Anchors in appFw.so [VERIFIED_IN_ELF]
 * ========================================================================== */
/* presenter_controller_manager::process_input_event(const ds_event&, bool, bool) */
#define A1M2_APPFW_PROCESS_INPUT_EVENT   0x01D22164UL
#define A1M2_APPFW_PROCESS_INPUT_BACK    0x01D22168UL
/* Stock instruction at 0x1d22164: `sub sp, sp, #0x480` = 0xD11203FF (LE: ff 03 12 d1) */
#define A1M2_APPFW_HOOK_STOCK_INSN       0xD11203FFU
/* Stock 16-byte prologue guard at 0x1d22164..0x1d22173:
 *   sub sp, sp, #0x480
 *   stp x29, x30, [sp, #-0x60]!
 *   mov x29, sp
 *   stp x19, x20, [sp, #0x10] */
#define A1M2_APPFW_HOOK_GUARD_W0         0xD11203FFU
#define A1M2_APPFW_HOOK_GUARD_W1         0xA9BA7BFDU
#define A1M2_APPFW_HOOK_GUARD_W2         0x910003FDU
#define A1M2_APPFW_HOOK_GUARD_W3         0xA90153F3U

/* Branch instruction `b 0x4d0d8b0` from 0x1d22164:
 * delta = (0x4d0d8b0 - 0x1d22164) >> 2 = 0x2feb74c >> 2 = 0xbfaDD3
 * encoding: 0x14000000 | 0x00bfadd3 = 0x14BFADD3 */
#define A1M2_APPFW_HOOK_BRANCH_TO_CAVE   0x14BFADD3U

/* Raw hardware touchscreen entrypoints in appFw.so (pre-WidgetSystem) [VERIFIED_IN_ELF]
 * Called from 0x168462c/0x1684634/0x1684544 with (w0=finger, w1=x, w2=y) in 640x480 space.
 * Returning 0 skips WidgetSystem::processEvent() cleanly (zero touch bleed-through). */
#define A1M2_APPFW_TOUCH_PRESS           0x01681BF8UL
#define A1M2_APPFW_TOUCH_PRESS_BACK      0x01681BFCUL
#define A1M2_APPFW_TOUCH_PRESS_STOCK     0xA9B77BFDU  /* stp x29, x30, [sp, #-0x90]! */
#define A1M2_APPFW_TOUCH_PRESS_W1        0x910003FDU  /* mov x29, sp */
#define A1M2_APPFW_TOUCH_PRESS_BRANCH    0x14DA2F56U  /* b 0x4d0d950 (cave + 0xA0) */

#define A1M2_APPFW_TOUCH_MOVE            0x01681E90UL
#define A1M2_APPFW_TOUCH_MOVE_BACK       0x01681E94UL
#define A1M2_APPFW_TOUCH_MOVE_STOCK      0xA9BA7BFDU  /* stp x29, x30, [sp, #-0x60]! */
#define A1M2_APPFW_TOUCH_MOVE_W1         0x93407C00U  /* sxtw x0, w0 */
#define A1M2_APPFW_TOUCH_MOVE_BRANCH     0x14DA2EB8U  /* b 0x4d0d970 (cave + 0xC0) */

#define A1M2_APPFW_TOUCH_RELEASE         0x01681FA4UL
#define A1M2_APPFW_TOUCH_RELEASE_BACK    0x01681FA8UL
#define A1M2_APPFW_TOUCH_RELEASE_STOCK   0xA9B97BFDU  /* stp x29, x30, [sp, #-0x70]! */
#define A1M2_APPFW_TOUCH_RELEASE_W1      0x93407C00U  /* sxtw x0, w0 */
#define A1M2_APPFW_TOUCH_RELEASE_BRANCH  0x14DA2E7BU  /* b 0x4d0d990 (cave + 0xE0) */

/* PLT & utility anchors in appFw.so [VERIFIED_IN_ELF] */
#define A1M2_APPFW_DLSYM_PLT             0x0155FE80UL  /* JUMP_SLOT GOT 0x56d6ba8 */
#define A1M2_APPFW_SYSTEM_MODE_ACC       0x0268EB3CUL  /* returns &model_data[+0xd508] */
#define A1M2_APPFW_MODEL_DATA_BASE       0x0791C488UL  /* static model_data singleton VA */
#define A1M2_APPFW_MODEL_DATA_LOCK       0x02BC06B4UL  /* RAII lock helper (seen in get_iso_sensitivity) */
#define A1M2_APPFW_MODEL_DATA_UNLOCK     0x02BC02C0UL  /* RAII unlock helper (seen in got_convert_touch_event) */
#define A1M2_APPFW_VDF_SET_YUV_LAYOUT    0x0317926CUL  /* layout wrapper (calls detail 0x31a5650) */

/* System mode enum values (at *system_mode_acc()) [INFERRED_FROM_A7IV_NEEDS_RECON] */
#define A1M2_SYSMODE_STILLS              2U
#define A1M2_SYSMODE_MOVIE               3U
#define A1M2_SYSMODE_PLAYBACK            4U

/* ============================================================================
 * 3. ds_event Struct Layout (passed as x1 = const ds_event& to process_input_event)
 *    [VERIFIED_IN_ELF via 0x1684660, 0x16c0054..0x16c0138, 0x1d2218c..0x1d222c4]
 * ========================================================================== */
#define A1M2_DSEVENT_SIZE                0x178U
#define A1M2_DSEVENT_OFF_CATEGORY        0x00U  /* uint32_t: 0=key/dial, 5=touch/converted */
#define A1M2_DSEVENT_OFF_EVENT_ID        0x08U  /* uint32_t: EVENT_* code */
#define A1M2_DSEVENT_OFF_WIDGET_ID       0x0CU  /* int32_t: widget id (touch) */
#define A1M2_DSEVENT_OFF_WIDGET_NAME     0x10U  /* const char*: widget name ptr (touch) */
#define A1M2_DSEVENT_OFF_PARAM           0x18U  /* int32_t: event param */
#define A1M2_DSEVENT_OFF_TOUCH_X         0x20U  /* int32_t: touch X coordinate (from ldrsh) */
#define A1M2_DSEVENT_OFF_TOUCH_Y         0x24U  /* int32_t: touch Y coordinate (from ldrsh) */
#define A1M2_DSEVENT_OFF_RAW_EVENT_ID    0x34U  /* uint32_t: raw event code */

/* ============================================================================
 * 4. Input Event IDs in appFw.so [VERIFIED_IN_ELF from table 0x5389358..0x5390700]
 * ========================================================================== */
/* Swallow / No-op event codes */
#define A1M2_EV_NONE                     0x20000001U  /* early-exit sentinel at 0x1d22268 */
#define A1M2_EV_NOOP_NOT_SET             0x020F00BCU  /* EVENT_FUNC_CUSTOM_NOT_SET_ON (proven on A7IV) */

/* Touch events (table 0x5390638..0x53906f8) */
#define A1M2_EV_TOUCH_PRESS              0x03010000U  /* EVENT_TOUCH_PRESS */
#define A1M2_EV_TOUCH_MOVE               0x03010001U  /* EVENT_TOUCH_MOVE */
#define A1M2_EV_TOUCH_RELEASE            0x03010002U  /* EVENT_TOUCH_RELEASE */
#define A1M2_EV_TOUCH_FLICK              0x03010003U  /* EVENT_TOUCH_FLICK */
#define A1M2_EV_TOUCH_LONG_PRESS         0x03010004U  /* EVENT_TOUCH_LONG_PRESS */
#define A1M2_EV_TOUCH_DOUBLE_TAP         0x03010006U  /* EVENT_TOUCH_DOUBLE_TAP */

/* D-Pad & Center (table 0x5389358..0x5389458) */
#define A1M2_EV_KEY_UP_ON                0x02010000U  /* EVENT_INPUT_TACT_UP_ON */
#define A1M2_EV_KEY_UP_REPEAT            0x02010002U  /* EVENT_INPUT_TACT_UP_REPEAT */
#define A1M2_EV_KEY_DOWN_ON              0x02010003U  /* EVENT_INPUT_TACT_DOWN_ON */
#define A1M2_EV_KEY_DOWN_REPEAT          0x02010005U  /* EVENT_INPUT_TACT_DOWN_REPEAT */
#define A1M2_EV_KEY_LEFT_ON              0x02010006U  /* EVENT_INPUT_TACT_LEFT_ON */
#define A1M2_EV_KEY_LEFT_REPEAT          0x02010008U  /* EVENT_INPUT_TACT_LEFT_REPEAT */
#define A1M2_EV_KEY_RIGHT_ON             0x02010009U  /* EVENT_INPUT_TACT_RIGHT_ON */
#define A1M2_EV_KEY_RIGHT_REPEAT         0x0201000BU  /* EVENT_INPUT_TACT_RIGHT_REPEAT */
#define A1M2_EV_KEY_ENTER_ON             0x0201000CU  /* EVENT_INPUT_TACT_ENTER_ON (Center) */
#define A1M2_EV_KEY_MENU_ON              0x0201000FU  /* EVENT_INPUT_TACT_MENU_ON */
#define A1M2_EV_KEY_MENU_OFF             0x02010010U  /* EVENT_INPUT_TACT_MENU_OFF */
#define A1M2_EV_KEY_MENU_LONG            0x020F0008U  /* EVENT_INPUT_TACT_MENU_LONG_PRESS */

/* Multi-Selector (Joystick) */
#define A1M2_EV_JOY_UP_ON                0x02010011U  /* EVENT_INPUT_TACT_MULTI_SELECTOR_UP_ON */
#define A1M2_EV_JOY_DOWN_ON              0x02010014U  /* EVENT_INPUT_TACT_MULTI_SELECTOR_DOWN_ON */
#define A1M2_EV_JOY_LEFT_ON              0x02010017U  /* EVENT_INPUT_TACT_MULTI_SELECTOR_LEFT_ON */
#define A1M2_EV_JOY_RIGHT_ON             0x0201001AU  /* EVENT_INPUT_TACT_MULTI_SELECTOR_RIGHT_ON */
#define A1M2_EV_JOY_ENTER_ON             0x0201001DU  /* EVENT_INPUT_TACT_MULTI_SELECTOR_ENTER_ON */

/* Function / Playback / Trash / Custom Buttons */
#define A1M2_EV_KEY_FN_ON                0x02020000U  /* EVENT_INPUT_TACT_FN_ON */
#define A1M2_EV_KEY_PLAY_ON              0x02020003U  /* EVENT_INPUT_TACT_PLAY_ON */
#define A1M2_EV_KEY_DELETE_ON            0x02030000U  /* EVENT_INPUT_TACT_DELETE_ON (Trash/Back) */
#define A1M2_EV_KEY_C1_ON                0x02150000U  /* EVENT_INPUT_KEY_TACT_CUSTOM_ON */
#define A1M2_EV_KEY_C2_ON                0x02150003U  /* EVENT_INPUT_KEY_TACT_CUSTOM2_ON */
#define A1M2_EV_KEY_C3_ON                0x02150006U  /* EVENT_INPUT_KEY_TACT_CUSTOM3_ON */
#define A1M2_EV_KEY_C4_ON                0x02150009U  /* EVENT_INPUT_KEY_TACT_CUSTOM5_ON (no CUSTOM4) */
#define A1M2_EV_KEY_C5_ON                0x0215000CU  /* EVENT_INPUT_KEY_TACT_CUSTOM6_ON */

/* Physical Dials & Control Wheel (table 0x53896b8..0x5389728) */
#define A1M2_EV_WHEEL_RIGHT              0x02050000U  /* Control Wheel CW */
#define A1M2_EV_WHEEL_LEFT               0x02050001U  /* Control Wheel CCW */
#define A1M2_EV_FRONT_DIAL_RIGHT         0x02050002U  /* EVENT_INPUT_OTHER_WHEEL2_RIGHT (Front Dial) */
#define A1M2_EV_FRONT_DIAL_LEFT          0x02050003U  /* EVENT_INPUT_OTHER_WHEEL2_LEFT */
#define A1M2_EV_REAR_DIAL_RIGHT          0x02050004U  /* EVENT_INPUT_OTHER_WHEEL3_RIGHT (Rear Dial) */
#define A1M2_EV_REAR_DIAL_LEFT           0x02050005U  /* EVENT_INPUT_OTHER_WHEEL3_LEFT */
#define A1M2_EV_REAR_DIAL_L_RIGHT        0x02050006U  /* EVENT_INPUT_OTHER_WHEEL2_SUB_RIGHT (Rear Dial L/EV) */
#define A1M2_EV_REAR_DIAL_L_LEFT         0x02050007U  /* EVENT_INPUT_OTHER_WHEEL2_SUB_LEFT */

/* ============================================================================
 * 5. Display / OSD 2D Surface APIs (Exported by libObj.so, resolved via dlsym)
 *    [VERIFIED_IN_ELF in libObj.so]
 * ========================================================================== */
#define A1M2_LCD_WIDTH                   1024U
#define A1M2_LCD_HEIGHT                  682U
/* Live hardware OSD bitmap plane dimensions & pixel formats (libObj.so GRM) */
#define A1M2_OSD_PLANE_WIDTH             640U
#define A1M2_OSD_PLANE_HEIGHT            480U
#define A1M2_BMP_FMT_RGBA4444            1     /* 16bpp packed RGBA4444 (hardware OSD mode A) */
#define A1M2_BMP_FMT_RGBA8888            2     /* 32bpp RGBA8888 (hardware OSD mode B) */

/* libObj.so relative offsets (also exported in .dynsym for dlsym(RTLD_DEFAULT, name)) */
#define A1M2_LIBOBJ_GRM_SCREEN_GET_ON_BMP     0x000F5314UL  /* int GRM_screenGetOnBitmap(void **out_bmp) */
#define A1M2_LIBOBJ_GRM_SCREEN_IS_DIRTY       0x000F52B0UL  /* int GRM_screenIsDirty(uint8_t *out_dirty) */
#define A1M2_LIBOBJ_GRM_FBRM_LOCK_SWAP        0x000F53B8UL  /* int GRM_fbrmLockSwap(void) */
#define A1M2_LIBOBJ_GRM_FBRM_UNLOCK_SWAP      0x000F53D4UL  /* int GRM_fbrmUnlockSwap(void) */
#define A1M2_LIBOBJ_GRM_BMP_GET_FORMAT        0x000FD0D0UL  /* int GRM_bitmapGetFormat(void *bmp, int *fmt) */
#define A1M2_LIBOBJ_GRM_BMP_GET_SIZE          0x000FD0BCUL  /* int GRM_bitmapGetSize(void *bmp, size_t *sz) */
#define A1M2_LIBOBJ_GRM_BMP_GET_ROW_PIXELS    0x000FD32CUL  /* int GRM_bitmapGetRowPixelCount(void *bmp, int16_t *w) */
#define A1M2_LIBOBJ_GRM_BMP_GET_RECT          0x000FD018UL  /* int GRM_bitmapGetRectangle(void *bmp, void **rect) */
#define A1M2_LIBOBJ_GRM_BMP_GET_PHYS          0x000FD130UL  /* int GRM_bitmapGetPhysicalAddress(void *bmp, uint64_t *pa) */
#define A1M2_LIBOBJ_GRM_BMP_READ_LOCK         0x000FD158UL  /* int GRM_bitmapReadLockBits(void *bmp, int fl, const void **p) */
#define A1M2_LIBOBJ_GRM_BMP_READ_UNLOCK       0x000FD16CUL  /* int GRM_bitmapReadUnlockBits(void *bmp) */
#define A1M2_LIBOBJ_GRM_BMP_WRITE_LOCK        0x000FD180UL  /* int GRM_bitmapWriteLockBits(void *bmp, int fl, void **p) */
#define A1M2_LIBOBJ_GRM_BMP_WRITE_UNLOCK      0x000FD194UL  /* int GRM_bitmapWriteUnlockBits(void *bmp) */
#define A1M2_LIBOBJ_GFXENG_GET_INSTANCE       0x001701B0UL  /* _ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv */
#define A1M2_LIBOBJ_GFXENG_GET_FB_WIDTH       0x001701C0UL  /* _ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv */
#define A1M2_LIBOBJ_GFXENG_GET_FB_HEIGHT      0x001701C4UL  /* _ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv */
#define A1M2_LIBOBJ_GFXENG_DRAW_FB            0x0017151CUL  /* _ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv */

/* ============================================================================
 * 6. Live Camera Setting Getters & Setters in appFw.so
 *    Entry VAs & prologues [VERIFIED_IN_ELF]; exact enum mappings [NEEDS_LIVE_RECON]
 * ========================================================================== */
/* model::model_setting_value::* read-only getters [VERIFIED_IN_ELF] */
#define A1M2_APPFW_GET_ISO_SENSITIVITY        0x02C3A794UL  /* setting_iso_sensitivity_t get_iso_sensitivity() */
#define A1M2_APPFW_GET_FILE_FORMAT            0x02C3B870UL  /* setting_file_format_t get_file_format(mr_mode_t) */
#define A1M2_APPFW_GET_SHOOT_MODE_SWITCH      0x02C3B59CUL  /* shoot_mode_switch_position_t get_shoot_mode_switch_position(mr_mode_t) */
#define A1M2_APPFW_GET_WB_TEMP                0x02398378UL  /* white_balance_color_temperature_type get_white_balance_adjust_each_value_temp() */

/* Verified model_data field accessors called by get_iso_sensitivity() [VERIFIED_IN_ELF] */
#define A1M2_APPFW_MD_OFF_SYSTEM_MODE         0x0000D508UL  /* VA 0x7929990 */
#define A1M2_APPFW_MD_OFF_ISO_PRIMARY         0x00027268UL  /* VA 0x79436F0 (acc 0x269fab0) [NEEDS_LIVE_RECON] */
#define A1M2_APPFW_MD_OFF_ISO_ALT1            0x00027290UL  /* VA 0x7943718 (acc 0x269fad8) [NEEDS_LIVE_RECON] */
#define A1M2_APPFW_MD_OFF_ISO_MOVIE           0x00027D50UL  /* VA 0x79441D8 (acc 0x26a0280) [NEEDS_LIVE_RECON] */

/* model::model_api::detail::* live setters [VERIFIED_IN_ELF, calling conv NEEDS_LIVE_RECON] */
#define A1M2_APPFW_SET_WB_TEMP                0x0247DDE4UL  /* set_white_balance_adjust_each_value_temp(u16/u32) */
#define A1M2_APPFW_SET_MOVIE_REC_FPS          0x02448714UL  /* set_movie_rec_frame_rate(enum) */
#define A1M2_APPFW_SET_MOVIE_REC_SETTING      0x02448B9CUL  /* set_movie_record_setting(enum) */
#define A1M2_APPFW_SET_CREATIVE_LOOK          0x0247A6B8UL  /* set_creative_style_plus_box_creative_style(enum) */
#define A1M2_APPFW_SET_PP_GAMMA               0x02489310UL  /* set_picture_profile_gamma(enum) */
#define A1M2_APPFW_SET_MONITOR_BRIGHT_SEQ     0x02461EFCUL  /* set_monitor_brightness_seq() */
#define A1M2_APPFW_VDF_SET_PEAKING            0x0319B238UL  /* infra_wrapper_bb::detail::vdf_set_peaking(in&, out&) */
#define A1M2_APPFW_VDF_SET_LCD_BRIGHTNESS     0x0319B61CUL  /* infra_wrapper_bb::detail::vdf_set_disp_brightness_lcd(in&, out&) */

/* remote_presenter::* setting entry points [VERIFIED_IN_ELF, require model_accessor&] */
#define A1M2_APPFW_RP_SET_F_NUMBER            0x02286BACUL  /* remote_presenter::set_f_number */
#define A1M2_APPFW_RP_SET_SHUTTER_SPEED       0x02297900UL  /* remote_presenter::set_shutter_speed */
#define A1M2_APPFW_RP_SET_ISO_SENSITIVITY     0x022A6950UL  /* remote_presenter::set_iso_sensitivity */
#define A1M2_APPFW_RP_SET_SHUTTER_TYPE        0x022996B8UL  /* remote_presenter::set_shutter_type */
#define A1M2_APPFW_RP_SET_MONITOR_BRIGHTNESS  0x02294480UL  /* remote_presenter::set_monitor_brightness_manual */

/* Stock 16-byte prologue guard for key getter verified by recon probe */
#define A1M2_APPFW_GET_ISO_GUARD_W0           0xA9B57BFDU   /* stp x29, x30, [sp, #-0xb0]! */
#define A1M2_APPFW_GET_ISO_GUARD_W1           0x910003FDU   /* mov x29, sp */
#define A1M2_APPFW_GET_ISO_GUARD_W2           0x9102A3A5U   /* add x5, x29, #0xa8 */
#define A1M2_APPFW_GET_ISO_GUARD_W3           0xA90153F3U   /* stp x19, x20, [sp, #0x10] */

#endif /* A1M2_400_HUI_ADDRS_H */
