#!/usr/bin/env python3
"""Generate VoidSony native app icons (assets/icon-1024.png, assets/AppIcon.icns,
assets/AppIcon.ico, docs/favicon.png, docs/apple-touch-icon.png).

Zeiss Monochrome x Leica x SpaceTime Optical Monolith aesthetic:
anodized obsidian squircle, 24-detent knurled lens barrel, razor daylight-white
optical ring, pitch-black void glass with subtle APO steel-blue (#7AA2F0) and
optical sage (#6ECFB0) multi-coating reflections, and precision Swiss reticle.
Pure stdlib (no Pillow needed).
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
DOCS = REPO_ROOT / "docs"


def encode_png(w: int, h: int, rgba: bytes) -> bytes:
    def chunk(tag: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + tag
            + data
            + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        )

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
    # Anti-aliasing width scales cleanly for small favicon sizes
    aa = max(0.004, 2.2 * inv)

    for y in range(size):
        ny = (y + 0.5) * inv * 2.0 - 1.0
        for x in range(size):
            nx = (x + 0.5) * inv * 2.0 - 1.0

            # macOS squircle mask (superellipse n=5, standard 0.88 optical inset)
            ax = abs(nx) / 0.88
            ay = abs(ny) / 0.88
            sq = (ax ** 5 + ay ** 5) ** 0.2
            alpha = 1.0 - smoothstep(0.988 - aa * 0.5, 1.006 + aa * 0.5, sq)
            if alpha <= 0.001:
                continue

            # Anodized obsidian magnesium gradient (#07090F -> #111521)
            grad = clamp(0.54 - ny * 0.48)
            r = 7.0 + grad * 12.0
            g = 9.0 + grad * 14.0
            b = 14.0 + grad * 21.0

            # Subtle machined outer metallic bevel rim
            rim = smoothstep(0.935, 0.972, sq) * (1.0 - smoothstep(0.978, 1.002, sq))
            top_light = clamp(0.65 - ny * 0.55)
            r += rim * (32.0 + top_light * 28.0)
            g += rim * (38.0 + top_light * 34.0)
            b += rim * (54.0 + top_light * 44.0)

            dist = math.hypot(nx, ny)
            ang = math.atan2(ny, nx)

            # 24-detent precision knurled lens dial around outer ring (4 single cardinal marks at 12/3/6/9)
            if 0.655 < dist < 0.755:
                pos24 = ((ang + math.pi) / (2.0 * math.pi) * 24.0 + 0.5) % 24.0
                slot = int(math.floor(pos24)) % 24
                frac24 = abs((pos24 - math.floor(pos24)) - 0.5)
                is_cardinal = (slot % 6 == 0)
                r_end = 0.752 if is_cardinal else 0.716
                rad_mask = smoothstep(0.662, 0.672, dist) * (1.0 - smoothstep(r_end - 0.01, r_end, dist))
                tick_w = 0.056 if is_cardinal else 0.040
                tick = (1.0 - smoothstep(tick_w * 0.5, tick_w + aa * 2.0, frac24)) * rad_mask
                if is_cardinal:
                    r += tick * 205.0
                    g += tick * 214.0
                    b += tick * 232.0
                else:
                    r += tick * 56.0
                    g += tick * 64.0
                    b += tick * 84.0

            # Outer machined lens housing step (dark graphite recess)
            if 0.585 < dist < 0.648:
                bevel = smoothstep(0.585, 0.60, dist) * (1.0 - smoothstep(0.635, 0.648, dist))
                r += bevel * 14.0
                g += bevel * 17.0
                b += bevel * 25.0

            # Razor-clean Zeiss Monochrome daylight-white primary aperture ring
            ring_outer = smoothstep(0.562 - aa, 0.568, dist) * (1.0 - smoothstep(0.592, 0.598 + aa, dist))
            r = r * (1.0 - ring_outer) + 238.0 * ring_outer
            g = g * (1.0 - ring_outer) + 242.0 * ring_outer
            b = b * (1.0 - ring_outer) + 250.0 * ring_outer

            # Deep pitch-black Void optical glass cavity
            if dist < 0.564:
                well = 1.0 - smoothstep(0.556, 0.564, dist)

                # Base OLED pure void black
                wr, wg, wb = 2.0, 3.0, 5.0

                # Subtle upper-left APO steel-blue (#7AA2F0) lens coating crescent
                d_spec1 = math.hypot(nx + 0.19, ny + 0.21)
                coat1 = math.exp(-(d_spec1 * d_spec1) / 0.072) * smoothstep(0.18, 0.52, dist) * 0.42
                wr += coat1 * 122.0
                wg += coat1 * 162.0
                wb += coat1 * 240.0

                # Subtle lower-right optical sage (#6ECFB0) secondary T* coating reflection
                d_spec2 = math.hypot(nx - 0.22, ny - 0.23)
                coat2 = math.exp(-(d_spec2 * d_spec2) / 0.068) * smoothstep(0.20, 0.52, dist) * 0.24
                wr += coat2 * 110.0
                wg += coat2 * 207.0
                wb += coat2 * 176.0

                # Crisp curved specular arc near upper-left glass rim
                arc_r = smoothstep(0.455, 0.468, dist) * (1.0 - smoothstep(0.492, 0.506, dist))
                # Angle around -135 deg (-2.356 rad)
                ang_diff = math.atan2(math.sin(ang + 2.356), math.cos(ang + 2.356))
                arc_a = math.exp(-(ang_diff * ang_diff) / 0.34)
                arc = arc_r * arc_a * 0.62
                wr += arc * 155.0
                wg += arc * 188.0
                wb += arc * 250.0

                # Whisper-thin cold steel-blue inner focal ring (#7AA2F0)
                ring_inner = smoothstep(0.312 - aa, 0.318, dist) * (1.0 - smoothstep(0.328, 0.334 + aa, dist))
                wr = wr * (1.0 - ring_inner) + 122.0 * ring_inner
                wg = wg * (1.0 - ring_inner) + 162.0 * ring_inner
                wb = wb * (1.0 - ring_inner) + 240.0 * ring_inner

                # Precision Swiss optical crosshair ticks (4 broken hairline arms)
                in_arm = smoothstep(0.155, 0.165, dist) * (1.0 - smoothstep(0.275, 0.285, dist))
                hx = 1.0 - smoothstep(0.004, 0.009 + aa, abs(ny))
                hy = 1.0 - smoothstep(0.004, 0.009 + aa, abs(nx))
                cross = max(hx, hy) * in_arm * 0.45
                wr += cross * 180.0
                wg += cross * 195.0
                wb += cross * 220.0

                # Center razor-clean Zeiss Monochrome daylight-white optical point
                core = 1.0 - smoothstep(0.068, 0.076 + aa, dist)
                wr = wr * (1.0 - core) + 246.0 * core
                wg = wg * (1.0 - core) + 248.0 * core
                wb = wb * (1.0 - core) + 252.0 * core

                # Soft cold halo around center point
                halo = math.exp(-(dist * dist) / 0.016) * 0.14
                wr += halo * 122.0
                wg += halo * 162.0
                wb += halo * 240.0

                r = r * (1.0 - well) + wr * well
                g = g * (1.0 - well) + wg * well
                b = b * (1.0 - well) + wb * well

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
    DOCS.mkdir(parents=True, exist_ok=True)

    png1024 = encode_png(1024, 1024, render_icon(1024))
    (ASSETS / "icon-1024.png").write_bytes(png1024)
    print(f"Wrote {ASSETS / 'icon-1024.png'} ({len(png1024)} B)")

    ico_pngs = {sz: encode_png(sz, sz, render_icon(sz)) for sz in (16, 32, 48, 64, 128, 256)}
    write_ico(ASSETS / "AppIcon.ico", ico_pngs)
    print(f"Wrote {ASSETS / 'AppIcon.ico'}")

    # Web favicon + iOS touch icon matching native desktop icon 1:1
    (DOCS / "favicon.png").write_bytes(ico_pngs[64])
    (DOCS / "apple-touch-icon.png").write_bytes(encode_png(180, 180, render_icon(180)))
    print(f"Wrote {DOCS / 'favicon.png'} and {DOCS / 'apple-touch-icon.png'}")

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
                subprocess.run(
                    ["sips", "-z", str(sz), str(sz), str(src), "--out", str(iconset / name)],
                    check=True,
                    stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL,
                )
            subprocess.run(
                ["iconutil", "-c", "icns", str(iconset), "-o", str(ASSETS / "AppIcon.icns")],
                check=True,
            )
        print(f"Wrote {ASSETS / 'AppIcon.icns'}")


if __name__ == "__main__":
    main()
