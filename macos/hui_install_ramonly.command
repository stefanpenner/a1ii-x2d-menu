#!/bin/bash
# A1 II (firmware 4.00): RAM-ONLY staged HUI menu install (1 USB connection, 8 pinned steps).
#   1) read-only recon (must report READY, hook STOCK, cave 0)
#   2) 6 freestanding chunks (< 50 KB each) -> /tmp_wbshd/libHuiOverlay.so.staging
#   3) installer verifies exact SHA-256 on camera, renames, dlopens, installs cave FIRST & hook SECOND
# RAM-ONLY: zero flash writes; battery pull (10 s) restores stock firmware.
# Pass --replug if the camera ever refuses a second library in one session.
printf '\033]0;%s\007' "A1 II HUI Menu Install (RAM-only)"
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
  *" --dry-run "*|*" --selftest "*) "$PY" -B "$SCRIPT" install "$@"; close $? ;;
esac
echo "==== Sony A1 II (Ver. 4.00) — RAM-ONLY HUI Menu Install ===="
echo "Modifies running RAM only (zero flash writes). A battery pull (10 s) restores stock."
read -r -p "Firmware version shown in the camera's menu (Setup, Version), e.g. 4.00: " FWV
read -r -p "Type YES to install HUI into running RAM on this A1 II: " CONFIRM
if [ "$CONFIRM" != "YES" ]; then
  echo "Cancelled. Nothing was sent."
  close 1
fi
echo "Do NOT switch the camera off or unplug USB until it says it has finished."
echo "macOS asks for your password: taking the camera over from its own USB driver needs admin rights."
sudo /bin/bash -c 'trap : INT; private=$1; shift; "$@"; status=$?
  [ -d "$private" ] && chown -R "$SUDO_UID:$SUDO_GID" "$private"; exit $status' \
  run "$PRIVATE" "$PY" -B "$SCRIPT" install --go --writes-memory --firmware-shown "$FWV" "$@"
close $?
