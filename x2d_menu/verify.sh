#!/bin/bash
# Every offline check for the HUI kit, in order. Exits non-zero at the first failure. Sends nothing to any device.
#   x2d_menu/verify.sh            (PY=<python with unicorn, pyelftools, capstone, ziglang, pyusb, pycryptodomex> to override)
set -euo pipefail
cd "$(dirname "$0")/.."
PY="${PY:-/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python}"
step() { printf '\n==== %s\n' "$*"; }

step "1/7 firmware addresses, guards, symbols (static, real appFw.so / libObj.so 4.00)"
"$PY" x2d_menu/tools/re_verify_a1m2_addrs.py
step "1b/7 TLA+ FSM & 2-thread concurrency proofs + hui_fsm_gen.h SHA-256 freshness"
"$PY" -c "
import hashlib, re
from pathlib import Path
sha = hashlib.sha256(Path('x2d_menu/tla/HUI_UI_FSM.tla').read_bytes()).hexdigest()
hdr = Path('x2d_menu/core/hui_fsm_gen.h').read_text()
m = re.search(r'#define HUI_FSM_TLA_SHA256 \"([0-9a-f]+)\"', hdr)
assert m and m.group(1) == sha, f'hui_fsm_gen.h stale: hdr={m.group(1) if m else None} tla={sha}'
print(f'PASS: hui_fsm_gen.h matches HUI_UI_FSM.tla SHA-256 {sha[:16]}...')
"
if command -v /Users/stef/.ai/bin/tlc >/dev/null 2>&1; then
    (cd x2d_menu/tla && /Users/stef/.ai/bin/tlc HUI_UI_FSM.tla)
    (cd x2d_menu/tla && /Users/stef/.ai/bin/tlc -c A1II_OverlayConcurrency_Fixed.cfg A1II_OverlayConcurrency.tla)
    (cd x2d_menu/tla && ! /Users/stef/.ai/bin/tlc -c A1II_OverlayConcurrency_Buggy.cfg A1II_OverlayConcurrency.tla >/dev/null)
    echo "PASS: TLC verified HUI_UI_FSM & A1II_OverlayConcurrency (Fixed pass, Buggy caught)"
fi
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
step "6c/7 Staged RAM-only install, putback & live state-recon: one_session simulated runs"
"$PY" x2d_menu/tools/hui_camera_launch.py state-recon --selftest
"$PY" x2d_menu/tools/hui_camera_launch.py install --dry-run
"$PY" x2d_menu/tools/hui_camera_launch.py install --selftest
"$PY" x2d_menu/tools/hui_camera_launch.py putback --selftest
step "7/7 mutation check: each safety test must catch its regression"
"$PY" x2d_menu/tests/mutation_check.py
printf '\nALL OFFLINE CHECKS PASSED (nothing was sent to any device; only the read-only probes have run on a camera)\n'
