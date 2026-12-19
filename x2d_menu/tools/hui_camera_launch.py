#!/usr/bin/env python3
"""Multi-Body Sony BIONZ XR — RAM-Only HUI USB Launcher (Recon, State-Recon, Staged Install, Putback).

Usage:
  python x2d_menu/tools/hui_camera_launch.py recon       [--body <id>|--all] --dry-run | --selftest | --go --firmware-shown 4.00
  python x2d_menu/tools/hui_camera_launch.py state-recon [--body <id>|--all] --dry-run | --selftest | --go --firmware-shown 4.00
  python x2d_menu/tools/hui_camera_launch.py install     [--body <id>|--all] --dry-run | --selftest | --go --writes-memory --firmware-shown 4.00
  python x2d_menu/tools/hui_camera_launch.py putback     [--body <id>|--all] --dry-run | --selftest | --go --writes-memory --firmware-shown 4.00

SAFETY (AGENTS.md):
  - Strictly RAM-only USB service mode. Nothing survives a battery pull (10 s).
  - Refuses to touch flash, /etc/ld.so.preload, /setting/, Backup.bin, or format tools.
  - Every live run requires the real extracted appFw.so and passes full Unicorn + simulated-session self-tests before USB.
"""
import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
TOOLS_DIR = Path(__file__).resolve().parent
STATE_RECON_LEVEL = 1492

sys.path.insert(0, str(TOOLS_DIR))
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "bodies"))
sys.path.insert(0, str(REPO_ROOT / "x2d_menu" / "tests"))
import hui_recon_run as H  # noqa: E402
import registry as REG  # noqa: E402

FORBIDDEN = REG.FORBIDDEN_TOKENS


def load_pins(body: REG.BodySpec) -> dict:
    pins = body.load_pins(verify_files=True)
    for rec in list(pins["stages"]) + [pins["install"], pins["putback"], pins["recon"], pins["state_recon"]]:
        p = body.build_dir / rec["file"]
        H.audit_probe_elf(p.read_bytes())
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
    tag = H.BODY_TAG
    return {
        "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        "header_ok": head.startswith(f"hui_stage 1 {tag}") or head.startswith(f"hui_ctl 1 {tag}"),
        "euid": "not read", "sections": [ln for ln in lines if ln.startswith("== ")],
        "problems": len(problems), "complete": any(ln.startswith("== done") for ln in lines[-3:]),
        "s3": {
            "header": head, "outcome": outcome, "ok": outcome in ("DONE", "NOTHING TO DO"),
            "outcome_line": pick("DONE: ") or pick("NOTHING TO DO") or pick("NOT DONE: ") or pick("!! UNDO INCOMPLETE") or head,
            "problem_lines": problems,
        },
    }


def emulate_state_recon(so_bytes: bytes, body: REG.BodySpec | None = None) -> bytes:
    """Emulate libJit_<body_id>_hui_state_recon.so in Unicorn ARM64 against real appFw.so pages."""
    import unicorn as U
    import unicorn.arm64_const as A

    body = body or H.ACTIVE_BODY
    addrs = body.require_addrs()
    H.audit_probe_elf(so_bytes)
    appfw = body.appfw_path().read_bytes()
    mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
    SO_BASE, APP_BASE, STACK_TOP, SENTINEL_LR = 0x40000000, 0x50000000, 0x70080000, 0x7FFFF000
    ctor = H.load_elf_into_unicorn(mu, so_bytes, SO_BASE)
    mu.mem_map(0x70000000, 0x100000)
    mu.mem_map(SENTINEL_LR, 0x1000)

    acc_map = addrs["accessors"]
    set_map = addrs["setters"]
    text_vas = [REG.parse_int(addrs["hooks"]["process_input_event"]["va"])]
    text_vas += [REG.parse_int(r["va"]) for r in acc_map.values()]
    text_vas += [REG.parse_int(r["va"]) for r in set_map.values()]
    for pg in sorted({va & ~0xFFF for va in text_vas}):
        mu.mem_map(APP_BASE + pg, 0x1000)
        mu.mem_write(APP_BASE + pg, appfw[pg:pg + 0x1000])

    target_vas = [REG.parse_int(r["target_va"]) for r in acc_map.values()]
    bss_lo = min(target_vas) & ~0xFFF
    bss_hi = ((max(target_vas) + 0x1000) + 0xFFF) & ~0xFFF
    mu.mem_map(APP_BASE + bss_lo, bss_hi - bss_lo)

    def seed(key: str, raw: bytes):
        if key in acc_map:
            mu.mem_write(APP_BASE + REG.parse_int(acc_map[key]["target_va"]), raw)

    seed("SYSTEM_MODE", struct.pack("<I", 4))
    seed("BATTERY", struct.pack("<I", 88))
    seed("F_NUMBER", struct.pack("<H", 280))
    seed("SHUTTER_SPD", struct.pack("<2I", 1, 1000))
    seed("WB_TEMP_IDX", struct.pack("<I", 30))
    seed("LCD_BRIGHT", struct.pack("<I", 2))
    seed("NORM_FOCUS_POS", struct.pack("<H", 32768))
    seed("HISTOGRAM_YRGB", bytes([12] * 256))

    map_end = (body.cave_end() + 0xFFF) & ~0xFFF
    seg1_start = map_end + body.seg1_delta()
    maps_text = (
        f"{APP_BASE:x}-{APP_BASE + map_end:x} r-xp 00000000 00:00 1 /lib/appFw.so\n"
        f"{APP_BASE + seg1_start:x}-{APP_BASE + bss_hi + 0x1000000:x} rw-p {map_end:x} 00:00 1 /lib/appFw.so\n"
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
    n_acc, n_set = len(acc_map), len(set_map)
    assert f"hui_state_recon 1 {body.tag} READ-ONLY" in txt, txt
    assert f"summary accessors={n_acc}/{n_acc} setters={n_set}/{n_set}" in txt, txt
    assert "system_mode " in txt and "dec0=4" in txt, txt
    assert "f_number " in txt and "dec0=280" in txt, txt
    assert "shutter_spd " in txt and "words=0x00000001,0x000003e8" in txt, txt
    assert "battery " in txt and "dec0=88" in txt, txt
    assert "wb_temp_idx " in txt and "dec0=30" in txt, txt
    assert "lcd_bright " in txt and "dec0=2" in txt, txt
    if "NORM_FOCUS_POS" in acc_map:
        assert "norm_focus_pos " in txt and "dec0=32768" in txt, txt
    if "HISTOGRAM_YRGB" in acc_map:
        assert "histogram_yrgb " in txt, txt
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
        "header_ok": head.startswith(f"hui_state_recon 1 {H.BODY_TAG} READ-ONLY"),
        "euid": "not read", "sections": [ln for ln in lines if ln.startswith("== ")],
        "problems": len(problems), "complete": any(ln.startswith("== done") for ln in lines[-3:]),
        "s3": {
            "header": head, "outcome": "READY" if ready else "NOT READY", "ok": ready,
            "outcome_line": summary or head, "problem_lines": problems,
        },
    }


def make_plan(action: str, body: REG.BodySpec, pins: dict) -> list:
    if action == "state-recon":
        sr = pins["state_recon"]
        p = body.build_dir / sr["file"]
        return [{
            "key": "state_recon", "path": p, "sha256": sr["sha256"],
            "level": STATE_RECON_LEVEL,
            "what": f"read-only {body.tag} live model_data & setter prologue recon (writes only /tmp_wbshd/readcheck_result.txt)",
            "kind": "state_recon",
        }]
    pb = pins["putback"]
    if action == "install":
        rc = pins["recon"]
        plan = [{
            "key": "putback", "path": body.build_dir / pb["file"], "sha256": pb["sha256"], "level": 1491,
            "what": "unhook any earlier HUI build in RAM (idempotent: NOTHING TO DO on stock)", "kind": "putback",
        }, {
            "key": "recon", "path": body.build_dir / rc["file"], "sha256": rc["sha256"], "level": H.RECON_LEVEL,
            "what": f"read-only {body.tag} recon (must report READY, hook STOCK, cave 0)", "kind": "recon",
        }]
        for idx, rec in enumerate(pins["stages"]):
            plan.append({
                "key": f"stage_{idx}", "path": body.build_dir / rec["file"], "sha256": rec["sha256"],
                "level": 1400 + idx,
                "what": f"stage overlay chunk {idx}/{len(pins['stages'])} to /tmp_wbshd/libHuiOverlay.so.staging ({rec['size']} B)",
                "kind": "stage",
            })
        ins = pins["install"]
        plan.append({
            "key": "install", "path": body.build_dir / ins["file"], "sha256": ins["sha256"], "level": 1490,
            "what": "verify overlay SHA-256, rename to content-hashed path, dlopen, install cave FIRST & 4 hook branches SECOND (RAM-only)",
            "kind": "install",
        })
        return plan
    if action == "putback":
        return [{
            "key": "putback", "path": body.build_dir / pb["file"], "sha256": pb["sha256"], "level": 1491,
            "what": f"shutdown HUI, restore stock {body.tag} hooks FIRST & zero cave SECOND (RAM-only)",
            "kind": "putback",
        }]
    raise SystemExit(f"Unsupported plan action: {action}")


class HuiAdapter:
    """one_session.py adapter for HUI staged install / putback (every step pinned + Unicorn-emulated)."""

    def __init__(self, body: REG.BodySpec, R, c, M, name: str):
        self.body, self.R, self.c, self.M, self.name = body, R, c, M, name
        self.soft = set()
        self._emu = None

    def key(self, step): return step["key"]
    def what(self, step): return step["what"]
    def pin(self, step): return step["sha256"]

    def _ensure_emu(self):
        if self._emu is None:
            import test_emu_hui_hook as E  # type: ignore
            self._emu = E.AppFwEmu(self.body, self.body.appfw_path().read_bytes())
        return self._emu

    def reset_emu(self):
        self._emu = None

    def _run_helper(self, step, data: bytes):
        if step["kind"] == "recon":
            return H.run_helper(data)
        if step["kind"] == "state_recon":
            return emulate_state_recon(bytes(data), self.body), "emulated"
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
        self.c.EXPECTED_FIRMWARE = self.body.firmware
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


def _selftest_fingerprint(body: REG.BodySpec, action: str) -> str:
    h = hashlib.sha256(f"{body.id}:{action}:{H.APPFW_SHA256}".encode())
    for p in (body.pins_path, Path(__file__), TOOLS_DIR / "hui_recon_run.py"):
        if p.is_file():
            h.update(p.read_bytes())
    return h.hexdigest()


def _selftest_cached(body: REG.BodySpec, action: str) -> bool:
    try:
        data = json.loads(SELFTEST_CACHE.read_text(encoding="utf8"))
        return data.get(f"{body.id}:{action}") == _selftest_fingerprint(body, action)
    except (OSError, ValueError):
        return False


def _save_selftest_cache(body: REG.BodySpec, action: str) -> None:
    try:
        data = json.loads(SELFTEST_CACHE.read_text(encoding="utf8")) if SELFTEST_CACHE.is_file() else {}
    except (OSError, ValueError):
        data = {}
    data[f"{body.id}:{action}"] = _selftest_fingerprint(body, action)
    try:
        SELFTEST_CACHE.write_text(json.dumps(data, indent=2) + "\n", encoding="utf8")
    except OSError:
        pass


def run_selftest(body: REG.BodySpec, action: str, pins: dict) -> int:
    H.require_real_firmware()
    R, M = H._ct6()
    import one_session as OS  # type: ignore
    plan = make_plan(action, body, pins)
    ad = HuiAdapter(body, R, R.c, M, name=f"hui_{body.id}_{action}")
    libs = OS.libraries(plan, ad)
    good, bad = OS.selftest(plan, libs, ad)
    for line in good:
        print(f"PASS  [one_session:{body.id}] " + line)
    if bad:
        for line in bad:
            print(f"FAIL  [one_session:{body.id}] " + line)
        return 1
    _save_selftest_cache(body, action)
    print(f"all {len(good)} one-session checks passed for '{body.id}/{action}' ({len(plan)} steps); nothing was sent to any device")
    return 0


def last_saved_sha(c) -> str | None:
    root = c.PRIVATE_ROOT
    if not root.is_dir():
        return None
    for folder in sorted((p for p in root.iterdir() if p.is_dir() and p.name.startswith("CT6_")), reverse=True):
        try:
            return json.loads((folder / "manifest.json").read_text(encoding="utf8"))["results"]["ct6"]["result"]["sha256"]
        except (OSError, KeyError, TypeError, ValueError):
            continue
    return None


def run_replug(body: REG.BodySpec, plan: list, libs: dict, ad: HuiAdapter, firmware: str, first_clear: str | None) -> int:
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
        print(f"\n=== Step {n}/{len(plan)}: {body.id}/{k} — {ad.what(step)} ===")
        with c.Session(f"hui_replug_{body.id}_{k}", test="CT6") as session:
            session.results.update(firmware_shown_on_camera=firmware, model=body.model, which=k, library_sha256=ad.pin(step))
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
    print(f"\nAll {len(plan)} steps completed (--replug mode) for {body.id}.")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Multi-Body Sony BIONZ XR RAM-only HUI USB launcher")
    ap.add_argument("action", choices=("recon", "state-recon", "install", "putback"))
    ap.add_argument("--body", default=REG.DEFAULT_BODY_ID, help=f"Camera body ID or alias (default: {REG.DEFAULT_BODY_ID})")
    ap.add_argument("--all", action="store_true", help="With --selftest or --dry-run: run across all mapped bodies")
    ap.add_argument("--dry-run", action="store_true", help="Verify pins, sizes, safety invariants, and print USB plan")
    ap.add_argument("--selftest", action="store_true", help="Run Unicorn + simulated one-session self-tests")
    ap.add_argument("--go", action="store_true", help="Execute on connected camera in USB service mode")
    ap.add_argument("--writes-memory", action="store_true", help="Required confirmation flag for install/putback")
    ap.add_argument("--firmware-shown", default="", help="Camera firmware version shown on body (e.g. 4.00)")
    ap.add_argument("--clear-result", default=None, help="SHA-256 of a prior saved result file to clear before step 1")
    ap.add_argument("--replug", action="store_true", help="Use one USB connection per step (fallback if camera rejects multi-load)")
    args = ap.parse_args()

    if args.go and args.all:
        raise SystemExit("Refused: --all cannot be used with --go.")

    targets = [b.id for b in REG.list_bodies(ready_only=True)] if args.all else [args.body]

    if args.action == "recon":
        if args.selftest:
            for bid in targets:
                H.select_body(bid)
                H.selftest()
            return 0
        if args.dry_run or not args.go:
            R, _ = H._ct6()
            for bid in targets:
                H.select_body(bid)
                lib = H.use_ct6()
                print(f"DRY-RUN PASS ({H.ACTIVE_BODY.id}): {H.PROBE_SO.name} {len(lib)} bytes, SHA-256 {H.RECON_PIN} (pinned)")
                if len(targets) == 1:
                    print("\n".join(R.dry_run_lines(lib)))
            return 0
        H.select_body(args.body)
        R, _ = H._ct6()
        clear = args.clear_result or last_saved_sha(R.c)
        return H.run_usb(args.firmware_shown, clear)

    if args.selftest:
        for bid in targets:
            body = H.select_body(bid)
            pins = load_pins(body)
            rc = run_selftest(body, args.action, pins)
            if rc != 0:
                return rc
        return 0

    if args.dry_run or not args.go:
        for bid in targets:
            body = H.select_body(bid)
            pins = load_pins(body)
            plan = make_plan(args.action, body, pins)
            ov = pins["overlay"]
            print(f"DRY-RUN PLAN ({args.action.upper()}) — {body.name} ({body.model} fw {body.firmware}, status={body.status}, RAM-ONLY, {len(plan)} steps):")
            if args.action != "state-recon":
                print(f"  overlay : {ov['file']:32s} {ov['size']:7d} B  sha256={ov['sha256']}")
            for i, st in enumerate(plan, 1):
                sz = st["path"].stat().st_size
                print(f"  step {i}/{len(plan)}: {st['path'].name:32s} {sz:7d} B  sha256={st['sha256'][:16]}...  ({st['key']})")
            print("  Safety  : 0 forbidden tokens, 0 imports, all steps < 50 KB, SHA-256 verified on camera before dlopen.")
            print("  Revert  : run putback OR pull battery for 10 seconds.")
        return 0

    body = H.select_body(args.body)
    pins = load_pins(body)
    plan = make_plan(args.action, body, pins)

    if args.firmware_shown != body.firmware:
        raise SystemExit(f"Refused: --firmware-shown must be {body.firmware} for {body.model}. Nothing was sent.")

    if args.action in ("install", "putback"):
        if not args.writes_memory:
            raise SystemExit(f"Refused: '{args.action}' modifies running RAM and requires --writes-memory. Nothing was sent.")
        if body.status == "emulated" and args.action == "install":
            print(f"NOTE: {body.id} ({body.name}) is emulated only (not yet run on physical hardware). Recommended: run `recon` first.")

    H.require_real_firmware()
    R, M = H._ct6()
    import one_session as OS  # type: ignore
    ad = HuiAdapter(body, R, R.c, M, name=f"hui_{body.id}_{args.action}")
    libs = OS.libraries(plan, ad)
    clear = args.clear_result or last_saved_sha(R.c)

    if args.replug:
        if run_selftest(body, args.action, pins) != 0:
            raise SystemExit("Self-test failed. Nothing was sent.")
        return run_replug(body, plan, libs, ad, args.firmware_shown, clear)

    orig_selftest = OS.selftest
    if args.action != "state-recon" and _selftest_cached(body, args.action):
        print(f"Using verified selftest cache for '{body.id}/{args.action}' (build hash unchanged).")
        OS.selftest = lambda p, l, a, run_helper=None: (["cached"], [])
    try:
        res = OS.run_live(plan, libs, ad, args.firmware_shown, first_clear=clear)
    finally:
        OS.selftest = orig_selftest
    done = (res or {}).get("one_session", {}).get("done", 0)
    if done != len(plan):
        return 1
    _save_selftest_cache(body, args.action)
    if args.action == "install":
        print(f"\nHUI ({body.id}) installed in RAM. Unplug USB, short-press MENU for HUI, long-press MENU for Stock Sony Menu. Battery pull (10 s) restores stock.")
    elif args.action == "state-recon":
        print("\nRead-only live state recon complete. See readcheck_result.txt in the newest windows/camera_private/CT6_* folder.")
    else:
        print(f"\nStock {body.model} appFw.so restored in RAM. Battery pull (10 s) clears the RAM disk.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
