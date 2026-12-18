#!/bin/bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
CORE="$(cd "$HERE/../../core" && pwd)"
PY="${PY:-/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python}"

# 1. Generate verified 120-byte AArch64 cave trampoline header
"$PY" "$HERE/gen_cave_trampoline.py"

# 2. Build resident RAM-only HUI overlay shared library (links pure-C99 core + A1 II backend)
#    Split optimization: -O2 on hot pixel/blit inner loops (hui_gfx.c, hui_a1m2_overlay.c),
#    -Os on cold state/menu/layout code -> cuts .text by >50% & drops USB stage chunks from 6 to 4!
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
"$PY" -m ziglang cc "${COMMON_FLAGS[@]}" -Os -c "$HERE/hui_a1m2_overlay.c" -o "$OBJ_DIR/overlay.o" &
"$PY" -m ziglang cc "${COMMON_FLAGS[@]}" -O2 -c "$CORE/hui_gfx.c"         -o "$OBJ_DIR/gfx.o"     &
"$PY" -m ziglang cc "${COMMON_FLAGS[@]}" -Os -c "$CORE/hui_icons.c"       -o "$OBJ_DIR/icons.o"   &
"$PY" -m ziglang cc "${COMMON_FLAGS[@]}" -Os -c "$CORE/hui_state.c"       -o "$OBJ_DIR/state.o"   &
"$PY" -m ziglang cc "${COMMON_FLAGS[@]}" -Os -c "$CORE/hui_render.c"      -o "$OBJ_DIR/render.o"  &
"$PY" -m ziglang cc "${COMMON_FLAGS[@]}" -Os -c "$CORE/hui_input.c"       -o "$OBJ_DIR/input.o"   &
wait
"$PY" -m ziglang cc \
    -target aarch64-linux-gnu -shared \
    -Wl,-soname,libHuiOverlay.so -Wl,-Bsymbolic -Wl,-z,now -Wl,-z,max-page-size=4096 -Wl,--gc-sections -s \
    "$OBJ_DIR/overlay.o" "$OBJ_DIR/gfx.o" "$OBJ_DIR/icons.o" "$OBJ_DIR/state.o" "$OBJ_DIR/render.o" "$OBJ_DIR/input.o" \
    -ldl -o "$HERE/libHuiOverlay.so"

# 3. Split libHuiOverlay.so into <= 44,000-byte C chunk headers + SHA-256 metadata header
"$PY" "$HERE/gen_stage_chunks.py"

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
    "$PY" -m ziglang cc "${JIT_FLAGS[@]}" \
        "-DSTAGE_CHUNK_HDR=\"stage_chunks/${base}.h\"" \
        "$HERE/hui_stage.c" -o "$HERE/libJit_a1m2_hui_stage_${idx}.so" &
    PIDS+=($!)
done
"$PY" -m ziglang cc "${JIT_FLAGS[@]}" -DACTION_INSTALL=1 "$HERE/hui_jit_ctl.c" -o "$HERE/libJit_a1m2_hui_install.so" &
PIDS+=($!)
"$PY" -m ziglang cc "${JIT_FLAGS[@]}" -DACTION_PUTBACK=1 "$HERE/hui_jit_ctl.c" -o "$HERE/libJit_a1m2_hui_putback.so" &
PIDS+=($!)
for pid in "${PIDS[@]}"; do
    wait "$pid"
done

# 5. Audit sizes and emit pinned manifest (hui_pins.json)
"$PY" - "$HERE" <<'PYEOF'
import hashlib, json, sys
from pathlib import Path

here = Path(sys.argv[1])
stages = sorted(here.glob("libJit_a1m2_hui_stage_*.so"), key=lambda p: int(p.stem.rsplit("_", 1)[1]))
entries = [("overlay", here / "libHuiOverlay.so")]
for p in stages:
    entries.append((f"stage_{p.stem.rsplit('_', 1)[1]}", p))
entries += [("install", here / "libJit_a1m2_hui_install.so"), ("putback", here / "libJit_a1m2_hui_putback.so")]

pins = {"overlay": {}, "stages": [], "install": {}, "putback": {}}
print("\n=== Built A1 II 4.00 RAM-Only HUI Binaries ===")
for key, p in entries:
    b = p.read_bytes()
    sha = hashlib.sha256(b).hexdigest()
    print(f"  {p.name:32s}  {len(b):7d} bytes  sha256={sha}")
    if p.name.startswith("libJit_") and len(b) >= 51200:
        raise SystemExit(f"ERROR: {p.name} exceeds 50 KB single-packet limit ({len(b)} >= 51200)!")
    rec = {"file": p.name, "size": len(b), "sha256": sha}
    if key.startswith("stage_"):
        pins["stages"].append(rec)
    else:
        pins[key] = rec

(here / "hui_pins.json").write_text(json.dumps(pins, indent=2) + "\n", encoding="utf8")
print(f"Wrote {here / 'hui_pins.json'} ({len(pins['stages'])} stage chunks)")
PYEOF
