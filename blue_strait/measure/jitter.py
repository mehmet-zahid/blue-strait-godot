"""Frame-to-frame shift of screen regions by phase correlation (subpixel, parabolic peak).

uv run --with numpy python jitter.py clip.avi W H name:x,y,w,h [name:x,y,w,h ...] [--skip=N]
Prints per region: rms and peak of |shift| (px) between consecutive frames, and of the high-frequency part
(shift minus a 5-frame moving average), which is what jitter looks like.
"""
import subprocess
import sys

import numpy as np


def frames(path, w, h):
    p = subprocess.Popen(["ffmpeg", "-v", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "gray", "-"],
                         stdout=subprocess.PIPE)
    n = w * h
    while True:
        b = p.stdout.read(n)
        if len(b) < n:
            break
        yield np.frombuffer(b, np.uint8).reshape(h, w).astype(np.float32)


def sub_peak(c, i, n):
    a, b, d = c[(i - 1) % n], c[i], c[(i + 1) % n]
    den = a - 2 * b + d
    return 0.0 if den == 0 else 0.5 * (a - d) / den


def shift(a, b):
    win = np.outer(np.hanning(a.shape[0]), np.hanning(a.shape[1]))
    fa, fb = np.fft.fft2((a - a.mean()) * win), np.fft.fft2((b - b.mean()) * win)
    r = fa * np.conj(fb)
    r /= np.abs(r) + 1e-9
    c = np.fft.ifft2(r).real
    y, x = np.unravel_index(np.argmax(c), c.shape)
    h, w = c.shape
    dy = y + sub_peak(c[:, x], y, h)
    dx = x + sub_peak(c[y, :], x, w)
    if dy > h / 2:
        dy -= h
    if dx > w / 2:
        dx -= w
    return dx, dy


def main():
    path, w, h = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    skip = 0
    regions = []
    for a in sys.argv[4:]:
        if a.startswith("--skip="):
            skip = int(a[7:])
            continue
        name, box = a.split(":")
        regions.append((name, [int(v) for v in box.split(",")]))
    prev = None
    out = {n: [] for n, _ in regions}
    for k, f in enumerate(frames(path, w, h)):
        if k < skip:
            continue
        if prev is not None:
            for n, (x, y, bw, bh) in regions:
                out[n].append(shift(prev[y:y + bh, x:x + bw], f[y:y + bh, x:x + bw]))
        prev = f
    for n, s in out.items():
        s = np.array(s)
        mag = np.hypot(s[:, 0], s[:, 1])
        k = np.ones(5) / 5
        hf = s - np.stack([np.convolve(s[:, 0], k, "same"), np.convolve(s[:, 1], k, "same")], 1)
        hmag = np.hypot(hf[2:-2, 0], hf[2:-2, 1])
        print(f"{n}: {len(s)} pairs  shift rms {np.sqrt((mag ** 2).mean()):.3f} px peak {mag.max():.2f}"
              f"  |  high-freq rms {np.sqrt((hmag ** 2).mean()):.3f} px peak {hmag.max():.2f}")


main()
