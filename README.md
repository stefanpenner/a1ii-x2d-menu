# VoidSony

A minimal, RAM-only touch and dial menu overlay for the **Sony α1 II (`ILCE-1M2`, firmware 4.00)**, inspired by the Hasselblad X2D interface in a pure-black Obsidian Void palette.

It is written in standalone C99 with no dynamic allocation and shares the same `640×480` renderer across the camera overlay (`libHuiOverlay.so`), a macOS SDL2 simulator, and a WebAssembly browser emulator.

**[Try the interactive Web Emulator →](https://iamstef.net/void-sony/)**

![Menu walkthrough demo](media/hui_a1ii_demo.gif)

*[Download full-resolution MP4](media/hui_a1ii_demo.mp4)*

## Status & Safety

- **RAM-only over USB.** Nothing is written to camera flash, no start-up loader is installed, and card formatting is not implemented. Pulling the battery for 10 seconds restores stock firmware. See [AGENTS.md](AGENTS.md) for the repo's camera safety rules.
- **Live camera bridge (RAM-only).** Wired for live telemetry (aperture/lens range, shutter, WB Kelvin, LCD brightness, 256-bin Y histogram), coalesced shooting controls, CP live-view OSD hiding, VDF OSD alpha overlay (auto-restored on close), and precision focus/multi-shot APIs — with zero `Backup_write*` or flash reachability.
- **What has run on hardware vs. emulation:**
  - **Ran on a physical α1 II (Ver. 4.00):** the read-only recon probe, OSD snapshot (`640×480` 16-bit `RGBA4444`, `VERDICT READY`), read-only live state probe (`31/31` accessors, `37/37` setters), and the RAM-only HUI overlay.
  - **Emulated / verified offline before every USB run:** static firmware checks, TLA+ proofs, 639 C unit tests, 13 Unicorn ARM64 emulation suites, simulated USB sessions, and 20/20 mutation checks.

## Try It in Your Browser or on macOS

The easiest way to try the menu is the **[interactive WebAssembly emulator](https://iamstef.net/void-sony/)** (built with `make -C x2d_menu/platform/web` using Zig and hosted via GitHub Pages from `docs/`).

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
| `M` / `Esc` | Toggle menu / unwind back to live view |
| `P` | Save screenshot (`PNG`) |

## Offline Verification

Run the full pure-Rust offline test suite (static firmware address checks, TLA+ proofs, 639 C unit tests, 13 Unicorn ARM64 hook/overlay emulation suites, read-only probe emulation, safety mutation checks, simulated USB CLI sessions, and 50,000-transition WASM invariants — zero Python required):

```bash
x2d_menu/verify.sh
```

## Running on a Physical α1 II (Firmware 4.00)

Read [x2d_menu/docs/A1II_FIRST_TRY.md](x2d_menu/docs/A1II_FIRST_TRY.md) first for camera prep and safety notes. All camera binaries are pinned by SHA-256 and loaded into RAM only.

### Quick Start (Standalone CLI — Recommended)

Install the prebuilt [`voidsony`](cli/) binary (verifies download SHA-256; bundles `libusb` and SHA-256-pinned camera payloads — no Rust, Python, or firmware unpacking required):

```bash
# macOS / Linux
curl -fsSL https://iamstef.net/void-sony/install.sh | sh

# Windows (PowerShell)
# irm https://iamstef.net/void-sony/install.ps1 | iex

voidsony check     # optional read-only hardware check
voidsony install   # load into RAM (short-press MENU for VoidSony, long-press for Stock Sony)
voidsony revert    # restore stock in RAM (or pull the battery for 10 s)
```

Or download directly from [GitHub Releases](https://github.com/stefanpenner/void-sony/releases/latest), or build from source with `cargo install --git https://github.com/stefanpenner/void-sony voidsony`.

### Developer / Python Launchers (macOS)

```bash
# 1. Read-only recon probe
./macos/hui_recon_readonly.command

# 2. RAM-only install (1 USB session)
./macos/hui_install_ramonly.command

# 3. Restore stock appFw.so in RAM without rebooting (or pull the battery for 10 s)
./macos/hui_putback_ramonly.command
```

## Credits, Licensing & Disclaimer

VoidSony is licensed under the [GNU GPL v3.0](LICENSE) (`voidsony-verifier` is dual-licensed `MIT OR Apache-2.0` for Unicorn `GPL-2.0` compatibility). Full third-party license texts and notices (including SIL OFL 1.1 for Inter, MIT for Sony-PMCA-RE, and LGPL-2.1 for libusb) are in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

This is an unofficial, experimental project and is **not affiliated with or endorsed by Sony Corporation or Hasselblad AB**. No Sony firmware binaries, `DeviceInfo.xml` payloads, or proprietary fonts are distributed inside the `voidsony` binary.

- **[ArcaneLantern/a1ii-open-gate-test](https://github.com/ArcaneLantern/a1ii-open-gate-test)** (GPLv3) — A1 II Ver. 4.00 RAM-only USB runner, `process_input_event` hook research, and [AGENTS.md](AGENTS.md) safety rules.
- **[ma1co/Sony-PMCA-RE](https://github.com/ma1co/Sony-PMCA-RE)** (MIT) — Sony Senser USB service-mode library (`windows/tools/third_party/sony-pmca-re`).
- **[Inter v4.1](https://rsms.me/inter/)** by Rasmus Andersson (SIL OFL 1.1) — Embedded UI font.
- **[DavidBuchanan314/fwtool.py](https://github.com/DavidBuchanan314/fwtool.py)** — Firmware unpacking tool used for offline static analysis.
- **Hasselblad X2D UI** — Visual and navigation inspiration.
