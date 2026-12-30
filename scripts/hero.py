"""Redraw the rotating ASCII JAL cube inside assets/profile/hero.svg.

    py -3.11 scripts/hero.py        (needs numpy, pillow, fonttools, brotli)

The name, location, stars and embedded font are read from the current file and kept.
Only the cube frames and the style block are rebuilt.
"""
import base64
import io
import re
from pathlib import Path

import numpy as np
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

HERO = Path(__file__).resolve().parent.parent / "assets/profile/hero.svg"

SECONDS, FPS = 9, 15
FRAMES = SECONDS * FPS
FONT = 6.6                       # px
CW, LH = FONT * 0.6, 6.0         # cell width, line height
COLS, ROWS = 46, 34
CENTRE = (694.0, 109.0)          # cube centre in the banner
EDGE = 97.0                      # hexagon radius of the front view, px
SX, SY = 6, 8                    # samples per cell
TILT = np.arcsin(1 / np.sqrt(3))  # isometric, like the logo

# Colour ramps, brightest first. Sides shift along the ramp as they turn from the light.
SIDE = ["#ffffff", "#dbe8fd", "#b1cdf9", "#9abdf4", "#86aef0"]
SIDE_CUT = ["#4a72b4", "#4268a6", "#3a5d97", "#335387", "#2c4977"]
TOP, TOP_CUT, GLINT = "#7fb0f5", "#26385a", "#cfe2ff"


def faces(yaw):
    """Sample the cube. Returns lit letters, inset areas (bool) and a colour id per sample."""
    xs = (np.arange(COLS * SX) + 0.5) / SX * CW - COLS * CW / 2
    ys = (np.arange(ROWS * SY) + 0.5) / SY * LH - ROWS * LH / 2
    px, py = np.meshgrid(xs, ys)
    scale = EDGE / np.cos(TILT)  # length of one cube edge in px
    px, py = px / scale, -py / scale
    c, s = np.cos(yaw), np.sin(yaw)
    ct, st = np.cos(TILT), np.sin(TILT)
    right = np.array([c, 0, -s])
    up = np.array([-s * st, ct, -c * st])
    view = np.array([s * ct, st, c * ct])  # towards the viewer
    best = np.full(px.shape, -9.0)
    lit = np.zeros(px.shape, bool)
    hit = np.zeros(px.shape, bool)
    colour = np.zeros(px.shape, int)
    # u runs left to right and v top to bottom on every side.
    for k, n in enumerate([(0, 0, 1), (1, 0, 0), (0, 0, -1), (-1, 0, 0), (0, 1, 0)]):
        n = np.array(n, float)
        facing = n @ view
        if facing < 1e-6:
            continue
        depth = (0.5 - (px * (n @ right) + py * (n @ up))) / facing
        p = [px * right[i] + py * up[i] + depth * view[i] for i in range(3)]
        if k < 4:
            along = np.cross([0, 1, 0], n)
            u = sum(p[i] * along[i] for i in range(3)) + 0.5
            v = 0.5 - p[1]
            if k % 2 == 0:
                letter = (u > 0.6) | (v > 0.655) | ((u < 0.322) & (v > 0.462))  # J
            else:
                letter = (u < 0.4) | (v > 0.655)                                  # L
            angle = np.arctan2(n @ right, facing / ct)  # -45 deg left, +45 deg right
            shade = int(np.clip(round(1 + angle / (np.pi / 4)), 0, 4))
            if angle < -np.pi / 4 - 0.35:
                shade = 1
            tone = shade
        else:
            u, v = p[0] + 0.5, p[2] + 0.5
            hole = (u > 0.143) & (v > 0.143) & (u + v < 0.768)
            letter = ~(hole | ((u > 0.6) & (v > 0.6)))                             # A
            tone = 5
        inside = (u >= 0) & (u <= 1) & (v >= 0) & (v <= 1) & (depth > best)
        best[inside] = depth[inside]
        lit[inside], hit[inside], colour[inside] = letter[inside], True, tone
    return lit, hit, colour


def cells(a):
    return a.reshape(ROWS, SY, COLS, SX).transpose(0, 2, 1, 3)


def glyph_table(ttf):
    """Ink of each candidate character in a 2 x 4 grid, used to follow the letter edges."""
    size = 60
    font = ImageFont.truetype(io.BytesIO(ttf), size)
    w, h = round(size * 0.6), round(size * LH / FONT)
    chars = "#%@MW&8XHNKEFLTJYV7PbdqpgyA4/\\|()[]{}<>!=+-_^\"'`~,.;:*oxcrnuvs"
    ink = []
    for ch in chars:
        im = Image.new("L", (w, h))
        ImageDraw.Draw(im).text((0, h * 0.82), ch, 255, font=font, anchor="ls")
        ink.append(np.asarray(im.resize((2, 4), Image.BOX), float).ravel() / 255)
    ink = np.array(ink)
    return chars, np.clip(ink / np.percentile(ink[0], 60), 0, 1.1)


def yaw_at(t):
    """One full turn per loop: lingers on the logo view, then sweeps round."""
    return np.pi / 4 - 2 * np.pi * t + 0.96 * np.sin(2 * np.pi * t)


def frame(t, chars, table):
    lit, hit, colour = map(cells, faces(yaw_at(t)))
    cover_lit = lit.mean((2, 3))
    cover_hit = hit.mean((2, 3))
    zones = lit.reshape(ROWS, COLS, 4, SY // 4, 2, SX // 2).mean((3, 5)).reshape(ROWS, COLS, 8)
    glint = ((t + 0.5) % 1 - 0.5) * SECONDS / 1.5  # one pass of light while the logo rests
    rows = []
    for r in range(ROWS):
        row = []
        for c in range(COLS):
            if cover_lit[r, c] > 0.22:
                tone = np.bincount(colour[r, c][lit[r, c]]).argmax()
                if cover_lit[r, c] > 0.86:
                    ch = "@" if tone == 5 else "#"
                else:
                    ch = chars[((table - zones[r, c]) ** 2).sum(1).argmin()]
                name = "t" if tone == 5 else "abcde"[tone]
                x = (c / COLS + 0.35 * r / ROWS) / 1.35 * 2 - 1
                if abs(x - glint * 1.4) < 0.09:
                    name = "g" if tone == 5 else "a"
                row.append((ch, name))
            elif cover_hit[r, c] > 0.5:
                tone = np.bincount(colour[r, c][hit[r, c]]).argmax()
                row.append((":", "u") if tone == 5 else ("+", "hijkl"[tone]))
            else:
                row.append((" ", ""))
        rows.append(row)
    return rows


def markup(rows, i):
    x0, y0 = CENTRE[0] - COLS * CW / 2, CENTRE[1] - ROWS * LH / 2 + LH * 0.82
    out = []
    for r, row in enumerate(rows):
        c = 0
        fresh = True
        while c < COLS:
            ch, name = row[c]
            end = c
            text = ""
            while end < COLS and row[end][1] == name:
                text += row[end][0]
                end += 1
            if name:
                text = text.replace("&", "&amp;").replace("<", "&lt;")
                at = f' x="{x0 + c * CW:.1f}" y="{y0 + r * LH:.1f}"' if fresh else ""
                out.append(f'<tspan class="{name}"{at}>{text}</tspan>')
            fresh = not name
            c = end
    delay = f"{i / FPS - SECONDS:.3f}"
    return f'<text class="f{" z" if i == 0 else ""}" style="animation-delay:{delay}s">{"".join(out)}</text>'


def main():
    svg = HERO.read_text(encoding="utf8")
    font64 = re.search(r"base64,([^)]+)\)", svg).group(1)
    font = TTFont(io.BytesIO(base64.b64decode(font64)))
    font.flavor = None
    buf = io.BytesIO()
    font.save(buf)
    chars, table = glyph_table(buf.getvalue())

    colours = dict(zip("abcde", SIDE)) | dict(zip("hijkl", SIDE_CUT)) | {"t": TOP, "u": TOP_CUT, "g": GLINT}
    style = (
        f"@font-face{{font-family:GM;font-weight:500;src:url(data:font/woff2;base64,{font64}) format('woff2')}}"
        f".f{{font:500 {FONT}px GM,monospace;white-space:pre;visibility:hidden}}.z{{visibility:visible}}"
        + "".join(f".{k}{{fill:{v}}}" for k, v in colours.items())
        + f"@keyframes s{{0%{{visibility:visible}}{100 / FRAMES:.4f}%,100%{{visibility:hidden}}}}"
        f"@media(prefers-reduced-motion:no-preference){{.f{{animation:s {SECONDS}s step-end infinite}}}}"
        # Phones: enlarge the location line, keeping its left edge under the name.
        "@media(max-width:530px){.p{transform:translate(-20.6px,-52px) scale(1.42)}}"
    )
    frames = "".join(markup(frame(i / FRAMES, chars, table), i) for i in range(FRAMES))
    svg = re.sub(r"<style>.*?</style>", lambda _: f"<style>{style}</style>", svg, flags=re.S)
    # First run: replace the old cube group and centre the name block. Later runs: cube only.
    if 'id="cube"' in svg:
        svg = re.sub(r'<g id="cube">.*?</g>', lambda _: f'<g id="cube">{frames}</g>', svg, flags=re.S)
    else:
        svg = re.sub(r'<g transform="translate\(549\.2 -2\.0\)">.*?</g>',
                     lambda _: f'<g id="cube">{frames}</g>', svg, flags=re.S)
        svg = svg.replace('<path fill="#fffaf3"', '<g transform="translate(0 -6)"><path fill="#fffaf3"', 1)
        svg = svg.replace('<g id="cube">', '</g><g id="cube">', 1)
    HERO.write_text(svg, encoding="utf8", newline="")
    print(f"{HERO.name}: {FRAMES} frames, {len(svg) // 1024} KB")


if __name__ == "__main__":
    main()
