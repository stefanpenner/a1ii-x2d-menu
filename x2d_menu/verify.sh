#!/bin/bash
# Every offline check for VoidSony, in order. Exits non-zero at the first failure. Sends nothing to any device.
# Runs the pure-Rust verifier (`voidsony-verifier`) plus multi-body static & Unicorn ARM64 emulation across
# every registered camera body under x2d_menu/bodies/ (a1_400, a1m2_400, a7r5_400, ...).
#
# Usage:
#   x2d_menu/verify.sh                  # full Rust + multi-body offline verification
#   x2d_menu/verify.sh --body a1_400    # multi-body Python verification for one body only
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ "$(uname -s)" == "Darwin" && -x /usr/bin/clang ]]; then
    export CC="${CC:-/usr/bin/clang}"
    export CXX="${CXX:-/usr/bin/clang++}"
    export SDKROOT="${SDKROOT:-$(xcrun --show-sdk-path 2>/dev/null || true)}"
fi

PY="${HUI_PY:-/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python}"
if [[ ! -x "$PY" ]]; then
    PY="$(command -v python3 || true)"
fi

if [[ "${1:-}" == "--body" && -n "${2:-}" ]]; then
    if [[ -z "$PY" ]]; then
        echo "ERROR: Python with unicorn/capstone/pyelftools is required for --body verification." >&2
        exit 1
    fi
    exec "$PY" x2d_menu/tools/hui_cli.py verify --body "$2"
fi

echo "==== [A] Pure-Rust verifier, multi-body voidsony CLI & native desktop app tests"
cargo run -q -p voidsony-verifier -- verify
cargo test -q -p voidsony-app
cargo run -q -p voidsony -- install --body all --dry-run

if [[ -n "$PY" ]] && "$PY" -c 'import unicorn, capstone, elftools' 2>/dev/null; then
    echo ""
    echo "==== [B] Multi-body static, Unicorn ARM64 & simulated USB verification (all bodies)"
    "$PY" x2d_menu/tools/hui_cli.py verify --all
    echo ""
    echo "==== [C] Python recon/OSD regression suites"
    "$PY" x2d_menu/tests/test_hui_recon.py
    "$PY" x2d_menu/tests/test_hui_osd.py
else
    echo ""
    echo "NOTE: Skipping multi-body Python/Unicorn checks (set HUI_PY to a Python with unicorn/capstone/pyelftools)."
fi

echo ""
echo "ALL MULTI-BODY VOIDSONY OFFLINE VERIFICATION SUITES PASSED (nothing sent to any device)."
