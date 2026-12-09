#!/usr/bin/env python3
"""Regression tests for the read-only OSD snapshot probe (hui_osd v1) and its runner.

Run:  <venv>/bin/python x2d_menu/tests/test_hui_osd.py      (also part of x2d_menu/verify.sh)
"""
import hashlib
import os
import subprocess
import sys
import tempfile
import types
import unittest
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "x2d_menu" / "tools"))
import hui_osd_run as O  # noqa: E402
import hui_recon_run as H  # noqa: E402

BUILD = REPO / "x2d_menu" / "probe" / "build_osd.sh"


class OsdProbe(unittest.TestCase):
    def test_O1_shipped_binary_matches_the_pin(self):
        self.assertEqual(hashlib.sha256(O.OSD_SO.read_bytes()).hexdigest(), O.OSD_PIN)

    def test_O2_binary_rebuilds_bit_for_bit_from_source(self):
        with tempfile.TemporaryDirectory() as d:
            out = Path(d) / "libJit.so"
            subprocess.run(["bash", str(BUILD)], env=dict(os.environ, OUT=str(out)), check=True, capture_output=True)
            self.assertEqual(hashlib.sha256(out.read_bytes()).hexdigest(), O.OSD_PIN)

    def test_O3_emulated_scenarios(self):
        lines = O.probe_unit_tests(O.OSD_SO.read_bytes())
        self.assertEqual(len(lines), 10, lines)

    def test_O4_whole_session_on_the_simulated_camera(self):
        self.assertEqual(len(H.session_selftest(H.use_ct6(O.OSD), O.OSD)), 11)
        H.use_ct6()                                        # leave the runner pointed at the default probe

    def test_O5_binary_names_no_lock_draw_or_swap_function(self):
        # Static: the only GRM names in the binary are the six query getters hui_recon v2 already called on the camera.
        b = O.OSD_SO.read_bytes()
        for bad in (b"LockBits", b"LockSwap", b"drawFramebuffer", b"Backup", b"/dev/mem", b"ld.so.preload", b"mount"):
            self.assertNotIn(bad, b)
        names = {n.decode() for n in __import__("re").findall(rb"GRM_[A-Za-z]+", b)}
        self.assertEqual(names, {"GRM_screenGetOnBitmap", "GRM_bitmapGetSize", "GRM_bitmapGetRowPixelCount", "GRM_bitmapGetFormat",
                                 "GRM_bitmapGetRectangle", "GRM_bitmapGetPhysicalAddress"})

    def test_O6_decoder_formats(self):
        f = O.FORMATS
        self.assertEqual(f["rgba4444"](0xF00F), (255, 0, 0, 255))
        self.assertEqual(f["argb4444"](0xFF00), (255, 0, 0, 255))
        self.assertEqual(f["rgb565"](0xF800), (255, 0, 0, 255))
        self.assertEqual(f["rgb565"](0x07E0), (0, 255, 0, 255))
        self.assertEqual(f["argb1555"](0xFC00), (255, 0, 0, 255))
        self.assertEqual(f["argb1555"](0x7C00)[3], 0)
        raw = b"".join(__import__("struct").pack("<HH", v, n) for v, n in ((1, 3), (2, 2)))
        self.assertEqual(O.rle_decode(raw, 6), [1, 1, 1, 2, 2, 0])          # short input pads with zeros

    def test_O7_failing_osd_gate_stops_before_usb(self):
        R, _ = H._ct6()
        contacted = []
        mod = types.ModuleType("ct1_stage2_service")
        mod.connect = lambda s: contacted.append(s)
        real_session = R.c.Session
        with mock.patch.dict(sys.modules, {"ct1_stage2_service": mod}), \
                mock.patch.object(R.c, "Session", lambda stage, **kw: real_session(stage, **dict(kw, write=False))), \
                mock.patch.object(O, "probe_unit_tests", mock.Mock(side_effect=AssertionError("gate"))), \
                self.assertRaises(AssertionError):
            H.run_usb("4.00", None, probe=O.OSD)
        self.assertEqual(contacted, [])
        H.use_ct6()


if __name__ == "__main__":
    unittest.main(verbosity=2)
