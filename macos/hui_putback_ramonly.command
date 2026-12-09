#!/bin/bash
# A1 II (firmware 4.00): RAM-ONLY HUI Menu Putback (restores stock appFw.so in RAM without rebooting).
printf '\033]0;%s\007' "A1 II HUI Menu Putback (RAM-only)"
cd "$(dirname "$0")" || exit 1
close() { echo; read -r -p "Press Return to close. "; exit "$1"; }
SCRIPT="$PWD/../x2d_menu/tools/hui_camera_launch.py"
PRIVATE="$PWD/../windows/camera_private"
for cand in "$HUI_PY" "/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python" "$PWD/.venv/bin/python"; do
  if [ -n "$cand" ] && [ -x "$cand" ] && "$cand" -c 'import usb, Cryptodome, unicorn, elftools' 2>/dev/null; then PY="$cand"; break; fi
done
if [ -z "$PY" ]; then
  echo "No Python with pyusb, pycryptodomex, unicorn and pyelftools found. Set HUI_PY to one."
  close 1
fi
case " $* " in
  *" --dry-run "*|*" --selftest "*) "$PY" -B "$SCRIPT" putback "$@"; close $? ;;
esac
read -r -p "Firmware version shown in the camera's menu (Setup, Version), e.g. 4.00: " FWV
echo "macOS asks for your password: taking the camera over from its own USB driver needs admin rights."
sudo /bin/bash -c 'trap : INT; private=$1; shift; "$@"; status=$?
  [ -d "$private" ] && chown -R "$SUDO_UID:$SUDO_GID" "$private"; exit $status' \
  run "$PRIVATE" "$PY" -B "$SCRIPT" putback --go --writes-memory --firmware-shown "$FWV" "$@"
close $?
