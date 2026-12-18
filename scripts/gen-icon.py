#!/usr/bin/env python3
"""Generate VoidSony native app icons (assets/icon-1024.png, assets/AppIcon.icns, assets/AppIcon.ico).

Obsidian Void dark-room aesthetic: matte obsidian squircle, precision optical aperture ring,
and signature Hasselblad Shutter Orange (#F26522) optical dot. Pure stdlib (no Pillow needed).
"""
from __future__ import annotations

import math
import shutil
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
ASSETS = REPO_ROOT / "assets"


def encode_png(w: int, h: int, rgba: bytes) -> bytes:
    def chunk(tag: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    rows = bytearray()
    stride = w * 4
    for y in range(h):
        rows.append(0)
        rows.extend(rgba[y * stride:(y + 1) * stride])
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(bytes(rows), 9))
        + chunk(b"IEND", b"")
    )


def clamp(v: float, lo: float = 0.0, hi: float = 1.0) -> float:
    return lo if v < lo else hi if v > hi else v


def smoothstep(e0: float, e1: float, x: float) -> float:
    t = clamp((x - e0) / (e1 - e0))
    return t * t * (3.0 - 2.0 * t)


def render_icon(size: int) -> bytes:
    out = bytearray(size * size * 4)
    inv = 1.0 / size
    for y in range(size):
        ny = (y + 0.5) * inv * 2.0 - 1.0
        for x in range(size):
            nx = (x + 0.5) * inv * 2.0 - 1.0
            # macOS squircle mask (superellipse n=5, margin 0.08)
            ax = abs(nx) / 0.88
            ay = abs(ny) / 0.88
            sq = (ax ** 5 + ay ** 5) ** 0.2
            alpha = 1.0 - smoothstep(0.985, 1.008, sq)
            if alpha <= 0.001:
                continue

            # Deep obsidian gradient background
            grad = clamp(0.5 - ny * 0.45)
            r = 12.0 + grad * 16.0
            g = 13.0 + grad * 17.0
            b = 17.0 + grad * 21.0

            # Subtle inner rim highlight
            rim = smoothstep(0.92, 0.97, sq) * (1.0 - smoothstep(0.975, 1.0, sq))
            r += rim * 38.0
            g += rim * 40.0
            b += rim * 48.0

            dist = math.hypot(nx, ny)
            ang = math.atan2(ny, nx)

            # Outer precision lens ring (cool silver-slate)
            ring_outer = smoothstep(0.56, 0.575, dist) * (1.0 - smoothstep(0.615, 0.63, dist))
            r = r * (1.0 - ring_outer) + 218.0 * ring_outer
            g = g * (1.0 - ring_outer) + 224.0 * ring_outer
            b = b * (1.0 - ring_outer) + 235.0 * ring_outer

            # Subtle tick marks around outer ring (12 camera dial detents)
            if 0.66 < dist < 0.72:
                sector = abs(((ang + math.pi) / (2.0 * math.pi) * 12.0) % 1.0 - 0.5)
                tick = 1.0 - smoothstep(0.03, 0.07, sector)
                r += tick * 72.0
                g += tick * 76.0
                b += tick * 88.0

            # Deep optical glass well inside the ring
            if dist < 0.56:
                well = 1.0 - smoothstep(0.54, 0.56, dist)
                # Subtle obsidian optical sheen
                sheen = max(0.0, 1.0 - math.hypot(nx + 0.16, ny + 0.18) * 1.45)
                wr = 4.0 + sheen * 22.0
                wg = 5.0 + sheen * 25.0
                wb = 8.0 + sheen * 34.0
                r = r * (1.0 - well) + wr * well
                g = g * (1.0 - well) + wg * well
                b = b * (1.0 - well) + wb * well

            # Inner thin Hasselblad-orange ring arc
            ring_inner = smoothstep(0.35, 0.365, dist) * (1.0 - smoothstep(0.39, 0.405, dist))
            r = r * (1.0 - ring_inner) + 242.0 * ring_inner
            g = g * (1.0 - ring_inner) + 101.0 * ring_inner
            b = b * (1.0 - ring_inner) + 34.0 * ring_inner

            # Center luminous Hasselblad Shutter Orange dot
            dot = 1.0 - smoothstep(0.14, 0.165, dist)
            r = r * (1.0 - dot) + 248.0 * dot
            g = g * (1.0 - dot) + 112.0 * dot
            b = b * (1.0 - dot) + 42.0 * dot

            # Soft orange ambient glow around dot
            glow = math.exp(-(dist * dist) / 0.055) * 0.22
            r += glow * 242.0
            g += glow * 101.0
            b += glow * 34.0

            idx = (y * size + x) * 4
            out[idx] = int(clamp(r / 255.0) * 255.0)
            out[idx + 1] = int(clamp(g / 255.0) * 255.0)
            out[idx + 2] = int(clamp(b / 255.0) * 255.0)
            out[idx + 3] = int(clamp(alpha) * 255.0)
    return bytes(out)


def write_ico(path: Path, png_by_size: dict[int, bytes]) -> None:
    sizes = sorted(png_by_size.keys())
    header = struct.pack("<HHH", 0, 1, len(sizes))
    entries = bytearray()
    payload = bytearray()
    offset = 6 + 16 * len(sizes)
    for sz in sizes:
        data = png_by_size[sz]
        dim = 0 if sz >= 256 else sz
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset)
        payload += data
        offset += len(data)
    path.write_bytes(header + bytes(entries) + bytes(payload))


def main() -> None:
    ASSETS.mkdir(parents=True, exist_ok=True)
    png1024 = encode_png(1024, 1024, render_icon(1024))
    (ASSETS / "icon-1024.png").write_bytes(png1024)
    print(f"Wrote {ASSETS / 'icon-1024.png'} ({len(png1024)} B)")

    ico_pngs = {sz: encode_png(sz, sz, render_icon(sz)) for sz in (16, 32, 48, 64, 128, 256)}
    write_ico(ASSETS / "AppIcon.ico", ico_pngs)
    print(f"Wrote {ASSETS / 'AppIcon.ico'}")

    if shutil.which("iconutil") and shutil.which("sips"):
        with tempfile.TemporaryDirectory() as td:
            iconset = Path(td) / "AppIcon.iconset"
            iconset.mkdir()
            src = ASSETS / "icon-1024.png"
            specs = [
                (16, "icon_16x16.png"), (32, "icon_16x16@2x.png"),
                (32, "icon_32x32.png"), (64, "icon_32x32@2x.png"),
                (128, "icon_128x128.png"), (256, "icon_128x128@2x.png"),
                (256, "icon_256x256.png"), (512, "icon_256x256@2x.png"),
                (512, "icon_512x512.png"), (1024, "icon_512x512@2x.png"),
            ]
            for sz, name in specs:
                subprocess.run(["sips", "-z", str(sz), str(sz), str(src), "--out", str(iconset / name)],
                               check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            subprocess.run(["iconutil", "-c", "icns", str(iconset), "-o", str(ASSETS / "AppIcon.icns")], check=True)
        print(f"Wrote {ASSETS / 'AppIcon.icns'}")


if __name__ == "__main__":
    main()
