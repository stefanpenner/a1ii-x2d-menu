# VoidSony

A minimal, RAM-only touch and dial menu overlay for **Sony BIONZ XR cameras** (**Sony α1 II**, **Sony α1**, and **Sony α7R V** on Ver. 4.00 — architected to scale to N bodies), inspired by the Hasselblad X2D interface in a pure-black Obsidian Void palette.

It is written in standalone C99 with no dynamic allocation and shares the same `640×480` renderer across every camera overlay (`libHuiOverlay.so`), a macOS SDL2 simulator, and a WebAssembly browser emulator.

**[Try the interactive Web Emulator →](https://iamstef.net/void-sony/)**

![Menu walkthrough demo](media/hui_a1ii_demo.gif)

*[Download full-resolution MP4](media/hui_a1ii_demo.mp4)*

## Supported Bodies & Honest Verification Status

| Body ID | Camera | Model | Firmware | Readiness | Hardware vs. Emulation |
|---|---|---|---|---|---|
| `a1m2_400` | Sony α1 II | `ILCE-1M2` | `4.00` | `recon_verified` | **Ran on physical α1 II:** read-only recon, OSD snapshot (`640×480` `RGBA4444`), state-recon, and RAM-only overlay. Full offline static + 13/13 Unicorn ARM64 emulation passed. |
| `a1_400` | Sony α1 | `ILCE-1` | `4.00` | `emulated` | **Emulated only (not yet run on physical hardware):** official 4.00 firmware statically verified (256 B zero cave, 29 pure accessors, 39 zero-`Backup_write*` setters) + 13/13 Unicorn ARM64 & simulated USB suites passed. |
| `a7r5_400` | Sony α7R V | `ILCE-7RM5` | `4.00` | `emulated` | **Emulated only (not yet run on physical hardware):** official 4.00 firmware statically verified (1,088 B zero cave, 30 pure accessors, 40 zero-`Backup_write*` setters) + 13/13 Unicorn ARM64 & simulated USB suites passed. |

- **RAM-only over USB.** Nothing is written to camera flash, no start-up loader is installed, and card formatting is not implemented. Pulling the battery for 10 seconds restores stock firmware. See [AGENTS.md](AGENTS.md) for the repo's camera safety rules.
- **Live camera bridge (RAM-only).** Wired for live telemetry (aperture/lens range, shutter, WB Kelvin, LCD brightness, 256-bin Y histogram), coalesced shooting controls, CP live-view OSD hiding, VDF OSD alpha overlay (auto-restored on close), and precision focus/multi-shot APIs — with zero `Backup_write*` or flash reachability (proven via 6-hop static call-graph analysis on every body).
- **Want to test on α1 / α7R V or add body N+1?** See [x2d_menu/docs/MULTI_BODY_GUIDE.md](x2d_menu/docs/MULTI_BODY_GUIDE.md).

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

Run the full offline test suite across all registered bodies (static firmware address checks, 6-hop `Backup_write*` safety audit, TLA+ proofs, 639 C unit tests, 13 Unicorn ARM64 hook/overlay emulation suites per body, read-only recon/OSD/state-recon emulation, 20/20 safety mutation checks, multi-body simulated USB CLI sessions, and 50,000-transition WASM invariants):

```bash
x2d_menu/verify.sh
```

## Running on a Physical Camera (Firmware 4.00)

Read [x2d_menu/docs/MULTI_BODY_GUIDE.md](x2d_menu/docs/MULTI_BODY_GUIDE.md) and [x2d_menu/docs/A1II_FIRST_TRY.md](x2d_menu/docs/A1II_FIRST_TRY.md) first for camera prep and safety notes. All camera binaries are pinned by SHA-256 and loaded into RAM only.

### Native Desktop App (macOS & Windows — Recommended)

[`voidsony-app`](app/) is a pure-Rust native desktop app (AppKit/CoreGraphics on macOS, Win32/GDI on Windows — zero Electron/WebView) that combines the **live 640×480 C99 camera emulator**, **multi-body RAM-only USB installer**, and **Sparkle 2 automatic updates** (macOS):

```bash
# Run locally on macOS or Windows
cargo run --release -p voidsony-app

# Package VoidSony.app + Sparkle 2 + .zip + .dmg on macOS
bash scripts/bundle-macos.sh --fetch-sparkle --zip --dmg
```

Download prebuilt `.dmg` (macOS) and `.zip` (Windows) packages from [GitHub Releases](https://github.com/stefanpenner/void-sony/releases/latest).

### Standalone Multi-Body Rust CLI

Install or build the [`voidsony`](cli/) binary (bundles `libusb` and SHA-256-pinned payloads for **all supported bodies** — no Python or firmware unpacking required):

```bash
# Build from source (or download from GitHub Releases)
cargo install --path cli

voidsony bodies                      # list all supported bodies & readiness status
voidsony check   --body a1_400       # strictly read-only hardware check (recommended first!)
voidsony install --body a1_400       # load into RAM (short-press MENU = VoidSony, long-press = Stock)
voidsony revert  --body a1_400       # restore stock in RAM (or pull the battery for 10 s)

# Aliases work too: --body a1ii | --body a1 | --body a7rv (or omit --body for USB auto-detect)
voidsony install --body all --dry-run
```

### Developer / Python Launchers (macOS)

```bash
# Unified multi-body developer CLI (list / discover / build / verify / recon / install / putback)
python3 x2d_menu/tools/hui_cli.py list

# Interactive macOS launchers (or pass --body a1_400 / a7r5_400 / a1m2_400)
./macos/hui_recon_readonly.command
./macos/hui_install_ramonly.command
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
