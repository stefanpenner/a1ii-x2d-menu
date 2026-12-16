#!/usr/bin/env python3
"""Encode PNG frames dumped by `hui_sim --record-demo <frames_dir>` into a showcase GIF (and MP4 if ffmpeg is present).

Usage:
  ./x2d_menu/platform/mac_sim/hui_sim --record-demo /tmp/hui_demo_frames
  /Users/stef/src/ArcaneLantern/a1ii-work/venv/bin/python x2d_menu/tools/render_demo_media.py /tmp/hui_demo_frames /tmp/hui_demo.gif --fps 15
"""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path
from PIL import Image


def main() -> int:
    ap = argparse.ArgumentParser(description="Encode HUI --record-demo PNG sequence to GIF/MP4")
    ap.add_argument("frames_dir", type=Path, help="Directory containing frame_*.png")
    ap.add_argument("output", type=Path, help="Output .gif or .mp4 path")
    ap.add_argument("--fps", type=int, default=15, help="Playback framerate (default: 15)")
    ap.add_argument("--width", type=int, default=640, help="GIF resize width (default: 640; 0 = keep native)")
    args = ap.parse_args()

    frames = sorted(args.frames_dir.glob("frame_*.png"))
    if not frames:
        raise SystemExit(f"No frame_*.png files found in {args.frames_dir}")

    if args.output.suffix.lower() == ".mp4":
        ff = None
        sys_ff = shutil.which("ffmpeg")
        if sys_ff:
            try:
                subprocess.run([sys_ff, "-version"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
                ff = sys_ff
            except Exception:
                ff = None
        if not ff:
            try:
                import imageio_ffmpeg
                ff = imageio_ffmpeg.get_ffmpeg_exe()
            except Exception:
                ff = None
        if not ff:
            raise SystemExit("Working ffmpeg not found (nor imageio_ffmpeg); use a .gif output path instead.")
        cmd = [
            ff, "-y", "-framerate", str(args.fps),
            "-i", str(args.frames_dir / "frame_%04d.png"),
            "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "18",
            "-movflags", "+faststart",
            str(args.output),
        ]
        subprocess.run(cmd, check=True)
        print(f"Wrote MP4: {args.output} ({len(frames)} frames @ {args.fps} fps, {args.output.stat().st_size} bytes)")
        return 0

    imgs = []
    for p in frames:
        im = Image.open(p).convert("RGB")
        if args.width > 0 and im.width != args.width:
            h = round(im.height * args.width / im.width)
            im = im.resize((args.width, h), Image.Resampling.LANCZOS)
        imgs.append(im.quantize(colors=256, method=Image.Quantize.MEDIANCUT))

    duration_ms = max(20, int(round(1000.0 / max(1, args.fps))))
    imgs[0].save(
        args.output,
        save_all=True,
        append_images=imgs[1:],
        duration=duration_ms,
        loop=0,
        optimize=True,
    )
    print(f"Wrote GIF: {args.output} ({len(frames)} frames @ {args.fps} fps, {args.output.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
