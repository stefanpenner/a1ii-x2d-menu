#!/usr/bin/env python3
"""Sony A1 II (ILCE-1M2, fw 4.00) — RAM-Only HUI USB Launcher (Recon, Staged Install, Putback).

Usage:
  python x2d_menu/tools/hui_camera_launch.py recon   --dry-run | --selftest | --go --firmware-shown 4.00
  python x2d_menu/tools/hui_camera_launch.py install --dry-run | --selftest | --go --writes-memory --firmware-shown 4.00
  python x2d_menu/tools/hui_camera_launch.py putback --dry-run | --selftest | --go --writes-memory --firmware-shown 4.00

Install runs in ONE USB service session via the kit's one_session.py:
  1) hui_recon v2 (read-only check -> must report READY, hook STOCK, cave 0)
  2) hui_stage_0..5 (6 freestanding chunks <= 50 KB each -> /tmp_wbshd/libHuiOverlay.so.staging, read-back verified)
  3) hui_install (verifies exact size + SHA-256 of staged overlay, renames, dlopens, writes cave FIRST & hook SECOND)

Use --replug on install if the camera ever refuses a second library in one session (runs each step in its own
connection, carrying the previous result's SHA-256 to --clear-result automatically; do not cold boot between steps).

SAFETY (AGENTS.md):
  - Strictly RAM-only USB service mode. Nothing survives a battery pull (10 s).
  - Refuses to touch flash, /etc/ld.so.preload, /setting/, Backup.bin, or format tools.
  - Every live run requires the real appFw.so 4.00 and passes full Unicorn + simulated-session self-tests before USB.
"""
import argparse
import hashlib
import json
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = Path(__file__).resolve().parent
A1M2_DIR = REPO_ROOT / "x2d_menu" / "platform" / "a1m2"
STATE_RECON_SO = REPO_ROOT / "x2d_menu" / "probe" / "libJit_a1m2_hui_state_recon.so"
STATE_RECON_LEVEL = 1492
PINS_JSON = A1M2_DIR / "hui_pins.json"
CT6_DIR = REPO_ROOT / "windows" / "tools" / "camera_tests" / "CT6_memory_read_check"

sys.path.insert(0, str(TOOLS_DIR))
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "tests"))
import hui_recon_run as H  # noqa: E402

FORBIDDEN = (b"ld.so.preload", b"Backup_write", b"mkdosfs", b"uc_mkfs", b"pformat", b"/dev/nflash", b"/dev/mmcb")


def load_pins() -> dict:
    if not PINS_JSON.is_file():
        raise SystemExit(f"Missing {PINS_JSON}. Run x2d_menu/platform/a1m2/build_a1m2.sh first.")
    pins = json.loads(PINS_JSON.read_text(encoding="utf8"))
    # Verify every pinned artifact on disk right now
    all_recs = [pins["overlay"]] + list(pins["stages"]) + [pins["install"], pins["putback"]]
    for rec in all_recs:
        p = A1M2_DIR / rec["file"]
        if not p.is_file():
            raise SystemExit(f"Missing binary: {p}. Run build_a1m2.sh first.")
        b = p.read_bytes()
        sha = hashlib.sha256(b).hexdigest()
        if sha != rec["sha256"] or len(b) != rec["size"]:
            raise SystemExit(f"Pin mismatch for {p.name}: got {len(b)} B sha256={sha[:16]}..., "
                             f"pinned {rec['size']} B sha256={rec['sha256'][:16]}...")
        for bad in FORBIDDEN:
            if bad in b:
                raise SystemExit(f"SAFETY REFUSAL: forbidden token {bad!r} found in {p.name}")
        if p.name.startswith("libJit_"):
            H.audit_probe_elf(b)
    return pins


def check_ctl_result(data: bytes) -> dict:
    text = data.decode("utf8", "replace")
    lines = text.split("\n")
    pick = lambda start: next((ln for ln in lines if ln.startswith(start)), None)
    head = lines[0] if lines else ""
    outcome = ("UNDO INCOMPLETE" if pick("!! UNDO INCOMPLETE") else
               "DONE" if pick("DONE: ") else
               "NOTHING TO DO" if pick("NOTHING TO DO") else
               "NOT DONE (rolled back)" if pick("NOT DONE: ") else
               "REFUSED" if any("nothing is written" in ln for ln in lines) else "UNKNOWN")
    problems = [ln for ln in lines if ln.startswith("!!")]
    return {
        "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        "header_ok": head.startswith("hui_stage 1 A1M2_400") or head.startswith("hui_ctl 1 A1M2_400"),
        "euid": "not read", "sections": [ln for ln in lines if ln.startswith("== ")],
        "problems": len(problems), "complete": any(ln.startswith("== done") for ln in lines[-3:]),
        "s3": {
            "header": head, "outcome": outcome, "ok": outcome in ("DONE", "NOTHING TO DO"),
            "outcome_line": pick("DONE: ") or pick("NOTHING TO DO") or pick("NOT DONE: ") or pick("!! UNDO INCOMPLETE") or head,
            "problem_lines": problems,
        },
    }


def emulate_state_recon(so_bytes: bytes) -> bytes:
    """Emulate libJit_a1m2_hui_state_recon.so in Unicorn ARM64 against real appFw.so 4.00 pages."""
    import struct
    import unicorn as U
    import unicorn.arm64_const as A

    H.audit_probe_elf(so_bytes)
    appfw = H.FW_APPFW.read_bytes()
    mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
    SO_BASE, APP_BASE, STACK_TOP, SENTINEL_LR = 0x40000000, 0x50000000, 0x70080000, 0x7FFFF000
    ctor = H.load_elf_into_unicorn(mu, so_bytes, SO_BASE)
    mu.mem_map(0x70000000, 0x100000)
    mu.mem_map(SENTINEL_LR, 0x1000)

    # Map every appFw.so 4.00 text page probed by hui_state_recon.c + model_data BSS range
    text_pages = sorted({
        0x01D22000,
        0x02394000, 0x02397000, 0x0239E000, 0x0239F000, 0x023B1000, 0x023D2000, 0x02402000, 0x0241E000,
        0x0246F000, 0x0247D000, 0x0247E000, 0x02490000, 0x024B2000, 0x024C7000, 0x024CC000, 0x024CF000,
        0x024DB000, 0x024E8000, 0x024FC000, 0x02594000,
        0x0268E000, 0x02693000, 0x02695000, 0x02697000, 0x02698000, 0x02699000, 0x0269A000,
        0x0269D000, 0x0269F000, 0x026A0000, 0x026A7000, 0x026A8000, 0x026C3000, 0x026C8000,
        0x0319B000, 0x0319C000,
    })
    for pg in text_pages:
        mu.mem_map(APP_BASE + pg, 0x1000)
        mu.mem_write(APP_BASE + pg, appfw[pg:pg + 0x1000])
    # Map live model_data BSS window [0x0791C000 .. 0x07A30000) and seed sample live words
    mu.mem_map(APP_BASE + 0x0791C000, 0x114000)
    md_base = APP_BASE + 0x0791C488
    mu.mem_write(md_base + 0x00D508, struct.pack("<I", 4))       # system_mode = STILL
    mu.mem_write(md_base + 0x00C1D0, struct.pack("<I", 88))      # battery = 88
    mu.mem_write(md_base + 0x019E90, struct.pack("<H", 280))     # f_number = f/2.8
    mu.mem_write(md_base + 0x0186D0, struct.pack("<2I", 1, 1000))# shutter_spd = 1/1000s
    mu.mem_write(md_base + 0x0253A0, struct.pack("<I", 30))      # wb_temp_idx = 30 (5500K)
    mu.mem_write(md_base + 0x0255D8, struct.pack("<I", 2))       # lcd_bright = 2 (0)
    mu.mem_write(md_base + 0x0ACEE8, struct.pack("<H", 32768))   # norm_focus = 0x8000
    mu.mem_write(md_base + 0x100648, bytes([12] * 256))          # hist_yrgb Y channel

    maps_text = (
        f"{APP_BASE:x}-{APP_BASE + 0x04d0e000:x} r-xp 00000000 00:00 1 /lib/appFw.so\n"
        f"{APP_BASE + 0x04d1e000:x}-{APP_BASE + 0x0932f000:x} rw-p 04d0e000 00:00 1 /lib/appFw.so\n"
    ).encode()
    fds = {}
    out_buf = bytearray()

    def cstr(addr):
        raw = bytes(mu.mem_read(addr, 256))
        return raw.split(b"\0", 1)[0].decode("utf8", "replace")

    def on_intr(m, intno, _):
        nr = m.reg_read(A.UC_ARM64_REG_X8)
        x0, x1, x2 = m.reg_read(A.UC_ARM64_REG_X0), m.reg_read(A.UC_ARM64_REG_X1), m.reg_read(A.UC_ARM64_REG_X2)
        if nr == 56:  # openat
            path = cstr(x1)
            if path == "/proc/self/maps" and x2 == 0:
                fds[3] = [maps_text, 0]
                m.reg_write(A.UC_ARM64_REG_X0, 3)
            elif path == "/tmp_wbshd/readcheck_result.txt" and (x2 & 0xC1) == 0xC1:
                fds[4] = "out"
                m.reg_write(A.UC_ARM64_REG_X0, 4)
            else:
                raise AssertionError(f"Forbidden openat in state-recon: {path!r} flags={x2:#x}")
        elif nr == 63:  # read
            st = fds.get(x0)
            assert isinstance(st, list)
            chunk = st[0][st[1]:st[1] + x2]
            st[1] += len(chunk)
            if chunk:
                m.mem_write(x1, chunk)
            m.reg_write(A.UC_ARM64_REG_X0, len(chunk))
        elif nr == 64:  # write
            assert fds.get(x0) == "out", f"Write to unexpected fd {x0}"
            out_buf.extend(bytes(m.mem_read(x1, x2)))
            m.reg_write(A.UC_ARM64_REG_X0, x2)
        elif nr == 57:  # close
            fds.pop(x0, None)
            m.reg_write(A.UC_ARM64_REG_X0, 0)
        else:
            raise AssertionError(f"Forbidden syscall {nr} in state-recon")

    mu.hook_add(U.UC_HOOK_INTR, on_intr)
    mu.reg_write(A.UC_ARM64_REG_SP, STACK_TOP)
    mu.reg_write(A.UC_ARM64_REG_X30, SENTINEL_LR)
    mu.emu_start(ctor, SENTINEL_LR, count=20_000_000)
    assert mu.reg_read(A.UC_ARM64_REG_PC) == SENTINEL_LR, "hui_state_recon did not return"
    txt = out_buf.decode("utf8")
    assert "hui_state_recon 1 A1M2_400 READ-ONLY" in txt, txt
    assert "summary accessors=31/31 setters=37/37" in txt, txt
    assert "system_mode off=0x7929990 dec0=4" in txt, txt
    assert "f_number off=0x7936318 dec0=280" in txt, txt
    assert "shutter_spd off=0x7934b58 dec0=1 words=0x00000001,0x000003e8" in txt, txt
    assert "battery off=0x7928658 dec0=88" in txt, txt
    assert "wb_temp_idx off=0x7941828 dec0=30" in txt, txt
    assert "lcd_bright off=0x7941a60 dec0=2" in txt, txt
    assert "norm_focus off=0x79c9370 dec0=32768" in txt, txt
    assert "hist_yrgb off=0x7a1cad0" in txt, txt
    assert "== verdict: READY" in txt and "== done" in txt, txt
    return bytes(out_buf)


def check_state_recon_result(data: bytes) -> dict:
    text = data.decode("utf8", "replace")
    lines = text.split("\n")
    head = lines[0] if lines else ""
    ready = any(ln.strip() == "== verdict: READY" for ln in lines)
    summary = next((ln for ln in lines if ln.startswith("summary ")), "")
    problems = [ln for ln in lines if ln.startswith("!!")]
    return {
        "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        "header_ok": head.startswith("hui_state_recon 1 A1M2_400 READ-ONLY"),
        "euid": "not read", "sections": [ln for ln in lines if ln.startswith("== ")],
        "problems": len(problems), "complete": any(ln.startswith("== done") for ln in lines[-3:]),
        "s3": {
            "header": head, "outcome": "READY" if ready else "NOT READY", "ok": ready,
            "outcome_line": summary or head, "problem_lines": problems,
        },
    }


def make_plan(action: str, pins: dict) -> list:
    """Return list of step dicts: {key, path, sha256, level, what, kind}."""
    if action == "state-recon":
        if not STATE_RECON_SO.is_file():
            raise SystemExit(f"Missing {STATE_RECON_SO}. Run x2d_menu/probe/build_state_recon.sh first.")
        b = STATE_RECON_SO.read_bytes()
        H.audit_probe_elf(b)
        return [{
            "key": "state_recon", "path": STATE_RECON_SO, "sha256": hashlib.sha256(b).hexdigest(),
            "level": STATE_RECON_LEVEL,
            "what": "read-only live model_data enum & setter prologue recon (writes only /tmp_wbshd/readcheck_result.txt)",
            "kind": "state_recon",
        }]
    pb = pins["putback"]
    if action == "install":
        plan = [{
            "key": "putback", "path": A1M2_DIR / pb["file"], "sha256": pb["sha256"], "level": 1491,
            "what": "unhook any earlier HUI build in RAM (idempotent: NOTHING TO DO on stock)", "kind": "putback",
        }, {
            "key": "recon", "path": H.PROBE_SO, "sha256": H.RECON_PIN, "level": H.RECON_LEVEL,
            "what": "read-only A1 II 4.00 recon (must report READY, hook STOCK, cave 0)", "kind": "recon",
        }]
        for idx, rec in enumerate(pins["stages"]):
            plan.append({
                "key": f"stage_{idx}", "path": A1M2_DIR / rec["file"], "sha256": rec["sha256"],
                "level": 1400 + idx,
                "what": f"stage overlay chunk {idx}/{len(pins['stages'])} to /tmp_wbshd/libHuiOverlay.so.staging ({rec['size']} B)",
                "kind": "stage",
            })
        ins = pins["install"]
        plan.append({
            "key": "install", "path": A1M2_DIR / ins["file"], "sha256": ins["sha256"], "level": 1490,
            "what": "verify overlay SHA-256, rename to content-hashed path, dlopen, install cave FIRST & hook branch SECOND (RAM-only)",
            "kind": "install",
        })
        return plan
    if action == "putback":
        return [{
            "key": "putback", "path": A1M2_DIR / pb["file"], "sha256": pb["sha256"], "level": 1491,
            "what": "shutdown HUI, restore stock 0x1d22164 FIRST & zero cave SECOND (RAM-only)",
            "kind": "putback",
        }]
    raise SystemExit(f"Unsupported plan action: {action}")


class HuiAdapter:
    """one_session.py adapter for HUI staged install / putback (every step pinned + Unicorn-emulated)."""

    def __init__(self, R, c, M, name: str):
        self.R, self.c, self.M, self.name = R, c, M, name
        self.soft = set()
        self._emu = None

    def key(self, step): return step["key"]
    def what(self, step): return step["what"]
    def pin(self, step): return step["sha256"]

    def _ensure_emu(self):
        if self._emu is None:
            import test_emu_hui_hook as E  # type: ignore
            self._emu = E.AppFwEmu(H.FW_APPFW.read_bytes())
        return self._emu

    def reset_emu(self):
        self._emu = None

    def _run_helper(self, step, data: bytes):
        if step["kind"] == "recon":
            return H.run_helper(data)
        if step["kind"] == "state_recon":
            return emulate_state_recon(bytes(data)), "emulated"
        emu = self._ensure_emu()
        txt, _ = emu.run_ctl(bytes(data))
        return txt.encode("utf8"), "emulated"

    def prepare(self, step):
        R, M = self.R, self.M
        R.LEVEL, R.DESIGN, R.LIB, R.LIB_SHA256 = step["level"], "og4k_data_v1", step["path"], step["sha256"]
        R.check_result = (H.check_result if step["kind"] == "recon" else
                          check_state_recon_result if step["kind"] == "state_recon" else
                          check_ctl_result)
        R.known_answer = M.known_answer
        R.run_helper = lambda data, s=step: self._run_helper(s, data)
        R.make_sim = M.make_sim
        self.c.EXPECTED_FIRMWARE = H.FIRMWARE
        lib = R.library()
        H.audit_probe_elf(lib)
        return lib

    def judge(self, step, facts):
        if not facts.get("complete"):
            return False, "incomplete result", False
        s3 = facts.get("s3") or {}
        if step["kind"] == "recon":
            ok = bool(facts.get("header_ok") and s3.get("ready") and s3.get("hook") == "STOCK"
                      and s3.get("cave_nonzero_bytes") == "cave_nonzero_bytes: 0")
            why = "READY, hook STOCK, cave 0" if ok else f"{s3.get('verdict')} (hook={s3.get('hook')}, {s3.get('cave_nonzero_bytes')})"
            return ok, why, False
        outcome = s3.get("outcome", "UNKNOWN")
        if outcome == "UNDO INCOMPLETE":
            return False, "UNDO INCOMPLETE: cold boot camera (battery out 10 s)", True
        return bool(s3.get("ok")), str(s3.get("outcome_line") or outcome), False

    def report(self, session, facts, step_key):
        if step_key == "recon":
            H.report(session, facts)
        else:
            s3 = facts.get("s3") or {}
            session.say(f"[{step_key}] {s3.get('outcome')}: {s3.get('outcome_line')}")

    def make_sim(self, step, lib, files=None, fault=None):
        self.reset_emu()
        return self.M.make_sim(lib, files, fault)

    def offline_checks(self, step, lib):
        self.R.refusals(lib)


SELFTEST_CACHE = Path("/tmp/hui_selftest_cache.json")


def _selftest_fingerprint(action: str) -> str:
    h = hashlib.sha256(f"{action}:{H.APPFW_SHA256}".encode())
    files = [PINS_JSON, Path(__file__), TOOLS_DIR / "hui_recon_run.py", H.PROBE_SO]
    if STATE_RECON_SO.is_file():
        files.append(STATE_RECON_SO)
    for p in files:
        h.update(p.read_bytes())
    return h.hexdigest()


def _selftest_cached(action: str) -> bool:
    try:
        data = json.loads(SELFTEST_CACHE.read_text(encoding="utf8"))
        return data.get(action) == _selftest_fingerprint(action)
    except (OSError, ValueError):
        return False


def _save_selftest_cache(action: str) -> None:
    try:
        data = json.loads(SELFTEST_CACHE.read_text(encoding="utf8")) if SELFTEST_CACHE.is_file() else {}
    except (OSError, ValueError):
        data = {}
    data[action] = _selftest_fingerprint(action)
    try:
        SELFTEST_CACHE.write_text(json.dumps(data, indent=2) + "\n", encoding="utf8")
    except OSError:
        pass


def run_selftest(action: str, pins: dict) -> int:
    H.require_real_firmware()
    R, M = H._ct6()
    import one_session as OS  # type: ignore
    plan = make_plan(action, pins)
    ad = HuiAdapter(R, R.c, M, name=f"hui_{action}")
    libs = OS.libraries(plan, ad)
    good, bad = OS.selftest(plan, libs, ad)
    for line in good:
        print("PASS  [one_session] " + line)
    if bad:
        for line in bad:
            print("FAIL  [one_session] " + line)
        return 1
    _save_selftest_cache(action)
    print(f"all {len(good)} one-session checks passed for '{action}' ({len(plan)} steps); nothing was sent to any device")
    return 0


def last_saved_sha(c) -> str | None:
    """SHA-256 of the newest result already saved in windows/camera_private/CT6_*, or None.
    Safe to auto-clear: CT6's guard only deletes readcheck_result.txt if its on-camera SHA-256 matches."""
    root = c.PRIVATE_ROOT
    if not root.is_dir():
        return None
    for folder in sorted((p for p in root.iterdir() if p.is_dir() and p.name.startswith("CT6_")), reverse=True):
        try:
            return json.loads((folder / "manifest.json").read_text(encoding="utf8"))["results"]["ct6"]["result"]["sha256"]
        except (OSError, KeyError, TypeError, ValueError):
            continue
    return None


def run_replug(plan: list, libs: dict, ad: HuiAdapter, firmware: str, first_clear: str | None) -> int:
    """Fallback: run each step in its own USB service session, asking the user to unplug/replug between steps."""
    import ct1_stage2_service as service  # type: ignore
    import one_session as OS  # type: ignore
    R, c = ad.R, ad.c
    clear = first_clear
    for n, step in enumerate(plan, 1):
        if n > 1:
            input(f"\nStep {n - 1}/{len(plan)} done. Unplug and replug USB (do NOT cold boot!), wait for MSC, then press Return...")
        k = ad.key(step)
        lib = libs[k]
        ad.prepare(step)
        R.CLEAR_SHA = clear
        R.KNOWN_LIBS.update(OS.known_libs(plan, ad))
        print(f"\n=== Step {n}/{len(plan)}: {k} — {ad.what(step)} ===")
        with c.Session(f"hui_replug_{k}", test="CT6") as session:
            session.results.update(firmware_shown_on_camera=firmware, model=H.MODEL, which=k, library_sha256=ad.pin(step))
            inner = service.connect(session)
            R.service_session(session, inner, lambda cam: R.body_run(session, cam, lib), lib)
            facts = session.results.get("ct6", {}).get("result")
            if not facts:
                raise SystemExit(f"Step {n} ({k}): no result read. Stopped.")
            ad.report(session, facts, k)
            ok, text, _ = ad.judge(step, facts)
            print(f"Step {n}/{len(plan)}: {text}")
            if not ok:
                raise SystemExit(f"Step {n} ({k}) failed: {text}. Stopped.")
            clear = facts.get("sha256")
    print(f"\nAll {len(plan)} steps completed (--replug mode).")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Sony A1 II 4.00 RAM-only HUI USB launcher")
    ap.add_argument("action", choices=("recon", "state-recon", "install", "putback"))
    ap.add_argument("--dry-run", action="store_true", help="Verify pins, sizes, safety invariants, and print USB plan")
    ap.add_argument("--selftest", action="store_true", help="Run Unicorn + simulated one-session self-tests")
    ap.add_argument("--go", action="store_true", help="Execute on connected ILCE-1M2 in USB service mode")
    ap.add_argument("--writes-memory", action="store_true", help="Required confirmation flag for install/putback")
    ap.add_argument("--firmware-shown", default="", help="Camera firmware version shown on body (must be 4.00)")
    ap.add_argument("--clear-result", default=None, help="SHA-256 of a prior saved result file to clear before step 1")
    ap.add_argument("--replug", action="store_true", help="Use one USB connection per step (fallback if camera rejects multi-load)")
    args = ap.parse_args()

    if args.action == "recon":
        if args.selftest:
            return H.selftest()
        if args.dry_run or not args.go:
            R, _ = H._ct6()
            lib = H.use_ct6()
            print(f"DRY-RUN PASS: {H.PROBE_SO.name} {len(lib)} bytes, SHA-256 {H.RECON_PIN} (pinned)")
            print("\n".join(R.dry_run_lines(lib)))
            return 0
        R, _ = H._ct6()
        clear = args.clear_result or last_saved_sha(R.c)
        return H.run_usb(args.firmware_shown, clear)

    if args.action == "state-recon":
        plan = make_plan("state-recon", {})
        if args.selftest:
            return run_selftest("state-recon", {})
        if args.dry_run or not args.go:
            st = plan[0]
            sz = st["path"].stat().st_size
            print(f"DRY-RUN PASS (STATE-RECON, READ-ONLY): {st['path'].name} {sz} B, sha256={st['sha256']}")
            return 0
        if args.firmware_shown != H.FIRMWARE:
            raise SystemExit(f"Refused: --firmware-shown must be {H.FIRMWARE} for ILCE-1M2. Nothing was sent.")
        H.require_real_firmware()
        R, M = H._ct6()
        import one_session as OS  # type: ignore
        ad = HuiAdapter(R, R.c, M, name="hui_state_recon")
        libs = OS.libraries(plan, ad)
        clear = args.clear_result or last_saved_sha(R.c)
        res = OS.run_live(plan, libs, ad, args.firmware_shown, first_clear=clear)
        if (res or {}).get("one_session", {}).get("done", 0) != len(plan):
            return 1
        print("\nRead-only live state recon complete. See readcheck_result.txt in the newest windows/camera_private/CT6_* folder.")
        return 0

    pins = load_pins()
    plan = make_plan(args.action, pins)

    if args.selftest:
        return run_selftest(args.action, pins)

    if args.dry_run or not args.go:
        ov = pins["overlay"]
        print(f"DRY-RUN PLAN ({args.action.upper()}) — ILCE-1M2 fw 4.00 (RAM-ONLY, {len(plan)} steps):")
        print(f"  overlay : {ov['file']:32s} {ov['size']:7d} B  sha256={ov['sha256']}")
        for i, st in enumerate(plan, 1):
            sz = st["path"].stat().st_size
            print(f"  step {i}/{len(plan)}: {st['path'].name:32s} {sz:7d} B  sha256={st['sha256'][:16]}...  ({st['key']})")
        print("  Safety  : 0 forbidden tokens, 0 imports, all steps < 50 KB, SHA-256 verified on camera before dlopen.")
        print("  Revert  : run putback OR pull battery for 10 seconds.")
        return 0

    if args.firmware_shown != H.FIRMWARE:
        raise SystemExit(f"Refused: --firmware-shown must be {H.FIRMWARE} for ILCE-1M2. Nothing was sent.")
    if not args.writes_memory:
        raise SystemExit(f"Refused: '{args.action}' modifies running RAM and requires --writes-memory. Nothing was sent.")

    H.require_real_firmware()
    R, M = H._ct6()
    import one_session as OS  # type: ignore
    ad = HuiAdapter(R, R.c, M, name=f"hui_{args.action}")
    libs = OS.libraries(plan, ad)
    clear = args.clear_result or last_saved_sha(R.c)

    if args.replug:
        if run_selftest(args.action, pins) != 0:
            raise SystemExit("Self-test failed. Nothing was sent.")
        return run_replug(plan, libs, ad, args.firmware_shown, clear)

    # If this exact build already passed one_session.selftest on this machine, skip redundant 25s emulation
    orig_selftest = OS.selftest
    if _selftest_cached(args.action):
        print(f"Using verified selftest cache for '{args.action}' (build hash unchanged).")
        OS.selftest = lambda p, l, a, run_helper=None: (["cached"], [])
    try:
        res = OS.run_live(plan, libs, ad, args.firmware_shown, first_clear=clear)
    finally:
        OS.selftest = orig_selftest
    done = (res or {}).get("one_session", {}).get("done", 0)
    if done != len(plan):
        return 1
    _save_selftest_cache(args.action)
    if args.action == "install":
        print("\nHUI installed in RAM. Unplug USB, short-press MENU for HUI, long-press MENU for Stock Sony Menu. Battery pull (10 s) restores stock.")
    elif args.action == "state-recon":
        print("\nRead-only live state recon complete. See readcheck_result.txt in the newest windows/camera_private/CT6_* folder.")
    else:
        print("\nStock appFw.so restored in RAM. Battery pull (10 s) clears the RAM disk.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
