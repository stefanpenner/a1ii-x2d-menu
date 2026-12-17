# Hasselblad X2D-Style Menu for Sony α1 II

An experimental, RAM-only touch and dial menu overlay for the **Sony α1 II (`ILCE-1M2`, firmware 4.00)**, inspired by the Hasselblad X2D interface.

It is written in standalone C99 with no dynamic allocation and shares the same `640×480` renderer across the camera overlay (`libHuiOverlay.so`), a macOS SDL2 simulator, and a WebAssembly browser emulator.

**[Try the interactive Web Emulator →](https://stefanpenner.github.io/a1ii-x2d-menu/)**

![Menu walkthrough demo](media/hui_a1ii_demo.gif)

*[Download full-resolution MP4](media/hui_a1ii_demo.mp4)*

## Status & Safety

- **RAM-only over USB.** Nothing is written to camera flash, no start-up loader is installed, and card formatting is not implemented. Pulling the battery for 10 seconds restores stock firmware. See [AGENTS.md](AGENTS.md) for the repo's camera safety rules.
- **No live camera writes yet.** Setting changes stay in shadow state (`HUI_ENABLE_LIVE_WRITES=0`) until the live firmware enum tables are confirmed on hardware.
- **What has run on hardware vs. emulation:**
  - **Ran on a physical α1 II (Ver. 4.00):** the read-only recon probe and OSD snapshot, which confirmed the `640×480` 16-bit `RGBA4444` OSD plane (`VERDICT READY`).
  - **Emulated / tested offline only:** the current v2 overlay build passes static firmware checks, C unit tests, Unicorn ARM64 emulation, and simulated USB sessions, and **has not been run on physical hardware yet**.

## Screenshots

| Live View HUD | Control Grid | Sections |
|---|---|---|
| ![Live View HUD](x2d_menu/screenshots/01_l0_full_hud_hist.png) | ![Control Grid](x2d_menu/screenshots/03_l1_control_still.png) | ![Sections](x2d_menu/screenshots/16_hub_sections.png) |

| Exposure Compensation | White Balance Tint Pad | Find Setting |
|---|---|---|
| ![Exposure Compensation](x2d_menu/screenshots/05_l2_ev_histogram.png) | ![White Balance Tint Pad](x2d_menu/screenshots/09b_l2_wb_tintpad.png) | ![Find Setting](x2d_menu/screenshots/11_find_index.png) |

<details>
<summary>More screens (12)</summary>

| Minimal HUD & Quick Edit | Movie Control + Audio VU | Subject Recognition |
|---|---|---|
| ![Minimal HUD](x2d_menu/screenshots/02_l0_minimal_speed_edit.png) | ![Movie Control](x2d_menu/screenshots/04_l1_control_movie.png) | ![Subject Recognition](x2d_menu/screenshots/06_l2_subject_auto.png) |

| ISO & Auto Min Shutter | Drive & Pre-Capture | White Balance Kelvin |
|---|---|---|
| ![ISO](x2d_menu/screenshots/07_l2_iso_automin.png) | ![Drive](x2d_menu/screenshots/08_l2_drive_precapture.png) | ![White Balance Kelvin](x2d_menu/screenshots/09_l2_wb_temp.png) |

| Detail Sheet | Custom Profiles (MR1–MR4) | Video Setting Conflicts |
|---|---|---|
| ![Detail Sheet](x2d_menu/screenshots/10_l3_swiss_table.png) | ![Custom Profiles](x2d_menu/screenshots/12_profiles_mr.png) | ![Video Conflicts](x2d_menu/screenshots/13_video_conflicts.png) |

| Sunlight Theme | Night Red Theme | Storage Info (Read-Only) |
|---|---|---|
| ![Sunlight Theme](x2d_menu/screenshots/14_theme_sunlight.png) | ![Night Red Theme](x2d_menu/screenshots/15_theme_night_red.png) | ![Storage Info](x2d_menu/screenshots/17_l2_storage_ro.png) |

</details>

## Try It in Your Browser or on macOS

The easiest way to try the menu is the **[interactive WebAssembly emulator](https://stefanpenner.github.io/a1ii-x2d-menu/)** (built with `make -C x2d_menu/platform/web` using Zig and hosted via GitHub Pages from `docs/`).

To run the native macOS SDL2 simulator instead (`brew install sdl2`):

```bash
make -C x2d_menu/platform/mac_sim all
./x2d_menu/platform/mac_sim/hui_sim
```

### Simulator Controls

| Input | Action |
|---|---|
| Mouse click / drag | Touch input (tiles, sliders, 2D WB pad) |
| Arrow keys / `Enter` / `Backspace` | D-pad / Center / Back |
| `[` `]` / `-` `=` | Front dial / Rear dial |
| `1`–`5` | Jump to section tab |
| `I` | Cycle live-view HUD (Full / Minimal / Clean) |
| `S` `A` `E` `W` | Quick-edit Shutter / Aperture / EV / WB in live view |
| `G` / `R` | Open Find / Custom Profiles (`MR1`–`MR4`) |
| `T` | Cycle color theme |
| `M` / `Esc` | Toggle menu / unwind back to live view |
| `P` | Save screenshot (`PNG`) |

## Offline Verification

Run the full offline test suite (static firmware address checks, C unit tests, ARM64 hook/probe emulation, simulated USB session, and mutation checks):

```bash
x2d_menu/verify.sh
```

## Running on a Physical α1 II (Firmware 4.00)

Read [x2d_menu/docs/A1II_FIRST_TRY.md](x2d_menu/docs/A1II_FIRST_TRY.md) first for camera prep, cold-boot instructions, and safety notes. All binaries are pinned by SHA-256 and loaded into RAM only.

```bash
# 1. Read-only recon probe (verified on α1 II 4.00)
./macos/hui_recon_readonly.command

# 2. RAM-only install (1 USB session: recon, 4 overlay chunks, SHA-256 check, hook)
./macos/hui_install_ramonly.command

# 3. Restore stock appFw.so in RAM without rebooting (or pull the battery for 10 s)
./macos/hui_putback_ramonly.command
```

## Credits & Disclaimer

This is an unofficial, experimental project and is **not affiliated with or endorsed by Sony Corporation or Hasselblad AB**. No Sony firmware binaries or proprietary fonts are distributed here.

- **[ArcaneLantern/a1ii-open-gate-test](https://github.com/ArcaneLantern/a1ii-open-gate-test)** (GPLv3) — A1 II Ver. 4.00 RAM-only USB runner, `process_input_event` hook research, and [AGENTS.md](AGENTS.md) safety rules.
- **[ma1co/Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE)** (MIT) — Sony Senser USB service-mode library (`windows/tools/third_party/sony-pmca-re`).
- **[Inter v4.1](https://rsms.me/inter/)** by Rasmus Andersson (SIL OFL 1.1) — Embedded UI font.
- **[DavidBuchanan314/fwtool.py](https://github.com/DavidBuchanan314/fwtool.py)** — Firmware unpacking tool used for offline static analysis.
- **Hasselblad X2D UI** — Visual and navigation inspiration.
