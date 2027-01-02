"""Build the moving banner at the top of the profile.

    py -3.11 scripts/banner/build.py            (needs g++, ffmpeg, Chrome, pillow)

Renders one 12 second loop at 3840 x 960, then writes
    assets/profile/banner.webp         1692 px, the README header
    assets/profile/banner-phone.webp   800 px, cropped closer to the cube, the name on two lines
    assets/profile/banner-still.webp   for readers who prefer reduced motion
    build/banner-master.mp4            3840 x 960 without lettering, not committed

The name and place are drawn from text.svg and text-phone.svg (lettering.py, in Inter). Pass --encode to change only those.

Water levels: NOAA station 9414290, San Francisco, January 2025, hourly, metres above MLLW.
The picture interprets those readings. NOAA does not endorse it.
"""
import json
import os
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = ROOT / "assets/profile"
BUILD = ROOT / "build"
FRAMES, FPS = 300, 25
WIDTH, HEIGHT = 3840, 960
LIMIT, PHONE_LIMIT = 9_900_000, 4_200_000  # bytes; keep the header quick to load


def outline(d):
    words = iter(re.findall(r"[MLQZ]|-?[.0-9]+", d))
    points = []

    def pair():
        return complex(float(next(words)), float(next(words)))

    for cmd in words:
        if cmd in "ML":
            points.append(pair())
        elif cmd == "Q":
            a, b, c = points[-1], pair(), pair()
            points += [(1 - u) ** 2 * a + 2 * u * (1 - u) * b + u * u * c for u in (j / 24 for j in range(1, 25))]
        elif cmd == "Z":
            yield points
            points = []


def prepare(folder):
    """The water table, and a map of which part of the mark each texel belongs to."""
    data = json.loads((HERE / "sf-2025-01.json").read_text())["data"]
    assert len(data) == 31 * 24
    (folder / "water").write_text("\n".join(r["v"] for r in data))
    n = 4096
    texture = Image.new("L", (n, n))
    draw = ImageDraw.Draw(texture)
    paths = [p for p in ET.parse(HERE / "logo.svg").iter() if p.tag.endswith("path")][-7:]
    for i, path in enumerate(paths, 1):
        for points in outline(path.attrib["d"]):
            draw.polygon([((p.real / 20 + 0.5) * n, (p.imag / 20 + 0.5) * n) for p in points], i)
    (folder / "faces").write_bytes(texture.tobytes())


def master():
    BUILD.mkdir(exist_ok=True)
    target = BUILD / "banner-master.mp4"
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        prepare(tmp)
        studio = tmp / "studio.exe"
        subprocess.run(["g++", "-static", "-std=c++17", "-O3", "-ffast-math", "-fopenmp", "-msse4.2",
                        str(HERE / "render.cpp"), "-o", str(studio)], check=True)
        render = subprocess.Popen([str(studio), str(WIDTH / 1584), "6", "32", str(tmp), str(FRAMES), "0", str(FRAMES)],
                                  stdout=subprocess.PIPE)
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24",
                        "-s", f"{WIDTH}x{HEIGHT}", "-r", str(FPS), "-i", "-",
                        "-vf", "scale=out_color_matrix=bt709:out_range=tv", "-c:v", "libx264", "-preset", "medium",
                        "-crf", "14", "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709",
                        "-color_trc", "bt709", "-movflags", "+faststart", str(target)], stdin=render.stdout, check=True)
        assert render.wait() == 0
    return target


def frames(source, crop, size):
    w, h = size
    raw = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-i", str(source), "-vf",
                            f"crop={crop},scale={w}:{h}:flags=lanczos:in_color_matrix=bt709,format=rgb24",
                            "-f", "rawvideo", "-"], stdout=subprocess.PIPE)
    while data := raw.stdout.read(w * h * 3):
        yield Image.frombytes("RGB", size, data)


def lettering(name, size):
    """Draw one of the text files with a clear background."""
    chrome = os.environ.get("CHROME", "C:/Program Files/Google/Chrome/Application/chrome.exe")
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        page, shot = Path(tmp) / "page.html", Path(tmp) / "text.png"
        svg = (HERE / name).read_text(encoding="utf8")
        page.write_text(f"<style>*{{margin:0}}svg{{display:block;width:{size[0]}px;height:{size[1]}px}}</style>{svg}", encoding="utf8")
        subprocess.run([chrome, "--headless=new", "--hide-scrollbars", "--default-background-color=00000000",
                        f"--user-data-dir={tmp}/chrome", f"--window-size={size[0]},{max(size[1], 600)}",
                        f"--screenshot={shot}", page.as_uri()], check=True, stderr=subprocess.DEVNULL)
        with Image.open(shot) as image:
            return image.convert("RGBA").crop((0, 0, *size))


def card(image, inset, radius):
    """Rounded corners and side margins, like the project cards below it."""
    big = Image.new("L", (image.width * 4, image.height * 4))
    ImageDraw.Draw(big).rounded_rectangle(
        (inset * 4, 0, (image.width - inset) * 4 - 1, image.height * 4 - 1), radius * 4, 255)
    image = image.convert("RGBA")
    image.putalpha(big.resize(image.size, Image.LANCZOS))
    return image


def webp(name, text, source, crop, size, inset, radius, quality, limit):
    words = lettering(text, size)
    shots = [card(Image.alpha_composite(f.convert("RGBA"), words), inset, radius) for f in frames(source, crop, size)]
    assert len(shots) == FRAMES
    target = OUT / name
    while True:
        shots[0].save(target, save_all=True, append_images=shots[1:], duration=1000 // FPS, loop=0,
                      quality=quality, method=4, alpha_quality=90, minimize_size=False, kmax=0)
        print(f"{name}: {target.stat().st_size:,} bytes at quality {quality}", flush=True)
        if target.stat().st_size < limit:
            return shots[0]
        quality -= 5


if __name__ == "__main__":
    video = BUILD / "banner-master.mp4"
    if "--encode" not in sys.argv:
        video = master()
    still = webp("banner.webp", "text.svg", video, "3840:960:0:0", (1692, 423), 10, 32, 62, LIMIT)
    still.save(OUT / "banner-still.webp", quality=92, method=6)
    webp("banner-phone.webp", "text-phone.svg", video, "2400:960:1440:0", (800, 320), 5, 15, 50, PHONE_LIMIT)
