#!/usr/bin/env python3
"""Mutation check for test_hui_recon.py: proves each safety test actually bites.

For every mutation below, a throw-away git worktree gets the current working tree plus ONE deliberate regression
(the pre-fix behaviour, or a weakened gate), and the named tests must FAIL there. A mutation that survives (tests still
pass) means a test is not doing its job, and this script exits non-zero.

Run:  <venv>/bin/python x2d_menu/tests/mutation_check.py
"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PY = sys.executable
RUNNER = "x2d_menu/tools/hui_recon_run.py"
PROBE_C = "x2d_menu/probe/hui_recon.c"
PROBE_SO = "x2d_menu/probe/libJit_a1m2_hui_recon.so"
LAUNCH = "x2d_menu/tools/hui_camera_launch.py"
OSD_C = "x2d_menu/probe/hui_osd.c"
OSD_TESTS = "x2d_menu/tests/test_hui_osd.py"
V1 = "7d844f0"          # the last commit before the 2026-12-09 fixes


def git(*a, cwd=REPO, **kw):
    return subprocess.run(["git", *a], cwd=cwd, check=True, capture_output=True, **kw)


def replace(path, old, new):
    def f(root):
        p = root / path
        t = p.read_text()
        assert old in t, f"mutation anchor not found in {path}: {old[:60]!r}"
        p.write_text(t.replace(old, new, 1))
    return f


def from_v1(*paths):
    def f(root):
        for p in paths:
            (root / p).write_bytes(git("show", f"{V1}:{p}").stdout)
    return f


def rebuild(root):
    subprocess.run(["bash", str(root / "x2d_menu/probe/build_recon.sh")], check=True, capture_output=True)


def rebuild_osd(root):
    subprocess.run(["bash", str(root / "x2d_menu/probe/build_osd.sh")], check=True, capture_output=True)


def both(*fs):
    def f(root):
        for g in fs:
            g(root)
    return f


MUTATIONS = [
    ("v1 probe source, binary untouched (source no longer builds to the pin)", from_v1(PROBE_C), ["B2"]),
    ("v1 probe source AND rebuilt binary (setting getters, rect dereference)", both(from_v1(PROBE_C), rebuild), ["B1", "B3", "B4"]),
    ("probe reverted to v1 binary only", from_v1(PROBE_SO), ["B1", "B3", "R3"]),
    ("rect dereference reintroduced in v2",
     both(replace(PROBE_C, 'puts_(" raw1="); puthex64(o[1]); puts_("\\n");',
                  'puts_(" raw1="); puthex64(o[1]); if (r2 == 0 && o[0]) { putdec(*(const i16 *)o[0]); } puts_("\\n");'),
          rebuild), ["B3"]),
    ("live run without the real-firmware check", replace(RUNNER, "    require_real_firmware()            #", "    pass  #"), ["R5"]),
    ("live run without the probe emulation gate",
     replace(RUNNER, "    for line in probe.unit_tests(lib):  #", "    for line in []:  #"), ["R6"]),
    ("live run without the session emulation gate",
     replace(RUNNER, "    for line in session_selftest(lib, probe):\n        print(\"PASS  [session] \" + line)\n    R.refusals(lib)",
             "    R.refusals(lib)"), ["R6"]),
    ("pin taken from the file instead of the constant",
     replace(RUNNER, "so, pin = probe.so(), probe.pin()",
             "so = probe.so(); pin = hashlib.sha256(so.read_bytes()).hexdigest()"), ["R2"]),
    ("emulator allowlist removed (getter entries allowed)",
     replace(RUNNER, "        elif APP_BASE <= addr < APP_BASE + map_end:", "        elif False:"),
     ["B5"]),
    ("result parser always READY", replace(RUNNER, "\"ready\": verdict == \"== verdict: READY\"", "\"ready\": True"), ["R1"]),
    ("install/putback launcher skips --writes-memory check",
     replace(LAUNCH, "        if not args.writes_memory:", "        if False:"), ["R8"]),
    ("emulator drifts back to guessed OSD values (1024x682 RGBA8888, mode 2)",
     replace(RUNNER, 'HW = {"w": 640, "h": 480, "fmt": 1, "bytes": 614400, "system_mode": 4,',
             'HW = {"w": 1024, "h": 682, "fmt": 2, "bytes": 1024 * 682 * 4, "system_mode": 2,'), ["H6"]),
    ("OSD probe dumps an unproven heap candidate",
     both(replace(OSD_C, "if (rank > pick_rank && rank > 0)", "if (rank > pick_rank)"), rebuild_osd), ["O3"]),
    ("OSD probe trusts a /dev mapping without the physical-address match",
     both(replace(OSD_C, "(m->kind == 2 && pa == phys[0]) ? 2", "(m->kind == 2) ? 2"), rebuild_osd), ["O3"]),
    ("OSD probe scans the bitmap object without the readable() check",
     both(replace(OSD_C, "while (obj_n && !readable(bmp, obj_n)) obj_n -= 0x20;", ""), rebuild_osd), ["O3"]),
    ("OSD probe also resolves GRM_bitmapReadLockBits",
     both(replace(OSD_C, 'fn_dlsym(0, "GRM_bitmapGetPhysicalAddress");', 'fn_dlsym(0, "GRM_bitmapGetPhysicalAddress"); (void)fn_dlsym(0, "GRM_bitmapReadLockBits");'),
          rebuild_osd), ["O5"]),
    ("OSD probe encodes from the live frame again (v1 race)",
     both(replace(OSD_C, "u64 rb = rle_bytes(snap, n);", "u64 rb = rle_bytes(live, n);"), rebuild_osd), ["O3"]),
    ("result parser trusts the declared RLE length", replace("x2d_menu/tools/hui_osd_run.py", "mismatch = not any(", "mismatch = False and not any("), ["O9"]),
    ("OSD source changed without rebuilding", replace(OSD_C, "#define RLE_CAP     (224 * 1024)", "#define RLE_CAP     (200 * 1024)"), ["O2"]),
    ("hardware fixture edited", replace("x2d_menu/tests/fixtures/a1m2_400_hui_recon_v2_20261209.txt", "fmt=1 raw=0x1", "fmt=2 raw=0x2"),
     ["H1", "H4"]),
]


def run_tests(root, ids):
    loader = (
        "import sys, unittest, importlib.util as u\n"
        "mods=[]\n"
        f"for name in ('test_hui_recon', 'test_hui_osd'):\n"
        f"    s=u.spec_from_file_location(name, r'{root}/x2d_menu/tests/' + name + '.py'); m=u.module_from_spec(s); s.loader.exec_module(m); mods.append(m)\n"
        f"want={['test_%s_' % i for i in ids]!r}\n"
        "cases=[t for m in mods for g in unittest.defaultTestLoader.loadTestsFromModule(m) for t in g"
        " if any(t.id().rsplit('.',1)[1].startswith(w) for w in want)]\n"
        "assert len(cases)==len(want), [t.id() for t in cases]\n"
        "r=unittest.TextTestRunner(verbosity=0, stream=open('/dev/null','w')).run(unittest.TestSuite(cases))\n"
        "print('FAILED' if (r.failures or r.errors) else 'PASSED', [t[0].id().rsplit('.',1)[1] for t in r.failures+r.errors])\n")
    p = subprocess.run([PY, "-c", loader], cwd=root, capture_output=True, text=True)
    return p.stdout.strip().splitlines()[-1] if p.stdout.strip() else "ERROR " + p.stderr.strip()[-400:]


def sync(wt):
    """Reset the worktree to HEAD, then copy the main tree's uncommitted and untracked files over it."""
    git("checkout", "--", ".", cwd=wt)
    git("clean", "-fdq", cwd=wt)
    for line in git("status", "--porcelain", "-z", "--untracked-files=all", text=True).stdout.split("\0"):
        src = REPO / line[3:] if line else None
        if src and src.is_file():
            (wt / line[3:]).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, wt / line[3:])


def main():
    d = Path(tempfile.mkdtemp(prefix="hui_mut_")) / "wt"
    git("worktree", "add", "--detach", str(d), "HEAD")
    survivors = 0
    try:
        sync(d)
        baseline = run_tests(d, sorted({i for _, _, ids in MUTATIONS for i in ids}))
        print(f"baseline (no mutation): {baseline}")
        if not baseline.startswith("PASSED"):
            print("baseline must pass first")
            return 2
        for what, mutate, ids in MUTATIONS:
            sync(d)
            mutate(d)
            out = run_tests(d, ids)
            killed = out.startswith("FAILED")
            survivors += not killed
            print(f"{'KILLED  ' if killed else 'SURVIVED'} {what}: tests {', '.join(ids)} -> {out}")
    finally:
        git("worktree", "remove", "--force", str(d))
    print(f"{len(MUTATIONS) - survivors}/{len(MUTATIONS)} mutations killed")
    return 1 if survivors else 0


if __name__ == "__main__":
    sys.exit(main())
