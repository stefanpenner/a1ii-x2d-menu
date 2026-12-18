#!/bin/bash
# Every offline check for VoidSony, in order. Exits non-zero at the first failure. Sends nothing to any device.
# Runs natively in Rust (`voidsony-verifier`) with zero Python/venv dependency.
#   x2d_menu/verify.sh
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ "$(uname -s)" == "Darwin" && -x /usr/bin/clang ]]; then
    export CC="${CC:-/usr/bin/clang}"
    export CXX="${CXX:-/usr/bin/clang++}"
    export SDKROOT="${SDKROOT:-$(xcrun --show-sdk-path 2>/dev/null || true)}"
fi

exec cargo run -q -p voidsony-verifier -- verify
