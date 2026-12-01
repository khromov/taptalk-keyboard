#!/usr/bin/env python3
"""Turn a take (capture.py's frame_*.png, 368×448 at 60 fps) into video at high resolution.

  render.py TAKE -o OUT.mp4                     H.264, yuv420p, 60 fps, 3× (1104×1344 screen), device body, dark grey
  render.py TAKE -o OUT.mov                     ProRes 4444 with alpha (transparent background) — for an editor
  render.py TAKE -o OUT.webm                    VP9 with alpha (transparent background) — for the web
  render.py TAKE -o DIR/                        RGBA PNG sequence (transparent background)
  render.py TAKE --still 120 -o look.png        one frame, composed exactly as the video would be

Options:
  --scale S            the screen's size: S × 368×448 (default 3). Not a whole number: fine with lanczos
  --filter F           lanczos (default), bicubic, or nearest (crisp pixels; use a whole --scale)
  --body simple|none   a drawn device body around the screen (default), or the screen alone with its corners
  --bg COLOR|transparent   the background: #RRGGBB (default #15171A for .mp4, transparent for the others)
  --pad PX             room around the device, in output pixels (default: 8 % of the screen's height)
  --canvas WxH         a fixed picture size (e.g. 1920x1080), the device in its middle
  --no-shadow          no soft shadow under the device
  --start S --end S    only part of the take, in seconds
  --crf N              H.264 quality (default 12; lower is better and bigger)

The screen's rounded corners (radius 44 px on the panel) are cut with an anti-aliased mask; the body is drawn here from
plain shapes (no outside artwork). ffmpeg (default /opt/homebrew/bin/ffmpeg, or $FFMPEG) does the scaling,
compositing and encoding in one pass.
"""
import argparse
import glob
import json
import os
import shutil
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageFilter

W, H, CORNER, FPS = 368, 448, 44.0, 60
FFMPEG = os.environ.get("FFMPEG") or shutil.which("ffmpeg") or "/opt/homebrew/bin/ffmpeg"


def rrect_cover(cw, ch, cx, cy, hw, hh, r):
    """Coverage (0..1) of a rounded rectangle centred at (cx, cy) with half sizes hw, hh and corner radius r, on a
    cw × ch grid of pixel centres: a signed distance, anti-aliased over one pixel."""
    y, x = np.mgrid[0:ch, 0:cw].astype(np.float32)
    qx = np.abs(x + 0.5 - cx) - (hw - r)
    qy = np.abs(y + 0.5 - cy) - (hh - r)
    d = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
    return np.clip(0.5 - d, 0, 1)


def over(dst, rgb, a):
    """Paint colour rgb (an array broadcasting to H×W×3, 0..1) with coverage a over dst (H×W×4, premultiplied)."""
    a = a[..., None]
    dst[..., :3] = rgb * a + dst[..., :3] * (1 - a)
    dst[..., 3:] = a + dst[..., 3:] * (1 - a)


def parse_color(s):
    s = s.lstrip("#")
    if len(s) != 6:
        raise SystemExit(f"--bg: #RRGGBB or transparent, not {s!r}")
    return [int(s[i:i + 2], 16) / 255 for i in (0, 2, 4)]


def layout(args):
    """Sizes and places: the screen (sw × sh at sx, sy) on a canvas cw × ch, and the static images."""
    s = args.scale
    sw, sh = int(round(W * s)), int(round(H * s))
    r = CORNER * sw / W
    body = args.body == "simple"
    bezel = 13 * s if body else 0  # black glass around the screen
    rim = 3.2 * s if body else 0   # the metal edge
    dw, dh = sw + 2 * (bezel + rim), sh + 2 * (bezel + rim)
    pad = args.pad if args.pad is not None else (0.08 * sh if body else 0)
    if args.canvas:
        cw, ch = (int(v) for v in args.canvas.lower().split("x"))
        if dw + 2 * pad > cw + 0.5 or dh + 2 * pad > ch + 0.5:
            pad = 0
        if dw > cw or dh > ch:
            raise SystemExit(f"--canvas {cw}x{ch}: the device is {dw:.0f}x{dh:.0f} at --scale {s}; use a smaller scale")
    else:
        cw, ch = int(np.ceil(dw + 2 * pad)), int(np.ceil(dh + 2 * pad))
    cw += cw & 1  # even sizes: yuv420p needs them
    ch += ch & 1
    sx, sy = (cw - sw) // 2, (ch - sh) // 2
    return dict(s=s, sw=sw, sh=sh, r=r, bezel=bezel, rim=rim, cw=cw, ch=ch, sx=sx, sy=sy, body=body)


def make_static(L, bg, shadow, tmp):
    """The screen's corner mask, and the canvas with the body (and shadow) that the screen goes onto."""
    sw, sh, r = L["sw"], L["sh"], L["r"]
    mask = rrect_cover(sw, sh, sw / 2, sh / 2, sw / 2, sh / 2, r)
    Image.fromarray((mask * 255 + 0.5).astype(np.uint8), "L").save(os.path.join(tmp, "mask.png"))

    cw, ch = L["cw"], L["ch"]
    cx, cy = L["sx"] + sw / 2, L["sy"] + sh / 2
    canvas = np.zeros((ch, cw, 4), np.float32)
    if bg is not None:
        canvas[..., :3] = bg
        canvas[..., 3] = 1
    if L["body"]:
        hw, hh = sw / 2 + L["bezel"] + L["rim"], sh / 2 + L["bezel"] + L["rim"]
        ro = r + L["bezel"] + L["rim"]
        outer = rrect_cover(cw, ch, cx, cy, hw, hh, ro)
        if shadow:
            blur = 0.035 * sh
            sh_a = rrect_cover(cw, ch, cx, cy + 0.025 * sh, hw, hh, ro)
            sh_a = np.asarray(Image.fromarray((sh_a * 255).astype(np.uint8), "L")
                              .filter(ImageFilter.GaussianBlur(blur)), np.float32) / 255
            over(canvas, np.zeros(3, np.float32), sh_a * 0.55)
        # The metal edge: light at the top, dark at the bottom, a brighter line where the light catches it
        t = (np.arange(ch, dtype=np.float32)[:, None, None] - (cy - hh)) / (2 * hh)
        metal = np.clip(np.array([0.42, 0.43, 0.45]) * (1 - t) + np.array([0.13, 0.135, 0.14]) * t, 0, 1)
        over(canvas, metal, outer)
        inner_rim = rrect_cover(cw, ch, cx, cy, hw - L["rim"] * 0.45, hh - L["rim"] * 0.45, ro - L["rim"] * 0.45)
        over(canvas, metal * 0.62, inner_rim)
        # The black glass around the panel, a shade lighter than the panel's black
        glass = rrect_cover(cw, ch, cx, cy, sw / 2 + L["bezel"], sh / 2 + L["bezel"], r + L["bezel"])
        over(canvas, np.array([0.05, 0.053, 0.058], np.float32), glass)
    # Under the screen: black, so that the mask's soft corner edge blends into the panel's own black
    over(canvas, np.zeros(3, np.float32), rrect_cover(cw, ch, cx, cy, sw / 2 - 1, sh / 2 - 1, max(r - 1, 0)))
    a = canvas[..., 3:]
    rgb = np.where(a > 0, canvas[..., :3] / np.maximum(a, 1e-6), 0)
    img = np.concatenate([rgb, a], axis=2)
    Image.fromarray((img * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(tmp, "body.png"))


def find_frames(take):
    files = sorted(glob.glob(os.path.join(take, "frame_*.png")))
    if not files:
        raise SystemExit(f"{take}: no frame_*.png")
    nums = [int(os.path.basename(f)[6:11]) for f in files]
    if nums != list(range(nums[0], nums[0] + len(nums))):
        raise SystemExit(f"{take}: the frames are not one unbroken run (a partial take?)")
    fps = FPS
    meta = os.path.join(take, "take.json")
    if os.path.exists(meta):
        info = json.load(open(meta))
        fps = info.get("fps", FPS)
        if info.get("every", 1) > 1:
            print("note: a preview take (--every): it plays faster than real time", file=sys.stderr)
    return nums[0], len(nums), fps


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("take")
    p.add_argument("-o", "--out", required=True)
    p.add_argument("--scale", type=float, default=3)
    p.add_argument("--filter", choices=["lanczos", "bicubic", "nearest"], default="lanczos")
    p.add_argument("--body", choices=["simple", "none"], default="simple")
    p.add_argument("--bg")
    p.add_argument("--pad", type=float)
    p.add_argument("--canvas")
    p.add_argument("--no-shadow", action="store_true")
    p.add_argument("--start", type=float, default=0)
    p.add_argument("--end", type=float)
    p.add_argument("--crf", type=int, default=12)
    p.add_argument("--still", type=int, help="only this frame, to a PNG")
    args = p.parse_args()

    first, count, fps = find_frames(args.take)
    out = args.out
    kind = "png" if out.endswith("/") or os.path.isdir(out) else os.path.splitext(out)[1].lower().lstrip(".")
    if args.still is not None:
        kind = "still"
    if kind not in ("mp4", "mov", "webm", "png", "still"):
        raise SystemExit("-o: .mp4, .mov, .webm, a directory/, or .png with --still")
    bg_s = args.bg or ("#15171A" if kind == "mp4" else "transparent")
    bg = None if bg_s == "transparent" else parse_color(bg_s)
    if bg is None and kind == "mp4":
        raise SystemExit("an .mp4 has no transparency: --bg #RRGGBB (or render .mov / .webm / PNGs)")
    if args.filter == "nearest" and args.scale != int(args.scale):
        print("note: nearest with a fractional --scale gives uneven pixels", file=sys.stderr)

    L = layout(args)
    tmp = tempfile.mkdtemp(prefix="render-")
    try:
        make_static(L, bg, not args.no_shadow, tmp)
        start = first + int(round(args.start * fps))
        end = first + count if args.end is None else min(first + count, first + int(round(args.end * fps)))
        if args.still is not None:
            start, end = args.still, args.still + 1
        n = end - start
        if n <= 0:
            raise SystemExit("--start/--end: no frames left")
        flags = {"lanczos": "lanczos+accurate_rnd+full_chroma_int", "bicubic": "bicubic+accurate_rnd",
                 "nearest": "neighbor"}[args.filter]
        graph = (f"[0:v]format=rgb24,scale={L['sw']}:{L['sh']}:flags={flags}[scr];"
                 f"[2:v]format=gray[m];[scr][m]alphamerge[sa];"
                 f"[1:v]format=rgba[b];[b][sa]overlay={L['sx']}:{L['sy']}:format=rgb:eof_action=endall")
        cmd = [FFMPEG, "-hide_banner", "-loglevel", "error", "-y",
               "-framerate", str(fps), "-start_number", str(start), "-i", os.path.join(args.take, "frame_%05d.png"),
               "-framerate", str(fps), "-loop", "1", "-i", os.path.join(tmp, "body.png"),
               "-framerate", str(fps), "-loop", "1", "-i", os.path.join(tmp, "mask.png")]
        tags = ["-color_primaries", "bt709", "-color_trc", "bt709", "-colorspace", "bt709"]
        # BT.709 throughout: the matrix for the conversion, and the tags (ffmpeg takes them from the frames)
        bt709 = "setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709"
        if kind == "mp4":
            graph += f",format=rgb24,scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,{bt709}:range=tv"
            enc = ["-c:v", "libx264", "-preset", "slow", "-tune", "animation", "-crf", str(args.crf),
                   "-profile:v", "high", "-pix_fmt", "yuv420p", "-color_range", "tv", *tags,
                   "-movflags", "+faststart", "-r", str(fps)]
        elif kind == "mov":
            graph += f",format=rgba,scale=out_color_matrix=bt709:out_range=tv,format=yuva444p10le,{bt709}:range=tv"
            enc = ["-c:v", "prores_ks", "-profile:v", "4444", "-pix_fmt", "yuva444p10le", "-alpha_bits", "16",
                   "-vendor", "apl0", *tags, "-r", str(fps)]
        elif kind == "webm":
            graph += f",format=rgba,scale=out_color_matrix=bt709:out_range=tv,format=yuva420p,{bt709}:range=tv"
            enc = ["-c:v", "libvpx-vp9", "-pix_fmt", "yuva420p", "-b:v", "0", "-crf", "18", "-row-mt", "1",
                   "-deadline", "good", "-auto-alt-ref", "0", *tags, "-r", str(fps)]
        else:  # png sequence, or one still
            graph += ",format=rgba"
            enc = ["-pix_fmt", "rgba"]
        if kind == "png":
            os.makedirs(out, exist_ok=True)
            target = os.path.join(out, "frame_%05d.png")
        else:
            target = out
        cmd += ["-filter_complex", graph, "-frames:v", str(n), *enc]
        if kind == "still":
            cmd += ["-update", "1"]
        cmd.append(target)
        subprocess.run(cmd, check=True)
        what = f"{n} frames, {n / fps:.2f} s" if kind != "still" else f"frame {args.still}"
        print(f"{out}: {L['cw']}x{L['ch']}, screen {L['sw']}x{L['sh']} at {L['sx']},{L['sy']}, {what}")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
