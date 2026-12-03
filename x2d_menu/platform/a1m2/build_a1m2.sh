#!/bin/bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
CORE="$(cd "$HERE/../../core" && pwd)"
PY="/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python"

# 1. Generate verified 120-byte AArch64 cave trampoline header
"$PY" "$HERE/gen_cave_trampoline.py"

# 2. Build resident RAM-only HUI overlay shared library (links pure-C99 core + A1 II backend)
"$PY" -m ziglang cc \
    -target aarch64-linux-gnu \
    -std=c99 -O2 -Wall -Wextra -Werror \
    -fPIC -shared \
    -fno-stack-protector -fno-asynchronous-unwind-tables \
    -Wl,-soname,libHuiOverlay.so -Wl,-z,max-page-size=4096 -s \
    "$HERE/hui_a1m2_overlay.c" \
    "$CORE/hui_gfx.c" "$CORE/hui_icons.c" "$CORE/hui_state.c" "$CORE/hui_render.c" "$CORE/hui_input.c" \
    -ldl -o "$HERE/libHuiOverlay.so"

# 3. Build freestanding single-packet libJit_a1m2_hui_install.so and libJit_a1m2_hui_putback.so
JIT_FLAGS=(
    -target aarch64-linux-gnu
    -std=gnu11 -O1 -Wall -Wextra -Werror
    -fPIC -shared -nostdlib -ffreestanding
    -fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables
    -Wl,-soname,libJit.so -Wl,--no-undefined -Wl,-z,now -g0 -s -Wl,-z,max-page-size=4096
)
"$PY" -m ziglang cc "${JIT_FLAGS[@]}" -DACTION_INSTALL=1 "$HERE/hui_jit_ctl.c" -o "$HERE/libJit_a1m2_hui_install.so"
"$PY" -m ziglang cc "${JIT_FLAGS[@]}" -DACTION_PUTBACK=1 "$HERE/hui_jit_ctl.c" -o "$HERE/libJit_a1m2_hui_putback.so"

echo ""
echo "=== Built A1 II 4.00 RAM-Only HUI Binaries ==="
for f in libHuiOverlay.so libJit_a1m2_hui_install.so libJit_a1m2_hui_putback.so; do
    p="$HERE/$f"
    sz=$(stat -f %z "$p" 2>/dev/null || stat -c %s "$p")
    sha=$(shasum -a 256 "$p" | awk '{print $1}')
    printf "  %-30s  %7d bytes  sha256=%s\n" "$f" "$sz" "$sha"
    if [[ "$f" == libJit_* && "$sz" -ge 51200 ]]; then
        echo "ERROR: $f exceeds 50 KB single-packet limit!" >&2
        exit 1
    fi
done
