# First try on a real α1 II (ILCE-1M2, Ver. 4.00)

Prepared 2026-12-09. The read-only recon probe **ran on the owner's camera on 2026-12-09 and reported READY**. The overlay
install is **not** ready yet (see "Not ready yet" below).

## Status

| What | Status |
|---|---|
| `hui_recon` v2 probe (`x2d_menu/probe/libJit_a1m2_hui_recon.so`, 13,232 B, SHA-256 `bea68bad158d3d78c6d7a6ed9bd1397ebbc5a05f6e7ce157c55e7f62ee5dfabe`) | Built. Emulated in Unicorn on real appFw.so 4.00 pages (4 cases) |
| USB session for the probe (CT6 guard: one write, one load, one delete, one result read) | Emulated end to end on the kit's simulated camera (11 cases). The 15 guard refusals are checked |
| Probe on a physical α1 II | **Ran 2026-12-09: READY.** It reported a 640×480 16-bpp OSD (`fmt=1`). Measured facts are in [A1M2_HUI_RE_MAP.md §6](A1M2_HUI_RE_MAP.md); the result is kept as a test fixture (tests H1–H6) |
| Overlay install / putback over USB | **Not wired. The launcher refuses** |

## Changes made today, and why

1. **The probe no longer calls the appFw setting getters.** Disassembly of appFw.so 4.00 shows that `get_file_format` and
   `get_shoot_mode_switch_position` take their index in `w1`, not `w0`. v1 passed whatever was left in `w1`, which can reach an
   assert path. `get_iso_sensitivity` and the WB-temperature getter enter a model-access scope (`0x2bc06b4`). We can't assume
   that scope is safe from the USB service thread. Live writes are off, so these values aren't needed yet.
2. **The probe never dereferences the GRM rectangle result.** v1 treated it as a pointer. If the callee stores the `{x,y,w,h}`
   record itself, im.elf would crash. v2 prints the raw 16 bytes instead. Every GRM out-parameter is now a zeroed 16-byte buffer
   because the store widths of the virtual callees aren't verified.
3. **`--go` now goes through the kit's own CT6 runner**, the same way `a1m2_run.py check` does. Before, it called
   `ct6_level1_run.main(argv)`. That function takes no arguments and would have re-selected the runner's own pinned library. The
   probe is now **pinned by SHA-256** in `hui_recon_run.py` (`RECON_PIN`). Every live run first re-runs the probe emulation and the
   simulated session.
4. **`hui_camera_launch.py install|putback --go` now refuse** with an explanation. They used to fail on the same broken call.

What v2 still does on the camera, all of it reads: it reads `/proc/self/maps`, lists `/dev`, and compares appFw guard bytes. It
calls `dlsym` through appFw's PLT, which the kit's lcdcycle step already uses. It calls `GraphicsEngine::sys_getInstance`
(a pure load) and `getFramebufferWidth/Height`. It calls `GRM_screenGetOnBitmap` and the GRM bitmap getters (virtual calls on
the live bitmap). It calls `system_mode_acc` (pure address arithmetic). The remaining risk is that one of those calls faults when
made from the USB thread. That would restart im.elf. Everything is RAM-only, and a battery pull returns the camera to stock.

## Verification (offline)

`x2d_menu/verify.sh` runs every offline check and stops at the first failure:

- the static firmware checks;
- the 466 core unit tests and the AArch64 build;
- the hook emulation;
- [test_hui_recon.py](../tests/test_hui_recon.py), 19 tests:
  - **F**, firmware facts the fix rests on, disassembled from the real 4.00 files;
  - **B**, the probe binary is pinned, rebuilds bit for bit from source, and stays inside its appFw allowlist in emulation,
    and the v1 binary is rejected;
  - **R**, the runner refuses an unpinned binary, a wrong firmware version, or a missing firmware image, and a failing
    emulation gate stops it before any USB contact;
- the simulated session;
- the dry-run;
- [mutation_check.py](../tests/mutation_check.py), which puts each regression back (the v1 probe, a rect dereference, a
  removed gate, an unpinned binary, the old launcher, ...) and requires the matching test to fail. It currently kills
  11 of 11 mutations.

The firmware-backed tests fail rather than skip when the extracted firmware is missing.

## Before you start

1. On the Mac: `x2d_menu/verify.sh` ends with `ALL OFFLINE CHECKS PASSED`.
2. The camera menu shows **Ver. 4.00**. If it shows any other version, stop.
3. **USB Connection Mode: Mass Storage (MSC)**. Use a charged battery. Unplug any other Sony USB device.
4. Mode switch on **STILL**, mode dial on P/A/S/M.
5. **Cold boot**: battery out for 10 s, then power on. This clears any old `/tmp_wbshd/readcheck_result.txt`, for example from
   the open-gate check. That file shares the same path, and the run stops if one is there.

6. At the prompt, type only `4.00`, without "Ver.".

## Run

```bash
./macos/hui_recon_readonly.command        # asks for the firmware version, then your Mac password (USB takeover)
```

or the CLI with the same effect:

```bash
sudo /Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python -B x2d_menu/tools/hui_recon_run.py --go --firmware-shown 4.00
```

Leave the cable in until it prints `Library sent: yes. On the camera now: no (confirmed).`

## What comes back

The result is in the newest `windows/camera_private/CT6_*` folder: `readcheck_result.txt` and `hui_recon_report.txt`. The
lines that decide the next step:

- `== verdict: READY` and `hook 0x1d22164: STOCK`: the addresses match this camera.
- `gfx_fb_dims`, `bmp_format ... raw=`, `bmp_row_pixels`, `bmp_size`: the OSD plane's real size and format. Is it 640×480 or
  1024×682? Is it RGBA4444 or RGBA8888?
- `bmp_rect raw0=... raw1=...`: tells us whether `GRM_bitmapGetRectangle` hands back a pointer or the record itself.
- `system_mode ... val=`: the system mode word in STILL.

## If something goes wrong

- **The camera freezes or restarts during the run:** pull the battery for 10 s. Nothing was written to its memory or settings.
  Keep the session folder.
- **The run says a copy of the probe is left on the service partition** (the cable was cut after the write): run the launcher
  again. The runner recognises its own pinned copy, deletes it, and continues. `--remove-only` only deletes it.
- **"a result file is already on the RAM disk":** cold boot, then run again.

## Step 2: OSD pixel snapshot (done 2026-12-09)

`hui_osd` v1 ran on the camera and copied the 640×480 OSD frame while the camera showed its "Accessing..." USB screen. The frame
came from `/dev/mem` at the physical address the camera reported, which proves it's the frame. The result:

- **`fmt=1` is RGBA4444: red in the high nibble, alpha in the low** (`r<<12 | g<<8 | b<<4 | a`). Only that layout turns the
  screen into neutral grey text on opaque black (test O10). The overlay already packs pixels this way.
- The result is kept as a test fixture (tests O8–O11). The decoded PNGs are in the session folder.
- **A probe bug showed up on hardware:** v1 counted the RLE bytes in one pass over the live frame and emitted them in a second pass,
  so the header was 64 bytes too long once the UI redrew. The parser now cuts the block at the verdict line (O9).
  v2 (`53f6ff41…`) reads the frame once into a snapshot. An emulated scenario that redraws the frame mid-dump fails on v1 and passes
  on v2. v2 isn't needed on the camera again unless we want another snapshot (`./macos/hui_osd_readonly.command`).

## Step 3: RAM-only staged install (ready to try, NOT YET RUN on hardware)

`./macos/hui_install_ramonly.command` runs all 8 pinned steps in **one USB service session** (via `one_session.py`), after passing full Unicorn ARM64 emulation and simulated-session self-tests:

1. **Read-only recon (`hui_recon` v2)** — must report `VERDICT READY`, `hook STOCK`, `cave 0`. If not, nothing else is sent.
2. **6 freestanding chunk stagers (`stage_0..5`, `< 50 KB` each)** — write `libHuiOverlay.so` (260,280 B) into `/tmp_wbshd/libHuiOverlay.so.staging` on the RAM disk, with byte-for-byte `pread64` read-back on every chunk.
3. **Installer (`libJit_a1m2_hui_install.so`, 8,848 B)** — computes the **SHA-256** of `/tmp_wbshd/libHuiOverlay.so.staging` on the camera in freestanding C before calling `dlopen`. On exact match, renames it to `/tmp_wbshd/libHuiOverlay.so`, calls `dlopen(..., RTLD_NODELETE)`, calls `hui_a1m2_init`, writes the 120-byte cave FIRST, and writes the 4-byte branch at `0x1d22164` SECOND.

**Overlay fixes applied from hardware recon before this step:**
- Zeroed 16-byte out-buffers for every `GRM_*` query (protects stack against 8-byte stores from virtual callees).
- Default `osd_fmt = 1` (`RGBA4444`, verified on hardware).
- Gated `get_white_balance_temp()` behind `HUI_ENABLE_LIVE_WRITES` (so `hui_a1m2_init` calls only `system_mode_acc`).
- When HUI is closed, **only** the `MENU` button enters HUI; dials, touch, and all other buttons pass through untouched to Sony's stock firmware.
- Closing HUI clears the 640×480 OSD bitmap to transparent (`0x0000`) and calls `drawFramebuffer()`.

**How to run:**
1. Cold boot (battery out for 10 s), switch on **STILL**, wait for live view.
2. Connect USB (Mass Storage / MSC), then run:
   ```bash
   ./macos/hui_install_ramonly.command
   ```
3. Type `4.00`, then `YES`, then your Mac password. Leave the cable in until it says `HUI installed in RAM`.
4. Unplug USB and press **MENU** on the camera to open/close HUI.
   - If the camera rejects a second library in one USB session, cold boot and re-run with `--replug`:
     `./macos/hui_install_ramonly.command --replug`
   - To revert without rebooting: `./macos/hui_putback_ramonly.command`
   - To revert at any time: pull the battery for 10 seconds.

## Not ready yet (do not attempt)

- **Live setting writes** stay off (`HUI_ENABLE_LIVE_WRITES=0`). HUI runs in safe shadow mode on the camera until live setting getters/setters are verified.
- None of this is a start-up loader. Nothing here is installed on flash or survives a battery pull. The `AGENTS.md` loader rules aren't engaged.
