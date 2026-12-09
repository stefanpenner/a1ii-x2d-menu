#!/bin/bash
# Read-only pull of /tmp_wbshd/hui_trace.txt from the A1 II (zero writes, ~1 second).
cd "$(dirname "$0")" || exit 1
SCRIPT="$PWD/../x2d_menu/tools/hui_trace.py"
for cand in "$HUI_PY" "/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python" "$PWD/.venv/bin/python"; do
  if [ -n "$cand" ] && [ -x "$cand" ] && "$cand" -c 'import usb, Cryptodome' 2>/dev/null; then PY="$cand"; break; fi
done
sudo "$PY" -B "$SCRIPT"
