# Hasselblad X2D II ("HUI") × Sony α1 II (ILCE-1M2, fw 4.00) — Refined RAM-Only Menu System

A pure-C99, zero-dependency, **RAM-only** refined menu overlay for the Sony α1 II (`ILCE-1M2`, firmware `4.00`) inspired by the Hasselblad X2D II ("HUI") design language and built to the [2026 UX Research & Architecture Spec](docs/UX_RESEARCH_2026_SPEC.md) — replacing Sony's 64-page menu maze with a strict **3-tier progressive disclosure** model (`L0 / L1 / L2 / L3`) usable with both touch and Sony's physical dials/buttons.

---

## Key UX & Visual Highlights (Optical Monolith × Hasselblad HUI · α1 II Ver. 4.00)

- **Optical Monolith Precision (`2px` Architectural Craft):** Deep obsidian well (`#040406`), flush command bars (`#09090B`), hairline cell matrix (`#0C0C0F` / `#131318`, `1px` `#1D1E22` seams), Hasselblad shutter-orange (`#F26522`) reserved strictly for the active top-filament / vernier needle / primary confirm, `6px` semantic optical dots (`#6ECFB0` Sage, `#F0D070` Warm, `#7AA2F0` Cool, `#DF585D` Red — zero heavy colored pill borders), and a whisper-thin **`1px` 5-stop prismatic spectral refraction filament** (`#7AA2F0 → #B48CF0 → #F08AB8 → #F0D070 → #6ECFB0`) on the WB Kelvin/Tint, Live Histogram, and L0 ribbon seams.
- **3-Mode L0 Live View (`Full / Minimal / Clean`) + Zero-Chrome Speed-Edit Plate:** Cycle `Full` (flush `42px` top command bar + live corner luminance histogram + flush bottom exposure ribbon) → `Minimal` (pure sky + bottom exposure hairline strip) → `Clean` (100% unobstructed viewfinder). Turning dials or pressing `S`/`A`/`E`/`W` in L0 pops a floating **`344×68px` Zero-Chrome Speed-Edit Plate** with inline **vernier needle fader** (zero modal detour!). Deterministic `Esc` unwind chain: `Speed-Edit → L3 Swiss Table → L2 Picker / FIND / Profiles → L1 Dashboard → L0 Live View`.
- **Vernier Needle Faders & Continuous Live Luminance Histogram:** Hairline `2px` tracks with `1px` reference ticks and `2px × 14px` vertical needles replace chunky sliders everywhere; continuous 48-bin filled luminance histogram (`#070709` well) shifts dynamically with exposure and lights shadow/highlight clip indicators in L0 Full HUD and L2 Exposure Comp.
- **L1 5-Tab Flush Hairline Matrix (`CONTROL`, `CAPTURE`, `FOCUS`, `VIDEO`, `SYSTEM`):** Always 6 spacious tiles per tab with `2px` top-edge orange focus filament, `›` drill-in chevrons, and a whisper-quiet **Live Physical Dial Legend**. `CONTROL` adapts automatically to `MOVIE` mode (`180°` shutter guide, S-Log3 `Base ISO 800/2500`, live stereo `L/R` Audio dB VU meter).
- **L2 Contextual Pickers + Coupled Sub-Controls:** `Auto` Subject Recognition FIRST (`Real-time Recognition AF+`) + Eye Priority & Persistence; ISO with teal S-Log3 `BASE` markers + inline `ISO Min / Max / Auto Min SS`; Drive with inline `Pre-Capture` + `0.05s–1.0s` buffer + `C5 Speed Boost`; WB with Kelvin scale + **interactive 2D A–B / G–M Tint Shift Pad** + `AWB Priority`; calm conflict dimming (`• Locked by Open Gate`, `• Locked by Pre-Cap`) with 1-tap safe resolution and `2px` obsidian toast.
- **L3 3-Column Swiss Typographic Table (Max Depth = 3):** 16 pro drill-in sheets (`< TAB · PARENT` breadcrumb + 1-tap `[×]` to Live View) formatted as flush 3-column hairline tables: Col 1 parameter + hint, Col 2 direct-draggable inline vernier faders / flush `OFF | ON` / segmented hairline strips, Col 3 right-aligned tabular value.
- **Quick Profiles (`MR1–MR4`), `FIND` Quick-Jump Index & 3 Readability Themes:** 1-tap `MR1 Birds 30fps`, `MR2 Studio Portrait`, `MR3 Open Gate 24p`, `MR4 Silent Event`; plain-English task-grouped `FIND` directory (zero Sony abbreviations); **Obsidian Monolith**, **Sunlight Boost**, and **Night Red** themes.
- **Hardware 640×480 OSD Downscale Support:** `libHuiOverlay.so` renders internally at `1024×682` ARGB8888 and automatically box-filter downscales to the A1 II's `640×480` hardware OSD plane (`BMP_PixelFormat` `fmt=1` `RGBA4444` or `fmt=2` `RGBA8888`) or copies 1:1 on `1024×682`, while auto-mapping incoming touch `(x, y)` from either coordinate space.

---

## Camera Safety (`AGENTS.md` Compliance)

- **Strictly RAM-only via USB service mode** (`libJiritsu.so` `adj_cmd_set_file2` + `dlopen`). Nothing survives a battery pull or cold boot.
- **Zero flash persistence:** Never installs a start-up loader, never writes `/etc/ld.so.preload`, `/setting/`, `Backup.bin`, `Backup_write*`, or any flash partition.
- **Zero storage format capability:** Card formatting tools (`mkdosfs`, `uc_mkfs.elf`, `pformat.elf`, etc.) are completely absent and unreachable. `STORAGE & SLOTS` is strictly read-only telemetry + safe Dual-Slot Routing mode, directing users to Sony's stock menu for formatting.
- **Guarded memory patching & atomic putback:** Every byte patched in `appFw.so` RAM (`0x1d22164` and zero-tail cave `0x4d0d8b0`) is protected by stock old-value guards, cache maintenance (`dc cvau` / `ic ivau`), read-back verification, automatic rollback on error, and a dedicated reverse-order putback library (`libJit_a1m2_hui_putback.so`).
- **Staged hardware bring-up:** Live camera setting writes are disabled by default (`HUI_ENABLE_LIVE_WRITES=0`) until the strictly read-only recon probe (`libJit_a1m2_hui_recon.so`) confirms live OSD pixel format and setting enum mappings on physical A1 II hardware.

---

## Verification & Honesty Matrix

| Component | Status | Evidence |
|---|---|---|
| A1 II 4.00 `appFw.so` & `libObj.so` addresses, guards, event table, `ds_event` touch offsets, `GRM_*` symbols | **Firmware-verified (static ELF + disassembly)** | `x2d_menu/tools/re_verify_a1m2_addrs.py` (PASS) |
| Pure-C99 HUI core (Optical Monolith L0–L3, vernier faders, live histogram, 3-col Swiss table, Inter v4.1 OFL, 3 themes) | **Compiled & unit-tested (macOS + AArch64 freestanding)** | `make test`: **466/466 PASS**; `make aarch64-check`: 0 warnings, 0 external symbols (226.0 KB) |
| All 15 HUI screens, modals, themes & `--record-demo` (147 frames) | **Visually verified via rendered PNGs** | `x2d_menu/screenshots/01_l0_full_hud_hist.png` .. `15_theme_night_red.png` |
| Read-only recon probe (`libJit_a1m2_hui_recon.so`, 14,728 B, SHA-256 `2654a52d...`) | **Compiled & Unicorn ARM64 emulated** | `hui_recon_run.py --selftest` (3/3 PASS) |
| Installer (`libJit_a1m2_hui_install.so`, 6,504 B, SHA-256 `a18c8112...`), Putback (`libJit_a1m2_hui_putback.so`, 5,160 B, SHA-256 `4a410711...`), 120-byte cave trampoline | **Compiled & Unicorn ARM64 emulated on real 4.00 `appFw.so` bytes** | `test_emu_hui_hook.py` (**10/10 PASS**: apply order, guard refusal, rollback, MENU/Touch/Dial swallow, reg preservation, byte-for-byte putback) |
| Resident AArch64 overlay (`libHuiOverlay.so`, 260,376 B, SHA-256 `da4eb1ec...`) | **Compiled for `aarch64-linux-gnu` & Unicorn ARM64 emulated** | `build_a1m2.sh` + Suite `[10/10]` verifying box-filtered `640×480` `RGBA8888`/`RGBA4444` downscale & dual-space touch mapping |
| **Execution on physical Sony A1 II hardware** | **NOT YET RUN** | Run `hui_recon_run.py --go --firmware-shown 4.00` FIRST on hardware before any live install |

---

## Quick Start Commands

### 1. Native macOS 1024×682 Interactive SDL2 Simulator
```bash
cd /Users/stef/src/ArcaneLantern/a1ii-x2d-menu/x2d_menu/platform/mac_sim
make all
./hui_sim
```
**Simulator Controls:**
- **Mouse click & drag**: Touchscreen (L0 exposure ribbon, L1 tiles, scale wheels, 2D WB Tint Pad, L3 sheets, dock & top-bar pills)
- **Arrow keys / Enter / Backspace**: A1 II D-pad / Center / Trash (Back)
- **`[` / `]`**: Front Dial CCW / CW (direct scrub) &nbsp;|&nbsp; **`-` / `=`**: Rear Dial CCW / CW
- **`1`–`5`**: Direct jump to `CONTROL`, `CAPTURE`, `FOCUS`, `VIDEO`, `SYSTEM`
- **`I`**: Cycle L0 Live View HUD (`Full / Minimal / Clean`) &nbsp;|&nbsp; **`S` / `A` / `E` / `W`**: Zero-Chrome Speed-Edit Plate in L0 (Shutter / Aperture / EV / WB)
- **`G`**: `FIND` Quick-Jump Index &nbsp;|&nbsp; **`R`**: Quick Profiles (`MR1–MR4`) &nbsp;|&nbsp; **`T`**: Cycle Theme (Obsidian / Sunlight / Night Red)
- **`M`**: Toggle L1 HUI / L0 Live View &nbsp;|&nbsp; **`Esc`**: Deterministic Unwind (`Speed-Edit → L3 → L2 → L1 → L0`) &nbsp;|&nbsp; **`P`**: Save screenshot (`hui_capture.png`)

### 2. Dump Screenshots & Record Showcase Video/GIF
```bash
# Render all 15 reference screenshots headlessly
./x2d_menu/platform/mac_sim/hui_sim --dump-all-screens x2d_menu/screenshots

# Render 147-frame interactive walkthrough sequence and encode to GIF (or MP4 with working ffmpeg)
./x2d_menu/platform/mac_sim/hui_sim --record-demo /tmp/hui_demo_frames
/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python x2d_menu/tools/render_demo_media.py /tmp/hui_demo_frames /tmp/hui_demo.gif --fps 15
```

### 3. Run All Verification & Emulation Suites
```bash
cd /Users/stef/src/ArcaneLantern/a1ii-x2d-menu
PY=/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python

$PY x2d_menu/tools/re_verify_a1m2_addrs.py
make -C x2d_menu/platform/mac_sim test aarch64-check
$PY x2d_menu/tools/hui_recon_run.py --selftest
$PY x2d_menu/tests/test_emu_hui_hook.py
$PY x2d_menu/tools/hui_camera_launch.py install --dry-run
```

### 4. Physical A1 II 4.00 USB Workflow (RAM-Only — Run Recon FIRST)
```bash
PY=/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python

# Step 1 (ALWAYS FIRST): Strictly read-only recon (writes only /tmp_wbshd/readcheck_result.txt)
$PY x2d_menu/tools/hui_recon_run.py --go --firmware-shown 4.00

# Step 2 (After recon confirms VERDICT READY & OSD format): RAM-only install
$PY x2d_menu/tools/hui_camera_launch.py install --go --writes-memory --firmware-shown 4.00

# Step 3 (Restore stock appFw.so in RAM without rebooting — or simply pull battery):
$PY x2d_menu/tools/hui_camera_launch.py putback --go --writes-memory --firmware-shown 4.00
```

---

## Typography & Open-Source Font Attribution

All embedded UI typography in `x2d_menu/core/hui_font_atlas.h` is rasterized by `x2d_menu/tools/gen_font_atlas.py` from **Inter v4.1** (`Inter-SemiBold`, `Inter-Medium`, `InterDisplay-SemiBold`) by Rasmus Andersson, licensed under the **SIL Open Font License 1.1 (OFL-1.1)** (`https://rsms.me/inter/`). No proprietary OS fonts are shipped or embedded.
