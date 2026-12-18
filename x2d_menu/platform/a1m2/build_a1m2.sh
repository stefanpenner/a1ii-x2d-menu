#!/bin/bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
CORE="$(cd "$HERE/../../core" && pwd)"

# Use system clang on macOS if available so Cargo/CMake C builds find Apple SDK headers.
if [[ "$(uname -s)" == "Darwin" && -x /usr/bin/clang ]]; then
    export CC="${CC:-/usr/bin/clang}"
    export CXX="${CXX:-/usr/bin/clang++}"
    export SDKROOT="${SDKROOT:-$(xcrun --show-sdk-path 2>/dev/null || true)}"
fi

# Prefer native `zig cc` (zero Python required); fall back to `python -m ziglang cc`.
if command -v "${ZIG:-zig}" >/dev/null 2>&1; then
    ZIG_CC=("${ZIG:-zig}" cc)
else
    PY="${PY:-/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python}"
    ZIG_CC=("$PY" -m ziglang cc)
fi

# Build the VoidSony Rust verifier/codegen CLI once.
cargo build -q --manifest-path "$ROOT/Cargo.toml" -p voidsony-verifier
TARGET_DIR="$(cargo metadata --manifest-path "$ROOT/Cargo.toml" --format-version 1 --no-deps | sed -n 's/.*"target_directory":"\([^"]*\)".*/\1/p')"
VERIFIER="$TARGET_DIR/debug/voidsony-verifier"

# 1. Generate verified AArch64 cave trampoline header (hui_cave_bytes.h)
"$VERIFIER" gen-cave

# 2. Build resident RAM-only HUI overlay shared library (links pure-C99 core + A1 II backend)
#    Split optimization: -O2 on hot pixel/blit inner loops (hui_gfx.c), -Os on cold menu/layout code
#    -ffixed-x18 -mgeneral-regs-only: never clobber platform reg x18 or caller SIMD/FP regs in hooks
#    -fvisibility=hidden -Wl,-Bsymbolic -Wl,-z,now: export only the 6 hui_a1m2_* entrypoints
LIVE_WRITES="${HUI_ENABLE_LIVE_WRITES:-1}"
COMMON_FLAGS=(
    -target aarch64-linux-gnu
    -std=c99 -Wall -Wextra -Werror
    -DHUI_SURFACE_RGBA4444=1
    "-DHUI_ENABLE_LIVE_WRITES=${LIVE_WRITES}"
    -fPIC -fvisibility=hidden
    -ffixed-x18 -mgeneral-regs-only
    -fno-stack-protector -fno-asynchronous-unwind-tables -fno-unwind-tables
    -ffunction-sections -fdata-sections
)
OBJ_DIR="$(mktemp -d)"
trap 'rm -rf "$OBJ_DIR"' EXIT
"${ZIG_CC[@]}" "${COMMON_FLAGS[@]}" -Os -c "$HERE/hui_a1m2_overlay.c" -o "$OBJ_DIR/overlay.o" &
"${ZIG_CC[@]}" "${COMMON_FLAGS[@]}" -O2 -c "$CORE/hui_gfx.c"          -o "$OBJ_DIR/gfx.o"     &
"${ZIG_CC[@]}" "${COMMON_FLAGS[@]}" -Os -c "$CORE/hui_icons.c"        -o "$OBJ_DIR/icons.o"   &
"${ZIG_CC[@]}" "${COMMON_FLAGS[@]}" -Os -c "$CORE/hui_state.c"        -o "$OBJ_DIR/state.o"   &
"${ZIG_CC[@]}" "${COMMON_FLAGS[@]}" -Os -c "$CORE/hui_render.c"       -o "$OBJ_DIR/render.o"  &
"${ZIG_CC[@]}" "${COMMON_FLAGS[@]}" -Os -c "$CORE/hui_input.c"        -o "$OBJ_DIR/input.o"   &
wait
"${ZIG_CC[@]}" \
    -target aarch64-linux-gnu -shared \
    -Wl,-soname,libHuiOverlay.so -Wl,-Bsymbolic -Wl,-z,now -Wl,-z,max-page-size=4096 -Wl,--gc-sections -s \
    "$OBJ_DIR/overlay.o" "$OBJ_DIR/gfx.o" "$OBJ_DIR/icons.o" "$OBJ_DIR/state.o" "$OBJ_DIR/render.o" "$OBJ_DIR/input.o" \
    -ldl -o "$HERE/libHuiOverlay.so"

# 3. Split libHuiOverlay.so into <= 44,000-byte C chunk headers + SHA-256 metadata header
"$VERIFIER" gen-chunks

# 4. Build freestanding single-packet stagers, installer, and putback (< 51,200 B each)
JIT_FLAGS=(
    -target aarch64-linux-gnu
    -std=gnu11 -O1 -Wall -Wextra -Werror
    -fPIC -shared -nostdlib -ffreestanding
    -fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables
    -Wl,-soname,libJit.so -Wl,--no-undefined -Wl,-z,now -g0 -s -Wl,-z,max-page-size=4096
)

rm -f "$HERE"/libJit_a1m2_hui_stage_*.so
PIDS=()
for hdr in "$HERE"/stage_chunks/chunk_*.h; do
    base="$(basename "$hdr" .h)"
    idx="${base#chunk_}"
    "${ZIG_CC[@]}" "${JIT_FLAGS[@]}" \
        "-DSTAGE_CHUNK_HDR=\"stage_chunks/${base}.h\"" \
        "$HERE/hui_stage.c" -o "$HERE/libJit_a1m2_hui_stage_${idx}.so" &
    PIDS+=($!)
done
"${ZIG_CC[@]}" "${JIT_FLAGS[@]}" -DACTION_INSTALL=1 "$HERE/hui_jit_ctl.c" -o "$HERE/libJit_a1m2_hui_install.so" &
PIDS+=($!)
"${ZIG_CC[@]}" "${JIT_FLAGS[@]}" -DACTION_PUTBACK=1 "$HERE/hui_jit_ctl.c" -o "$HERE/libJit_a1m2_hui_putback.so" &
PIDS+=($!)
for pid in "${PIDS[@]}"; do
    wait "$pid"
done

# 5. Audit sizes and emit pinned manifest (hui_pins.json)
"$VERIFIER" gen-pins
