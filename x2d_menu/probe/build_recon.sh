#!/bin/bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="${OUT:-$HERE/libJit_a1m2_hui_recon.so}"   # OUT=... builds elsewhere (the reproducible-build test)
PY="${PY:-/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python}"

"$PY" -m ziglang cc \
    -target aarch64-linux-gnu \
    -std=gnu11 -O1 -Wall -Wextra -Werror \
    -fPIC -shared -nostdlib -ffreestanding \
    -fno-stack-protector -fno-builtin -fno-asynchronous-unwind-tables \
    -Wl,-soname,libJit.so -Wl,--no-undefined -Wl,-z,now -g0 -s -Wl,-z,max-page-size=4096 \
    "$HERE/hui_recon.c" -o "$OUT"

SIZE=$(stat -f %z "$OUT" 2>/dev/null || stat -c %s "$OUT")
SHA=$(shasum -a 256 "$OUT" | awk '{print $1}')
echo "Built: $OUT"
echo "Size:  $SIZE bytes (limit: 51200)"
echo "SHA256: $SHA"
if [ "$SIZE" -ge 51200 ]; then
    echo "ERROR: recon library exceeds 50 KB single-packet limit!" >&2
    exit 1
fi
