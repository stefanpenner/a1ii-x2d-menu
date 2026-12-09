#!/usr/bin/env python3
"""Sony A1 II (ILCE-1M2, fw 4.00) — strictly READ-ONLY OSD pixel snapshot (hui_osd v2): runner, emulator, decoder.

Usage:
  python x2d_menu/tools/hui_osd_run.py --selftest     # probe in Unicorn (8 scenarios) + the whole USB session, simulated
  python x2d_menu/tools/hui_osd_run.py --dry-run      # pin check and the exact packets a live run would send
  python x2d_menu/tools/hui_osd_run.py --go --firmware-shown 4.00
  python x2d_menu/tools/hui_osd_run.py --decode <readcheck_result.txt> <out_dir>   # PNGs under each pixel-format hypothesis

The probe is delivered exactly like hui_recon (hui_recon_run.py): CT6 guard, one write, one load, one delete, one result read.
"""
import argparse
import hashlib
import random
import re
import struct
import sys
import zlib
from pathlib import Path

import unicorn as U
import unicorn.arm64_const as A

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hui_recon_run as H  # noqa: E402

REPO_ROOT = H.REPO_ROOT
OSD_SO = REPO_ROOT / "x2d_menu" / "probe" / "libJit_a1m2_hui_osd.so"
OSD_PIN = "53f6ff418751abaf8c6ff05818a9899fb9ec067bcb800684f02f829a32227b29"   # hui_osd v2 (2026-12-09): one snapshot read
OSD_LEVEL = 1302
RESULT = H.RESULT
HEADER = "hui_osd 2 A1M2_400 READ-ONLY"
HEADERS = ("hui_osd 1 A1M2_400 READ-ONLY", HEADER)        # v1 results (the 2026-12-09 fixture) still parse

# Hardware layout seen by hui_recon v2 (tests/fixtures/a1m2_400_hui_recon_v2_20261209.txt)
W, HGT = H.HW["w"], H.HW["h"]
BYTES = H.HW["bytes"]
BMP = 0x17AF7B0
PHYS = 0x436E16100
DLSYM_PLT = 0x155FE80

RLE_BLOCK = re.compile(rb"== osd_rle va (0x[0-9a-f]+) width (\d+) height (\d+) pairs_bytes (\d+) raw (\d+) bytes follow\n")


# --------------------------------------------------------------------------- decoding

def split_rle(data: bytes):
    """(text with the binary block replaced, block facts or None, raw pair bytes).

    The block must be followed by "\\n== verdict: ". If the declared length does not land there (hui_osd v1 counted the
    pairs in one pass and emitted them in a second pass over a live frame), the block is cut at the LAST verdict line
    instead (a 4-byte-aligned length), and length_mismatch is set."""
    m = RLE_BLOCK.search(data)
    if not m:
        return data, None, b""
    n = int(m.group(5))
    end = m.end() + n
    trailers = (b"\n== verdict: ", b"\n!! rle truncated\n")
    mismatch = not any(data.startswith(t, end) for t in trailers)
    if mismatch:
        found = [p for p in (data.rfind(t) for t in trailers) if p >= m.end()]
        v = min(found) if found else len(data)
        end = m.end() + (v - m.end()) // 4 * 4
    raw = data[m.end():end]
    facts = {"va": m.group(1).decode(), "width": int(m.group(2)), "height": int(m.group(3)),
             "pairs_bytes": int(m.group(4)), "raw": n, "got": len(raw), "length_mismatch": mismatch}
    rest = data[:m.end()] + b"(%d raw bytes, saved as osd_rle.bin)" % len(raw) + data[end:]
    return rest, facts, raw


def rle_decode(raw: bytes, n: int) -> list:
    px = []
    for i in range(0, len(raw) - len(raw) % 4, 4):
        v, run = struct.unpack_from("<HH", raw, i)
        px.extend([v] * run)
        if len(px) >= n:
            break
    return (px + [0] * n)[:n]


FORMATS = {   # value -> (r, g, b, a) in 0..255, for each hypothesis about BMP_PixelFormat fmt=1
    "rgba4444": lambda v: (((v >> 12) & 15) * 17, ((v >> 8) & 15) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17),
    "argb4444": lambda v: (((v >> 8) & 15) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17, ((v >> 12) & 15) * 17),
    "rgb565":   lambda v: (((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31, 255),
    "argb1555": lambda v: (((v >> 10) & 31) * 255 // 31, ((v >> 5) & 31) * 255 // 31, (v & 31) * 255 // 31, 255 * (v >> 15)),
}


def png(width: int, height: int, rgba_rows) -> bytes:
    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + bytes(r) for r in rgba_rows)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def decode_pngs(raw: bytes, width: int, height: int) -> dict:
    """PNG bytes per hypothesis, composited over a checkerboard so alpha is visible."""
    px = rle_decode(raw, width * height)
    out = {}
    for name, f in FORMATS.items():
        lut = {}
        rows = []
        for y in range(height):
            row = bytearray()
            for x in range(width):
                v = px[y * width + x]
                if v not in lut:
                    lut[v] = f(v)
                r, g, b, a = lut[v]
                bg = 96 if ((x >> 3) ^ (y >> 3)) & 1 else 160
                row += bytes(((r * a + bg * (255 - a)) // 255, (g * a + bg * (255 - a)) // 255, (b * a + bg * (255 - a)) // 255, 255))
            rows.append(row)
        out[name] = png(width, height, rows)
    return out


def histogram(raw: bytes, n: int, top: int = 12) -> list:
    counts = {}
    for i in range(0, len(raw) - len(raw) % 4, 4):
        v, run = struct.unpack_from("<HH", raw, i)
        counts[v] = counts.get(v, 0) + run
    return sorted(counts.items(), key=lambda kv: -kv[1])[:top]


def check_result(data: bytes) -> dict:
    text_b, blk, raw = split_rle(data)
    text = text_b.decode("utf8", "replace")
    lines = text.split("\n")
    verdict = next((ln for ln in lines if ln.startswith("== verdict: ")), "no verdict line")
    pick = lambda start: next((ln.strip() for ln in lines if ln.strip().startswith(start)), None)
    s3 = {"header": lines[0] if lines else "", "verdict": verdict,
          "dumped": verdict.startswith("== verdict: DUMPED"), "truncated": "(truncated)" in verdict,
          "hook": (pick("hook@0x1d22164") or "").split(" ")[-1] or "not read", "bitmap": pick("bitmap "),
          "rect": pick("rect"), "candidates": [ln.strip() for ln in lines if ln.startswith("  obj+") or ln.startswith("  phys-map")],
          "large_maps": [ln.strip() for ln in lines[lines.index("== large mappings (>= 512 KiB, not file-backed, first 48)") + 1:]
                         if not ln.startswith("== ")][:48] if "== large mappings (>= 512 KiB, not file-backed, first 48)" in lines else [],
          "rle": blk, "histogram": histogram(raw, blk["width"] * blk["height"]) if blk else [],
          "problem_lines": [ln for ln in lines if ln.startswith("!!")]}
    if blk:
        s3["large_maps"] = [ln for ln in s3["large_maps"] if ln and not ln.startswith("rect") and not ln.startswith("bitmap")]
    return {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(), "header_ok": s3["header"] in HEADERS,
            "euid": "not read", "sections": [ln for ln in lines if ln.startswith("== ")], "problems": len(s3["problem_lines"]),
            "complete": "== done" in lines[-3:], "s3": s3, "_rle": raw}


# --------------------------------------------------------------------------- emulator

def pattern(kind: str) -> list:
    """Synthetic OSD content. 'ui': transparent field with bars and text-like runs; 'noise': incompressible."""
    if kind == "noise":
        rnd = random.Random(1)
        return [rnd.randrange(65536) for _ in range(W * HGT)]
    px = [0] * (W * HGT)
    for y in range(HGT):
        for x in range(W):
            if y < 40:
                px[y * W + x] = 0x000F if x % 7 else 0xF00F          # top bar, alpha 15
            elif 200 <= y < 260 and 100 <= x < 540:
                px[y * W + x] = ((x // 4) & 0xFFF0) | 0xF          # gradient band
            elif y % 37 == 0:
                px[y * W + x] = 0xFFFF
    return px


def run_osd_in_unicorn(so: bytes, scenario: str = "anon", content: str = "ui", changing: bool = False):
    """Run the probe constructor. Scenarios: anon, dev_phys, physmap_only, dev_wrong, heap_only, obj_short, guard, preexist.
    Returns (files, calls, reads_by_region)."""
    mu = U.Uc(U.UC_ARCH_ARM64, U.UC_MODE_ARM)
    SO_BASE, APP_BASE, STUB = 0x40000000, 0x50000000, 0x60000000
    STACK_LO, STACK_TOP, SENTINEL = 0x70000000, 0x70100000, 0x7FFFF000
    HEAP_LO = 0x01700000
    HEAP_HI = (BMP + 0xE0) if scenario == "obj_short" else 0x01900000
    ANON_LO = 0x7F80000000
    DEV_LO = 0x7F90000000
    REG_LO = 0x7FA0000000                                     # a small /dev register window: must never be read

    ctor = H.load_elf_into_unicorn(mu, so, SO_BASE)
    so_hi = SO_BASE + 0x100000
    mu.mem_map(STACK_LO, STACK_TOP - STACK_LO)
    mu.mem_map(SENTINEL, 0x1000)
    mu.mem_map(STUB, 0x10000)
    for off in range(0, 0x400, 4):
        mu.mem_write(STUB + off, struct.pack("<I", 0xD65F03C0))
    appfw = H.FW_APPFW.read_bytes()
    for pg in (0x0155F000, 0x01D22000):
        mu.mem_map(APP_BASE + pg, 0x1000)
        mu.mem_write(APP_BASE + pg, appfw[pg:pg + 0x1000])
    if scenario == "guard":
        mu.mem_write(APP_BASE + 0x1D22164, struct.pack("<I", 0xDEADBEEF))

    heap_map_hi = (HEAP_HI + 0xFFF) & ~0xFFF
    mu.mem_map(HEAP_LO, heap_map_hi - HEAP_LO)               # Unicorn maps whole pages; "maps" text says HEAP_HI
    px = pattern(content)
    pix_bytes = struct.pack("<%dH" % len(px), *px)
    dev_off = PHYS & ~0xFFF if scenario != "dev_wrong" else 0x500000000
    pix_va = None
    if scenario in ("anon", "obj_short", "guard", "preexist"):
        mu.mem_map(ANON_LO, 0x97000)
        pix_va = ANON_LO + 0x40
    else:
        mu.mem_map(DEV_LO, 0x97000)
        pix_va = DEV_LO + (PHYS & 0xFFF)
    mu.mem_write(pix_va, pix_bytes)
    mu.mem_map(REG_LO, 0x10000)

    obj = bytearray(0xE0 if scenario == "obj_short" else 0x200)
    struct.pack_into("<Q", obj, 0x00, 0x7FA1100000)          # a vtable-like pointer into libObj (mapped in "maps", too short)
    struct.pack_into("<Q", obj, 0x18, REG_LO)                 # a pointer into the register window
    struct.pack_into("<Q", obj, 0x30, HEAP_LO + 0x100)        # a heap pointer too short for a frame
    if scenario not in ("physmap_only", "heap_only"):
        struct.pack_into("<Q", obj, 0x48, pix_va)
    struct.pack_into("<4h", obj, 0xD4, 0, 0, W, HGT)
    mu.mem_write(BMP, bytes(obj))

    maps = [f"{APP_BASE:x}-{APP_BASE + 0x4D0E000:x} r-xp 00000000 b3:0f 100 /usr/lib/appFw.so",
            f"{HEAP_LO:08x}-{HEAP_HI:08x} rw-p 00000000 00:00 0 [heap]",
            f"7fa0f6e000-7fa11b3000 r-xp 00000000 b3:0f 101 /usr/lib/libObj.so",
            f"{REG_LO:x}-{REG_LO + 0x10000:x} rw-s 1c000000 00:06 9 /dev/regs0"]
    if scenario in ("anon", "obj_short", "guard", "preexist"):
        maps.append(f"{ANON_LO:x}-{ANON_LO + 0x97000:x} rw-p 00000000 00:00 0 ")
    elif scenario != "heap_only":
        maps.append(f"{DEV_LO:x}-{DEV_LO + 0x97000:x} rw-s {dev_off:08x} 00:06 7 /dev/gpe0")
    maps_text = ("\n".join(maps) + "\n").encode()
    readable = []
    for ln in maps:
        lo, hi = (int(v, 16) for v in ln.split()[0].split("-"))
        if ln.split()[1][0] == "r":
            readable.append((lo, hi))

    files, calls, reads, fds, nxt = {}, [], {"pixels": 0, "regs": 0, "outside": [], "first_pixel": 0}, {}, [10]

    def cstr(a):
        b = bytes(mu.mem_read(a, 160))
        return b[:b.index(0)].decode()

    def ret(v=None):
        if v is not None:
            mu.reg_write(A.UC_ARM64_REG_X0, v & (2 ** 64 - 1))
        mu.reg_write(A.UC_ARM64_REG_PC, mu.reg_read(A.UC_ARM64_REG_X30))

    def on_svc(m, intno, _):
        nr, x0, x1, x2 = (m.reg_read(r) for r in (A.UC_ARM64_REG_X8, A.UC_ARM64_REG_X0, A.UC_ARM64_REG_X1, A.UC_ARM64_REG_X2))
        if nr == 56:
            path = cstr(x1)
            calls.append(("openat", path, x2))
            if path == RESULT:
                assert x2 == (1 | 0x40 | 0x80), "result must be O_WRONLY|O_CREAT|O_EXCL"
                if scenario == "preexist":
                    m.reg_write(A.UC_ARM64_REG_X0, (-17) & (2 ** 64 - 1)); return
                fds[nxt[0]] = ["w", path, bytearray()]
            elif path == "/proc/self/maps":
                assert x2 == 0
                fds[nxt[0]] = ["r", maps_text, 0]
            else:
                raise AssertionError(f"unexpected openat {path!r}")
            m.reg_write(A.UC_ARM64_REG_X0, nxt[0]); nxt[0] += 1
        elif nr == 63:
            e = fds[x0]; chunk = e[1][e[2]:e[2] + x2]; m.mem_write(x1, chunk); e[2] += len(chunk)
            m.reg_write(A.UC_ARM64_REG_X0, len(chunk))
        elif nr == 64:
            e = fds[x0]; assert e[0] == "w"; e[2].extend(bytes(m.mem_read(x1, x2))); m.reg_write(A.UC_ARM64_REG_X0, x2)
        elif nr == 57:
            e = fds.pop(x0, None)
            if e and e[0] == "w":
                files[e[1]] = bytes(e[2])
            m.reg_write(A.UC_ARM64_REG_X0, 0)
        else:
            raise AssertionError(f"forbidden syscall {nr}")

    stubs = {"GRM_screenGetOnBitmap": 0x100, "GRM_bitmapGetSize": 0x120, "GRM_bitmapGetRowPixelCount": 0x130,
             "GRM_bitmapGetFormat": 0x110, "GRM_bitmapGetRectangle": 0x140, "GRM_bitmapGetPhysicalAddress": 0x150}

    def on_code(m, addr, size, _):
        if addr == APP_BASE + DLSYM_PLT:
            sym = cstr(m.reg_read(A.UC_ARM64_REG_X1)); calls.append(("dlsym", sym))
            ret(STUB + stubs[sym] if sym in stubs else 0)
        elif APP_BASE <= addr < APP_BASE + 0x4D0E000:
            raise AssertionError(f"probe executed appFw.so code outside the allowlist at {addr - APP_BASE:#x}")
        elif STUB <= addr < STUB + 0x400:
            name = next(k for k, v in stubs.items() if v == addr - STUB)
            calls.append(("call", name))
            x0, x1 = m.reg_read(A.UC_ARM64_REG_X0), m.reg_read(A.UC_ARM64_REG_X1)
            if name == "GRM_screenGetOnBitmap":
                m.mem_write(x0, struct.pack("<Q", BMP))
            else:
                assert x0 == BMP, f"{name} without the bitmap in x0"
                m.mem_write(x1, {"GRM_bitmapGetSize": struct.pack("<Q", BYTES), "GRM_bitmapGetRowPixelCount": struct.pack("<h", W),
                                 "GRM_bitmapGetFormat": struct.pack("<i", 1), "GRM_bitmapGetRectangle": struct.pack("<Q", BMP + 0xD4),
                                 "GRM_bitmapGetPhysicalAddress": struct.pack("<Q", PHYS)}[name])
            ret(0)

    def on_read(m, access, addr, size, value, _):
        # Hooked only on: the register window, the heap tail past what "maps" declares, and the first page of the frame.
        # Every other address the probe reads must be mapped in Unicorn (= a readable mapping), or emulation faults.
        if REG_LO <= addr < REG_LO + 0x10000:
            reads["regs"] += 1
        elif HEAP_HI <= addr < heap_map_hi:
            reads["outside"].append(hex(addr))
        else:
            reads["pixels"] += 1
            if addr == pix_va:
                reads["first_pixel"] += 1
                if changing and reads["first_pixel"] == 2:   # the frame changes under a second pass (the UI redraws)
                    m.mem_write(pix_va + 300 * W * 2, struct.pack("<H", 0x1234) * (W * 10))

    mu.hook_add(U.UC_HOOK_INTR, on_svc)
    mu.hook_add(U.UC_HOOK_CODE, on_code, None, APP_BASE, APP_BASE + 0x4D0E000)
    mu.hook_add(U.UC_HOOK_CODE, on_code, None, STUB, STUB + 0x400)
    mu.hook_add(U.UC_HOOK_MEM_READ, on_read, None, REG_LO, REG_LO + 0x10000 - 1)
    if heap_map_hi > HEAP_HI:
        mu.hook_add(U.UC_HOOK_MEM_READ, on_read, None, HEAP_HI, heap_map_hi - 1)
    mu.hook_add(U.UC_HOOK_MEM_READ, on_read, None, pix_va, pix_va + 0xFFF)
    mu.reg_write(A.UC_ARM64_REG_SP, STACK_TOP)
    mu.reg_write(A.UC_ARM64_REG_X30, SENTINEL)
    mu.emu_start(ctor, SENTINEL, count=60_000_000)
    assert mu.reg_read(A.UC_ARM64_REG_PC) == SENTINEL, "constructor did not return"
    assert not fds, f"leaked fds {fds}"
    return files, calls, reads, px


def pix_va_of(scenario: str) -> int:
    return 0x7F80000000 + 0x40 if scenario in ("anon", "obj_short", "guard", "preexist") else 0x7F90000000 + (PHYS & 0xFFF)


def probe_unit_tests(so: bytes) -> list:
    done = []
    info = H.audit_probe_elf(so)
    done.append(f"[audit] size={info['size']} sha256={info['sha256'][:16]}... undefs=0, no forbidden strings")
    allowed_calls = {"GRM_screenGetOnBitmap", "GRM_bitmapGetSize", "GRM_bitmapGetRowPixelCount", "GRM_bitmapGetFormat",
                     "GRM_bitmapGetRectangle", "GRM_bitmapGetPhysicalAddress"}

    def common(files, calls, reads):
        assert not reads["outside"], f"read outside every readable mapping: {reads['outside'][:5]}"
        assert reads["regs"] == 0, "read the /dev register window"
        assert {c[1] for c in calls if c[0] in ("dlsym", "call")} <= allowed_calls, calls
        f = check_result(files[RESULT])
        assert f["header_ok"] and f["complete"], files[RESULT][:200]
        assert len(files[RESULT]) <= 256 * 1024
        return f

    for scen, what in (("anon", "frame in an anonymous mapping"), ("dev_phys", "frame in a /dev mapping at the reported physical address"),
                       ("physmap_only", "no object pointer; found by physical address in a /dev mapping")):
        files, calls, reads, px = run_osd_in_unicorn(so, scen)
        f = common(files, calls, reads)
        assert f["s3"]["dumped"] and not f["s3"]["truncated"], f["s3"]["verdict"]
        assert int(f["s3"]["rle"]["va"], 16) == pix_va_of(scen), f"dumped {f['s3']['rle']['va']}, not the frame"
        assert not f["s3"]["rle"]["length_mismatch"], "header length differs from the block"
        assert rle_decode(f["_rle"], W * HGT) == px, "decoded frame differs from the emulated one"
        assert f["s3"]["rect"] == f"rect 0,0,{W},{HGT}"
        done.append(f"[emu-{scen}] {what} -> DUMPED, decodes bit-exact, no read outside a readable mapping, register window untouched")

    files, calls, reads, px = run_osd_in_unicorn(so, "anon", changing=True)
    f = common(files, calls, reads)
    assert reads["first_pixel"] == 1, f"the live frame was read {reads['first_pixel']} times (must be one snapshot)"
    assert not f["s3"]["rle"]["length_mismatch"] and rle_decode(f["_rle"], W * HGT) == px
    done.append("[emu-changing] frame redrawn while dumping -> read once into a snapshot, header length matches, decodes bit-exact")

    files, calls, reads, _ = run_osd_in_unicorn(so, "dev_wrong")
    f = common(files, calls, reads)
    assert not f["s3"]["dumped"] and reads["pixels"] == 0, (f["s3"]["verdict"], reads)
    done.append("[emu-dev_wrong] /dev mapping whose page offset is NOT the reported physical address -> NOT DUMPED, zero pixel reads")

    files, calls, reads, _ = run_osd_in_unicorn(so, "heap_only")
    f = common(files, calls, reads)
    assert not f["s3"]["dumped"] and any("heap unproven peek" in c for c in f["s3"]["candidates"]), f["s3"]
    done.append("[emu-heap_only] only a heap pointer of frame size -> listed as unproven (32-byte peek), NOT DUMPED")

    files, calls, reads, px = run_osd_in_unicorn(so, "obj_short")
    f = common(files, calls, reads)
    assert "bytes 224" in next(s for s in f["sections"] if s.startswith("== bitmap object")), f["sections"]
    done.append("[emu-obj_short] heap ends 0xe0 after the bitmap -> object scan stops at the mapping end")

    files, calls, reads, px = run_osd_in_unicorn(so, "anon", content="noise")
    f = common(files, calls, reads)
    assert f["s3"]["truncated"] and f["s3"]["rle"]["raw"] == 224 * 1024 and f["s3"]["rle"]["got"] == 224 * 1024
    done.append("[emu-noise] incompressible frame -> RLE truncated at 224 KiB, file complete and under 256 KiB")

    files, calls, reads, _ = run_osd_in_unicorn(so, "guard")
    assert "NOT READY" in files[RESULT].decode() and not any(c[0] in ("dlsym", "call") for c in calls)
    done.append("[emu-guard] appFw guard mismatch -> NOT READY, zero dlsym/GRM calls, zero pixel reads")

    files, calls, reads, _ = run_osd_in_unicorn(so, "preexist")
    assert not files and len(calls) == 1
    done.append("[emu-preexist] result file exists -> nothing else done")
    return done


def run_helper(data: bytes):
    files, calls, reads, _ = run_osd_in_unicorn(bytes(data), "dev_phys")
    if reads["outside"] or reads["regs"]:
        raise AssertionError("emulated probe read outside the allowed mappings")
    return files.get(RESULT, b""), "emulated"


def report(session, facts) -> None:
    f = facts["s3"]
    raw = facts.pop("_rle", b"")
    lines = ["A1 II 4.00 HUI OSD snapshot (read-only)", f["header"], f["verdict"], f"hook {f['hook']}", str(f["bitmap"]), str(f["rect"]),
             "pixel candidates:"] + ["  " + c for c in f["candidates"]] + ["large mappings:"] + ["  " + m for m in f["large_maps"]]
    if f["rle"]:
        b = f["rle"]
        lines.append(f"rle: va {b['va']} {b['width']}x{b['height']}, {b['got']} of {b['pairs_bytes']} pair bytes")
        lines.append("most common 16-bit values: " + ", ".join(f"{v:#06x}x{n}" for v, n in f["histogram"]))
        session.save_bytes("osd_rle.bin", raw)
        for name, data in decode_pngs(raw, b["width"], b["height"]).items():
            session.save_bytes(f"osd_{name}.png", data)
        lines.append("saved osd_rle.bin and osd_<format>.png for rgba4444, argb4444, rgb565, argb1555")
    lines += ["problem lines:"] + ["  " + p for p in f["problem_lines"]] if f["problem_lines"] else ["no problem lines"]
    session.save_bytes("hui_osd_report.txt", ("\n".join(lines) + "\n").encode())
    for ln in lines:
        session.say(ln)


OSD = H.Probe("hui_osd_v2", lambda: OSD_SO, lambda: OSD_PIN, OSD_LEVEL,
              lambda d: check_result(d), lambda d: run_helper(d), lambda lib: probe_unit_tests(lib), lambda s, f: report(s, f),
              lambda f: f["s3"]["header"] == HEADER and f.get("complete") and f["s3"]["dumped"] and f["s3"]["hook"] == "STOCK",
              "the result reads as hui_osd v2, complete, hook STOCK, frame DUMPED")


def selftest() -> int:
    H.require_real_firmware()
    for line in probe_unit_tests(OSD_SO.read_bytes()):
        print("PASS  " + line)
    lib = H.use_ct6(OSD)
    for line in H.session_selftest(lib, OSD):
        print("PASS  [session] " + line)
    print("all checks passed; nothing was sent to any device")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="A1 II 4.00 read-only OSD snapshot (hui_osd v2)")
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--go", action="store_true")
    ap.add_argument("--remove-only", action="store_true")
    ap.add_argument("--firmware-shown", default="")
    ap.add_argument("--clear-result", default=None)
    ap.add_argument("--decode", nargs=2, metavar=("RESULT", "OUT_DIR"))
    a = ap.parse_args()
    if a.decode:
        f = check_result(Path(a.decode[0]).read_bytes())
        out = Path(a.decode[1]); out.mkdir(parents=True, exist_ok=True)
        b = f["s3"]["rle"]
        if not b:
            raise SystemExit(f"no RLE block: {f['s3']['verdict']}")
        for name, data in decode_pngs(f["_rle"], b["width"], b["height"]).items():
            (out / f"osd_{name}.png").write_bytes(data)
        print(f"wrote {len(FORMATS)} PNGs to {out}")
        return 0
    if a.selftest:
        return selftest()
    if a.dry_run:
        R, _ = H._ct6()
        lib = H.use_ct6(OSD)
        print(f"DRY-RUN PASS: {OSD_SO.name} {len(lib)} bytes, SHA-256 {OSD_PIN} (pinned)")
        print("\n".join(R.dry_run_lines(lib)))
        return 0
    if a.go:
        return H.run_usb(a.firmware_shown, a.clear_result, a.remove_only, probe=OSD)
    ap.print_help()
    return 1


if __name__ == "__main__":
    sys.exit(main())
