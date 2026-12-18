# Multi-Body Support & Testing Guide

VoidSony uses a **single-source-of-truth N-body architecture** so every Sony BIONZ XR camera body shares the same C99 UI core (`x2d_menu/core/`), shared Sony XR runtime (`x2d_menu/platform/sony_xr/`), shared read-only probes (`x2d_menu/probe/`), and multi-body Rust USB CLI (`cli/`).

## Supported Bodies & Honest Verification Status

| Body ID | Camera | Model | Firmware | Status | What Has Been Verified |
|---|---|---|---|---|---|
| `a1m2_400` | Sony α1 II | `ILCE-1M2` | `4.00` | **`recon_verified`** | Ran read-only recon, OSD snapshot (`640×480` `RGBA4444`), state-recon, and RAM-only overlay on physical hardware; static + 13/13 Unicorn ARM64 emulation passed. |
| `a1_400` | Sony α1 | `ILCE-1` | `4.00` | **`emulated`** | Official Sony 4.00 firmware unpacked & statically verified (4 hooks, 256 B zero cave, 29 pure accessors, 39 zero-`Backup_write*` setters); 13/13 Unicorn ARM64 + recon/OSD/state-recon/one-session emulation passed. **Not yet run on physical hardware.** |
| `a7r5_400` | Sony α7R V | `ILCE-7RM5` | `4.00` | **`emulated`** | Official Sony 4.00 firmware unpacked & statically verified (4 hooks, 1,088 B zero cave, 30 pure accessors, 40 zero-`Backup_write*` setters); 13/13 Unicorn ARM64 + recon/OSD/state-recon/one-session emulation passed. **Not yet run on physical hardware.** |

> **Safety reminder (`AGENTS.md`):** VoidSony is strictly **RAM-only over USB Mass Storage (MSC)**. It never writes camera flash, `/etc/ld.so.preload`, `/setting/`, or `Backup.bin`. Every setter is statically proven to have zero call-graph reachability to `Backup_write*` within 6 hops. Pulling the battery for 10 seconds always restores stock firmware.

---

## For Testers: Trying VoidSony on α1 or α7R V

### 1. Camera preparation

1. Confirm **Setup → Setup Option → Version** shows **Ver. 4.00** (exact match required; guards refuse any other firmware with zero writes).
2. Set **USB Connection Mode** to **Mass Storage (MSC)** and **USB Power Supply** to **On** (charged battery).
3. Put the camera in **STILL** mode (P/A/S/M) and do a **cold boot** (battery out 10 seconds, back in, power on) so `/tmp_wbshd/readcheck_result.txt` is clean.
4. Connect USB-C directly to your computer (unplug any other Sony USB devices; close Photos/Finder/Imaging Edge).

### 2. Recommended first test: strictly READ-ONLY check

Using the standalone Rust CLI (`voidsony`, built with `cargo build --release -p voidsony` — embeds all 3 bodies, zero Python required):

```bash
# List all embedded bodies and their readiness status
voidsony bodies

# Step 1 (READ-ONLY): verify guards, OSD dimensions/format, and clean cave on your camera
voidsony check --body a1_400      # alias: --body a1
# or:
voidsony check --body a7r5_400    # alias: --body a7rv

# Step 2 (READ-ONLY, optional): verify live telemetry accessors & setter prologues
voidsony state --body a1_400
```

Look for `== verdict: READY`, `hook@0x...: ... STOCK`, `cave_nonzero_bytes: 0`, and `gfx_fb_dims` / `bmp_format` in the output! Please share that read-only output in an issue/PR so the body can be promoted from `emulated` → `recon_verified`.

### 3. RAM-only install & revert

```bash
# Load VoidSony into camera RAM (zero flash writes)
voidsony install --body a1_400    # or --body a7r5_400

# Unplug USB:
#   Short-press MENU -> VoidSony overlay
#   Long-press MENU  -> Stock Sony menu escape hatch

# Revert to stock in RAM without rebooting (or pull the battery for 10 s):
voidsony revert --body a1_400
```

You can also run `--dry-run` on any body without connecting a camera:

```bash
voidsony install --body all --dry-run
```

---

## For Contributors: Adding Camera Body N+1

Every camera body lives in its own self-contained folder:

```text
x2d_menu/bodies/<body_id>/
  body.json        # metadata, model, firmware, status, capability flags
  addrs.json       # auto-discovered & verified appFw.so + libObj.so map
  build/           # generated headers, pinned AArch64 binaries, hui_pins.json
```

To add a new BIONZ XR body (e.g., `a7m5_100` or `fx2_101`):

1. **Unpack the official Sony `BODYDATA.DAT`** with `fwtool.py` into `$HUI_FW_ROOT/<body_id>/firmware.tar_unpacked/...` (outside the git repo).
2. **Create `x2d_menu/bodies/<body_id>/body.json`** (copy `a1_400/body.json` and update `id`, `name`, `model`, `tag`, `firmware`, `status: "scaffolded"`, `capabilities`).
3. **Auto-discover addresses & build pinned binaries:**
   ```bash
   python3 x2d_menu/tools/hui_cli.py discover --body <body_id> --write
   python3 x2d_menu/tools/hui_cli.py build --body <body_id>
   ```
4. **Verify statically and in Unicorn ARM64 emulation:**
   ```bash
   python3 x2d_menu/tools/hui_cli.py verify --body <body_id>
   ```
   Once all 13 Unicorn ARM64 suites and read-only probe suites pass, update `body.json` `"status": "emulated"` and rebuild `voidsony` (`cargo test -p voidsony` automatically picks up and tests the new body with zero Rust code changes!).
