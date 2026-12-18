#!/bin/bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
X2D="$(cd "$HERE/.." && pwd)"
BODY="${BODY:-a1m2_400}"
BDIR="$X2D/bodies/$BODY/build"
USER_OUT="${OUT:-}"
OUT="${OUT:-$BDIR/libJit_${BODY}_hui_state_recon.so}"
PY="${PY:-/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python}"

mkdir -p "$BDIR" "$(dirname "$OUT")"
if [ ! -f "$BDIR/hui_body_addrs.h" ]; then
    "$PY" "$X2D/platform/sony_xr/gen_body_header.py" --body "$BODY"
fi

"$PY" -m ziglang cc \
    -target aarch64-linux-gnu \
    -std=gnu11 -O1 -Wall -Wextra -Werror \
    -I"$BDIR" \
    -fPIC -shared -nostdlib -ffreestanding \
    -fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables \
    -Wl,-soname,libJit.so -Wl,--no-undefined -Wl,-z,now -g0 -s -Wl,-z,max-page-size=4096 \
    "$HERE/hui_state_recon.c" -o "$OUT"

SIZE=$(stat -f %z "$OUT" 2>/dev/null || stat -c %s "$OUT")
SHA=$(shasum -a 256 "$OUT" | awk '{print $1}')
echo "Built: $OUT ($BODY)"
echo "Size:  $SIZE bytes (limit: 51200)"
echo "SHA256: $SHA"
if [ "$SIZE" -ge 51200 ]; then
    echo "ERROR: state recon library exceeds 50 KB single-packet limit!" >&2
    exit 1
fi
if [ -z "$USER_OUT" ] && [ "$BODY" = "a1m2_400" ]; then
    cp "$OUT" "$HERE/libJit_a1m2_hui_state_recon.so"
fi
