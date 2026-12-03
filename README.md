# Hasselblad X2D II ("HUI")-Inspired Menu System for Sony α1 II (`ILCE-1M2`, Firmware 4.00)

An experimental, **RAM-only** full-screen touch + physical-dial menu overlay for the **Sony Alpha 1 II (ILCE-1M2, Ver. 4.00)**—combining the minimalist restraint of the Hasselblad X2D II ("HUI") with the full flagship depth of the Sony α1 II (Ver. 4.00 Real-time Recognition AF+ `Auto`, Pre-Capture, C5 Speed Boost, Open Gate guardrails, Pixel Shift, and 60+ settings organized into a strict 3-layer progressive disclosure hierarchy).

Built in **zero-malloc, freestanding C99** (`Inter v4.1`, SIL OFL 1.1) shared byte-for-byte between the AArch64 camera runtime (`640×480` box-filtered `libObj.so` OSD blit) and a native macOS `1024×682` SDL2 interactive simulator.

> **Safety & Status:** 100% **RAM-only** over USB service mode (zero flash writes, zero start-up loader, zero card-format calls—pulling the battery restores stock firmware). Live camera setting writes default to safe shadow mode (`HUI_ENABLE_LIVE_WRITES=0`) until hardware recon confirms live enum tables. Static firmware RE, `453/453` unit tests, `10/10` Unicorn ARM64 emulation tests, and visual QA across 14 screens all pass. **Not yet tested on physical A1 II hardware**—run the strictly read-only recon probe first.

![X2D-Menu HUI Walkthrough Demo](media/hui_a1ii_demo.gif)

*[Download full-resolution 1024×682 H.264 MP4 walkthrough](media/hui_a1ii_demo.mp4)*

---

## Screenshots

| L0 Live View HUD (Direct Tap-to-Scrub) | L1 Control (Still) | L1 Control (Movie + Live VU) |
|---|---|---|
| ![L0 Live View](x2d_menu/screenshots/01_l0_liveview_hud.png) | ![L1 Control Still](x2d_menu/screenshots/02_l1_control_still.png) | ![L1 Control Movie](x2d_menu/screenshots/03_l1_control_movie.png) |

| L2 Subject Rec (`Auto` AF+ & Eye Priority) | L2 ISO (+ Auto ISO Min Shutter) | L2 Drive (+ Pre-Capture & C5 Boost) |
|---|---|---|
| ![L2 Subject Rec](x2d_menu/screenshots/04_l2_subject_auto.png) | ![L2 ISO](x2d_menu/screenshots/05_l2_iso_automin.png) | ![L2 Drive](x2d_menu/screenshots/06_l2_drive_precapture.png) |

| L2 White Balance (+ 2D A–B / G–M Pad) | Plain-English `FIND` Index | Named Custom Profiles (`MR1–MR4`) |
|---|---|---|
| ![L2 WB Tint Pad](x2d_menu/screenshots/07_l2_wb_tintpad.png) | ![FIND Index](x2d_menu/screenshots/09_find_index.png) | ![Profiles](x2d_menu/screenshots/10_profiles_mr.png) |

| L3 Pro Drill-In Sheet | Sunlight Boost Theme | Night Red Theme |
|---|---|---|
| ![L3 Sheet](x2d_menu/screenshots/08_l3_pro_sheet.png) | ![Sunlight](x2d_menu/screenshots/13_theme_sunlight.png) | ![Night Red](x2d_menu/screenshots/14_theme_night_red.png) |

---

## UX Architecture (2026 Research Spec)

- **L0 Live View HUD:** Tapping any exposure value on the bottom ribbon pops *only* that L2 picker directly; center touch passes through to Sony Touch-AF.
- **L1 5-Tab Dashboard:** Always 6 spacious touch-and-dial tiles (`CONTROL`, `CAPTURE`, `FOCUS`, `VIDEO`, `SYSTEM`) with an interactive top bar, **Active-Risk Pills** (`PRE 0.5s`, `S35 CROP`, `OG 3:2`, `SILENT`), and a live physical dial legend.
- **L2 Contextual Pickers & L3 Pro Drill-In Sheets:** Tightly coupled controls stay together (ISO + Auto ISO Min Shutter; Subject Rec `Auto` + Eye Priority; Drive + Pre-Capture buffer + C5 Speed Boost; WB + 2D A–B/G–M pad) with max depth = 3, `< TAB · PARENT` breadcrumbs, calm conflict dimming, plain-English `FIND` quick-jump index, and 1-tap `MR1–MR4` profiles.
- See [x2d_menu/docs/UX_RESEARCH_2026_SPEC.md](x2d_menu/docs/UX_RESEARCH_2026_SPEC.md) and [x2d_menu/docs/A1M2_HUI_RE_MAP.md](x2d_menu/docs/A1M2_HUI_RE_MAP.md) for the full design and A1 II 4.00 firmware map.

---

## Quick Start

### 1. Run the Interactive macOS Simulator (`1024×682` SDL2)
Requires Homebrew SDL2 (`brew install sdl2`):

```bash
make -C x2d_menu/platform/mac_sim all
./x2d_menu/platform/mac_sim/hui_sim
```

**Controls:** Mouse click/drag = Touch · Arrows / Enter / Backspace = D-pad · `[` / `]` = Front Dial · `-` / `=` = Rear Dial · `1–5` = Tabs · `M` / `Esc` = Toggle L0 Live View ↔ L1 HUI · `P` = Save PNG.

### 2. Offline Verification & Emulation
```bash
python3 x2d_menu/tools/re_verify_a1m2_addrs.py
make -C x2d_menu/platform/mac_sim test aarch64-check
python3 x2d_menu/tools/hui_recon_run.py --selftest
python3 x2d_menu/tests/test_emu_hui_hook.py
```

### 3. Physical A1 II (Firmware 4.00, RAM-Only over USB)
Set **USB Connection Mode: Mass Storage (MSC)** and **USB Power Supply: Off**, and **always run the read-only recon probe first**:

```bash
# Step 1: Strictly read-only hardware recon (writes nothing to camera memory)
python3 x2d_menu/tools/hui_recon_run.py --go --firmware-shown 4.00

# Step 2: RAM-only install / putback (pulling the battery also restores stock)
python3 x2d_menu/tools/hui_camera_launch.py install --go --writes-memory --firmware-shown 4.00
python3 x2d_menu/tools/hui_camera_launch.py putback --go --writes-memory --firmware-shown 4.00
```

### Running from a Phone or Pocket Injector
- **Android (USB-C OTG):** Supported via **Termux + `termux-usb`** (`pkg install python libusb`, camera `USB Power Supply: Off`) or a 16 KB chunked Kotlin `UsbManager` APK.
- **iPhone (iOS):** Not supported directly (iOS blocks raw vendor-specific `libusb` bulk transfers). Use a tiny pocket USB-Host injector (e.g., **M5Stack CoreS3** or **Raspberry Pi Zero 2 W + PiSugar 3**).

---

## Credits & Licenses

This is an unofficial, experimental research project—**not affiliated with or endorsed by Sony Corporation or Hasselblad AB**. No Sony firmware binaries or proprietary fonts are distributed here.

- **[ArcaneLantern/a1ii-open-gate-test](https://github.com/ArcaneLantern/a1ii-open-gate-test)** (GPLv3) — Original A1 II Ver. 4.00 RAM-only USB service runner (`CT1`/`CT6`), `process_input_event` hook research, and [AGENTS.md](AGENTS.md) camera safety rules.
- **[ma1co/Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE)** (MIT) — Sony Senser USB service-mode library (vendored under `windows/tools/third_party/sony-pmca-re`).
- **[Inter v4.1](https://rsms.me/inter/)** by Rasmus Andersson (SIL Open Font License 1.1) — Embedded anti-aliased UI typography.
- **[DavidBuchanan314/fwtool.py](https://github.com/DavidBuchanan314/fwtool.py)** — Offline CXD90057 firmware unpacking tool used during clean-room static analysis.
- **Hasselblad X2D II ("HUI")** — Aesthetic & interaction inspiration for clean, uncluttered camera UI design.
