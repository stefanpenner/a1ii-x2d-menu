#!/bin/bash
# A1 II (firmware 4.00): RAM-ONLY staged HUI menu install (1 USB connection, 8 pinned steps).
#   1) read-only recon (must report READY, hook STOCK, cave 0)
#   2) 6 freestanding chunks (< 50 KB each) -> /tmp_wbshd/libHuiOverlay.so.staging
#   3) installer verifies exact SHA-256 on camera, renames, dlopens, installs cave FIRST & hook SECOND
# RAM-ONLY: zero flash writes; battery pull (10 s) restores stock firmware.
# Options: -y/--yes (no prompts, defaults to 4.00), --replug, --dry-run, --selftest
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
AUTO=0; EXTRA=()
for arg in "$@"; do
  case "$arg" in
    -y|--yes) AUTO=1 ;;
    *) EXTRA+=("$arg") ;;
  esac
done
case " ${EXTRA[*]} " in
  *" --dry-run "*|*" --selftest "*) "$PY" -B "$SCRIPT" install "${EXTRA[@]}"; close $? ;;
esac
echo "==== Sony A1 II (Ver. 4.00) — RAM-ONLY HUI Menu Install ===="
echo "Modifies running RAM only (zero flash writes). A battery pull (10 s) restores stock."
FWV="4.00"
if [ "$AUTO" -eq 0 ]; then
  read -r -p "Firmware version [4.00]: " INPUT_FW
  FWV="${INPUT_FW:-4.00}"
  read -r -p "Install HUI into running RAM on A1 II $FWV? [Y/n]: " CONFIRM
  case "$CONFIRM" in
    [nN]*) echo "Cancelled. Nothing was sent."; close 1 ;;
  esac
fi
echo "Do NOT switch the camera off or unplug USB until it says it has finished."
echo "macOS asks for your password: taking the camera over from its own USB driver needs admin rights."
sudo ${A1M2_FW_APPFW:+A1M2_FW_APPFW="$A1M2_FW_APPFW"} /bin/bash -c 'trap : INT; private=$1; shift; "$@"; status=$?
  [ -d "$private" ] && chown -R "$SUDO_UID:$SUDO_GID" "$private"; exit $status' \
  run "$PRIVATE" "$PY" -B "$SCRIPT" install --go --writes-memory --firmware-shown "$FWV" "${EXTRA[@]}"
rc=$?
[ "$AUTO" -eq 1 ] && exit "$rc"
close "$rc"
