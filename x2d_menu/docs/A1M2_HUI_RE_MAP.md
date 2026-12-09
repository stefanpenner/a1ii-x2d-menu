# Sony A1 II (ILCE-1M2, Firmware 4.00) — HUI Firmware Reverse Engineering Map

This document records all **binary-verified** findings from the extracted Sony A1 II (ILCE-1M2) firmware 4.00 images (`nflasha15_unpacked/`, `nflasha7_unpacked/`) required to host the Hasselblad X2D II ("HUI")-inspired RAM-only menu overlay, plus an explicit inventory of items that require confirmation via the strictly read-only hardware recon probe (`libJit_a1m2_hui_recon.so`).

---

## 1. Analyzed Firmware Artifacts

| Binary | Size (bytes) | SHA-256 | Role |
|---|---:|---|---|
| `nflasha15/lib/appFw.so` | 94,665,016 | `d04cc70b41382a147ef5c67d7e86ba706d66526aee17619767b07cbb416b77ca` | Main camera application (input router, model state, presenters, settings) |
| `nflasha15/lib/libObj.so` | 2,893,088 | `9e5dd2479083304ff4d7c82072bea39e890e37640381d8d312cf1766a4bb3b7e` | Graphics Resource Manager (`GRM_*`), `BMP_*`, `ux::gfxeng::GraphicsEngine`, `InfraInput` |
| `nflasha15/lib/libgpe.so` | 106,520 | (extracted 4.00) | Low-level BIONZ XR GPE 2D hardware blitter (`GpeInit`, `cglPutImage*`, `cglSwapWindowBSel`) |
| `nflasha15/lib/libJiritsu.so` | 237,512 | (extracted 4.00) | USB service mode `adj_cmd_set_file2` + `dlopen("/tmp/jiritsu/ramdsk_libJit/libJit.so")` |
| `nflasha15/lib/libbackup.so` | 14,232 | (extracted 4.00) | Read-only setting backup (`Backup_read*`); **NEVER** call `Backup_write*` (per `AGENTS.md`) |
| `nflasha15/bin/im.elf` | 40,920 | (extracted 4.00) | Host process that loads `appFw.so`, `libObj.so`, `libsencore.so`, and `libJiritsu.so` |

---

## 2. Display / OSD 2D Surface & Compositing API (`libObj.so`)

The A1 II rear LCD panel is `1024 × 682` (2,095,104 dots = `1024 × 682 × 3`, verified in `PORT_NOTES.md`).
Unlike bare Linux `/dev/fb0` systems, `appFw.so` composites its OSD overlay over the live-view YUV pipeline through Sony's **Graphics Resource Manager (`GRM_*`)** and **`ux::gfxeng::GraphicsEngine`**, both dynamically exported in `.dynsym` of **`libObj.so`** (which is already loaded in `im.elf` and imported by `appFw.so`).

### Exported C / C++ Symbols in `libObj.so` (`[VERIFIED_IN_ELF]`)

Because every function below is exported in `libObj.so`'s `.dynsym`, camera-side RAM-only code resolves them cleanly at runtime via `dlsym(RTLD_DEFAULT, name)` (no brittle internal offsets needed!):

| Symbol | `libObj.so` VA | Verified C Signature (from `Bitmap.cpp` & disassembly) | Purpose |
|---|---:|---|---|
| `GRM_screenGetOnBitmap` | `0x0f5314` | `int GRM_screenGetOnBitmap(void **out_bmp)` | Fetches the active on-screen OSD `Bitmap` handle |
| `GRM_screenIsDirty` | `0x0f52b0` | `int GRM_screenIsDirty(uint8_t *out_dirty)` | Checks OSD dirty flag |
| `GRM_fbrmLockSwap` | `0x0f53b8` | `int GRM_fbrmLockSwap(void)` | Locks framebuffer swap while blitting overlay |
| `GRM_fbrmUnlockSwap` | `0x0f53d4` | `int GRM_fbrmUnlockSwap(void)` | Releases framebuffer swap lock |
| `GRM_bitmapGetFormat` | `0x0fd0d0` | `int GRM_bitmapGetFormat(void *bmp, int *out_fmt)` | Queries `BMP_PixelFormat` enum (e.g., ARGB8888 / RGBA8888 / RGB565 / CLUT8) |
| `GRM_bitmapGetSize` | `0x0fd0bc` | `int GRM_bitmapGetSize(void *bmp, size_t *out_bytes)` | Total byte size of the OSD bitmap buffer |
| `GRM_bitmapGetRowPixelCount` | `0x0fd32c` | `int GRM_bitmapGetRowPixelCount(void *bmp, int16_t *out_pixels)` | Row stride in pixels |
| `GRM_bitmapGetRectangle` | `0x0fd018` | `int GRM_bitmapGetRectangle(void *bmp, void **out_rect_rec)` | Pointer to `BMP_RectangleRecord` (`{int16_t x, y, w, h}`) |
| `GRM_bitmapGetPhysicalAddress` | `0x0fd130` | `int GRM_bitmapGetPhysicalAddress(void *bmp, uint64_t *out_phys)` | Physical DRAM address of OSD surface |
| `GRM_bitmapReadLockBits` | `0x0fd158` | `int GRM_bitmapReadLockBits(void *bmp, int flags, const void **out_ptr)` | Maps/locks OSD pixels for read-only inspection |
| `GRM_bitmapReadUnlockBits` | `0x0fd16c` | `int GRM_bitmapReadUnlockBits(void *bmp)` | Releases read lock |
| `GRM_bitmapWriteLockBits` | `0x0fd180` | `int GRM_bitmapWriteLockBits(void *bmp, int flags, void **out_ptr)` | Maps/locks OSD pixels for CPU blitting (calls `BMP_WriteLockBits`) |
| `GRM_bitmapWriteUnlockBits` | `0x0fd194` | `int GRM_bitmapWriteUnlockBits(void *bmp)` | Releases write lock & flushes cache (calls `BMP_WriteUnlockBits`) |
| `ux::gfxeng::GraphicsEngine::sys_getInstance()` | `0x1701b0` | `void *sys_getInstance(void)` | Singleton `GraphicsEngine*` (`_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv`) |
| `GraphicsEngine::getFramebufferWidth()` | `0x1701c0` | `uint16_t getFramebufferWidth(void *self)` | Live OSD framebuffer width (`_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv`) |
| `GraphicsEngine::getFramebufferHeight()` | `0x1701c4` | `uint16_t getFramebufferHeight(void *self)` | Live OSD framebuffer height (`_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv`) |
| `GraphicsEngine::drawFramebuffer()` | `0x17151c` | `void drawFramebuffer(void *self)` | Triggers OSD flush/composition onto the LCD/EVF (`_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv`) |

**Blit strategy (`x2d_menu/platform/a1m2/`):**
1. Cross-firmware analysis of `libObj.so` confirms the A1 II live OSD plane runs at **`640 × 480`** (hardware-scaled by the display engine onto the `1024 × 682` rear LCD), using `BMP_PixelFormat` `fmt=1` (**`RGBA4444`**, 16bpp) or `fmt=2` (**`RGBA8888`**, 32bpp).
2. The read-only recon probe (`libJit_a1m2_hui_recon.so`) calls `GRM_screenGetOnBitmap`, `GRM_bitmapGetFormat`, `GRM_bitmapGetSize`, `GRM_bitmapGetRowPixelCount`, and `GraphicsEngine::getFramebufferWidth/Height` (zero writes!) to confirm the exact runtime mode on physical hardware.
3. When HUI is active, `hui_a1m2_overlay.c` locks the OSD bitmap with `GRM_fbrmLockSwap` + `GRM_bitmapWriteLockBits(bmp, 0, &dst)` and adapts automatically:
   - **1024×682 native**: direct 1:1 channel-converted copy (`ARGB8888` → `RGBA8888` / `RGBA4444` / `ARGB8888`).
   - **640×480 hardware OSD plane**: area-averaged **box-filtered downscale** from our internal `1024 × 682` high-res `ARGB8888` render buffer into `640 × 480` (preserving crisp anti-aliased typography and 1px hairlines without nearest-neighbor aliasing!), packed directly into `RGBA8888` (`fmt=2`) or `RGBA4444` (`fmt=1`).
   - Touch `(x, y)` coordinates from `ds_event` (`+0x20`, `+0x24`) are auto-mapped from `640 × 480` (or native `1024 × 682`) into HUI's `1024 × 682` logical layout space.

---

## 3. Touch + Physical Dial/Button Input Routing (`appFw.so`)

### Entry Hook: `presenter_controller_manager::process_input_event` (`[VERIFIED_IN_ELF]`)
- **VA:** `0x01D22164`
- **Signature:** `bool presenter_controller_manager::process_input_event(const ds_event& ev, bool a2, bool a3)`
- **Stock 16-byte guard (`0x01D22164..0x01D22173`):**
  ```
  0x1d22164: ff 03 12 d1   sub sp, sp, #0x480
  0x1d22168: fd 7b ba a9   stp x29, x30, [sp, #-0x60]!
  0x1d2216c: fd 03 00 91   mov x29, sp
  0x1d22170: f3 53 01 a9   stp x19, x20, [sp, #0x10]
  ```
- **Cave:** Zero tail of segment 0 (`r-x`), `0x04D0D8B0`–`0x04D0E000` (1,872 bytes of verified `0x00` padding after `p_filesz = 0x04D0D8A5`; segment 1 starts at file offset `0x04D0E780`).
- **Branch encoding (`0x1d22164 -> 0x4d0d8b0`):** `0x14BFADD3` (`b #0x4d0d8b0`).

### Verified `ds_event` (`0x178` bytes, passed in `x1`) Struct Offsets (`[VERIFIED_IN_ELF]`)
Verified from touch event builder `0x16c0054..0x16c0138` (`ds_input_event`), caller `0x1684660..0x168468c` (`memcpy(ds_event + 8, &ds_input_event, 0x168)` with `ds_event[0] = 5`), and `process_input_event` (`0x1d2218c..0x1d222c4`):

| Offset in `x1` | Type | Field | Evidence |
|---:|---|---|---|
| `+0x00` | `uint32_t` | `category` (`0` = key/dial, `5` = touch/converted) | `0x1684670: str w0, [x29, #0x238]` / `0x1d222c8: ldr w0, [x29, #0x1f0]` |
| `+0x08` | `uint32_t` | `event_id` (`EVENT_*`) | `0x1d222b8: ldr w1, [x24, #8]` |
| `+0x0C` | `int32_t` | `widget_id` (touch) | `0x16c0124: stp w1, w26, [x29, #0x70]` (+8) |
| `+0x10` | `const char *` | `widget_name` (touch) | `0x16c0120: str x25, [x29, #0x78]` (+8) |
| `+0x18` | `int32_t` | `param` | `0x16c0130: stp w3, wzr, [x29, #0x80]` (+8) |
| **`+0x20`** | **`int32_t`** | **`touch_x`** | `0x16c0054: ldrsh w23, [x29, #0x6c]` -> `0x16c0134: stp w23, w24, [x29, #0x88]` (+8) |
| **`+0x24`** | **`int32_t`** | **`touch_y`** | `0x16c0060: ldrsh w24, [x29, #0x6e]` -> `0x16c0134: stp w23, w24, [x29, #0x88]` (+8) |
| `+0x34` | `uint32_t` | `raw_event_id` | `0x16c0128: stp w28, w1, [x29, #0x98]` (+8) |

### Event Swallowing Mechanism (`[VERIFIED_IN_ELF]`)
When the HUI overlay consumes an event, the cave trampoline replaces `[x1, #8]` with `0x020F00BC` (`EVENT_FUNC_CUSTOM_NOT_SET_ON`, proven safe on A7 IV in `lcdcycle_v7`) — OR `0x20000001` (the `EVENT_NONE` sentinel checked at `0x1d22268: cmp w23, w0; b.eq #0x1d22370`, which causes `process_input_event` to exit immediately without dispatching anything to Sony's underlying menu!). We use `0x020F00BC` for key/dial events (matching `lcdcycle_a1m2_v1`) and verify `0x20000001` in emulation.

### Verified Event ID Table (`appFw.so` `0x5389358..0x5390700`, `[VERIFIED_IN_ELF]`)

| Category | Event ID | Record VA | Firmware Name |
|---|---:|---:|---|
| Touch | `0x03010000` | `0x5390638` | `EVENT_TOUCH_PRESS` |
| Touch | `0x03010001` | `0x5390648` | `EVENT_TOUCH_MOVE` |
| Touch | `0x03010002` | `0x5390658` | `EVENT_TOUCH_RELEASE` |
| Touch | `0x03010003` | `0x5390668` | `EVENT_TOUCH_FLICK` |
| Touch | `0x03010004` | `0x5390678` | `EVENT_TOUCH_LONG_PRESS` |
| Touch | `0x03010006` | `0x5390698` | `EVENT_TOUCH_DOUBLE_TAP` |
| D-pad | `0x02010000` / `0x02` | `0x5389358` | `EVENT_INPUT_TACT_UP_ON` / `_REPEAT` |
| D-pad | `0x02010003` / `0x05` | `0x5389388` | `EVENT_INPUT_TACT_DOWN_ON` / `_REPEAT` |
| D-pad | `0x02010006` / `0x08` | `0x53893b8` | `EVENT_INPUT_TACT_LEFT_ON` / `_REPEAT` |
| D-pad | `0x02010009` / `0x0b` | `0x53893e8` | `EVENT_INPUT_TACT_RIGHT_ON` / `_REPEAT` |
| Center | `0x0201000c` | `0x5389418` | `EVENT_INPUT_TACT_ENTER_ON` |
| MENU | `0x0201000f` / `0x10` | `0x5389448` | `EVENT_INPUT_TACT_MENU_ON` / `_OFF` |
| Joystick | `0x02010011/14/17/1a/1d` | `0x5389468` | `EVENT_INPUT_TACT_MULTI_SELECTOR_{UP,DOWN,LEFT,RIGHT,ENTER}_ON` |
| Fn / Play / Trash | `0x02020000` / `0x02020003` / `0x02030000` | `0x5389618` | `EVENT_INPUT_TACT_{FN,PLAY,DELETE}_ON` |
| Custom C1–C4 | `0x02150000/03/06/09` | `0x538af28` | `EVENT_INPUT_KEY_TACT_CUSTOM{,2,3,5}_ON` (no `CUSTOM4` in table) |
| Control Wheel | `0x02050000` / `0x01` | `0x53896b8` | `EVENT_INPUT_OTHER_WHEEL_{RIGHT,LEFT}` |
| Front Dial | `0x02050002` / `0x03` | `0x53896d8` | `EVENT_INPUT_OTHER_WHEEL2_{RIGHT,LEFT}` |
| Rear Dial | `0x02050004` / `0x05` | `0x53896f8` | `EVENT_INPUT_OTHER_WHEEL3_{RIGHT,LEFT}` |
| Rear Dial L / EV | `0x02050006` / `0x07` | `0x5389718` | `EVENT_INPUT_OTHER_WHEEL2_SUB_{RIGHT,LEFT}` |
| No-op | `0x020F00BC` | `0x538a588` | `EVENT_FUNC_CUSTOM_NOT_SET_ON` |

---

## 4. Live Camera Settings Architecture (`appFw.so`)

In `appFw.so`, live camera settings live in a static RAM singleton **`model_data`** rooted at VA **`0x0791C488`**, guarded by a mutex (`0x02BC06B4` lock / `0x02BC02C0` unlock), and exposed through three layers:

1. **Direct Read-Only `model_data` Field Accessors** (e.g. `0x0268EB3C` -> `0x0791C488 + 0xD508` for `system_mode`, `0x0269FAB0` -> `+0x27268` for ISO primary).
2. **`model::model_setting_value::get_*` Read-Only Getters (`[VERIFIED_IN_ELF]`):**
   - `get_iso_sensitivity()` @ `0x02C3A794` (`stp x29, x30, [sp, #-0xb0]!`)
   - `get_file_format(mr_mode_t)` @ `0x02C3B870` (`stp x29, x30, [sp, #-0x50]!`)
   - `get_shoot_mode_switch_position(mr_mode_t)` @ `0x02C3B59C` (`stp x29, x30, [sp, #-0x50]!`)
   - `get_white_balance_adjust_each_value_temp()` @ `0x02398378` (`stp x29, x30, [sp, #-0x50]!`)
3. **Live RAM Setters (`model::model_api::detail::*`, `infra_wrapper_bb::detail::*`, `remote_presenter::*`):**
   - `model_api::detail::set_white_balance_adjust_each_value_temp` @ `0x0247DDE4`
   - `model_api::detail::set_movie_rec_frame_rate` @ `0x02448714`
   - `model_api::detail::set_movie_record_setting` @ `0x02448B9C`
   - `model_api::detail::set_creative_style_plus_box_creative_style` @ `0x0247A6B8`
   - `model_api::detail::set_picture_profile_gamma` @ `0x02489310`
   - `model_api::detail::set_monitor_brightness_seq` @ `0x02461EFC`
   - `infra_wrapper_bb::detail::vdf_set_peaking` @ `0x0319B238`
   - `infra_wrapper_bb::detail::vdf_set_disp_brightness_lcd` @ `0x0319B61C`
   - `remote_presenter::set_f_number` @ `0x02286BAC` (uses `model_accessor_f_number&`)
   - `remote_presenter::set_shutter_speed` @ `0x02297900` (uses `model_accessor_shutter_speed&`)
   - `remote_presenter::set_iso_sensitivity` @ `0x022A6950` (uses `model_accessor_iso_sensitivity&`)
   - `remote_presenter::set_shutter_type` @ `0x022996B8` (uses `model_accessor_shutter_type&`)
   - `remote_presenter::set_monitor_brightness_manual` @ `0x02294480`

### Safety Policy for Live Writes
- **Zero flash writes:** `Backup_write*` is strictly forbidden.
- **Staged bring-up:** The A1 II backend (`x2d_menu/platform/a1m2/`) ships with **live setting writes gated behind `HUI_ENABLE_LIVE_WRITES` (default `0` = safe shadow/read-sync mode)** until the strictly read-only recon probe (`libJit_a1m2_hui_recon.so`) has been run on physical A1 II 4.00 hardware to confirm exact live enum values and `BMP_PixelFormat`.

---

## 5. RAM-Only Delivery & `libJiritsu.so` Findings (`[VERIFIED_IN_ELF]`)

From `libJiritsu.so`:
- `adj_cmd_set_file2` uploads `libJit.so` into `/tmp/jiritsu/libJit.so`, copies it to RAM disk `/tmp/jiritsu/ramdsk_libJit/libJit.so`, calls `dlopen()`, invokes ELF constructors, and then calls `dlclose()`.
- Auxiliary RAM-only files can be staged in `/tmp_wbshd/` (the same RAM disk used for `/tmp_wbshd/readcheck_result.txt`).
- **Two-part RAM-only overlay architecture:**
  1. Stage `/tmp_wbshd/libHuiOverlay.so` (full C99 HUI engine + font atlas + GRM OSD blitter) in RAM disk.
  2. Run `libJit_a1m2_hui_install.so` (< 30 KB, single USB packet): `dlopen("/tmp_wbshd/libHuiOverlay.so", RTLD_NOW | RTLD_GLOBAL | RTLD_NODELETE)`, verify all `appFw.so` guard bytes, write the 144-byte cave trampoline at `0x4d0d8b0`, write the 4-byte branch `0x14BFADD3` at `0x1d22164`, flush instruction caches, and verify read-back (with full automatic rollback on any mismatch).
  3. Run `libJit_a1m2_hui_putback.so` (< 30 KB, single USB packet): restore `0xD11203FF` at `0x1d22164` FIRST, zero the cave SECOND, and notify the overlay to detach.

---

## 6. Explicit Honesty Inventory: Verified vs. Needs Live Hardware Recon

| Item | Status |
|---|---|
| `appFw.so` SHA-256, segment 0 zero tail (`0x4d0d8b0..0x4d0e000`), `process_input_event` (`0x1d22164`) stock bytes | **Verified byte-for-byte in extracted 4.00 ELF** |
| `dlsym` PLT (`0x155fe80`), `system_mode` accessor (`0x268eb3c`, `+0xd508`), `vdf_set_yuv_layout` (`0x317926c`) | **Verified byte-for-byte in extracted 4.00 ELF** |
| All Touch, Dial, D-pad, Joystick, MENU, Fn, Trash, C1–C4 event IDs & `ds_event` touch `(x, y)` offsets (`+0x20`, `+0x24`) | **Verified byte-for-byte in extracted 4.00 ELF** |
| `libObj.so` `GRM_*` & `ux::gfxeng::GraphicsEngine` exported symbols & C signatures | **Verified byte-for-byte in extracted 4.00 ELF** |
| `model_setting_value::get_*` and `model_api::detail::set_*` entry VAs & prologues | **Verified byte-for-byte in extracted 4.00 ELF** |
| Exact runtime `BMP_PixelFormat` enum & OSD bitmap dimensions (`1024×682` vs `640×480` scaled) | **Measured on hardware (2026-12-09):** `640×480`, `fmt=1`, 640 px/row, 614,400 B. **`fmt=1` = RGBA4444, red in the high nibble and alpha in the low nibble** (`r<<12 \| g<<8 \| b<<4 \| a`). Evidence: a pixel snapshot of the camera's "Accessing..." screen decodes to neutral greys on opaque black only under this layout (test O10). The overlay's `pack_rgba4444` already uses it |
| Where the OSD frame lives | **Measured on hardware:** `/dev/mem` shared mappings at physical `0x436e16000` (two in im.elf). The bitmap object holds the frame's virtual address at `+0x10` |
| `GRM_bitmapGetRectangle` out-parameter | **Measured on hardware:** a pointer into the bitmap object (`bitmap + 0xd4`), not the record itself |
| `GRM_*` / `GraphicsEngine` symbol VAs | **Measured on hardware:** every `dlsym` result equals libObj's mapped base + the VA in §2 (test H3) |
| `appFw.so` hook guard, ISO getter guard, zero cave | **Measured on hardware:** STOCK, STOCK, 0 non-zero bytes |
| `system_mode` word in STILL | **Measured on hardware:** `4` |
| `model_setting_value::get_file_format` / `get_shoot_mode_switch_position` calling convention | **Verified in ELF:** the index is in `w1`, not `w0` (§4 signatures need that fix before any getter is called) |
| `GRM_bitmapGetFormat` store width (the overlay passes an `int32_t *`) | **Open:** the value fits in 4 bytes, but whether the virtual callee stores 4 or 8 is unverified. Fix before install |
| Whether `touch_x`/`touch_y` coordinates arrive in `1024×682` or `640×480` coordinate space | **Needs live hardware recon** |
| Live enum value mappings for every setting getter/setter (`setting_iso_sensitivity_t`, Shutter, Aperture, WB, Focus, Drive, Metering) | **Needs live hardware recon** |
| Physical A1 II 4.00 execution | **Recon v2 RAN on hardware 2026-12-09 (READY).** Install and overlay: **NOT YET RUN** |

### 6.1 Hardware recon log

| Date | Probe | Result | Evidence |
|---|---|---|---|
| 2026-12-09 12:07 | `hui_recon` v2 (`bea68bad…`) | READY, `640×480 fmt=1`, rect = bitmap+0xd4, system_mode 4, `/dev` scan matched 0 names | [fixture](../tests/fixtures/a1m2_400_hui_recon_v2_20261209.txt) (SHA-256 `f8a196df…`), tests `H1`–`H6` |
| 2026-12-09 12:22 | `hui_osd` v1 (`63ef2a0e…`) | DUMPED the "Accessing..." screen from `/dev/mem` at phys `0x436e16100`, **fmt=1 is RGBA4444**. Probe bug found: the RLE byte count and the pairs came from two passes over the live frame (64 bytes short); fixed in v2 (one snapshot) | [fixture](../tests/fixtures/a1m2_400_hui_osd_v1_20261209.bin) (SHA-256 `8f721b98…`), tests `O8`–`O11` |
