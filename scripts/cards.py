"""Draw the project cards, the link buttons and the frame of the Rushes card.

    python scripts/cards.py GEIST.woff2 GEIST_MONO.woff2 [THUMBNAIL.jpg]       (needs fonttools, brotli)

All lettering becomes outlines, so it looks the same on every computer. The fonts are the variable
Geist and Geist Mono (SIL Open Font License 1.1). The numbers on the cards are the examples from each README.
"""
import functools
import sys
from pathlib import Path

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

OUT = Path(__file__).resolve().parent.parent / "assets/profile"
FILES = {"sans": sys.argv[1], "mono": sys.argv[2]}


@functools.cache
def face(kind, weight):
    font = instantiateVariableFont(TTFont(FILES[kind]), {"wght": weight})
    return font, font.getGlyphSet(), font.getBestCmap(), font["head"].unitsPerEm


def text(words, x, y, size, fill, weight=500, kind="sans", track=0.0, anchor="start", extra=""):
    """One line as a path. Returns (svg, width)."""
    _, glyphs, cmap, upm = face(kind, weight)
    k = size / upm
    wide = sum(glyphs[cmap[ord(c)]].width * k + track * size for c in words) - track * size
    at = x - {"start": 0, "middle": wide / 2, "end": wide}[anchor]
    pen = SVGPathPen(glyphs, ntos=lambda v: f"{v:.2f}".rstrip("0").rstrip("."))
    for c in words:
        glyph = glyphs[cmap[ord(c)]]
        glyph.draw(TransformPen(pen, (k, 0, 0, -k, at, y)))
        at += glyph.width * k + track * size
    return f'<path fill="{fill}" {extra} d="{pen.getCommands()}"/>', wide


def t(*a, **k):
    return text(*a, **k)[0]


WHITE, SOFT, DIM, ICE = "#f5f8fc", "#a9b4c2", "#6f7b8a", "#9fc4ea"
STEEL = (
    '<linearGradient id="bg" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#151c26"/><stop offset=".55" stop-color="#0b0f15"/>'
    '<stop offset="1" stop-color="#101722"/></linearGradient><radialGradient id="lit" cx=".82" cy="0" r=".9"><stop offset="0" stop-color="#7fa9d6" stop-opacity=".26"/>'
    '<stop offset="1" stop-color="#7fa9d6" stop-opacity="0"/></radialGradient><linearGradient id="edge" x1="0" y1="0" x2="1" y2="1">'
    '<stop offset="0" stop-color="#cfe2f5" stop-opacity=".5"/><stop offset=".4" stop-color="#cfe2f5" stop-opacity=".08"/><stop offset="1" stop-color="#cfe2f5" stop-opacity=".28"/></linearGradient>'
)


def card(name, label, title, line, right, picture, small, css="", defs=""):
    w, h = 413, 214
    bar = t(title, 18, 183, 19, WHITE, 600, track=-0.015) + t(line, 18, 201.5, 12.2, SOFT, 450) + t(right, w - 18, 183, 12.2, ICE, 550, anchor="end")
    tiny = t(title, 28, 168, 46, WHITE, 650, track=-0.02)
    (OUT / name).write_text(
        f'<svg xmlns="http://www.w3.org/2000/svg" width="423" height="222" viewBox="0 0 423 222" role="img" aria-labelledby="n"><title id="n">{label}</title>'
        f'<defs>{STEEL}{defs}<clipPath id="c"><rect width="{w}" height="{h}" rx="14"/></clipPath></defs>'
        f"<style>.s{{display:none}}@media(max-width:300px){{.s{{display:inline}}.l{{display:none}}}}{css}@media(prefers-reduced-motion:reduce){{*{{animation:none!important}}}}</style>"
        f'<g transform="translate(5 4)"><g clip-path="url(#c)"><rect width="{w}" height="{h}" fill="url(#bg)"/><rect width="{w}" height="{h}" fill="url(#lit)"/>'
        f'<g class="l">{picture}<path d="M0 156.500H{w}" stroke="#cfe2f5" stroke-opacity=".1"/>{bar}</g><g class="s">{small}{tiny}</g></g>'
        f'<rect x=".5" y=".5" width="{w - 1}" height="{h - 1}" rx="13.500" fill="none" stroke="url(#edge)"/></g></svg>\n'
    )


def seal(cx, cy, k):
    """Sealmark's own mark, unchanged, its rim turning slowly."""
    return (
        f'<g transform="translate({cx} {cy}) scale({k}) translate(-16 -16)"><g class="rim"><circle cx="16" cy="16" r="14" fill="none" stroke="#e9b949" stroke-width="3" stroke-dasharray="3 2.174387900030247"/></g>'
        '<circle cx="16" cy="16" r="10.500" fill="#e9b949"/><path d="M11 12.500H21M11 19.500H21" stroke="#1a1405" stroke-width="2.200" stroke-linecap="round"/>'
        '<path d="M11 16H21" stroke="#1a1405" stroke-width="2.200" stroke-linecap="round" opacity=".3"/></g>'
    )


def sealmark():
    m = dict(kind="mono", weight=450)
    a, wide = text("PACK core", 148, 52, 13, SOFT, **m)
    rows = a + t("GRADE A", 148 + wide + 16, 52, 13, WHITE, kind="mono", weight=700) + t("100%", 395, 52, 13, DIM, anchor="end", **m)
    for i, words in enumerate(("Valid MCP handshake", "Tool schemas well formed")):
        y = 83 + i * 29
        rows += (
            f'<g class="row" style="animation-delay:{i * .35:.2f}s"><rect x="148" y="{y - 12.500}" width="44" height="17" rx="4.500" fill="#1d3a2c"/>'
            + t("PASS", 170, y, 11, "#7ee2a8", kind="mono", weight=700, anchor="middle") + t(words, 203, y, 13, WHITE, weight=480) + "</g>"
        )
    css = (
        ".rim{transform-box:fill-box;transform-origin:center;animation:r 40s linear infinite}@keyframes r{to{transform:rotate(360deg)}}"
        ".row{animation:i 9s cubic-bezier(.2,.8,.2,1) infinite both}@keyframes i{0%{opacity:0;transform:translateX(10px)}6%,94%{opacity:1;transform:none}100%{opacity:0;transform:none}}"
    )
    card("card-sealmark.svg", "Sealmark. Behavioral tests for MCP servers.", "Sealmark", "See what your MCP server actually does", "sealmark.dev",
         seal(74, 79, 3.15) + rows, seal(76, 74, 3.0), css)


def ccrig():
    m = dict(kind="mono", weight=450)
    top, x = '<circle cx="22.500" cy="30" r="4" fill="#8fbfe8"/>', 34
    for words, fill, weight in (("work", "#8fbfe8", 600), ("|", "#3b4552", 400), ("my-project", WHITE, 600), ("|", "#3b4552", 400), ("git main", SOFT, 450)):
        p, wide = text(words, x, 34, 12.6, fill, weight, "mono")
        top, x = top + p, x + wide + 10
    rows, small = "", ""
    for i, (words, share, fill, when) in enumerate((("ctx", 42, "#8fbfe8", ""), ("session", 63, "#34d399", "resets 8:53a"), ("weekly", 88, "#f2b134", "resets Tue"))):
        y = 66 + i * 30
        rows += t(words, 18, y, 12.6, SOFT, **m) + f'<rect x="88" y="{y - 7.500}" width="172" height="7" rx="3.500" fill="#cfe2f5" fill-opacity=".1"/>'
        rows += f'<rect class="bar" style="animation-delay:{i * .18:.2f}s" x="88" y="{y - 7.500}" width="{172 * share / 100:.1f}" height="7" rx="3.500" fill="{fill}"/>'
        rows += t(f"{share}%", 303, y, 12.6, WHITE, kind="mono", weight=650, anchor="end") + (t(when, 395, y, 11.4, DIM, anchor="end", weight=450) if when else "")
        small += f'<rect x="28" y="{34 + i * 30}" width="356" height="15" rx="7.500" fill="#cfe2f5" fill-opacity=".12"/><rect x="28" y="{34 + i * 30}" width="{356 * share / 100:.1f}" height="15" rx="7.500" fill="{fill}"/>'
    css = ".bar{transform-box:fill-box;transform-origin:left;animation:g 9s cubic-bezier(.2,.8,.2,1) infinite both}@keyframes g{0%{transform:scaleX(.02)}14%,94%{transform:none}100%{transform:scaleX(.02)}}"
    card("card-ccrig.svg", "CCRig. See your Claude Code limits coming.", "CCRig", "See your Claude Code limits coming", "npm", top + rows, small, css)


ICONS = {
    "site": '<circle cx="8" cy="8" r="6.300"/><path d="M1.700 8H14.300M8 1.700C10.300 4 10.800 6 10.800 8S10.300 12 8 14.300C5.700 12 5.200 10 5.200 8S5.700 4 8 1.700Z"/>',
    "play": '<rect x="1.300" y="3" width="13.400" height="10" rx="3"/><path d="M6.700 6.100V9.900L10 8Z" class="f"/>',
    "in": '<rect x="1.800" y="1.800" width="12.400" height="12.400" rx="2.600"/><path d="M5 7V11.300M5 4.700V4.800M7.900 11.300V7M7.900 9C7.900 7.700 8.700 7 9.700 7S11.300 7.700 11.300 9V11.300"/>',
    "x": '<path d="M2.600 2.500H5.300L13.400 13.500H10.700ZM13 2.500 8.900 7.100M7 9 2.900 13.500"/>',
    "star": '<path d="M8 1.700 9.950 5.700 14.300 6.300 11.150 9.350 11.900 13.700 8 11.650 4.100 13.700 4.850 9.350 1.700 6.300 6.050 5.700Z"/>',
    "heart": '<path d="M8 13.700C3.900 10.700 1.900 8.600 1.900 6.200A3.200 3.200 0 0 1 8 4.600A3.200 3.200 0 0 1 14.100 6.200C14.100 8.600 12.100 10.700 8 13.700Z" class="h"/>',
}


def button(name, icon, words, label=None):
    p, wide = text(words, 35, 21.2, 13.2, "", 550, extra='class="t"')
    w = round(wide + 35 + 14)
    (OUT / f"{name}.svg").write_text(
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w + 8}" height="33" viewBox="-4 0 {w + 8} 33" role="img" aria-labelledby="n"><title id="n">{label or words}</title>'
        "<style>.b{fill:#f6f8fa;stroke:#d1d9e0}.t,.f{fill:#1f2328}.i{fill:none;stroke:#59636e;stroke-width:1.300;stroke-linejoin:round;stroke-linecap:round}.h{stroke:#bf3989}"
        "@media(prefers-color-scheme:dark){.b{fill:#121922;stroke:#323e4d}.t,.f{fill:#f0f6fc}.i{stroke:#9fc4ea}.h{stroke:#f778ba}}.f{stroke:none}</style>"
        f'<rect class="b" x=".5" y=".5" width="{w - 1}" height="32" rx="9"/><g class="i" transform="translate(12 8.500)">{ICONS[icon]}</g>{p.replace(chr(32) + "fill=" + chr(34) * 2, "")}</svg>\n'
    )


def rushes():
    """The Rushes card: as wide as the two cards together, with the thumbnail of the launch film as its picture.
    Written as an SVG beside argv[3] (the thumbnail); a browser draws it at twice its size for card-rushes.webp."""
    w, pic, h = 836, 470, 528
    bar = t("Rushes", 18, pic + 27, 19, WHITE, 600, track=-0.015) + t("Edits your videos on your own computer with local AI models", 18, pic + 45.5, 12.2, SOFT, 450)
    bar += t("GitHub", w - 18, pic + 27, 12.2, ICE, 550, anchor="end")
    film = Path(sys.argv[3])
    film.with_name("card-rushes.svg").write_text(
        f'<svg xmlns="http://www.w3.org/2000/svg" width="846" height="536" viewBox="0 0 846 536"><defs>{STEEL}<clipPath id="c"><rect width="{w}" height="{h}" rx="14"/></clipPath></defs>'
        f'<g transform="translate(5 4)"><g clip-path="url(#c)"><rect width="{w}" height="{h}" fill="url(#bg)"/><rect width="{w}" height="{h}" fill="url(#lit)"/>'
        f'<image href="{film.name}" width="{w}" height="{pic + .5}" preserveAspectRatio="xMidYMid slice"/><path d="M0 {pic}.500H{w}" stroke="#cfe2f5" stroke-opacity=".1"/>{bar}</g>'
        f'<rect x=".5" y=".5" width="{w - 1}" height="{h - 1}" rx="13.500" fill="none" stroke="url(#edge)"/></g></svg>\n'
    )


sealmark()
ccrig()
button("link-site", "site", "jordanallenlewis.com")
button("link-youtube", "play", "YouTube")
button("link-linkedin", "in", "LinkedIn")
button("link-x", "x", "@jordan_a_lewis", "@jordan_a_lewis on X")
button("link-star", "star", "Star Rushes on GitHub")
button("link-rushes", "site", "rushes.cloud")
button("sponsor", "heart", "Sponsor", "Sponsor Jordan Allen Lewis on GitHub")
if len(sys.argv) > 3:
    rushes()
