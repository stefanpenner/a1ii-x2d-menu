#!/usr/bin/env python3
"""Regression tests for the read-only HUI recon probe (v2) and its USB runner.

Run:  <venv>/bin/python x2d_menu/tests/test_hui_recon.py        (or: make -C x2d_menu verify)

What these pin down, and why (see x2d_menu/docs/A1II_FIRST_TRY.md):
  F*  firmware facts the v2 fix rests on, read from the real appFw.so / libObj.so 4.00 with Capstone
  B*  the shipped probe binary: pinned, reproducible from source, behaves in emulation
  R*  the runner: pin enforcement, the emulation gate runs before any USB contact, refusals, result parsing

The firmware-backed tests FAIL (they do not skip) when the extracted firmware is missing: they are a safety gate.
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
import hui_recon_run as H  # noqa: E402

import capstone  # noqa: E402
from elftools.elf.elffile import ELFFile  # noqa: E402

LIB_DIR = H.FW_APPFW.parent
LIBOBJ_SHA256 = "9e5dd2479083304ff4d7c82072bea39e890e37640381d8d312cf1766a4bb3b7e"
BUILD = REPO / "x2d_menu" / "probe" / "build_recon.sh"
LAUNCH = REPO / "x2d_menu" / "tools" / "hui_camera_launch.py"


class _Elf:
    _cache = {}

    def __init__(self, name):
        path = LIB_DIR / name
        if not path.is_file():
            raise AssertionError(f"extracted firmware missing: {path} (these tests are a safety gate and do not skip)")
        self.data = path.read_bytes()
        import io
        self.elf = ELFFile(io.BytesIO(self.data))
        self.md = capstone.Cs(capstone.CS_ARCH_ARM64, capstone.CS_MODE_ARM)

    @classmethod
    def get(cls, name):
        if name not in cls._cache:
            cls._cache[name] = cls(name)
        return cls._cache[name]

    def insns(self, va, count):
        for seg in self.elf.iter_segments():
            if seg["p_type"] == "PT_LOAD" and seg["p_vaddr"] <= va < seg["p_vaddr"] + seg["p_filesz"]:
                off = seg["p_offset"] + va - seg["p_vaddr"]
                return [(i.mnemonic, i.op_str) for i in self.md.disasm(self.data[off:off + 4 * count], va)]
        raise AssertionError(f"{va:#x} not in a loaded segment")


# --------------------------------------------------------------------------- F: firmware facts

class FirmwareFacts(unittest.TestCase):
    def test_F1_firmware_files_are_the_pinned_400_build(self):
        self.assertEqual(hashlib.sha256(_Elf.get("appFw.so").data).hexdigest(), H.APPFW_SHA256)
        self.assertEqual(hashlib.sha256(_Elf.get("libObj.so").data).hexdigest(), LIBOBJ_SHA256)

    def test_F2_file_format_and_shoot_mode_getters_take_their_index_in_w1(self):
        # Why v2 must not call them as f(0): w0 is ignored (overwritten), the index is w1, and v1 left w1 as garbage.
        for va in (0x2C3B870, 0x2C3B59C):
            ins = _Elf.get("appFw.so").insns(va, 10)
            i_w1 = ins.index(("mov", "w19, w1"))
            i_x0 = ins.index(("mov", "x0, x22"))
            self.assertLess(i_x0, i_w1, f"{va:#x}: x0 is overwritten before anything reads it")
            self.assertFalse(any("x0" in ops or "w0" in ops for _, ops in ins[2:i_x0]), f"{va:#x}: x0/w0 read before overwrite")
            self.assertTrue(any(m == "cbnz" and ops.startswith("w19,") for m, ops in ins[i_w1:]), f"{va:#x}: w1 picks the path")

    def test_F3_iso_and_wb_getters_enter_the_model_access_scope(self):
        # Why v2 must not call them from the USB service thread: both call 0x2bc06b4 (scope enter, thread bookkeeping).
        for va in (0x2C3A794, 0x2398378):
            self.assertIn(("bl", "#0x2bc06b4"), _Elf.get("appFw.so").insns(va, 12), f"{va:#x}")

    def test_F4_system_mode_acc_is_pure_address_arithmetic(self):
        ins = _Elf.get("appFw.so").insns(0x268EB3C, 5)
        self.assertEqual([m for m, _ in ins], ["adrp", "mov", "add", "add", "ret"])

    def test_F5_graphics_engine_instance_is_a_pure_load(self):
        self.assertEqual([m for m, _ in _Elf.get("libObj.so").insns(0x1701B0, 4)], ["adrp", "ldr", "ldr", "ret"])

    def test_F6_grm_getters_take_bitmap_in_x0_and_out_pointer_in_x1(self):
        # RowPixelCount stores a halfword, Size a doubleword; Format/Rect/Phys hand x1 to a virtual of unknown store width:
        # hence v2's zeroed 16-byte out-buffers and the raw (never dereferenced) rectangle.
        obj = _Elf.get("libObj.so")
        self.assertIn(("strh", "w0, [x19]"), obj.insns(0xF0C0C, 24))
        self.assertIn(("str", "x0, [x19]"), obj.insns(0xF04B4, 24))
        for va in (0xF0510, 0xF03A4, 0xF0598):            # Format, Rectangle, PhysicalAddress back-ends
            ins = obj.insns(va, 16)
            self.assertIn(("cbnz", ins[2][1]), ins)         # null bitmap -> assert path: the probe only calls with a live bitmap
            self.assertIn(("blr", "x2"), ins)


# --------------------------------------------------------------------------- B: the probe binary

class ProbeBinary(unittest.TestCase):
    def test_B1_shipped_binary_matches_the_pin(self):
        self.assertEqual(hashlib.sha256(H.PROBE_SO.read_bytes()).hexdigest(), H.RECON_PIN)

    def test_B2_binary_rebuilds_bit_for_bit_from_source(self):
        with tempfile.TemporaryDirectory() as d:
            out = Path(d) / "libJit.so"
            subprocess.run(["bash", str(BUILD)], env=dict(os.environ, OUT=str(out)), check=True, capture_output=True)
            self.assertEqual(hashlib.sha256(out.read_bytes()).hexdigest(), H.RECON_PIN,
                             "hui_recon.c does not build to the pinned binary: rebuild, re-run every test, update RECON_PIN")

    def test_B3_emulation_cases_on_real_appfw_pages(self):
        lines = H.probe_unit_tests(H.PROBE_SO.read_bytes())
        self.assertEqual(len(lines), 5)

    def test_B4_any_appfw_entry_outside_the_allowlist_fails(self):
        # The emulator itself must catch a probe that calls into appFw.so anywhere but dlsym's PLT / system_mode_acc.
        calls = []
        real = H.run_probe_in_unicorn

        def spy(so, **kw):
            files, c = real(so, **kw)
            calls.extend(c)
            return files, c
        with mock.patch.object(H, "run_probe_in_unicorn", spy):
            H.probe_unit_tests(H.PROBE_SO.read_bytes())
        entered = {c[0] for c in calls} & {"dlsym", "system_mode_acc", "FORBIDDEN_GETTER"}
        self.assertEqual(entered, {"dlsym", "system_mode_acc"})

    def test_B5_v1_probe_is_rejected(self):
        # Red/green evidence kept as a test: the pre-fix v1 binary (git 7d844f0) must fail the v2 gate.
        v1 = subprocess.run(["git", "-C", str(REPO), "show", "7d844f0:x2d_menu/probe/libJit_a1m2_hui_recon.so"],
                            capture_output=True, check=True).stdout
        self.assertEqual(hashlib.sha256(v1).hexdigest()[:16], "2654a52d036df8d5")
        with self.assertRaises(AssertionError) as cm:
            H.probe_unit_tests(v1)
        self.assertIn("outside the allowlist", str(cm.exception))


# --------------------------------------------------------------------------- R: the runner

READY = (b"hui_recon 2 A1M2_400 READ-ONLY\nmaps_bytes 10\n== appFw.so guard verification\n"
         b"  hook@0x1d22164: 0xd11203ff 0xa9ba7bfd STOCK\n  bmp_rect rc=0 raw0=0x1 raw1=0x0\n"
         b"== verdict: READY\n== done\n")


class Runner(unittest.TestCase):
    def test_R1_result_parser(self):
        f = H.check_result(READY)
        self.assertTrue(f["header_ok"] and f["complete"] and f["s3"]["ready"])
        self.assertEqual(f["s3"]["hook"], "STOCK")
        self.assertEqual(f["s3"]["bmp_rect"], "bmp_rect rc=0 raw0=0x1 raw1=0x0")
        nr = H.check_result(READY.replace(b"== verdict: READY", b"== verdict: NOT READY (guards did not match A1 II 4.00)")
                            .replace(b"STOCK", b"MISMATCH"))
        self.assertFalse(nr["s3"]["ready"])
        self.assertEqual(nr["s3"]["hook"], "MISMATCH")
        cut = H.check_result(READY[:60])
        self.assertFalse(cut["complete"] or cut["s3"]["ready"])
        self.assertFalse(H.check_result(READY.replace(b"hui_recon 2", b"hui_recon 1"))["header_ok"])

    def test_R2_unpinned_binary_is_refused(self):
        with tempfile.TemporaryDirectory() as d:
            bad = Path(d) / "libJit_a1m2_hui_recon.so"
            data = bytearray(H.PROBE_SO.read_bytes())
            data[len(data) // 2] ^= 1
            bad.write_bytes(bytes(data))
            with mock.patch.object(H, "PROBE_SO", bad), self.assertRaises(SystemExit) as cm:
                H.use_ct6()
            self.assertIn("not the pinned build", str(cm.exception))
        H.use_ct6()                                       # restore the runner's state to the real pin

    def test_R3_whole_session_on_the_simulated_camera(self):
        self.assertEqual(len(H.session_selftest(H.use_ct6())), 11)

    def _fake_service(self):
        contacted = []
        mod = types.ModuleType("ct1_stage2_service")
        mod.connect = lambda session: contacted.append(session) or (_ for _ in ()).throw(RuntimeError("would touch USB"))
        return mod, contacted

    def setUp(self):
        # No session folder on disk, no USB device listing, no 3 s sleeps while exercising run_usb offline.
        R, _ = H._ct6()
        real_session = R.c.Session
        for p in (mock.patch.object(R.c, "Session", lambda stage, **kw: real_session(stage, **dict(kw, write=False))),
                  mock.patch.object(R.c, "print_pnp", lambda *a, **k: []),
                  mock.patch.object(H.time, "sleep", lambda s: None)):
            p.start()
            self.addCleanup(p.stop)

    def test_R4_wrong_firmware_is_refused_before_anything(self):
        mod, contacted = self._fake_service()
        with mock.patch.dict(sys.modules, {"ct1_stage2_service": mod}), self.assertRaises(SystemExit) as cm:
            H.run_usb("4.01", None)
        self.assertIn("Nothing was sent", str(cm.exception))
        self.assertEqual(contacted, [])

    def test_R5_missing_or_wrong_firmware_image_blocks_the_live_run(self):
        mod, contacted = self._fake_service()
        with tempfile.TemporaryDirectory() as d:
            fake = Path(d) / "appFw.so"
            for setup in (lambda: None, lambda: fake.write_bytes(b"not appFw")):
                setup()
                with mock.patch.dict(sys.modules, {"ct1_stage2_service": mod}), mock.patch.object(H, "FW_APPFW", fake), \
                        self.assertRaises(SystemExit) as cm:
                    H.run_usb("4.00", None)
                self.assertIn("Nothing was sent", str(cm.exception))
        self.assertEqual(contacted, [])

    def test_R6_a_failing_emulation_gate_stops_before_usb(self):
        mod, contacted = self._fake_service()
        boom = mock.Mock(side_effect=AssertionError("gate failed"))
        for target in ("probe_unit_tests", "session_selftest"):
            with mock.patch.dict(sys.modules, {"ct1_stage2_service": mod}), mock.patch.object(H, target, boom), \
                    self.assertRaises(AssertionError):
                H.run_usb("4.00", None)
        self.assertEqual(contacted, [])

    def test_R7_the_gate_passes_then_usb_is_reached(self):
        # Positive control for R4-R6: with everything valid, the run gets as far as connect() (faked here).
        mod, contacted = self._fake_service()
        with mock.patch.dict(sys.modules, {"ct1_stage2_service": mod}), self.assertRaises(RuntimeError):
            H.run_usb("4.00", None)
        self.assertEqual(len(contacted), 1)

    def test_R8_install_and_putback_require_writes_memory_and_400(self):
        for action in ("install", "putback"):
            # Missing --writes-memory must refuse before USB
            p = subprocess.run([sys.executable, str(LAUNCH), action, "--go", "--firmware-shown", "4.00"],
                               capture_output=True, text=True)
            self.assertNotEqual(p.returncode, 0)
            self.assertIn("Nothing was sent", p.stderr + p.stdout)
            # Wrong firmware version must refuse before USB
            p2 = subprocess.run([sys.executable, str(LAUNCH), action, "--go", "--writes-memory", "--firmware-shown", "4.01"],
                                capture_output=True, text=True)
            self.assertNotEqual(p2.returncode, 0)
            self.assertIn("Nothing was sent", p2.stderr + p2.stdout)


# --------------------------------------------------------------------------- H: what the physical camera reported

FIXTURE = REPO / "x2d_menu" / "tests" / "fixtures" / "a1m2_400_hui_recon_v2_20261209.txt"
FIXTURE_SHA256 = "f8a196df2177fd1eeda88b560d18023ac9ae7fd34724436ae4d8af6f3b5ec57e"   # = manifest.json of session CT6_20261209T190710Z


class Hardware(unittest.TestCase):
    """hui_recon v2 on the owner's ILCE-1M2 4.00, 2026-12-09 12:07 local. Facts here are measured, not assumed."""

    @classmethod
    def setUpClass(cls):
        cls.raw = FIXTURE.read_bytes()
        cls.text = cls.raw.decode()
        cls.f = H.check_result(cls.raw)

    def field(self, prefix):
        return next(ln.strip() for ln in self.text.splitlines() if ln.strip().startswith(prefix))

    def test_H1_fixture_is_the_saved_session_result(self):
        self.assertEqual(hashlib.sha256(self.raw).hexdigest(), FIXTURE_SHA256)

    def test_H2_camera_matches_the_static_map(self):
        f = self.f
        self.assertTrue(f["header_ok"] and f["complete"] and f["s3"]["ready"] and f["problems"] == 0)
        self.assertEqual(f["s3"]["hook"], "STOCK")
        self.assertIn("0xa9b57bfd 0x910003fd STOCK", f["s3"]["iso_guard"])
        self.assertEqual(f["s3"]["cave_nonzero_bytes"], "cave_nonzero_bytes: 0")

    def test_H3_dlsym_results_equal_load_base_plus_the_static_libobj_vas(self):
        # Every symbol the camera resolved sits exactly at libObj's mapped base + the VA in a1m2_400_hui_addrs.h / the RE map.
        base = int(self.field("/libObj.so").split()[1].split("-")[0], 16)
        want = {"GRM_screenGetOnBitmap": 0x0F5314, "GRM_bitmapGetFormat": 0x0FD0D0, "GRM_bitmapGetSize": 0x0FD0BC,
                "GRM_bitmapGetRowPixelCnt": 0x0FD32C, "GRM_bitmapWriteLockBits": 0x0FD180, "GRM_bitmapWriteUnlockBits": 0x0FD194,
                "GRM_fbrmLockSwap": 0x0F53B8, "GRM_fbrmUnlockSwap": 0x0F53D4, "GraphicsEngine::instance": 0x1701B0,
                "GraphicsEngine::drawFB": 0x17151C}
        for name, va in want.items():
            self.assertEqual(int(self.field(name).split("=")[1], 16), base + va, name)

    def test_H4_osd_plane_is_640x480_16bpp(self):
        self.assertEqual(self.field("gfx_fb_dims"), "gfx_fb_dims = 640x480")
        self.assertIn("fmt=1 ", self.field("bmp_format"))
        self.assertEqual(self.field("bmp_row_pixels").split()[2], "px=640")
        self.assertEqual(int(self.field("bmp_size").split("bytes=")[1]), 640 * 480 * 2)

    def test_H5_rectangle_is_a_pointer_into_the_bitmap_object(self):
        bmp = int(self.field("on_bitmap").split("ptr=")[1], 16)
        raw0 = int(self.field("bmp_rect").split("raw0=")[1].split()[0], 16)
        self.assertEqual(raw0 - bmp, H.HW["rect_offset"])

    def test_H6_emulator_uses_the_measured_values(self):
        # The emulator must not drift back to guesses: its stand-in values are the fixture's.
        self.assertEqual((H.HW["w"], H.HW["h"]), (640, 480))
        self.assertEqual(H.HW["fmt"], int(self.field("bmp_format").split("fmt=")[1].split()[0]))
        self.assertEqual(H.HW["bytes"], int(self.field("bmp_size").split("bytes=")[1]))
        self.assertEqual(H.HW["system_mode"], int(self.field("system_mode").split("val=")[1].split()[0]))


if __name__ == "__main__":
    unittest.main(verbosity=2)
