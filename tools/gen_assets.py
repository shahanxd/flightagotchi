"""
Generates firmware/flight_tracker/assets.h (aircraft sprites + airline badges)
and preview sheets in docs/designs/.

    python tools/gen_assets.py

Airline badges are simplified, hand-drawn renditions built from basic shapes.
To use a real logo instead, put a square PNG at assets/airline_logos/<ICAO>.png
(for example assets/airline_logos/IGO.png) and run the script again: it is scaled
to 32x32 and replaces the drawn badge.
"""
import math
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_H = os.path.join(ROOT, "firmware", "flight_tracker", "assets.h")
DESIGN_DIR = os.path.join(ROOT, "docs", "designs")
LOGO_DIR = os.path.join(ROOT, "assets", "airline_logos")

FONT_BOLD = "C:/Windows/Fonts/arialbd.ttf"
if not os.path.exists(FONT_BOLD):
    FONT_BOLD = None


def font(size):
    return ImageFont.truetype(FONT_BOLD, size) if FONT_BOLD else ImageFont.load_default()


def rgb565(c):
    r, g, b = c[:3]
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def hexc(s):
    s = s.lstrip("#")
    return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))


# =====================================================================
# Aircraft sprites (side view, facing right). Palette indices:
#   0 transparent, 1 body, 2 shade (wing/engine), 3 window, 4 tail,
#   5 tail accent, 6 cockpit / canopy, 7 rotor / propeller (animated)
# Drawn at 8x with shapes, then reduced to 1x by majority vote.
# =====================================================================
SS = 8


class Sprite:
    def __init__(self, name, w, h):
        self.name, self.w, self.h = name, w, h
        self.img = Image.new("L", (w * SS, h * SS), 0)
        self.d = ImageDraw.Draw(self.img)

    def P(self, pts):
        return [(x * SS, y * SS) for x, y in pts]

    def poly(self, pts, idx):
        self.d.polygon(self.P(pts), fill=idx)

    def ell(self, x0, y0, x1, y1, idx):
        self.d.ellipse([x0 * SS, y0 * SS, x1 * SS, y1 * SS], fill=idx)

    def rect(self, x0, y0, x1, y1, idx):
        self.d.rectangle([x0 * SS, y0 * SS, x1 * SS - 1, y1 * SS - 1], fill=idx)

    def px(self, x, y, idx):          # exact 1x pixel
        self.rect(x, y, x + 1, y + 1, idx)

    def reduce(self):
        out = []
        for y in range(self.h):
            row = []
            for x in range(self.w):
                counts = {}
                for yy in range(y * SS, y * SS + SS):
                    for xx in range(x * SS, x * SS + SS):
                        v = self.img.getpixel((xx, yy))
                        counts[v] = counts.get(v, 0) + 1
                filled = SS * SS - counts.get(0, 0)
                if filled < SS * SS * 0.42:
                    row.append(0)
                    continue
                counts.pop(0, None)
                # small details (windows, cockpit) win if they cover a decent part of the pixel
                best = max(counts, key=lambda k: counts[k] * (2.2 if k in (3, 6) else 1))
                row.append(best)
            out.append(row)
        return out


def fuselage(s, x0, x1, top, bot, nose, tailx, tail_bot, idx=1):
    """Body from tail (x0) to nose (x1). Tail cone rises from bot to tail_bot."""
    mid = (top + bot) / 2
    s.poly([(x0, top), (x1 - nose, top), (x1 - nose, bot), (tailx, bot), (x0, tail_bot)], idx)
    s.ell(x1 - nose * 2, top, x1, bot, idx)
    # slightly rounded tail end
    s.ell(x0 - 0.6, top, x0 + 1.4, tail_bot, idx)
    return mid


def windows(s, y, xa, xb, step=2):
    x = xa
    while x <= xb:
        s.px(int(x), y, 3)
        x += step


def build_sprites():
    sp = {}

    # --- narrowbody (A320 / 737) ---
    s = Sprite("narrow", 52, 18)
    s.poly([(2.5, 1.5), (7.5, 1.5), (13.5, 9), (5, 9)], 4)          # fin
    s.poly([(4.2, 4.5), (8.6, 4.5), (11.2, 7.6), (5.8, 7.6)], 5)      # fin stripe
    fuselage(s, 3, 51, 8.5, 13.5, 4, 12, 11)
    s.poly([(1.5, 10.5), (9, 10.2), (10, 11.4), (2.5, 11.6)], 2)      # tail plane
    s.poly([(19, 12.6), (33, 12.6), (29, 15), (22, 15)], 2)           # wing root
    s.ell(21, 13.4, 30.5, 17.2, 2)                                    # engine
    s.px(29, 14, 1); s.px(29, 15, 1)                                   # intake lip
    windows(s, 10, 12, 42)
    s.poly([(45.5, 9.6), (48.6, 9.6), (49.4, 10.8), (45.5, 10.8)], 6)
    sp["narrow"] = s

    # --- widebody twin (787 / 777 / A350) ---
    s = Sprite("wide", 64, 22)
    s.poly([(2.5, 1.2), (9.5, 1.2), (17, 10.5), (6.5, 10.5)], 4)
    s.poly([(4.8, 4.6), (11, 4.6), (14, 8.6), (7.2, 8.6)], 5)
    fuselage(s, 3, 63, 9.5, 16.8, 5, 15, 13.2)
    s.poly([(1.5, 12), (11, 11.6), (12, 13.2), (2.5, 13.4)], 2)
    s.poly([(23, 15.6), (40, 15.6), (35, 18.4), (27, 18.4)], 2)
    s.ell(25, 16.4, 37, 21.4, 2)
    s.px(36, 17, 1); s.px(36, 18, 1); s.px(36, 19, 1)
    windows(s, 12, 15, 54)
    s.poly([(55.5, 10.8), (59.4, 10.8), (60.4, 12.2), (55.5, 12.2)], 6)
    sp["wide"] = s

    # --- jumbo (747) ---
    s = Sprite("jumbo", 70, 24)
    s.poly([(2.5, 1.0), (10, 1.0), (18, 11.5), (7, 11.5)], 4)
    s.poly([(5, 4.8), (11.8, 4.8), (15, 9), (7.6, 9)], 5)
    fuselage(s, 3, 69, 10.5, 18, 5, 16, 14.2)
    s.poly([(44, 10.6), (50, 7.2), (63, 7.2), (66, 10.6)], 1)          # upper deck hump
    s.ell(60, 7.2, 67.2, 12, 1)
    s.poly([(1.5, 13), (12, 12.6), (13, 14.2), (2.5, 14.4)], 2)
    s.poly([(24, 16.8), (44, 16.8), (40, 19.6), (29, 19.6)], 2)
    s.ell(25, 17.6, 34.5, 22.6, 2)
    s.ell(36.5, 17.2, 45, 21.8, 2)
    windows(s, 13, 16, 60)
    windows(s, 9, 52, 61)
    s.poly([(61.5, 8.6), (64.6, 8.6), (65.6, 9.8), (61.5, 9.8)], 6)
    sp["jumbo"] = s

    # --- superjumbo (A380): full double deck ---
    s = Sprite("super", 74, 27)
    s.poly([(2.5, 0.8), (11, 0.8), (19.5, 10), (7.5, 10)], 4)
    s.poly([(5.2, 4.6), (12.8, 4.6), (16.2, 8.4), (8.2, 8.4)], 5)
    fuselage(s, 3, 73, 9, 20, 7, 18, 15)
    s.poly([(1.5, 14), (13, 13.6), (14, 15.2), (2.5, 15.4)], 2)
    s.poly([(25, 18.6), (47, 18.6), (42, 21.6), (31, 21.6)], 2)
    s.ell(26, 19.6, 36, 25, 2)
    s.ell(38, 19.2, 47, 24, 2)
    windows(s, 12, 19, 64)
    windows(s, 16, 17, 64)
    s.poly([(65, 11), (68.8, 11), (69.8, 12.4), (65, 12.4)], 6)
    sp["super"] = s

    # --- turboprop (ATR 72 / Q400): high wing, T-tail ---
    s = Sprite("turboprop", 44, 17)
    s.poly([(2.5, 2.5), (6.5, 2.5), (11, 9), (5, 9)], 4)
    s.poly([(1, 1.6), (8.5, 1.6), (8.5, 2.8), (1, 2.8)], 4)           # T stab
    s.poly([(4, 5), (7.4, 5), (9.2, 7.6), (5.2, 7.6)], 5)
    fuselage(s, 3, 43, 8.5, 13, 3.5, 11, 10.8)
    s.poly([(17, 7.2), (29, 7.2), (29, 8.8), (17, 8.8)], 2)            # wing on top
    s.ell(22, 7.6, 31.5, 11.2, 2)                                     # nacelle
    s.rect(32, 5, 33, 14, 7)                                          # propeller disc
    windows(s, 10, 12, 37, 2)
    s.poly([(38.5, 9.4), (41, 9.4), (41.6, 10.4), (38.5, 10.4)], 6)
    s.rect(24, 13, 25, 15, 2)                                         # gear pod
    sp["turboprop"] = s

    # --- business jet: slim, rear engines, T-tail ---
    s = Sprite("bizjet", 38, 14)
    s.poly([(2.5, 1.5), (6.5, 1.5), (10.5, 7.2), (5, 7.2)], 4)
    s.poly([(1.2, 1), (8, 1), (8, 2.2), (1.2, 2.2)], 4)
    fuselage(s, 3, 37.5, 6.8, 10.5, 4.5, 10, 8.8)
    s.ell(7.5, 4.6, 15, 7.6, 2)                                       # rear engine
    s.poly([(15, 9.6), (24, 9.6), (20.5, 12), (17, 12)], 2)           # wing
    windows(s, 8, 14, 28, 3)
    s.poly([(30, 7.6), (33, 7.6), (34, 8.6), (30, 8.6)], 6)
    sp["bizjet"] = s

    # --- light single prop (C172): high wing, fixed gear ---
    s = Sprite("light", 30, 13)
    s.poly([(1.5, 2.5), (4.5, 2.5), (7.5, 6.5), (2.5, 6.5)], 4)
    s.poly([(2, 6), (8, 5.2), (26, 5.2), (28.5, 6.5), (28.5, 9.6), (25, 10), (11, 9.2), (2.5, 7.6)], 1)
    s.rect(12, 3.6, 22, 5, 2)                                         # high wing
    s.poly([(13, 5), (14, 5), (16.5, 8), (15.5, 8)], 2)               # strut
    s.poly([(19, 5.4), (22.5, 5.4), (23.2, 7.2), (19, 7.2)], 6)       # window
    s.rect(28.6, 3.4, 29.6, 11.4, 7)                                  # propeller
    s.rect(15, 10, 16, 12, 2); s.rect(24, 10, 25, 12, 2)              # wheels
    s.rect(14, 11.4, 17, 12.6, 2); s.rect(23, 11.4, 26, 12.6, 2)
    sp["light"] = s

    # --- helicopter ---
    s = Sprite("heli", 42, 22)
    s.ell(17, 8, 33, 17.5, 1)                                         # cabin
    s.poly([(2, 10.5), (20, 10), (20, 13.4), (2, 12.4)], 1)           # tail boom
    s.poly([(1, 6), (4, 6), (5, 12.4), (1.5, 12.4)], 4)               # tail fin
    s.poly([(26, 9), (31.5, 9.6), (32.6, 13), (26, 13)], 6)           # windscreen
    s.rect(23.5, 5.5, 25.5, 8.4, 2)                                   # mast
    s.rect(8, 4.2, 41, 5.4, 7)                                        # rotor
    s.rect(2, 9.4, 3, 13, 7)                                          # tail rotor
    s.rect(20, 17, 21, 20, 2); s.rect(29, 17, 30, 20, 2)              # skid legs
    s.rect(16, 19.6, 35, 20.8, 2)
    sp["heli"] = s

    # --- fighter jet ---
    s = Sprite("fighter", 46, 15)
    s.poly([(4, 1), (8, 1), (14, 7.5), (6, 7.5)], 4)                  # fin
    s.poly([(2, 7), (32, 6.4), (45.5, 8.6), (32, 10.6), (4, 10.6)], 1)  # body + nose
    s.poly([(1, 7.4), (3, 7.4), (3, 10.2), (1, 10.2)], 2)             # exhaust
    s.poly([(12, 10), (30, 9.8), (17, 13.6), (11, 13.6)], 2)           # delta wing
    s.ell(26, 4.6, 36, 8.4, 6)                                        # canopy
    s.poly([(20, 9.2), (25, 9.2), (25, 11), (20, 11)], 2)             # intake
    sp["fighter"] = s

    # --- military transport (C-17 / C-130): high wing, T-tail, chunky ---
    s = Sprite("miltransport", 64, 24)
    s.poly([(3, 2.5), (9.5, 2.5), (16, 12), (7, 12)], 4)
    s.poly([(1, 1.4), (12, 1.4), (12, 3), (1, 3)], 4)
    s.poly([(4, 11), (16, 10.5), (16, 19), (6, 15.5)], 1)              # upswept rear
    s.poly([(15, 10), (56, 10), (56, 19), (15, 19)], 1)
    s.ell(51, 10, 63, 19, 1)
    s.rect(24, 8.4, 42, 10.4, 2)                                      # high wing
    s.ell(26, 10.6, 34, 14.6, 2)
    s.ell(35, 10.4, 42.5, 14, 2)
    s.poly([(28, 17), (40, 17), (40, 20.5), (28, 20.5)], 2)           # gear sponson
    s.poly([(56.5, 11.4), (60, 11.4), (61.2, 12.8), (56.5, 12.8)], 6)
    sp["miltransport"] = s
    return sp


SPRITE_ORDER = ["light", "turboprop", "bizjet", "narrow", "wide", "jumbo", "super",
                "heli", "fighter", "miltransport"]


# =====================================================================
# Airline badges (32x32). Drawn at 128x128 then reduced.
# =====================================================================
B = 128


def tile(d, bg, r=26):
    d.rounded_rectangle([0, 0, B - 1, B - 1], radius=r, fill=bg)


def circ(d, cx, cy, r, fill):
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=fill)


def ring(d, cx, cy, r, w, fill):
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=fill, width=w)


def poly(d, pts, fill):
    d.polygon(pts, fill=fill)


def text(d, s, cx, cy, size, fill):
    f = font(size)
    box = d.textbbox((0, 0), s, font=f)
    d.text((cx - (box[2] + box[0]) / 2, cy - (box[3] + box[1]) / 2), s, font=f, fill=fill)


def topplane(cx, cy, s, ang=0):
    """Top view plane polygon, nose up, size s (span)."""
    pts = [(0, -0.5), (0.06, -0.42), (0.07, -0.12), (0.5, 0.08), (0.5, 0.15), (0.07, 0.06),
           (0.06, 0.33), (0.2, 0.43), (0.2, 0.48), (0, 0.44)]
    full = pts + [(-x, y) for x, y in reversed(pts[1:-1])]
    a = math.radians(ang)
    out = []
    for x, y in full:
        xr, yr = x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a)
        out.append((cx + xr * s, cy + yr * s))
    return out


def fin(d, fill, x=26, w=70):
    """Tail fin shape across the tile (used for flag-style liveries)."""
    poly(d, [(x, 118), (x + 30, 10), (x + 30 + w * 0.55, 10), (x + w + 20, 118)], fill)


def swoosh(d, fill, y=78, thick=22, bend=34):
    pts = []
    for i in range(21):
        t = i / 20
        pts.append((10 + t * 108, y - math.sin(t * math.pi) * bend - t * 10))
    for i in range(20, -1, -1):
        t = i / 20
        pts.append((10 + t * 108, y - math.sin(t * math.pi) * bend - t * 10 + thick * (1 - abs(t - .5))))
    poly(d, pts, fill)


AIRLINES = []   # (icao, iata, name, primary, accent, draw)


def airline(icao, iata, name, primary, accent):
    def deco(fn):
        AIRLINES.append((icao, iata, name, hexc(primary), hexc(accent), fn))
        return fn
    return deco


W_, K_ = (255, 255, 255), (20, 20, 20)


# ---------------- India ----------------
@airline("IGO", "6E", "IndiGo", "#1A1F71", "#FFFFFF")
def _(d):
    tile(d, hexc("#1A1F71"))
    mask = Image.new("L", (B, B), 0)
    ImageDraw.Draw(mask).polygon(topplane(64, 64, 116, 0), fill=255)
    for y in range(6, B, 9):
        for x in range(10, B, 9):
            if mask.getpixel((x, y)):
                circ(d, x, y, 3.4, W_)


@airline("AIC", "AI", "Air India", "#C8102E", "#E8B14A")
def _(d):
    tile(d, hexc("#C8102E"))
    gold = hexc("#E8B14A")
    # "window" arch with a peak
    d.line([(34, 104), (34, 52), (64, 22), (94, 52), (94, 104)], fill=gold, width=11, joint="curve")
    d.line([(52, 104), (52, 60), (64, 48), (76, 60), (76, 104)], fill=gold, width=7, joint="curve")


@airline("AXB", "IX", "AI Express", "#F26722", "#0F7F7A")
def _(d):
    tile(d, hexc("#F26722"))
    t = hexc("#0F7F7A")
    poly(d, [(20, 22), (46, 22), (108, 106), (82, 106)], W_)
    poly(d, [(82, 22), (108, 22), (46, 106), (20, 106)], t)


@airline("SEJ", "SG", "SpiceJet", "#E21F26", "#FDB813")
def _(d):
    tile(d, hexc("#E21F26"))
    circ(d, 64, 64, 40, W_)
    for i, c in enumerate([hexc("#E21F26"), hexc("#FDB813"), hexc("#E21F26")]):
        d.arc([30 + i * 9, 30 + i * 9, 98 - i * 9, 98 - i * 9], 200, 340, fill=c, width=7)


@airline("AKJ", "QP", "Akasa Air", "#FF6D38", "#5A2D82")
def _(d):
    tile(d, hexc("#FF6D38"))
    d.pieslice([24, 44, 104, 124], 180, 360, fill=W_)
    for a in range(200, 345, 24):
        r = math.radians(a)
        d.line([(64 + 50 * math.cos(r), 84 + 50 * math.sin(r)),
                (64 + 62 * math.cos(r), 84 + 62 * math.sin(r))], fill=W_, width=7)
    poly(d, [(0, 92), (128, 92), (128, 128), (0, 128)], hexc("#FF6D38"))
    d.rectangle([22, 94, 106, 100], fill=hexc("#5A2D82"))


@airline("LLR", "9I", "Alliance Air", "#FFFFFF", "#D2232A")
def _(d):
    tile(d, W_)
    swoosh(d, hexc("#D2232A"), y=86)
    swoosh(d, hexc("#1B3F8B"), y=104, thick=14, bend=26)


@airline("SDG", "S5", "Star Air", "#1D2B5B", "#F2B630")
def _(d):
    tile(d, hexc("#1D2B5B"))
    pts = []
    for i in range(10):
        r = 46 if i % 2 == 0 else 19
        a = math.radians(-90 + i * 36)
        pts.append((64 + r * math.cos(a), 66 + r * math.sin(a)))
    poly(d, pts, hexc("#F2B630"))


@airline("BDA", "BZ", "Blue Dart", "#1C3F94", "#FFCC00")
def _(d):
    tile(d, hexc("#1C3F94"))
    poly(d, [(18, 74), (92, 40), (110, 30), (98, 50), (30, 88)], hexc("#FFCC00"))
    poly(d, [(18, 74), (30, 88), (12, 96)], W_)


# ---------------- Middle East ----------------
@airline("UAE", "EK", "Emirates", "#D71A21", "#00843D")
def _(d):
    tile(d, W_)
    poly(d, [(36, 118), (62, 12), (100, 12), (112, 118)], hexc("#00843D"))
    poly(d, [(48, 118), (70, 30), (102, 30), (112, 118)], W_)
    poly(d, [(60, 118), (76, 54), (104, 54), (112, 118)], K_)
    poly(d, [(14, 118), (36, 26), (52, 26), (34, 118)], hexc("#D71A21"))


@airline("QTR", "QR", "Qatar Airways", "#5C0632", "#A7A9AC")
def _(d):
    tile(d, hexc("#5C0632"))
    d.arc([30, 20, 110, 110], 160, 300, fill=W_, width=9)
    d.arc([42, 32, 106, 104], 170, 300, fill=W_, width=6)
    d.ellipse([46, 70, 92, 100], fill=W_)
    poly(d, [(84, 74), (104, 62), (100, 80)], W_)


@airline("ETD", "EY", "Etihad", "#BD8B13", "#FFFFFF")
def _(d):
    tile(d, hexc("#BD8B13"))
    for i in range(5):
        d.arc([14 + i * 8, 34 + i * 4, 114 - i * 8, 110 - i * 4], 200, 340, fill=W_ if i % 2 == 0 else hexc("#8C6610"), width=6)


@airline("FDB", "FZ", "flydubai", "#1E3A6E", "#F37321")
def _(d):
    tile(d, hexc("#1E3A6E"))
    swoosh(d, hexc("#F37321"), y=88, thick=26, bend=40)
    text(d, "fz", 64, 42, 36, W_)


@airline("ABY", "G9", "Air Arabia", "#E4002B", "#7AB800")
def _(d):
    tile(d, W_)
    swoosh(d, hexc("#E4002B"), y=80, thick=24)
    swoosh(d, hexc("#7AB800"), y=104, thick=12, bend=22)


@airline("GFA", "GF", "Gulf Air", "#FFFFFF", "#B48C3C")
def _(d):
    tile(d, W_)
    poly(d, [(18, 96), (64, 26), (110, 30), (70, 56), (100, 60), (52, 106)], hexc("#B48C3C"))
    poly(d, [(18, 96), (52, 106), (40, 120)], hexc("#C8102E"))


@airline("OMA", "WY", "Oman Air", "#00727A", "#C4A46B")
def _(d):
    tile(d, hexc("#00727A"))
    ring(d, 64, 64, 40, 8, hexc("#C4A46B"))
    d.arc([40, 40, 88, 100], 200, 340, fill=hexc("#C4A46B"), width=8)
    d.line([(64, 30), (64, 98)], fill=hexc("#C4A46B"), width=7)


@airline("SVA", "SV", "Saudia", "#E8D9B5", "#1B5E9F")
def _(d):
    tile(d, hexc("#E8D9B5"))
    blue = hexc("#1B5E9F")
    d.line([(64, 112), (64, 52)], fill=blue, width=9)
    for a in (200, 230, 260, 280, 310, 340):
        r = math.radians(a)
        d.line([(64, 52), (64 + 44 * math.cos(r), 56 + 30 * math.sin(r) + 20)], fill=blue, width=7)


@airline("KAC", "KU", "Kuwait Airways", "#003C71", "#5FB0E5")
def _(d):
    tile(d, hexc("#003C71"))
    poly(d, [(16, 80), (64, 36), (112, 30), (74, 64), (110, 66), (40, 98)], W_)


@airline("JZR", "J9", "Jazeera", "#00205B", "#FFC72C")
def _(d):
    tile(d, hexc("#00205B"))
    circ(d, 64, 64, 34, hexc("#FFC72C"))
    swoosh(d, hexc("#00205B"), y=86, thick=12, bend=26)


# ---------------- Europe ----------------
@airline("BAW", "BA", "British Airways", "#075AAA", "#EB2226")
def _(d):
    tile(d, W_)
    swoosh(d, hexc("#075AAA"), y=96, thick=26, bend=42)
    swoosh(d, hexc("#EB2226"), y=110, thick=12, bend=36)


@airline("VIR", "VS", "Virgin Atlantic", "#DA0530", "#FFFFFF")
def _(d):
    tile(d, hexc("#DA0530"))
    d.arc([22, 22, 106, 106], 120, 420, fill=W_, width=12)
    circ(d, 64, 64, 14, W_)


@airline("DLH", "LH", "Lufthansa", "#05164D", "#FFFFFF")
def _(d):
    tile(d, hexc("#05164D"))
    ring(d, 64, 64, 44, 7, W_)
    d.line([(36, 52), (60, 62), (84, 46), (100, 40)], fill=W_, width=7)
    d.line([(60, 62), (52, 92)], fill=W_, width=6)
    d.line([(60, 62), (70, 92)], fill=W_, width=6)
    circ(d, 92, 38, 6, W_)


@airline("AFR", "AF", "Air France", "#002157", "#EF4135")
def _(d):
    tile(d, W_)
    for i, c in enumerate([hexc("#002157"), W_, hexc("#EF4135")]):
        x = 26 + i * 26
        poly(d, [(x, 116), (x + 40, 12), (x + 58, 12), (x + 18, 116)], c)
    poly(d, [(52, 116), (92, 12), (110, 12), (70, 116)], hexc("#EF4135"))
    poly(d, [(26, 116), (66, 12), (84, 12), (44, 116)], hexc("#002157"))


@airline("KLM", "KL", "KLM", "#00A1DE", "#FFFFFF")
def _(d):
    tile(d, hexc("#00A1DE"))
    d.arc([32, 40, 96, 92], 200, 340, fill=W_, width=8)
    for x in (40, 64, 88):
        circ(d, x, 46 if x != 64 else 36, 7, W_)
    d.rectangle([34, 74, 94, 82], fill=W_)


@airline("SWR", "LX", "Swiss", "#E2001A", "#FFFFFF")
def _(d):
    tile(d, hexc("#E2001A"))
    d.rectangle([52, 26, 76, 102], fill=W_)
    d.rectangle([26, 52, 102, 76], fill=W_)


@airline("AUA", "OS", "Austrian", "#E4002B", "#FFFFFF")
def _(d):
    tile(d, hexc("#E4002B"))
    poly(d, [(20, 100), (64, 24), (108, 100), (88, 100), (64, 58), (40, 100)], W_)


@airline("FIN", "AY", "Finnair", "#FFFFFF", "#0B1560")
def _(d):
    tile(d, W_)
    blue = hexc("#0B1560")
    d.rectangle([38, 22, 56, 106], fill=blue)
    d.rectangle([38, 22, 96, 38], fill=blue)
    d.rectangle([38, 56, 86, 72], fill=blue)


@airline("THY", "TK", "Turkish Airlines", "#C70A0C", "#FFFFFF")
def _(d):
    tile(d, hexc("#C70A0C"))
    circ(d, 64, 64, 40, W_)
    poly(d, [(34, 78), (78, 40), (98, 36), (82, 56), (96, 60), (52, 88)], hexc("#C70A0C"))


@airline("AFL", "SU", "Aeroflot", "#02458D", "#F58220")
def _(d):
    tile(d, hexc("#02458D"))
    o = hexc("#F58220")
    poly(d, [(14, 50), (64, 70), (114, 50), (100, 66), (64, 84), (28, 66)], o)
    d.line([(54, 34), (74, 54)], fill=hexc("#C9CED6"), width=8)
    d.line([(74, 34), (54, 54)], fill=hexc("#C9CED6"), width=8)


@airline("UZB", "HY", "Uzbekistan", "#1E4E9C", "#20A84D")
def _(d):
    tile(d, hexc("#1E4E9C"))
    poly(d, [(18, 84), (60, 40), (110, 32), (70, 70), (104, 74), (40, 104)], W_)
    d.rectangle([16, 108, 112, 114], fill=hexc("#20A84D"))


@airline("KZR", "KC", "Air Astana", "#00A3B4", "#B08A54")
def _(d):
    tile(d, hexc("#00A3B4"))
    br = hexc("#B08A54")
    d.arc([22, 30, 106, 114], 200, 340, fill=br, width=10)
    circ(d, 64, 54, 14, br)


@airline("AHY", "J2", "Azerbaijan", "#0092BC", "#E4002B")
def _(d):
    tile(d, hexc("#0092BC"))
    d.rectangle([0, 46, 128, 82], fill=hexc("#E4002B"))
    d.rectangle([0, 82, 128, 128], fill=hexc("#00B140"))
    d.rounded_rectangle([0, 0, 127, 127], radius=26, outline=K_, width=0)
    circ(d, 58, 64, 12, W_)
    circ(d, 62, 64, 10, hexc("#E4002B"))


# ---------------- Asia ----------------
@airline("SIA", "SQ", "Singapore", "#1D2951", "#F2B230")
def _(d):
    tile(d, hexc("#1D2951"))
    g = hexc("#F2B230")
    poly(d, [(28, 96), (64, 28), (100, 96), (84, 96), (64, 56), (44, 96)], g)
    poly(d, [(54, 72), (74, 72), (64, 92)], g)


@airline("THA", "TG", "Thai", "#5C2D91", "#D4A42A")
def _(d):
    tile(d, hexc("#5C2D91"))
    for a in range(0, 360, 72):
        r = math.radians(a - 90)
        d.ellipse([64 + 26 * math.cos(r) - 18, 64 + 26 * math.sin(r) - 18,
                   64 + 26 * math.cos(r) + 18, 64 + 26 * math.sin(r) + 18], fill=hexc("#D4A42A"))
    circ(d, 64, 64, 16, hexc("#C2185B"))


@airline("CPA", "CX", "Cathay Pacific", "#006564", "#FFFFFF")
def _(d):
    tile(d, hexc("#006564"))
    swoosh(d, W_, y=84, thick=24, bend=42)


@airline("MAS", "MH", "Malaysia", "#FFFFFF", "#D3172E")
def _(d):
    tile(d, W_)
    poly(d, [(64, 14), (100, 56), (64, 114), (28, 56)], hexc("#D3172E"))
    poly(d, [(64, 34), (84, 58), (64, 92), (44, 58)], hexc("#003A7D"))


@airline("AXM", "AK", "AirAsia", "#FF0000", "#FFFFFF")
def _(d):
    tile(d, hexc("#E4002B"))
    text(d, "aa", 64, 60, 62, W_)


@airline("ANA", "NH", "ANA", "#13448F", "#5FB0E5")
def _(d):
    tile(d, hexc("#13448F"))
    poly(d, [(0, 70), (128, 40), (128, 62), (0, 92)], hexc("#5FB0E5"))
    text(d, "ANA", 64, 104, 26, W_)


@airline("JAL", "JL", "Japan Airlines", "#FFFFFF", "#CC0000")
def _(d):
    tile(d, W_)
    ring(d, 64, 64, 42, 12, hexc("#CC0000"))
    d.arc([36, 36, 92, 92], 200, 340, fill=hexc("#CC0000"), width=8)


@airline("KAL", "KE", "Korean Air", "#A6D6F0", "#0064D2")
def _(d):
    tile(d, hexc("#A6D6F0"))
    circ(d, 64, 64, 40, hexc("#0064D2"))
    d.pieslice([24, 24, 104, 104], 180, 360, fill=hexc("#E4002B"))
    circ(d, 44, 64, 20, hexc("#E4002B"))
    circ(d, 84, 64, 20, hexc("#0064D2"))


@airline("CCA", "CA", "Air China", "#FFFFFF", "#E30613")
def _(d):
    tile(d, W_)
    r = hexc("#E30613")
    d.arc([24, 24, 104, 104], 30, 330, fill=r, width=12)
    circ(d, 92, 46, 10, r)


@airline("CES", "MU", "China Eastern", "#FFFFFF", "#B5002A")
def _(d):
    tile(d, W_)
    d.arc([20, 20, 108, 108], 0, 360, fill=hexc("#B5002A"), width=8)
    poly(d, [(26, 64), (64, 42), (102, 64), (64, 54)], hexc("#004E9F"))
    poly(d, [(40, 84), (64, 62), (88, 84), (64, 74)], hexc("#B5002A"))


@airline("CSN", "CZ", "China Southern", "#0C6AB3", "#E2001A")
def _(d):
    tile(d, hexc("#0C6AB3"))
    for a in range(0, 360, 72):
        r = math.radians(a - 90)
        d.ellipse([64 + 22 * math.cos(r) - 16, 64 + 22 * math.sin(r) - 16,
                   64 + 22 * math.cos(r) + 16, 64 + 22 * math.sin(r) + 16], fill=hexc("#E2001A"))


@airline("ALK", "UL", "SriLankan", "#0E2A5C", "#F58025")
def _(d):
    tile(d, hexc("#0E2A5C"))
    for i, c in enumerate([hexc("#F58025"), hexc("#7B2C8F"), hexc("#F58025")]):
        d.arc([20 + i * 12, 30 + i * 10, 108 - i * 12, 118 - i * 10], 180, 300, fill=c, width=8)


@airline("RNA", "RA", "Nepal Airlines", "#FFFFFF", "#DC143C")
def _(d):
    tile(d, W_)
    poly(d, [(34, 16), (100, 62), (56, 62), (100, 112), (34, 112)], hexc("#003893"))
    poly(d, [(42, 30), (84, 56), (46, 56), (84, 104), (42, 104)], hexc("#DC143C"))


@airline("BBC", "BG", "Biman", "#FFFFFF", "#E31B23")
def _(d):
    tile(d, W_)
    circ(d, 64, 64, 40, hexc("#E31B23"))
    poly(d, [(30, 70), (64, 40), (100, 36), (72, 62), (94, 66), (48, 90)], hexc("#006A4E"))


@airline("DRK", "KB", "Druk Air", "#FFCC33", "#FF4E12")
def _(d):
    tile(d, hexc("#FFCC33"))
    poly(d, [(0, 128), (128, 0), (128, 128)], hexc("#FF4E12"))
    d.rounded_rectangle([0, 0, 127, 127], radius=26, outline=None)
    ring(d, 64, 64, 26, 9, W_)


@airline("UBG", "BS", "US-Bangla", "#0F4C9A", "#E31B23")
def _(d):
    tile(d, hexc("#0F4C9A"))
    circ(d, 64, 64, 30, hexc("#E31B23"))
    swoosh(d, W_, y=84, thick=12, bend=28)


# ---------------- Americas / Africa ----------------
@airline("AAL", "AA", "American", "#C30019", "#0078D2")
def _(d):
    tile(d, hexc("#9DA6AB"))
    for i in range(4):
        poly(d, [(20 + i * 18, 118), (50 + i * 18, 10), (60 + i * 18, 10), (30 + i * 18, 118)],
             hexc("#0078D2") if i < 2 else hexc("#C30019"))


@airline("UAL", "UA", "United", "#002244", "#1414D2")
def _(d):
    tile(d, hexc("#002244"))
    lb = hexc("#5FB0E5")
    circ(d, 64, 64, 40, lb)
    for y in (40, 56, 72, 88):
        d.rectangle([20, y - 3, 108, y + 3], fill=hexc("#002244"))
    d.ellipse([46, 24, 82, 104], outline=hexc("#002244"), width=6)


@airline("ACA", "AC", "Air Canada", "#1A1A1A", "#F01428")
def _(d):
    tile(d, hexc("#1A1A1A"))
    r = hexc("#F01428")
    poly(d, [(64, 18), (74, 40), (92, 34), (86, 58), (104, 62), (82, 80), (86, 92), (68, 86),
             (68, 108), (60, 108), (60, 86), (42, 92), (46, 80), (24, 62), (42, 58), (36, 34), (54, 40)], r)


@airline("ETH", "ET", "Ethiopian", "#078930", "#FCDD09")
def _(d):
    tile(d, W_)
    for i, c in enumerate([hexc("#078930"), hexc("#FCDD09"), hexc("#DA121A")]):
        poly(d, [(18 + i * 26, 118), (52 + i * 26, 10), (76 + i * 26, 10), (42 + i * 26, 118)], c)


@airline("KQA", "KQ", "Kenya Airways", "#D3112B", "#000000")
def _(d):
    tile(d, W_)
    d.rectangle([0, 26, 128, 52], fill=K_)
    d.rectangle([0, 52, 128, 76], fill=hexc("#D3112B"))
    d.rectangle([0, 76, 128, 102], fill=hexc("#006600"))
    text(d, "KQ", 64, 64, 30, W_)


# ---------------- Cargo ----------------
@airline("FDX", "FX", "FedEx", "#4D148C", "#FF6600")
def _(d):
    tile(d, hexc("#4D148C"))
    text(d, "Fd", 50, 64, 52, W_)
    poly(d, [(84, 44), (112, 64), (84, 84), (92, 64)], hexc("#FF6600"))


@airline("UPS", "5X", "UPS", "#351C15", "#FFB500")
def _(d):
    tile(d, hexc("#351C15"))
    poly(d, [(30, 26), (98, 26), (98, 70), (64, 108), (30, 70)], hexc("#FFB500"))
    poly(d, [(38, 34), (90, 34), (90, 66), (64, 96), (38, 66)], hexc("#351C15"))


@airline("DHK", "D0", "DHL", "#FFCC00", "#D40511")
def _(d):
    tile(d, hexc("#FFCC00"))
    for y in (46, 60, 74):
        poly(d, [(16, y), (112, y), (108, y + 8), (12, y + 8)], hexc("#D40511"))


@airline("CLX", "CV", "Cargolux", "#003D7D", "#E2001A")
def _(d):
    tile(d, hexc("#003D7D"))
    poly(d, [(20, 96), (64, 30), (108, 96)], hexc("#E2001A"))
    poly(d, [(44, 96), (64, 64), (84, 96)], hexc("#003D7D"))


@airline("GTI", "5Y", "Atlas Air", "#00358E", "#9DA6AB")
def _(d):
    tile(d, hexc("#00358E"))
    ring(d, 64, 64, 36, 8, W_)
    d.line([(28, 64), (100, 64)], fill=W_, width=6)
    d.arc([46, 28, 82, 100], 0, 360, fill=W_, width=5)


@airline("CKS", "K4", "Kalitta Air", "#FFFFFF", "#C8102E")
def _(d):
    tile(d, W_)
    poly(d, [(14, 110), (64, 18), (82, 18), (40, 110)], hexc("#C8102E"))
    poly(d, [(50, 110), (92, 34), (106, 34), (66, 110)], hexc("#1B3F8B"))


# ---------------- Special ----------------
@airline("MIL", "--", "Military", "#4B5320", "#C9CED6")
def _(d):
    tile(d, hexc("#4B5320"))
    pts = []
    for i in range(10):
        r = 42 if i % 2 == 0 else 17
        a = math.radians(-90 + i * 36)
        pts.append((64 + r * math.cos(a), 66 + r * math.sin(a)))
    ring(d, 64, 64, 50, 6, hexc("#C9CED6"))
    poly(d, pts, W_)


CARGO_ONLY = {"FDX", "UPS", "DHK", "CLX", "GTI", "CKS", "BDA"}
# Callsign prefixes that mean the same badge
ALIASES = {"BCS": "DHK", "DAE": "DHK", "AHK": "DHK", "IAD": "AXB"}


def render_badge(icao, draw):
    path = os.path.join(LOGO_DIR, icao + ".png")
    if os.path.exists(path):
        img = Image.open(path).convert("RGBA")
        bg = Image.new("RGBA", img.size, (0, 0, 0, 255))
        bg.alpha_composite(img)
        return bg.convert("RGB").resize((32, 32), Image.LANCZOS), True
    img = Image.new("RGB", (B, B), (0, 0, 0))
    d = ImageDraw.Draw(img)
    draw(d)
    # re-apply the rounded mask so shapes never leak into the corners
    mask = Image.new("L", (B, B), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, B - 1, B - 1], radius=26, fill=255)
    black = Image.new("RGB", (B, B), (0, 0, 0))
    img = Image.composite(img, black, mask)
    return img.resize((32, 32), Image.LANCZOS), False


# =====================================================================
# Output
# =====================================================================
def c_bytes(vals, per=24):
    out = []
    for i in range(0, len(vals), per):
        out.append("  " + ",".join(vals[i:i + per]) + ",")
    return "\n".join(out)


def main():
    os.makedirs(DESIGN_DIR, exist_ok=True)
    sprites = build_sprites()
    lines = ["// Generated by tools/gen_assets.py - do not edit by hand.",
             "#pragma once", "#include <stdint.h>", ""]

    # ---- sprites (4 bits per pixel, 2 pixels per byte, high nibble first) ----
    lines.append("struct SpriteDef { const char *name; uint8_t w, h; const uint8_t *px; };")
    reduced = {}
    for name in SPRITE_ORDER:
        s = sprites[name]
        px = s.reduce()
        reduced[name] = px
        data = []
        for row in px:
            r = row + [0] * (len(row) % 2)
            for i in range(0, len(r), 2):
                data.append("0x%02X" % ((r[i] << 4) | r[i + 1]))
        lines.append("static const uint8_t SPR_%s[] = {\n%s\n};" % (name.upper(), c_bytes(data)))
    lines.append("enum SpriteId { " + ", ".join("SPR_ID_" + n.upper() for n in SPRITE_ORDER) + ", SPR_COUNT };")
    lines.append("static const SpriteDef SPRITES[SPR_COUNT] = {")
    for n in SPRITE_ORDER:
        lines.append('  { "%s", %d, %d, SPR_%s },' % (n, sprites[n].w, sprites[n].h, n.upper()))
    lines.append("};\n")

    # ---- airline badges ----
    lines.append("struct AirlineDef { char icao[4]; char iata[3]; const char *name; uint16_t color, accent; bool cargo; const uint16_t *badge; };")
    badges = []
    real = []
    for icao, iata, name, prim, acc, fn in AIRLINES:
        img, is_real = render_badge(icao, fn)
        if is_real:
            real.append(icao)
        badges.append((icao, img))
        vals = ["0x%04X" % rgb565(img.getpixel((x, y))) for y in range(32) for x in range(32)]
        lines.append("static const uint16_t BADGE_%s[1024] = {\n%s\n};" % (icao, c_bytes(vals, 16)))
    lines.append("static const AirlineDef AIRLINES[] = {")
    for icao, iata, name, prim, acc, fn in AIRLINES:
        lines.append('  { "%s", "%s", "%s", 0x%04X, 0x%04X, %s, BADGE_%s },' %
                     (icao, iata, name, rgb565(prim), rgb565(acc), "true" if icao in CARGO_ONLY else "false", icao))
    lines.append("};")
    lines.append("static const int AIRLINE_COUNT = sizeof(AIRLINES) / sizeof(AIRLINES[0]);")
    lines.append("struct AirlineAlias { char from[4], to[4]; };")
    lines.append("static const AirlineAlias AIRLINE_ALIASES[] = {")
    for a, b in ALIASES.items():
        lines.append('  { "%s", "%s" },' % (a, b))
    lines.append("};")
    with open(OUT_H, "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")

    # ---- preview: badges ----
    cols = 10
    rows = (len(badges) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * 112 + 20, rows * 130 + 20), (12, 12, 14))
    d = ImageDraw.Draw(sheet)
    for i, (icao, img) in enumerate(badges):
        x, y = 20 + (i % cols) * 112, 20 + (i // cols) * 130
        sheet.paste(img.resize((96, 96), Image.NEAREST), (x, y))
        d.text((x, y + 100), icao + "  " + AIRLINES[i][2][:12], fill=(200, 200, 200), font=font(12))
    sheet.save(os.path.join(DESIGN_DIR, "airline_badges.png"))

    # ---- preview: aircraft in day and night colours ----
    scale = 4
    day_sky, night_sky = (120, 180, 235), (14, 20, 48)
    pal_day = {1: (245, 245, 245), 2: (196, 200, 208), 3: (40, 50, 70), 4: (26, 31, 113), 5: (255, 255, 255),
               6: (30, 40, 60), 7: (150, 150, 150)}
    pal_night = {1: (40, 46, 70), 2: (30, 34, 54), 3: (255, 220, 120), 4: (30, 36, 80), 5: (50, 56, 90),
                 6: (255, 220, 120), 7: (60, 66, 90)}
    W = 2 * (80 * scale) + 60
    H = len(SPRITE_ORDER) * (30 * scale) + 40
    sheet = Image.new("RGB", (W, H), (12, 12, 14))
    d = ImageDraw.Draw(sheet)
    for i, n in enumerate(SPRITE_ORDER):
        px = reduced[n]
        for col, (sky, pal) in enumerate(((day_sky, pal_day), (night_sky, pal_night))):
            ox, oy = 20 + col * (80 * scale + 20), 20 + i * 30 * scale
            d.rectangle([ox, oy, ox + 78 * scale, oy + 28 * scale], fill=sky)
            for y, row in enumerate(px):
                for x, v in enumerate(row):
                    if v:
                        d.rectangle([ox + 4 * scale + x * scale, oy + y * scale,
                                     ox + 4 * scale + x * scale + scale - 1, oy + y * scale + scale - 1], fill=pal[v])
            d.text((ox + 4, oy + 28 * scale - 16), n, fill=(255, 255, 255), font=font(12))
    sheet.save(os.path.join(DESIGN_DIR, "aircraft_sprites.png"))
    print("assets.h: %d sprites, %d airlines (%d from PNG logos)" % (len(SPRITE_ORDER), len(AIRLINES), len(real)))


if __name__ == "__main__":
    main()
