# Hasselblad X2D II ("HUI")-Inspired Refined Menu System for Sony A1 II (ILCE-1M2, fw 4.00)

A pure-C99, zero-dependency, **RAM-only** refined menu overlay for the Sony A1 II (`ILCE-1M2`, firmware `4.00`) inspired by the Hasselblad X2D II ("HUI") design language — replacing Sony's 55-tab menu maze with 5 flat, calm, tactile screens usable with both touch and Sony's physical dials/buttons.

---

## Camera Safety (`AGENTS.md` Compliance)

- **Strictly RAM-only via USB service mode** (`libJiritsu.so` `adj_cmd_set_file2` + `dlopen`). Nothing survives a battery pull or cold boot.
- **Zero flash persistence:** Never installs a start-up loader, never writes `/etc/ld.so.preload`, `/setting/`, `Backup.bin`, `Backup_write*`, or any flash partition.
- **Zero storage format capability:** Card formatting tools (`mkdosfs`, `uc_mkfs.elf`, `pformat.elf`, etc.) are completely absent and unreachable. The `STORAGE MEDIA` tile in `SYSTEM` is strictly read-only telemetry directing users to Sony's stock menu for formatting.
- **Guarded memory patching & atomic putback:** Every byte patched in `appFw.so` RAM (`0x1d22164` and zero-tail cave `0x4d0d8b0`) is protected by stock old-value guards, cache maintenance (`dc cvau` / `ic ivau`), read-back verification, automatic rollback on error, and a dedicated reverse-order putback library (`libJit_a1m2_hui_putback.so`).
- **Staged hardware bring-up:** Live camera setting writes are disabled by default (`HUI_ENABLE_LIVE_WRITES=0`) until the strictly read-only recon probe (`libJit_a1m2_hui_recon.so`) confirms live OSD pixel format and setting enum mappings on physical A1 II hardware.

---

## Verification & Honesty Matrix

| Component | Status | Evidence |
|---|---|---|
| A1 II 4.00 `appFw.so` & `libObj.so` addresses, guards, event table, `ds_event` touch offsets, `GRM_*` symbols | **Firmware-verified (static ELF + disassembly)** | `x2d_menu/tools/re_verify_a1m2_addrs.py` (PASS) |
| Pure-C99 HUI core (`1024×682` ARGB8888 renderer, 4 anti-aliased Avenir Next font faces, 5 screens, pickers, dual touch/dial input) | **Compiled & unit-tested (macOS + AArch64 freestanding)** | `make test`: **192/192 PASS**; `make aarch64-check`: 0 warnings, 0 external symbols |
| All 11 HUI screens & pickers visual design QA | **Visually verified via rendered PNGs** | `x2d_menu/screenshots/01_*.png` .. `11_*.png` |
| Read-only recon probe (`libJit_a1m2_hui_recon.so`, 14,728 B) | **Compiled & Unicorn ARM64 emulated** | `hui_recon_run.py --selftest` (3/3 PASS) |
| Installer (`libJit_a1m2_hui_install.so`, 6,504 B), Putback (`libJit_a1m2_hui_putback.so`, 5,160 B), 120-byte cave trampoline | **Compiled & Unicorn ARM64 emulated on real 4.00 `appFw.so` bytes** | `test_emu_hui_hook.py` (9/9 PASS: apply order, guard refusal, rollback, MENU/Touch/Dial swallow, reg preservation, byte-for-byte putback) |
| Resident AArch64 overlay (`libHuiOverlay.so`, 169,080 B) | **Compiled for `aarch64-linux-gnu`** | `build_a1m2.sh` (0 warnings, 0 forbidden tokens) |
| **Execution on physical Sony A1 II hardware** | **NOT YET RUN** | Run `hui_recon_run.py --go --firmware-shown 4.00` FIRST on hardware before any live install |

---

## Directory Layout

```text
x2d_menu/
├── README.md
├── docs/
│   └── A1M2_HUI_RE_MAP.md            # Verified A1 II 4.00 RE map (GRM OSD, events, ds_event, settings)
├── include/
│   └── a1m2_400_hui_addrs.h          # Verified C header of A1 II 4.00 VAs, event IDs & guard words
├── core/                             # Zero-dependency portable C99 HUI engine (shared macOS + A1 II)
│   ├── hui_types.h / hui_backend.h
│   ├── hui_font_atlas.h              # 4 crisp 8-bit antialiased Avenir Next faces (94.9 KB .rodata)
│   ├── hui_gfx.h / hui_gfx.c         # SDF antialiased rounded rects, circles, lines, UTF-8 text
│   ├── hui_icons.h / hui_icons.c     # Vector-drawn Swiss/Hasselblad UI icons
│   ├── hui_state.h / hui_state.c     # Full Sony A1 II setting tables & read-only storage telemetry
│   ├── hui_render.h / hui_render.c   # Top bar, 5-tab dock, 5 screens, scale/option/storage modals
│   └── hui_input.h / hui_input.c     # Dual Touch + A1 II Dial/D-pad/Button controller
├── probe/
│   ├── hui_recon.c                   # Strictly read-only freestanding AArch64 recon probe
│   ├── build_recon.sh
│   └── libJit_a1m2_hui_recon.so      # Built AArch64 probe (14,728 B)
├── platform/
│   ├── mac_sim/                      # Native 1024x682 macOS SDL2 interactive simulator
│   │   ├── hui_sim_main.c
│   │   ├── hui_png.h
│   │   └── Makefile
│   └── a1m2/                         # A1 II 4.00 RAM-only AArch64 backend + installer/putback
│       ├── hui_a1m2_overlay.c        # libHuiOverlay.so (GRM OSD blit + appFw event/setting bridge)
│       ├── gen_cave_trampoline.py    # Assembles & verifies 120-byte cave trampoline -> hui_cave_bytes.h
│       ├── hui_jit_ctl.c             # Builds libJit_a1m2_hui_install.so & libJit_a1m2_hui_putback.so
│       └── build_a1m2.sh
├── tools/
│   ├── gen_font_atlas.py             # Regenerates core/hui_font_atlas.h from macOS Avenir Next
│   ├── re_verify_a1m2_addrs.py       # Verifies all firmware addresses & guards against extracted 4.00
│   ├── hui_recon_run.py              # Read-only recon Unicorn selftest, dry-run & USB runner
│   └── hui_camera_launch.py          # RAM-only USB recon / install / putback launcher
├── tests/
│   ├── test_hui_core.c               # 192 C99 unit tests for core UI & state logic
│   └── test_emu_hui_hook.py          # 9 Unicorn ARM64 emulation suites on real 4.00 appFw.so bytes
└── screenshots/                      # Headless PNG renders of all 11 screens from the C renderer
```

---

## Quick Start Commands

### 1. Native macOS 1024×682 Interactive SDL2 Simulator
```bash
cd /Users/stef/src/ArcaneLantern/a1ii-x2d-menu/x2d_menu/platform/mac_sim
make all
./hui_sim
```
**Simulator Controls:**
- **Mouse click & drag**: Touchscreen (tap tiles, drag horizontal scales, tap presets & dock tabs)
- **Arrow keys / Enter / Backspace**: A1 II D-pad / Center / Trash (Back)
- **`[` / `]`**: Front Dial CCW / CW (scrubs focused tile directly!)
- **`-` / `=`**: Rear Dial CCW / CW
- **`1` – `5`**: Direct jump to `CONTROL`, `CAPTURE`, `FOCUS`, `VIDEO`, `SYSTEM`
- **`M` or `Esc`**: Toggle HUI overlay on/off over simulated α1 II live view
- **`P`**: Save screenshot (`hui_capture.png`)

Headless PNG dump of all 11 screens:
```bash
./hui_sim --dump-all-screens ../../screenshots
```

### 2. Run All Verification & Emulation Suites
```bash
cd /Users/stef/src/ArcaneLantern/a1ii-x2d-menu
PY=/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python

# 1. Verify all A1 II 4.00 firmware addresses, event table, GRM exports & guard bytes
$PY x2d_menu/tools/re_verify_a1m2_addrs.py

# 2. Core C99 unit tests (192 checks) + freestanding AArch64 compile check
make -C x2d_menu/platform/mac_sim test aarch64-check

# 3. Read-only recon probe Unicorn emulation & safety audit
$PY x2d_menu/tools/hui_recon_run.py --selftest
$PY x2d_menu/tools/hui_recon_run.py --dry-run

# 4. Hook installer, trampoline & putback Unicorn ARM64 emulation (9 suites)
$PY x2d_menu/tests/test_emu_hui_hook.py

# 5. USB launcher dry-run audit
$PY x2d_menu/tools/hui_camera_launch.py install --dry-run
```

### 3. Rebuild A1 II 4.00 AArch64 Binaries
```bash
cd /Users/stef/src/ArcaneLantern/a1ii-x2d-menu
bash x2d_menu/probe/build_recon.sh
bash x2d_menu/platform/a1m2/build_a1m2.sh
```

### 4. Physical A1 II 4.00 USB Workflow (RAM-Only, Run Recon FIRST)
```bash
PY=/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python

# Step 1 (ALWAYS FIRST): Strictly read-only recon (writes only /tmp_wbshd/readcheck_result.txt)
$PY x2d_menu/tools/hui_recon_run.py --go --firmware-shown 4.00

# Step 2 (After recon confirms VERDICT READY & OSD format): RAM-only install
$PY x2d_menu/tools/hui_camera_launch.py install --go --writes-memory --firmware-shown 4.00

# Step 3 (Restore stock appFw.so in RAM without rebooting — or simply pull battery):
$PY x2d_menu/tools/hui_camera_launch.py putback --go --writes-memory --firmware-shown 4.00
```
