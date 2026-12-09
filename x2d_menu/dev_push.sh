#!/bin/bash
# Fast 1-command dev loop: parallel build -> C unit tests -> hot-reload onto connected A1 II.
set -euo pipefail
cd "$(dirname "$0")/.."
bash x2d_menu/platform/a1m2/build_a1m2.sh
make -s -C x2d_menu/platform/mac_sim test
exec ./macos/hui_install_ramonly.command -y "$@"
