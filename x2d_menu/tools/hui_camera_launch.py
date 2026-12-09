#!/usr/bin/env python3
"""Sony A1 II (ILCE-1M2, fw 4.00) — RAM-Only HUI USB Launcher & Putback Tool.

Usage:
  python x2d_menu/tools/hui_camera_launch.py recon   --dry-run
  python x2d_menu/tools/hui_camera_launch.py install --dry-run
  python x2d_menu/tools/hui_camera_launch.py putback --dry-run
  python x2d_menu/tools/hui_camera_launch.py recon   --go --firmware-shown 4.00
  python x2d_menu/tools/hui_camera_launch.py install --go --writes-memory --firmware-shown 4.00
  python x2d_menu/tools/hui_camera_launch.py putback --go --writes-memory --firmware-shown 4.00

SAFETY (AGENTS.md):
  - Strictly RAM-only USB service mode. Nothing survives a battery pull / cold boot.
  - Refuses to touch flash, /etc/ld.so.preload, /setting/, Backup.bin, or format tools.
  - Always run `recon` FIRST on physical A1 II 4.00 hardware before attempting `install`.
"""
import argparse
import hashlib
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
PROBE_SO = REPO_ROOT / "x2d_menu" / "probe" / "libJit_a1m2_hui_recon.so"
A1M2_DIR = REPO_ROOT / "x2d_menu" / "platform" / "a1m2"
OVERLAY_SO = A1M2_DIR / "libHuiOverlay.so"
INSTALL_SO = A1M2_DIR / "libJit_a1m2_hui_install.so"
PUTBACK_SO = A1M2_DIR / "libJit_a1m2_hui_putback.so"

FORBIDDEN = (b"ld.so.preload", b"Backup_write", b"mkdosfs", b"uc_mkfs", b"pformat", b"/dev/nflash", b"/dev/mmcb")


def check_artifact(p: Path, max_bytes: int | None = None) -> tuple[int, str]:
    if not p.exists():
        raise SystemExit(f"Missing binary: {p}. Run build scripts first.")
    b = p.read_bytes()
    for bad in FORBIDDEN:
        if bad in b:
            raise SystemExit(f"SAFETY REFUSAL: forbidden token {bad!r} found in {p.name}")
    if max_bytes is not None and len(b) >= max_bytes:
        raise SystemExit(f"Size limit exceeded for {p.name}: {len(b)} >= {max_bytes}")
    return len(b), hashlib.sha256(b).hexdigest()


def main() -> int:
    ap = argparse.ArgumentParser(description="Sony A1 II 4.00 RAM-only HUI USB launcher")
    ap.add_argument("action", choices=("recon", "install", "putback"))
    ap.add_argument("--dry-run", action="store_true", help="Verify binary hashes, sizes, safety invariants, and print USB plan")
    ap.add_argument("--go", action="store_true", help="Execute on connected ILCE-1M2 in USB service mode")
    ap.add_argument("--writes-memory", action="store_true", help="Required confirmation flag for install/putback")
    ap.add_argument("--firmware-shown", default="", help="Camera firmware version shown on body (must be 4.00)")
    args = ap.parse_args()

    recon_sz, recon_sha = check_artifact(PROBE_SO, 51200)
    ov_sz, ov_sha = check_artifact(OVERLAY_SO, None)
    ins_sz, ins_sha = check_artifact(INSTALL_SO, 51200)
    pb_sz, pb_sha = check_artifact(PUTBACK_SO, 51200)

    if args.dry_run or not args.go:
        print(f"DRY-RUN PLAN ({args.action.upper()}) — ILCE-1M2 fw 4.00 (RAM-ONLY):")
        print(f"  recon   : {PROBE_SO.name:30s} {recon_sz:7d} B  sha256={recon_sha[:16]}...")
        print(f"  overlay : {OVERLAY_SO.name:30s} {ov_sz:7d} B  sha256={ov_sha[:16]}...")
        print(f"  install : {INSTALL_SO.name:30s} {ins_sz:7d} B  sha256={ins_sha[:16]}...")
        print(f"  putback : {PUTBACK_SO.name:30s} {pb_sz:7d} B  sha256={pb_sha[:16]}...")
        print("  Safety  : 0 forbidden tokens, RAM-only /tmp_wbshd + /proc/self/mem, battery pull reverts all.")
        if args.action == "install":
            print("  Steps   : 1) Read-only recon check -> 2) Stage /tmp_wbshd/libHuiOverlay.so -> 3) Load libJit_a1m2_hui_install.so")
        elif args.action == "putback":
            print("  Steps   : 1) Load libJit_a1m2_hui_putback.so (restores 0x1d22164 first, zeros cave 0x4d0d8b0 second)")
        else:
            print("  Steps   : 1) Load libJit_a1m2_hui_recon.so (read-only) -> 2) Fetch /tmp_wbshd/readcheck_result.txt")
        return 0

    if args.firmware_shown != "4.00":
        raise SystemExit("Refused: --firmware-shown must be 4.00 for ILCE-1M2.")
    if args.action in ("install", "putback") and not args.writes_memory:
        raise SystemExit(f"Refused: '{args.action}' modifies running RAM and requires --writes-memory.")

    if args.action == "recon":
        from hui_recon_run import run_usb
        return run_usb("4.00", None)

    # install / putback over USB are NOT wired yet (2026-12-09 audit):
    #   - libHuiOverlay.so (260 KB) must be on /tmp_wbshd before install, and no tool stages it: the CT6 guard allows exactly
    #     one SET_FILE2 per session, only to /tmp/jiritsu/libJit.so, of at most 65,520 bytes.
    #   - the earlier code called ct6_level1_run.main(argv), which takes no arguments and would re-select its own pinned library.
    # Until a staging design exists, has an emulated session test, and the recon has run on the camera, refuse here.
    raise SystemExit("Refused: '%s' over USB is not wired yet (no overlay staging step; see x2d_menu/docs/A1II_FIRST_TRY.md). "
                     "Run the read-only recon only. Nothing was sent." % args.action)


if __name__ == "__main__":
    sys.exit(main())
