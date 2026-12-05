"""Mean absolute frame-to-frame change (0-255) inside screen regions: shadow and light flicker on a static cockpit.
uv run --with numpy python flicker.py clip.avi W H name:x,y,w,h ... [--skip=N]"""
import subprocess, sys
import numpy as np
path, w, h = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
skip, regions = 0, []
for a in sys.argv[4:]:
    if a.startswith("--skip="): skip = int(a[7:]); continue
    n, b = a.split(":"); regions.append((n, [int(v) for v in b.split(",")]))
p = subprocess.Popen(["ffmpeg", "-v", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "gray", "-"], stdout=subprocess.PIPE)
prev, out, k = None, {n: [] for n, _ in regions}, 0
while True:
    b = p.stdout.read(w * h)
    if len(b) < w * h: break
    f = np.frombuffer(b, np.uint8).reshape(h, w).astype(np.float32)
    if k >= skip and prev is not None:
        for n, (x, y, bw, bh) in regions:
            d = np.abs(f[y:y+bh, x:x+bw] - prev[y:y+bh, x:x+bw])
            out[n].append((d.mean(), (d > 12).mean() * 100))
    prev, k = f, k + 1
for n, v in out.items():
    v = np.array(v)
    print(f"{n}: mean |d| {v[:,0].mean():.3f}  p99 {np.percentile(v[:,0],99):.3f}  pixels >12: {v[:,1].mean():.3f} %")
