#!/usr/bin/env python3
"""Regression tests for the read-only OSD snapshot probe (hui_osd v2) and its runner; v1 hardware result as fixture.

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
        self.assertEqual(len(lines), 11, lines)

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


FIXTURE = REPO / "x2d_menu" / "tests" / "fixtures" / "a1m2_400_hui_osd_v1_20261209.bin"
FIXTURE_SHA256 = "8f721b9825d1e6f0ddb7c70fe822242ee1274adbbb86826383a47c247004687d"   # = manifest of CT6_20261209T192202Z_hui_osd_v1


class OsdHardware(unittest.TestCase):
    """hui_osd v1 on the owner's ILCE-1M2 4.00, 2026-12-09 12:22 local (the camera showed its USB "Accessing..." screen)."""

    @classmethod
    def setUpClass(cls):
        cls.raw = FIXTURE.read_bytes()
        cls.f = O.check_result(cls.raw)

    def test_O8_fixture_is_the_saved_session_result(self):
        self.assertEqual(hashlib.sha256(self.raw).hexdigest(), FIXTURE_SHA256)

    def test_O9_parser_survives_the_v1_length_mismatch(self):
        # v1 counted RLE bytes in one pass and emitted them in a second pass over a LIVE frame: the header says 11268, the
        # block holds fewer. The parser must end the block at the verdict line and flag it, not eat the trailer as pixels.
        s3 = self.f["s3"]
        self.assertTrue(self.f["complete"] and s3["dumped"] and self.f["header_ok"])
        self.assertTrue(s3["rle"]["length_mismatch"])
        self.assertLess(s3["rle"]["got"], s3["rle"]["raw"])
        self.assertEqual(s3["histogram"][0][0], 0x000F)
        self.assertNotIn(0x3D3D, dict(s3["histogram"]))                    # "==" from the trailer must not appear as a pixel
        self.assertEqual(sum(n for v, n in O.histogram(self.f["_rle"], 0, top=1 << 16)) >= 640 * 480, True)

    def test_O10_fmt1_is_rgba4444_red_in_the_high_nibble_alpha_in_the_low(self):
        # Sony's USB screen is neutral grey on black. Read as RGBA4444 the opaque colours are neutral (r = g = b within 1);
        # read as ARGB4444 the same values are blue-tinted. 0x000F (most of the screen) is then opaque black.
        px = O.rle_decode(self.f["_rle"], 640 * 480)
        counts = {}
        for v in px:
            counts[v] = counts.get(v, 0) + 1
        common = [(v, n) for v, n in counts.items() if n >= 20]

        def neutral_share(fmt, opaque):
            tot = ok = 0
            for v, n in common:
                r, g, b, a = O.FORMATS[fmt](v)
                if a < opaque:
                    continue
                tot += n
                ok += n * (max(r, g, b) - min(r, g, b) <= 17)
            return ok / tot if tot else 0.0
        self.assertGreater(neutral_share("rgba4444", 255), 0.99)
        self.assertLess(neutral_share("argb4444", 136), 0.10)
        self.assertEqual(O.FORMATS["rgba4444"](0x000F), (0, 0, 0, 255))
        # ... and the overlay already packs that layout (r<<12 | g<<8 | b<<4 | a).
        src = (REPO / "x2d_menu" / "platform" / "a1m2" / "hui_a1m2_overlay.c").read_text()
        self.assertIn("((quant4(r) << 12) | (quant4(g) << 8) | (quant4(b) << 4) | quant4(a))", src)

    def test_O11_frame_lives_in_dev_mem_at_the_reported_physical_address(self):
        cands = self.f["s3"]["candidates"]
        self.assertTrue(any("dev pgoff_phys 0x436e16100 PROVEN" in c for c in cands))
        self.assertTrue(any(c.startswith("phys-map") and "/dev/mem" in c for c in cands))
        self.assertEqual(self.f["s3"]["rle"]["va"], "0x7f6dbfd100")


if __name__ == "__main__":
    unittest.main(verbosity=2)
