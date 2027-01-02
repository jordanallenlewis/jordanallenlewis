"""Draw the name and place of the banner as outlines: text.svg and text-phone.svg.

    python scripts/banner/lettering.py InterVariable.ttf        (needs fonttools; Inter is under the SIL Open Font License 1.1)

Inter is the typeface of Rushes: extra bold for titles, medium for the line below.
"""
import sys
from pathlib import Path

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

HERE = Path(__file__).resolve().parent
TITLE = instantiateVariableFont(TTFont(sys.argv[1]), {"wght": 800, "opsz": 32})
BODY = instantiateVariableFont(TTFont(sys.argv[1]), {"wght": 500, "opsz": 20})


def line(font, words, x, y, size, fill, track):
    glyphs, cmap, k = font.getGlyphSet(), font.getBestCmap(), size / font["head"].unitsPerEm
    pen = SVGPathPen(glyphs, ntos=lambda v: f"{v:.2f}".rstrip("0").rstrip("."))
    for c in words:
        glyph = glyphs[cmap[ord(c)]]
        glyph.draw(TransformPen(pen, (k, 0, 0, -k, x, y)))
        x += glyph.width * k + track * size
    return f'<path fill="{fill}" d="{pen.getCommands()}"/>', x - track * size


def pin(x, y, k):
    return (f'<g transform="translate({x} {y}) scale({k})" fill="none" stroke="#fffaf3" stroke-opacity=".74" stroke-width="1.7" stroke-linejoin="round">'
            '<path d="M8 18.500C4.500 14.500 1.300 11.400 1.300 7.700A6.700 6.700 0 0 1 14.700 7.700C14.700 11.400 11.500 14.500 8 18.500Z"/><circle cx="8" cy="7.700" r="2.400"/></g>')


def write(name, width, stops, names, place):
    shade = "".join(f'<stop offset="{a}" stop-color="#05070a" stop-opacity="{o}"/>' for a, o in stops)
    body = "".join(line(TITLE, *n, "#fffaf3", -0.022)[0] for n in names)
    x, y, size = place
    body += pin(x - size * 1.36, y - size * 0.93, size / 17.5) + line(BODY, "San Francisco Bay Area", x, y, size, "#fffaf3\" fill-opacity=\".74", -0.008)[0]
    (HERE / name).write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} 211.5"><defs><linearGradient id="g">{shade}</linearGradient></defs>'
                             f'<rect width="{width}" height="211.5" fill="url(#g)"/>{body}</svg>\n', encoding="utf8")


write("text.svg", 846, ((0, .5), (.45, .45), (.68, 0)), [("Jordan Allen Lewis", 47.5, 106.5, 56)], (75, 143.5, 18.5))
write("text-phone.svg", 529, ((0, .8), (.52, .74), (.7, 0)), [("Jordan Allen", 22, 84, 41.5), ("Lewis", 22, 121.5, 41.5)], (49, 157.5, 19.5))
