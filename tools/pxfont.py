"""
Pixel-exact glyphs from Pixelify Sans (SIL Open Font Licence).

Pixelify Sans is drawn on a grid of about 91 font units. Rendering it at an
ordinary size lands that grid between screen pixels and the letters come out
uneven, so instead each grid cell is sampled at its centre: one cell = one pixel.
Bold is made the pixel-art way (each stroke thickened by one pixel), digits get
a fixed width so the clock doesn't jiggle, and arrows are drawn by hand.
"""
import os
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer
from fontTools.pens.pointInsidePen import PointInsidePen
from fontTools.pens.boundsPen import BoundsPen

FONT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "fonts", "PixelifySans.ttf")
CELL_X, CELL_Y = 91.0, 91.86
X0, Y0 = 60.0, -12.0                    # where the grid starts (left of a glyph, baseline overshoot)

ARROWS = {                              # rows from the top of the x-height (5 rows) - by hand
    3: ["..#..", "...#.", "#####", "...#.", "..#.."],
    4: ["..#..", ".###.", "#.#.#", "..#..", "..#.."],
    5: ["..#..", "..#..", "#.#.#", ".###.", "..#.."],
}

# a few Pixelify letters are stylised past easy reading at this size - drawn by hand
OVERRIDE = {
    "1": ([".#.", "##.", ".#.", ".#.", ".#.", ".#.", "###"], 7),
    "5": ["#####", "#....", "####.", "....#", "....#", "#...#", ".###."],
    "7": ["#####", "....#", "...#.", "..#..", "..#..", "..#..", "..#.."],
    "E": ["#####", "#....", "#....", "####.", "#....", "#....", "#####"],
    "Z": ["#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"],
    "B": ["####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."],
    "G": [".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."],
    "R": ["####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"],
    "°": ([".#.", "#.#", ".#."], 7),
}

_cache = {}


def _font():
    if "f" not in _cache:
        f = instancer.instantiateVariableFont(TTFont(FONT), {"wght": 400})
        _cache["f"] = (f, f.getGlyphSet(), f.getBestCmap(), f["hmtx"])
    return _cache["f"]


def cells(ch):
    """Returns (rows, top) where rows is a list of strings ('#' / '.') and top is the
    row of the first line, counted upwards from the baseline (7 = cap height)."""
    code = ord(ch)
    if ch in OVERRIDE:
        o = OVERRIDE[ch]
        return (o if isinstance(o, tuple) else (o, 7))
    if code in ARROWS:
        return ARROWS[code], 5
    f, gs, cm, hm = _font()
    if code not in cm:
        return [], 0
    g = gs[cm[code]]
    bp = BoundsPen(gs)
    g.draw(bp)
    if not bp.bounds:
        return [], 0
    xmin, ymin, xmax, ymax = bp.bounds
    # fit this glyph's own grid: a whole number of ~91-unit cells across its outline
    nx = max(1, round((xmax - xmin) / 91.5))
    ny = max(1, round((ymax - ymin) / 91.5))
    cx, cy = (xmax - xmin) / nx, (ymax - ymin) / ny
    jbase = round((ymin - Y0) / CELL_Y)              # bottom row, counted from the baseline
    grid = {}
    for j in range(ny):
        for k in range(nx):
            p = PointInsidePen(gs, (xmin + cx * (k + 0.5), ymin + cy * (j + 0.5)))
            g.draw(p)
            if p.getResult():
                grid[(k, j + jbase)] = 1
    if not grid:
        return [], 0
    ks = [k for k, _ in grid]; js = [j for _, j in grid]
    kmin, kmax, jmin, jmax = min(ks), max(ks), min(js), max(js)
    rows = []
    for j in range(jmax, jmin - 1, -1):
        rows.append("".join("#" if (k, j) in grid else "." for k in range(kmin, kmax + 1)))
    return rows, jmax + 1


def bolden(rows):
    if not rows:
        return rows
    out = []
    for r in rows:
        r = r + "."
        out.append("".join("#" if r[i] == "#" or (i > 0 and r[i - 1] == "#") else "." for i in range(len(r))))
    return out


def scale(rows, s):
    return ["".join(c * s for c in r) for r in rows for _ in range(s)]


def glyph(ch, bold=False, s=1, smear=0):
    """rows, xo, yo (top relative to baseline, negative = up), adv - all in pixels"""
    rows, top = cells(ch)
    if bold:
        rows = bolden(rows)
    w = len(rows[0]) if rows else 0
    if ch == " ":
        adv = 3
    elif ch.isdigit():
        adv = 6 + (1 if bold else 0)
    else:
        adv = w + 1
    xo = (5 + (1 if bold else 0) - w) // 2 if ch.isdigit() else 0     # digits sit centred in a fixed width
    rows = scale(rows, s)
    for _ in range(smear):
        rows = bolden(rows)
    return rows, xo * s, -top * s, adv * s + smear
