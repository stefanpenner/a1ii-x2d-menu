#!/bin/bash
# Multi-body Sony BIONZ XR: strictly READ-ONLY HUI recon probe (hui_recon v2).
# READ-ONLY: nothing in the camera's memory or settings is changed.
# Options: --body <a1m2_400|a1_400|a7r5_400>, -y/--yes, --dry-run, --selftest, --remove-only, --clear-result <sha256>
printf '\033]0;%s\007' "VoidSony HUI Recon (Read-Only)"
cd "$(dirname "$0")" || exit 1
close() { echo; read -r -p "Press Return to close. "; exit "$1"; }
SCRIPT="$PWD/../x2d_menu/tools/hui_recon_run.py"
PRIVATE="$PWD/../windows/camera_private"
for cand in "$HUI_PY" "/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python" "$PWD/.venv/bin/python"; do
  if [ -n "$cand" ] && [ -x "$cand" ] && "$cand" -c 'import usb, Cryptodome, unicorn, elftools' 2>/dev/null; then PY="$cand"; break; fi
done
if [ -z "$PY" ]; then
  echo "No Python with pyusb, pycryptodomex, unicorn and pyelftools found. Set HUI_PY to one."
  close 1
fi
AUTO=0; BODY=""; EXTRA=()
while [ $# -gt 0 ]; do
  case "$1" in
    -y|--yes) AUTO=1 ;;
    --body) BODY="$2"; shift ;;
    *) EXTRA+=("$1") ;;
  esac
  shift
done
case " ${EXTRA[*]} " in
  *" --dry-run "*|*" --selftest "*) "$PY" -B "$SCRIPT" ${BODY:+--body "$BODY"} "${EXTRA[@]}"; close $? ;;
esac
if [ -z "$BODY" ]; then
  if [ "$AUTO" -eq 1 ]; then
    BODY="a1m2_400"
  else
    echo "Select camera body (fw 4.00):"
    echo "  1) Sony a1 II  (a1m2_400 — recon_verified)"
    echo "  2) Sony a1     (a1_400   — emulated, untested on HW)"
    echo "  3) Sony a7R V  (a7r5_400 — emulated, untested on HW)"
    read -r -p "Choice [1]: " PICK
    case "${PICK:-1}" in
      2|a1|a1_400) BODY="a1_400" ;;
      3|a7rv|a7r5|a7r5_400) BODY="a7r5_400" ;;
      *) BODY="a1m2_400" ;;
    esac
  fi
fi
FWV="4.00"
if [ "$AUTO" -eq 0 ]; then
  read -r -p "Firmware version shown on camera [4.00]: " INPUT_FW
  FWV="${INPUT_FW:-4.00}"
fi
echo "Running strictly READ-ONLY recon for $BODY (fw $FWV). Results go to windows/camera_private."
echo "macOS asks for your password: taking the camera over from its own USB driver needs admin rights."
sudo ${HUI_FW_ROOT:+HUI_FW_ROOT="$HUI_FW_ROOT"} ${A1M2_FW_APPFW:+A1M2_FW_APPFW="$A1M2_FW_APPFW"} \
  /bin/bash -c 'trap : INT; private=$1; shift; "$@"; status=$?
  [ -d "$private" ] && chown -R "$SUDO_UID:$SUDO_GID" "$private"; exit $status' \
  run "$PRIVATE" "$PY" -B "$SCRIPT" --body "$BODY" --go --firmware-shown "$FWV" "${EXTRA[@]}"
rc=$?
[ "$AUTO" -eq 1 ] && exit "$rc"
close "$rc"
