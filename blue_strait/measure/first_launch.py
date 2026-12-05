"""First-launch timing of an exported macOS game (blue_strait/ROADMAP.md 0.1).

  python3 -I blue_strait/measure/first_launch.py "<Blue Strait.app>" [--cold] [--secs=150] [--runs=1] [--log=dir]

--cold clears what a player's first launch does not have: Godot's user://shader_cache, user://vulkan and
user://metal, and macOS's Metal compile cache for the app's bundle id (all caches; they rebuild). Your own copies of
the Godot caches are moved aside first and put back at the end.
Runs the player's path (--autolaunch=arena --bot: menu -> loading -> arena) with --print-fps on a pseudo-terminal
(a release build does not flush stdout per line) and prints, per run: the second the menu's first frame lands, the
second the arena is playable (first of 3 seconds in a row at 40+ FPS after the menu), and the FPS timeline.
"""
import os
import pty
import select
import shutil
import signal
import subprocess
import sys
import time

USER = os.path.expanduser("~/Library/Application Support/Godot/app_userdata/Blue Strait")
GODOT_CACHES = ["shader_cache", "vulkan", "metal"]


def metal_cache(bundle_id):
    d = subprocess.check_output(["getconf", "DARWIN_USER_CACHE_DIR"], text=True).strip()
    return [os.path.join(d, bundle_id, "com.apple.metal"), os.path.join(d, bundle_id, "com.apple.metalfe")]


def clear(bundle_id):
    for name in GODOT_CACHES:
        shutil.rmtree(os.path.join(USER, name), ignore_errors=True)
    for p in metal_cache(bundle_id):
        shutil.rmtree(p, ignore_errors=True)


def run(binary, secs, log):
    m, s = pty.openpty()
    p = subprocess.Popen([binary, "--windowed", "--resolution", "1280x720", "--print-fps", "--",
            "--autolaunch=arena", "--bot", "--force-draw"], stdout=s, stderr=s, stdin=subprocess.DEVNULL,
            start_new_session=True)
    os.close(s)
    t0 = time.time()
    out = []
    buf = b""
    with open(log, "wb") as f:
        while time.time() - t0 < secs and p.poll() is None:
            r, _, _ = select.select([m], [], [], 0.5)
            if not r:
                continue
            try:
                d = os.read(m, 65536)
            except OSError:
                break
            if not d:
                break
            f.write(d)
            buf += d
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                if b"Project FPS: " in line:
                    out.append((time.time() - t0, int(line.split(b"Project FPS: ")[1].split()[0])))
    try:
        os.killpg(p.pid, signal.SIGTERM)
    except (ProcessLookupError, PermissionError):
        pass
    return out


def summary(samples):
    if not samples:
        return None, None
    menu = samples[0][0]
    playable = None
    for i in range(len(samples) - 2):
        # after the menu's own seconds: the first stretch of 3 seconds at 40+ FPS that follows a dip
        if samples[i][0] > menu + 8 and all(v >= 40 for _, v in samples[i:i + 3]):
            playable = samples[i][0]
            break
    return menu, playable


def main():
    app = sys.argv[1]
    args = dict(a.split("=", 1) if "=" in a else (a, "1") for a in sys.argv[2:])
    secs = float(args.get("--secs", 150))
    runs = int(args.get("--runs", 1))
    logdir = args.get("--log", "/tmp")
    binary = os.path.join(app, "Contents", "MacOS", sorted(os.listdir(os.path.join(app, "Contents", "MacOS")))[0])
    bundle_id = subprocess.check_output(["defaults", "read", os.path.join(app, "Contents", "Info"), "CFBundleIdentifier"], text=True).strip()
    cold = "--cold" in args
    kept = []
    if cold:
        for name in GODOT_CACHES:
            src = os.path.join(USER, name)
            if os.path.isdir(src) and not os.path.exists(src + ".first-launch-keep"):
                os.rename(src, src + ".first-launch-keep")
                kept.append(name)
    try:
        for k in range(runs):
            if cold:
                clear(bundle_id)
            samples = run(binary, secs, os.path.join(logdir, f"first_launch_{k}.log"))
            menu, playable = summary(samples)
            timeline = " ".join(f"{t:.0f}s:{v}" for t, v in samples[:24])
            print(f"run {k + 1}: menu {menu and round(menu)} s, playable {playable and round(playable)} s | {timeline}")
    finally:
        if cold:
            clear(bundle_id)
            for name in kept:
                os.rename(os.path.join(USER, name + ".first-launch-keep"), os.path.join(USER, name))


main()
