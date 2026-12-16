# SpaceTime × Hasselblad X2D II ("HUI") Menu System for Sony α1 II (`ILCE-1M2`, Firmware 4.00)

An experimental, **RAM-only** full-screen touch + physical-dial menu overlay for the **Sony Alpha 1 II (ILCE-1M2, Ver. 4.00)**—fusing **SpaceTime's Optical Monolith × Command Surface** design grammar (flush `#040406`/`#09090B`/`#0C0C0F` obsidian surfaces, `2px` architectural precision, semantic optical dots, vernier needle faders, 3-column Swiss typographic tables, continuous luminance histogram curves, 1px spectral refraction filament, and zero-chrome Speed-Edit plate) with the Hasselblad X2D II ("HUI") minimalist tile hierarchy and the full flagship depth of the Sony α1 II (`Auto` Real-time Recognition AF+, Pre-Capture, C5 Speed Boost, Open Gate guardrails, Pixel Shift).

Built in **zero-malloc, freestanding pure-integer C99** (`Inter v4.1`, SIL OFL 1.1, 4-bit packed nibble font atlas) shared byte-for-byte between the AArch64 camera runtime (native 1:1 `640×480` branchless 64-bit SWAR + span-diff `RGBA4444` blit into `libObj.so`) and a native macOS `640×480` SDL2 interactive simulator.

> **Safety & Status:** 100% **RAM-only** over USB service mode (zero flash writes, zero start-up loader, zero card-format calls—pulling the battery restores stock firmware). Live camera setting writes default to safe shadow mode (`HUI_ENABLE_LIVE_WRITES=0`) until hardware recon confirms live enum tables. Static firmware RE, `610/610` unit tests, `12/12` Unicorn ARM64 emulation tests, `20/20` mutation checks, and visual QA across all 18 screens pass. **The read-only recon probe ran on a physical A1 II 4.00 on 2026-12-09 (VERDICT READY, OSD `640×480` 16 bpp `RGBA4444`).** The v2 overlay build has not run on physical hardware yet.

![SpaceTime x HUI Walkthrough Demo](media/hui_a1ii_demo.gif)

*[Download full-resolution 640×480 H.264 MP4 walkthrough](media/hui_a1ii_demo.mp4)*

---

## Screenshots

| L0 Full HUD + Live Histogram | L0 Minimal + Zero-Chrome Speed-Edit | L1 Control (Zero Top Chrome · 56px) |
|---|---|---|
| ![L0 Full HUD](x2d_menu/screenshots/01_l0_full_hud_hist.png) | ![L0 Speed-Edit](x2d_menu/screenshots/02_l0_minimal_speed_edit.png) | ![L1 Control Still](x2d_menu/screenshots/03_l1_control_still.png) |

| L1 Control (Movie + Live VU) | Hasselblad 2×2 Sections Hub | L2 Exposure Comp + Histogram |
|---|---|---|
| ![L1 Control Movie](x2d_menu/screenshots/04_l1_control_movie.png) | ![Sections Hub](x2d_menu/screenshots/16_hub_sections.png) | ![L2 EV Histogram](x2d_menu/screenshots/05_l2_ev_histogram.png) |

| L2 Subject Rec (`Auto` AF+ & Eye) | L2 ISO (+ Auto Min Shutter) | L2 Drive (+ Pre-Capture & C5) |
|---|---|---|
| ![L2 Subject Auto](x2d_menu/screenshots/06_l2_subject_auto.png) | ![L2 ISO](x2d_menu/screenshots/07_l2_iso_automin.png) | ![L2 Drive](x2d_menu/screenshots/08_l2_drive_precapture.png) |

| L2 WB Kelvin Temp (Spectral Ruler) | L2 WB Giant 2D A–B / G–M Tint Pad | L3 Paginated 4-Row Pro Sheet |
|---|---|---|
| ![L2 WB Temp](x2d_menu/screenshots/09_l2_wb_temp.png) | ![L2 WB Tint Pad](x2d_menu/screenshots/09b_l2_wb_tintpad.png) | ![L3 Swiss Table](x2d_menu/screenshots/10_l3_swiss_table.png) |

| Plain-English `FIND` Index | Named Custom Profiles (`MR1–MR4`) | Video Conflicts (Calm Dimming) |
|---|---|---|
| ![FIND Index](x2d_menu/screenshots/11_find_index.png) | ![Profiles](x2d_menu/screenshots/12_profiles_mr.png) | ![Video Conflicts](x2d_menu/screenshots/13_video_conflicts.png) |

| Sunlight Boost Theme | Night Red Theme | Storage Telemetry (Read-Only) |
|---|---|---|
| ![Sunlight](x2d_menu/screenshots/14_theme_sunlight.png) | ![Night Red](x2d_menu/screenshots/15_theme_night_red.png) | ![Storage RO](x2d_menu/screenshots/17_l2_storage_ro.png) |

---

## Quick Start

### 1. Run the Interactive macOS Simulator (`640×480` SDL2)
Requires Homebrew SDL2 (`brew install sdl2`):

```bash
make -C x2d_menu/platform/mac_sim all
./x2d_menu/platform/mac_sim/hui_sim
```

**Controls:** Mouse click/drag = Touch (L0 Ribbon, Tiles, Vernier Faders, 2D WB Pad) · Arrows / Enter / Backspace = D-pad · `[` / `]` = Front Dial · `-` / `=` = Rear Dial · `1–5` = Tabs · `I` = Cycle L0 HUD (`Full / Minimal / Clean`) · `S / A / E / W` = Zero-Chrome Speed-Edit Plate in L0 · `G` = `FIND` Index · `R` = `MR1–MR4` Profiles · `T` = Theme · `M` / `Esc` = Unwind / Live View · `P` = Save PNG.

### 2. Offline Verification & Emulation
One command runs everything and stops at the first failure: the static firmware checks, the core unit tests, the hook and probe emulation, the recon regression tests, the simulated USB session, and a mutation check that proves each safety test catches its regression:

```bash
x2d_menu/verify.sh
```

### 3. Physical A1 II (Firmware 4.00, RAM-Only over USB)
Follow [x2d_menu/docs/A1II_FIRST_TRY.md](x2d_menu/docs/A1II_FIRST_TRY.md) (camera prep, cold boot, and safety notes). All binaries are pinned by SHA-256, `< 50 KB` per USB packet, and RAM-only (battery pull for 10 s restores stock):

```bash
# 1. Read-only recon probe (already verified on A1 II 4.00)
./macos/hui_recon_readonly.command

# 2. RAM-only staged install (1 USB session: recon -> 4 overlay chunks -> SHA-256 verify -> hook)
./macos/hui_install_ramonly.command

# 3. Restore stock appFw.so in RAM without rebooting (or just pull the battery for 10 s)
./macos/hui_putback_ramonly.command
```

---

## Credits & Licenses

Unofficial, experimental research project—**not affiliated with or endorsed by Sony Corporation or Hasselblad AB**. No Sony firmware binaries or proprietary fonts are distributed here.

- **[ArcaneLantern/a1ii-open-gate-test](https://github.com/ArcaneLantern/a1ii-open-gate-test)** (GPLv3) — Original A1 II Ver. 4.00 RAM-only USB service runner (`CT1`/`CT6`), `process_input_event` hook research, and [AGENTS.md](AGENTS.md) camera safety rules.
- **[ma1co/Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE)** (MIT) — Sony Senser USB service-mode library (vendored under `windows/tools/third_party/sony-pmca-re`).
- **[Inter v4.1](https://rsms.me/inter/)** by Rasmus Andersson (SIL Open Font License 1.1) — Embedded anti-aliased UI typography.
- **[DavidBuchanan314/fwtool.py](https://github.com/DavidBuchanan314/fwtool.py)** — Offline CXD90057 firmware unpacking tool used during clean-room static analysis.
- **SpaceTime** (*Optical Monolith × Command Surface*) & **Hasselblad X2D II ("HUI")** — Visual grammar, vernier faders, flush hairline tables, and minimalist camera UX inspiration.
