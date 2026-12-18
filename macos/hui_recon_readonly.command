#!/bin/bash
# A1 II (firmware 4.00): the HUI menu's READ-ONLY recon probe (hui_recon v2, SHA-256 bea68bad...).
# READ-ONLY: nothing in the camera's memory or settings is changed.
# Options: -y/--yes (no prompts, defaults to 4.00), --dry-run, --selftest, --remove-only, --clear-result <sha256>
printf '\033]0;%s\007' "A1 II HUI recon readonly (v2)"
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
AUTO=0; EXTRA=()
for arg in "$@"; do
  case "$arg" in
    -y|--yes) AUTO=1 ;;
    *) EXTRA+=("$arg") ;;
  esac
done
case " ${EXTRA[*]} " in
  *" --dry-run "*|*" --selftest "*) "$PY" -B "$SCRIPT" "${EXTRA[@]}"; close $? ;;
esac
FWV="4.00"
if [ "$AUTO" -eq 0 ]; then
  read -r -p "Firmware version [4.00]: " INPUT_FW
  FWV="${INPUT_FW:-4.00}"
fi
echo "The results go to windows/camera_private (newest CT6_ folder)."
echo "macOS asks for your password: taking the camera over from its own USB driver needs admin rights."
sudo ${A1M2_FW_APPFW:+A1M2_FW_APPFW="$A1M2_FW_APPFW"} /bin/bash -c 'trap : INT; private=$1; shift; "$@"; status=$?
  [ -d "$private" ] && chown -R "$SUDO_UID:$SUDO_GID" "$private"; exit $status' run "$PRIVATE" "$PY" -B "$SCRIPT" --go --firmware-shown "$FWV" "${EXTRA[@]}"
rc=$?
[ "$AUTO" -eq 1 ] && exit "$rc"
close "$rc"
