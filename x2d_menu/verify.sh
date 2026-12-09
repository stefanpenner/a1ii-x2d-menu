#!/bin/bash
# Every offline check for the HUI kit, in order. Exits non-zero at the first failure. Sends nothing to any device.
#   x2d_menu/verify.sh            (PY=<python with unicorn, pyelftools, capstone, ziglang, pyusb, pycryptodomex> to override)
set -euo pipefail
cd "$(dirname "$0")/.."
PY="${PY:-/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python}"
step() { printf '\n==== %s\n' "$*"; }

step "1/7 firmware addresses, guards, symbols (static, real appFw.so / libObj.so 4.00)"
"$PY" x2d_menu/tools/re_verify_a1m2_addrs.py
step "2/7 HUI core unit tests + AArch64 freestanding build"
make -s -C x2d_menu/platform/mac_sim test aarch64-check
step "3/7 install/putback hook emulation (Unicorn, real appFw.so bytes)"
"$PY" x2d_menu/tests/test_emu_hui_hook.py
step "4/7 recon probe + runner regression tests (firmware facts, pin, reproducible build, gates)"
"$PY" x2d_menu/tests/test_hui_recon.py
step "5/7 recon probe emulation + whole USB session on the simulated camera"
"$PY" x2d_menu/tools/hui_recon_run.py --selftest
step "6/7 dry-run: the exact packets a live recon would send"
"$PY" x2d_menu/tools/hui_recon_run.py --dry-run
step "6b/7 OSD snapshot probe: regression tests, emulation (10 scenarios), simulated session, dry-run"
"$PY" x2d_menu/tests/test_hui_osd.py
"$PY" x2d_menu/tools/hui_osd_run.py --selftest
"$PY" x2d_menu/tools/hui_osd_run.py --dry-run | head -1
step "6c/7 Staged RAM-only install & putback: one_session simulated runs (8 steps + 1 step)"
"$PY" x2d_menu/tools/hui_camera_launch.py install --dry-run
"$PY" x2d_menu/tools/hui_camera_launch.py install --selftest
"$PY" x2d_menu/tools/hui_camera_launch.py putback --selftest
step "7/7 mutation check: each safety test must catch its regression"
"$PY" x2d_menu/tests/mutation_check.py
printf '\nALL OFFLINE CHECKS PASSED (nothing was sent to any device; only the read-only probes have run on a camera)\n'
