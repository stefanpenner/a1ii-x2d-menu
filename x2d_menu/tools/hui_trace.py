#!/usr/bin/env python3
"""Read-only fetcher for /tmp_wbshd/hui_trace.txt over USB service mode (zero writes to camera)."""
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
CT6_DIR = REPO_ROOT / "windows" / "tools" / "camera_tests" / "CT6_memory_read_check"
sys.path.insert(0, str(CT6_DIR.parent / "CT1_usb_first_contact"))
sys.path.insert(0, str(CT6_DIR))

import ct1_common as c  # noqa: E402
import ct1_stage2_service as service  # noqa: E402
import ct6_level1_run as R  # noqa: E402

TRACE_PATH = b"../../tmp_wbshd/hui_trace.txt"


def main() -> int:
    # Strictly read-only rule list: only SET_FILE_PATH(TRACE_PATH) and GET_FILE2
    ro_rules = {
        (c.PFUNC_ADJUST, 0x1001, R.SET_FILE_PATH): ("SET_FILE_PATH", lambda p: p == b"\x00" + TRACE_PATH),
        (c.PFUNC_ADJUST, 0x1001, R.GET_FILE2):     ("GET_FILE2",     lambda p: p == b"\x00\xff\x00"),
    }
    c.use_pmca()
    from pmca.usb.sony import SonySenserAuthDevice, SonySenserCamera, SonySenserDevice
    there, data = None, b""
    with c.Session("hui_trace", write=False, test="CT6") as session:
        inner = service.connect(session)
        driver = c.GuardedDriver(inner, session, "senser")
        auth = SonySenserAuthDevice(driver)
        auth.start()
        try:
            auth.authenticate()
            device = SonySenserDevice(driver)
            c.ServiceGuard(device, session, ro_rules)
            cam = SonySenserCamera(device)
            there, data = R.read(cam, TRACE_PATH)
        finally:
            auth.stop()
    if there is None:
        return 1
    if not there:
        print("No /tmp_wbshd/hui_trace.txt on camera yet (press MENU on the camera first).")
        return 1
    print("=== /tmp_wbshd/hui_trace.txt (%d bytes) ===" % len(data))
    print(data.decode("utf8", "replace"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
