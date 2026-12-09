#!/bin/bash
# A1 II (firmware 4.00): the HUI menu's READ-ONLY OSD pixel snapshot (hui_osd v1, SHA-256 63ef2a0e...).
# READ-ONLY: nothing in the camera's memory or settings is changed. The probe is written to the service partition, loaded
# once, deleted in the same session, and its one result file (/tmp_wbshd/readcheck_result.txt, RAM disk) is fetched.
# Before sending anything, the runner re-runs the probe in Unicorn and the whole USB session on the simulated camera.
# Extra options are passed on, e.g.  --dry-run  --selftest  --remove-only  --clear-result <sha256>
printf '\033]0;%s\007' "A1 II HUI OSD snapshot readonly (v1)"
cd "$(dirname "$0")" || exit 1
close() { echo; read -r -p "Press Return to close. "; exit "$1"; }
SCRIPT="$PWD/../x2d_menu/tools/hui_osd_run.py"
PRIVATE="$PWD/../windows/camera_private"
# Needs pyusb, pycryptodomex, unicorn and pyelftools (the emulation gate runs before every live send).
for cand in "$HUI_PY" "/Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python" "$PWD/.venv/bin/python"; do
  if [ -n "$cand" ] && [ -x "$cand" ] && "$cand" -c 'import usb, Cryptodome, unicorn, elftools' 2>/dev/null; then PY="$cand"; break; fi
done
if [ -z "$PY" ]; then
  echo "No Python with pyusb, pycryptodomex, unicorn and pyelftools found. Set HUI_PY to one."
  close 1
fi
case " $* " in
  *" --dry-run "*|*" --selftest "*) "$PY" -B "$SCRIPT" "$@"; close $? ;;
esac
read -r -p "Firmware version shown in the camera's menu (Setup, Version), e.g. 4.00: " FWV
echo "The results go to windows/camera_private (newest CT6_ folder)."
echo "macOS asks for your password: taking the camera over from its own USB driver needs admin rights."
sudo /bin/bash -c 'trap : INT; private=$1; shift; "$@"; status=$?
  [ -d "$private" ] && chown -R "$SUDO_UID:$SUDO_GID" "$private"; exit $status' run "$PRIVATE" "$PY" -B "$SCRIPT" --go --firmware-shown "$FWV" "$@"
close $?
