#!/usr/bin/env python3
"""Unified multi-body developer & tester CLI for VoidSony (x2d_menu).

Supports N Sony BIONZ XR camera bodies registered under x2d_menu/bodies/<body_id>/.

Examples:
  hui_cli.py list
  hui_cli.py discover --body a1_400 --check-only
  hui_cli.py build --all
  hui_cli.py verify --all
  hui_cli.py recon --body a7r5_400 --dry-run
  hui_cli.py install --body a1_400 --selftest
"""
from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parent
X2D_DIR = TOOLS_DIR.parent
REPO_ROOT = X2D_DIR.parent

sys.path.insert(0, str(X2D_DIR / "bodies"))
import registry as R  # noqa: E402

BODY_ALIASES = {
    "a1ii": "a1m2_400", "a1m2": "a1m2_400", "ilce-1m2": "a1m2_400",
    "a1": "a1_400", "ilce-1": "a1_400",
    "a9iii": "a9m3_400", "a9m3": "a9m3_400", "ilce-9m3": "a9m3_400",
    "a7rv": "a7r5_400", "a7r5": "a7r5_400", "ilce-7rm5": "a7r5_400",
    "a7cii": "a7cm2_201", "a7cm2": "a7cm2_201", "ilce-7cm2": "a7cm2_201",
    "a7cr": "a7cr_201", "ilce-7cr": "a7cr_201",
    "a6700": "a6700_200", "ilce-6700": "a6700_200",
    "fx2": "fx2_101", "ilme-fx2": "fx2_101",
    "zve10ii": "zve10m2_102", "zve10m2": "zve10m2_102", "zv-e10m2": "zve10m2_102",
}


def resolve_id(q: str) -> str:
    return BODY_ALIASES.get(q.strip().lower(), q.strip())


def run_step(cmd: list[str]) -> int:
    return subprocess.run(cmd, cwd=REPO_ROOT).returncode


def cmd_list(_args) -> int:
    print(f"{'BODY ID':12s} {'MODEL':11s} {'FW':5s} {'STATUS':18s} {'ADDRS':6s} {'BUILT':6s} {'FW ON DISK':11s} NAME")
    for b in R.list_bodies():
        has_addrs = "yes" if b.has_addrs else "no"
        has_pins = "yes" if b.pins_path.is_file() else "no"
        has_fw = "yes" if b.appfw_path().is_file() else "no"
        print(f"{b.id:12s} {b.model:11s} {b.firmware:5s} {b.status:18s} {has_addrs:6s} {has_pins:6s} {has_fw:11s} {b.name}")
    print("\nAliases: a1ii -> a1m2_400 | a1 -> a1_400 | a7rv / a7r5 -> a7r5_400")
    print("Note: 'emulated' bodies passed offline static & Unicorn ARM64 emulation, but have NOT yet run on physical hardware.")
    return 0


def cmd_discover(args) -> int:
    cmd = [sys.executable, str(TOOLS_DIR / "discover_body.py"), "--body", resolve_id(args.body)]
    if args.write:
        cmd.append("--write")
    if args.check_only:
        cmd.append("--check-only")
    if args.fw_dir:
        cmd += ["--fw-dir", args.fw_dir]
    return run_step(cmd)


def cmd_build(args) -> int:
    script = str(X2D_DIR / "platform" / "sony_xr" / "build_body.sh")
    if args.all:
        return run_step(["bash", script, "--all"])
    return run_step(["bash", script, resolve_id(args.body)])


def cmd_verify(args) -> int:
    body_flags = ["--all"] if args.all else ["--body", resolve_id(args.body)]
    steps = [
        [sys.executable, str(TOOLS_DIR / "verify_body_addrs.py"), *body_flags],
        [sys.executable, str(X2D_DIR / "tests" / "test_emu_hui_hook.py"), *body_flags],
        [sys.executable, str(TOOLS_DIR / "hui_recon_run.py"), "--selftest", *body_flags],
        [sys.executable, str(TOOLS_DIR / "hui_osd_run.py"), "--selftest", *body_flags],
        [sys.executable, str(TOOLS_DIR / "hui_camera_launch.py"), "state-recon", "--selftest", *body_flags],
        [sys.executable, str(TOOLS_DIR / "hui_camera_launch.py"), "install", "--selftest", *body_flags],
        [sys.executable, str(TOOLS_DIR / "hui_camera_launch.py"), "putback", "--selftest", *body_flags],
    ]
    for s in steps:
        rc = run_step(s)
        if rc != 0:
            return rc
    return 0


def cmd_camera(args, rest: list[str]) -> int:
    body_flags = ["--all"] if args.all else ["--body", resolve_id(args.body)]
    if args.command == "osd":
        return run_step([sys.executable, str(TOOLS_DIR / "hui_osd_run.py"), *body_flags, *rest])
    return run_step([sys.executable, str(TOOLS_DIR / "hui_camera_launch.py"), args.command, *body_flags, *rest])


def main() -> int:
    ap = argparse.ArgumentParser(description="Multi-body CLI for VoidSony (x2d_menu)")
    sub = ap.add_subparsers(dest="command", required=True)

    sub.add_parser("list", help="List all registered camera bodies and readiness status")

    p_disc = sub.add_parser("discover", help="Auto-discover appFw.so & libObj.so addresses for a body")
    p_disc.add_argument("--body", required=True)
    p_disc.add_argument("--write", action="store_true")
    p_disc.add_argument("--check-only", action="store_true")
    p_disc.add_argument("--fw-dir", default=None)

    p_bld = sub.add_parser("build", help="Compile all RAM-only AArch64 binaries for a body or --all")
    p_bld.add_argument("--body", default=R.DEFAULT_BODY_ID)
    p_bld.add_argument("--all", action="store_true")

    p_ver = sub.add_parser("verify", help="Run static + Unicorn ARM64 + simulated USB tests for a body or --all")
    p_ver.add_argument("--body", default=R.DEFAULT_BODY_ID)
    p_ver.add_argument("--all", action="store_true")

    for name, help_txt in (
        ("recon", "Run strictly read-only recon probe"),
        ("osd", "Run strictly read-only OSD pixel snapshot probe"),
        ("state-recon", "Run strictly read-only live state & setter prologue probe"),
        ("install", "Run RAM-only VoidSony install"),
        ("putback", "Restore stock appFw.so in RAM without rebooting"),
    ):
        p = sub.add_parser(name, help=help_txt)
        p.add_argument("--body", default=R.DEFAULT_BODY_ID)
        p.add_argument("--all", action="store_true")

    args, rest = ap.parse_known_args()
    if args.command == "list":
        return cmd_list(args)
    if args.command == "discover":
        return cmd_discover(args)
    if args.command == "build":
        return cmd_build(args)
    if args.command == "verify":
        return cmd_verify(args)
    return cmd_camera(args, rest)


if __name__ == "__main__":
    sys.exit(main())
