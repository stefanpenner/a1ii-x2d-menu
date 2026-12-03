# Hasselblad X2D II ("HUI") × Sony α1 II (ILCE-1M2, fw 4.00) — Refined RAM-Only Menu System

A pure-C99, zero-dependency, **RAM-only** refined menu overlay for the Sony α1 II (`ILCE-1M2`, firmware `4.00`) inspired by the Hasselblad X2D II ("HUI") design language and built to the [2026 UX Research & Architecture Spec](docs/UX_RESEARCH_2026_SPEC.md) — replacing Sony's 64-page menu maze with a strict **3-tier progressive disclosure** model (`L0 / L1 / L2 / L3`) usable with both touch and Sony's physical dials/buttons.

---

## Key UX & Feature Highlights (α1 II Ver. 4.00)

- **L0 Interactive Live View HUD:** Top micro-bar (`[Mode / MR]`, `AF-C · Auto+`, clickable Active-Risk Pills `PRE 0.5s` / `S35 CROP` / `OG 3:2` / `SILENT`, `[FIND]`, `[IBIS]`, `[1][2]`, Battery `%`) + interactive bottom exposure ribbon (`Shutter | Aperture | ISO | EV Comp | WB | Focus | MENU`). Tapping any ribbon pill opens **only** that L2 picker directly and returns straight to Live View on `DONE`/`BACK`; center live view passes touch straight through to Sony Touch-AF.
- **L1 5-Tab Dashboard (`CONTROL`, `CAPTURE`, `FOCUS`, `VIDEO`, `SYSTEM`):** Always 6 spacious tiles per tab with `›` drill-in chevrons and a whisper-quiet **Live Physical Dial Legend**. `CONTROL` automatically adapts to `MOVIE` mode (swapping in **180° shutter angle hint**, **S-Log3 Base ISO 800/2500 markers**, and **Audio dB with live stereo L/R VU bar meter**).
- **L2 Contextual Pickers + Coupled Sub-Controls:**
  - **Subject Recognition:** **`Auto`** FIRST (`Real-time Recognition AF+`), followed by `Human / Animal / Bird / Animal·Bird / Insect / Car·Train / Airplane / Off` + inline **Eye Priority** & **Persistence** + `MORE ›` to L3 **Auto-Subject Pool** (7 toggles).
  - **ISO:** Precision scale with teal S-Log3 `BASE` (`800` / `2500`) markers + inline **ISO Min**, **ISO Max**, and **Auto ISO Min Shutter Speed** (`Slower`..`1/1000`).
  - **Drive & Speed:** `Single / 10 / 20 / 30 fps` + inline **Pre-Capture toggle**, **`0.05s–1.0s` buffer**, and **C5 Speed Boost** (`Off / 15 / 20 / 30 fps`).
  - **White Balance:** Kelvin precision scale + Presets + **interactive 2D A–B / G–M Tint Shift Pad** + WB Mode pills + **AWB Priority** (`Standard / Ambience / White`).
  - **Calm Conflict Dimming & 1-Tap Safe Resolution:** Incompatible modes (e.g., `60p`/`120p` while `Open Gate 3×3` is active, or `Mechanical` with `Pre-Capture` / `30 fps`) are calmly dimmed with a short inline reason and safe resolution toast.
- **L3 Pro Drill-In Sheets (Max Depth = 3):** 16 clean 2-column pro sheets (`< TAB · PARENT` breadcrumb + 1-tap `[×]` return to Live View) covering Flash/Anti-Flicker/Hi-Freq Variable Shutter, APS-C S35 Crop & Dual-Slot Routing (RO Safe), Color Fine-Tune sliders, Focus Bracketing / 199MP Pixel Shift / Comp. RAW NR, AF-C/AF-S Priority, Video AF Transition Speed, Focus Map / Preset Focus, S&Q / Bitrate / Log & LUT / Dynamic Active / Framing Stabilizer / Breathing Comp / Anamorphic De-Squeeze, 4-Ch Audio & Timecode, EVF 240fps & Aspect Markers, C1–C5 Map, Thermal Auto Power Off, and RAM-Only Camera Safety.
- **Quick Profiles (`MR1–MR4`), `FIND` Quick-Jump Index & 3 Readability Themes:** 1-tap `MR1 Birds 30fps`, `MR2 Studio Portrait`, `MR3 Open Gate 24p`, `MR4 Silent Event` from the top bar; plain-English task-grouped `FIND` directory (zero Sony abbreviations); **Obsidian Matte**, **Sunlight Boost**, and **Night Red** (dark-adapted astro/theater) themes.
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
| Pure-C99 HUI core (L0–L3, Inter v4.1 OFL font atlas, 3 themes, 16 L3 pro sheets, dual touch/dial input) | **Compiled & unit-tested (macOS + AArch64 freestanding)** | `make test`: **453/453 PASS**; `make aarch64-check`: 0 warnings, 0 external symbols (217.3 KB) |
| All 14 HUI screens, modals, themes & `--record-demo` (157 frames) | **Visually verified via rendered PNGs** | `x2d_menu/screenshots/01_l0_liveview_hud.png` .. `14_theme_night_red.png` |
| Read-only recon probe (`libJit_a1m2_hui_recon.so`, 14,728 B, SHA-256 `2654a52d...`) | **Compiled & Unicorn ARM64 emulated** | `hui_recon_run.py --selftest` (3/3 PASS) |
| Installer (`libJit_a1m2_hui_install.so`, 6,504 B, SHA-256 `a18c8112...`), Putback (`libJit_a1m2_hui_putback.so`, 5,160 B, SHA-256 `4a410711...`), 120-byte cave trampoline | **Compiled & Unicorn ARM64 emulated on real 4.00 `appFw.so` bytes** | `test_emu_hui_hook.py` (**10/10 PASS**: apply order, guard refusal, rollback, MENU/Touch/Dial swallow, reg preservation, byte-for-byte putback) |
| Resident AArch64 overlay (`libHuiOverlay.so`, 250,504 B, SHA-256 `934469ee...`) | **Compiled for `aarch64-linux-gnu` & Unicorn ARM64 emulated** | `build_a1m2.sh` + Suite `[10/10]` verifying box-filtered `640×480` `RGBA8888`/`RGBA4444` downscale & dual-space touch mapping |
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
- **`G`**: `FIND` Quick-Jump Index &nbsp;|&nbsp; **`R`**: Quick Profiles (`MR1–MR4`) &nbsp;|&nbsp; **`T`**: Cycle Theme (Obsidian / Sunlight / Night Red)
- **`M` or `Esc`**: Toggle L1 HUI / L0 Live View &nbsp;|&nbsp; **`P`**: Save screenshot (`hui_capture.png`)

### 2. Dump Screenshots & Record Showcase Video/GIF
```bash
# Render all 14 reference screenshots headlessly
./x2d_menu/platform/mac_sim/hui_sim --dump-all-screens x2d_menu/screenshots

# Render 157-frame interactive walkthrough sequence and encode to GIF (or MP4 with working ffmpeg)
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
