"""
Generates firmware/flight_tracker/assets.h and preview sheets in docs/designs/.

    python -I tools/gen_assets.py

- Airline logos: assets/airline_logos/<ICAO>.png (real logos), scaled to 32x32 tiles.
  Airlines without a PNG get a simple drawn badge.
- Plane mascots: 10 chibi aircraft drawn from shapes at 4x, reduced to 1 byte per
  pixel (4-bit palette index + 4-bit coverage) so edges blend smoothly into the sky.
  Each has a dark visor where the mascot's eyes go.
- Dot-matrix font: the 5x7 font from Adafruit GFX (BSD licence), drawn as round dots.
"""
import math
import os
import re
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_H = os.path.join(ROOT, "firmware", "flight_tracker", "assets.h")
DESIGN_DIR = os.path.join(ROOT, "docs", "designs")
LOGO_DIR = os.path.join(ROOT, "assets", "airline_logos")
GLCDFONT = os.path.join(os.path.expanduser("~"), "Documents", "Arduino", "libraries",
                        "Adafruit_GFX_Library", "src", "glcdfont.c")
FONT_BOLD = "C:/Windows/Fonts/arialbd.ttf"


def font(size):
    return ImageFont.truetype(FONT_BOLD, size) if os.path.exists(FONT_BOLD) else ImageFont.load_default()


def rgb565(c):
    r, g, b = c[:3]
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def hexc(s):
    s = s.lstrip("#")
    return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))


def c_bytes(vals, per=24):
    return "\n".join("  " + ",".join(vals[i:i + per]) + "," for i in range(0, len(vals), per))


# =====================================================================
# Airlines: ICAO, IATA, short name, tail colour, accent colour, cargo
# =====================================================================
AIRLINES = [
    ("IGO", "6E", "IndiGo", "#1A1F71", "#FFFFFF", False),
    ("AIC", "AI", "Air India", "#C8102E", "#E8B14A", False),
    ("AXB", "IX", "AI Express", "#F26722", "#0F7F7A", False),
    ("SEJ", "SG", "SpiceJet", "#E21F26", "#FDB813", False),
    ("AKJ", "QP", "Akasa Air", "#FF6D38", "#5A2D82", False),
    ("LLR", "9I", "Alliance Air", "#D2232A", "#1B3F8B", False),
    ("SDG", "S5", "Star Air", "#1D2B5B", "#F2B630", False),
    ("BDA", "BZ", "Blue Dart", "#1C3F94", "#FFCC00", True),
    ("UAE", "EK", "Emirates", "#D71A21", "#00843D", False),
    ("QTR", "QR", "Qatar Airways", "#5C0632", "#A7A9AC", False),
    ("ETD", "EY", "Etihad", "#BD8B13", "#5C4B3C", False),
    ("FDB", "FZ", "flydubai", "#1E3A6E", "#F37321", False),
    ("ABY", "G9", "Air Arabia", "#E4002B", "#7AB800", False),
    ("GFA", "GF", "Gulf Air", "#B48C3C", "#C8102E", False),
    ("OMA", "WY", "Oman Air", "#00727A", "#C4A46B", False),
    ("SVA", "SV", "Saudia", "#1B5E9F", "#C9B38A", False),
    ("KAC", "KU", "Kuwait Airways", "#003C71", "#5FB0E5", False),
    ("JZR", "J9", "Jazeera", "#00205B", "#FFC72C", False),
    ("KNE", "XY", "flynas", "#4B2C83", "#9CCB3B", False),
    ("OMS", "OV", "SalamAir", "#00A8B5", "#6CC24A", False),
    ("BAW", "BA", "British Airways", "#075AAA", "#EB2226", False),
    ("VIR", "VS", "Virgin Atlantic", "#DA0530", "#6A1E74", False),
    ("DLH", "LH", "Lufthansa", "#05164D", "#FFAD00", False),
    ("AFR", "AF", "Air France", "#002157", "#EF4135", False),
    ("KLM", "KL", "KLM", "#00A1DE", "#FFFFFF", False),
    ("SWR", "LX", "Swiss", "#E2001A", "#FFFFFF", False),
    ("AUA", "OS", "Austrian", "#E4002B", "#FFFFFF", False),
    ("FIN", "AY", "Finnair", "#0B1560", "#FFFFFF", False),
    ("THY", "TK", "Turkish Airlines", "#C70A0C", "#FFFFFF", False),
    ("AFL", "SU", "Aeroflot", "#02458D", "#F58220", False),
    ("UZB", "HY", "Uzbekistan", "#1E4E9C", "#20A84D", False),
    ("KZR", "KC", "Air Astana", "#00A3B4", "#B08A54", False),
    ("AHY", "J2", "Azerbaijan", "#0092BC", "#E4002B", False),
    ("MSR", "MS", "EgyptAir", "#00265D", "#D4AF37", False),
    ("ETH", "ET", "Ethiopian", "#078930", "#FCDD09", False),
    ("KQA", "KQ", "Kenya Airways", "#D3112B", "#000000", False),
    ("AFG", "FG", "Ariana", "#00428A", "#D52B1E", False),
    ("KMF", "RQ", "Kam Air", "#E21B23", "#00305E", False),
    ("SIA", "SQ", "Singapore", "#1D2951", "#F2B230", False),
    ("THA", "TG", "Thai", "#5C2D91", "#D4A42A", False),
    ("AIQ", "FD", "Thai AirAsia", "#E4002B", "#FFFFFF", False),
    ("AXM", "AK", "AirAsia", "#E4002B", "#FFFFFF", False),
    ("MAS", "MH", "Malaysia", "#003A7D", "#D3172E", False),
    ("CPA", "CX", "Cathay Pacific", "#006564", "#FFFFFF", False),
    ("VJC", "VJ", "VietJet", "#E21F26", "#FFD200", False),
    ("HVN", "VN", "Vietnam Airlines", "#00659E", "#D4A646", False),
    ("ANA", "NH", "ANA", "#13448F", "#5FB0E5", False),
    ("JAL", "JL", "Japan Airlines", "#CC0000", "#FFFFFF", False),
    ("KAL", "KE", "Korean Air", "#A6D6F0", "#0064D2", False),
    ("CCA", "CA", "Air China", "#E30613", "#FFFFFF", False),
    ("CES", "MU", "China Eastern", "#004E9F", "#B5002A", False),
    ("CSN", "CZ", "China Southern", "#0C6AB3", "#E2001A", False),
    ("ALK", "UL", "SriLankan", "#0E2A5C", "#F58025", False),
    ("RNA", "RA", "Nepal Airlines", "#003893", "#DC143C", False),
    ("HIM", "H9", "Himalaya", "#E31837", "#00529B", False),
    ("BHA", "U4", "Buddha Air", "#003F87", "#F7A400", False),
    ("BBC", "BG", "Biman", "#006A4E", "#E31B23", False),
    ("UBG", "BS", "US-Bangla", "#0F4C9A", "#E31B23", False),
    ("DRK", "KB", "Druk Air", "#FF4E12", "#FFCC33", False),
    ("AAL", "AA", "American", "#0078D2", "#C30019", False),
    ("UAL", "UA", "United", "#002244", "#5FB0E5", False),
    ("ACA", "AC", "Air Canada", "#1A1A1A", "#F01428", False),
    ("FDX", "FX", "FedEx", "#4D148C", "#FF6600", True),
    ("UPS", "5X", "UPS", "#351C15", "#FFB500", True),
    ("DHK", "D0", "DHL", "#FFCC00", "#D40511", True),
    ("CLX", "CV", "Cargolux", "#003D7D", "#E2001A", True),
    ("GTI", "5Y", "Atlas Air", "#00358E", "#9DA6AB", True),
    ("CKS", "K4", "Kalitta Air", "#C8102E", "#1B3F8B", True),
    ("MIL", "--", "Military", "#4B5320", "#C9CED6", False),
]
ALIASES = {"BCS": "DHK", "DAE": "DHK", "AHK": "DHK", "IAD": "AXB"}


# ---------------- drawn badges for airlines without a logo PNG ----------------
B = 128


def _tile(d, bg):
    d.rounded_rectangle([0, 0, B - 1, B - 1], radius=0, fill=bg)


def _drawn_badge(icao):
    img = Image.new("RGB", (B, B), (255, 255, 255))
    d = ImageDraw.Draw(img)
    if icao == "MIL":
        _tile(d, hexc("#4B5320"))
        pts = []
        for i in range(10):
            r = 42 if i % 2 == 0 else 17
            a = math.radians(-90 + i * 36)
            pts.append((64 + r * math.cos(a), 66 + r * math.sin(a)))
        d.ellipse([14, 14, 114, 114], outline=hexc("#C9CED6"), width=6)
        d.polygon(pts, fill=(255, 255, 255))
    elif icao == "UPS":
        _tile(d, hexc("#351C15"))
        d.polygon([(30, 22), (98, 22), (98, 70), (64, 110), (30, 70)], fill=hexc("#FFB500"))
        d.polygon([(38, 30), (90, 30), (90, 66), (64, 98), (38, 66)], fill=hexc("#351C15"))
        f = font(30)
        d.text((64, 62), "ups", font=f, fill=hexc("#FFB500"), anchor="mm")
    elif icao == "DHK":
        _tile(d, hexc("#FFCC00"))
        f = font(44)
        d.text((64, 64), "DHL", font=f, fill=hexc("#D40511"), anchor="mm")
        for y in (34, 92):
            d.rectangle([12, y, 116, y + 5], fill=hexc("#D40511"))
    return img


def logo_tile(icao):
    """32x32 RGB on white. Real logo if available, otherwise a drawn badge."""
    path = os.path.join(LOGO_DIR, icao + ".png")
    if os.path.exists(path):
        im = Image.open(path).convert("RGBA")
        box = im.getbbox() or (0, 0, im.width, im.height)
        im = im.crop(box)
        bg = Image.new("RGBA", im.size, (255, 255, 255, 255))
        bg.alpha_composite(im)
        im = bg.convert("RGB")
        w, h = im.size
        square = abs(w - h) <= max(w, h) * 0.08
        if square:
            return im.resize((32, 32), Image.LANCZOS), True
        s = 30.0 / max(w, h)
        im = im.resize((max(1, round(w * s)), max(1, round(h * s))), Image.LANCZOS)
        tile = Image.new("RGB", (32, 32), (255, 255, 255))
        tile.paste(im, ((32 - im.width) // 2, (32 - im.height) // 2))
        return tile, True
    return _drawn_badge(icao).resize((32, 32), Image.LANCZOS), False


# =====================================================================
# Plane mascots (side view, facing right)
#   palette index: 0 none, 1 body, 2 belly shade, 3 tail, 4 tail accent,
#   5 windows / dark details, 6 visor (eyes go here), 7 wing, 8 engine,
#   9 highlight, 10 rotor / propeller (animated), 11 outline
# =====================================================================
SS = 4
K = 1.25          # mascots are designed in units, drawn 1.25 px per unit


class Chibi:
    def __init__(self, name, w, h, belly):
        self.name, self.w, self.h, self.belly = name, round(w * K), round(h * K), belly * K
        self.img = Image.new("L", (self.w * SS, self.h * SS), 0)
        self.d = ImageDraw.Draw(self.img)
        self.visor = (0, 0, 0, 0)

    def _b(self, box):
        x0, y0, x1, y1 = box
        f = SS * K
        return [x0 * f, y0 * f, x1 * f - 1, y1 * f - 1]

    def ell(self, box, i):
        self.d.ellipse(self._b(box), fill=i)

    def rr(self, box, r, i):
        self.d.rounded_rectangle(self._b(box), radius=r * SS * K, fill=i)

    def poly(self, pts, i):
        self.d.polygon([(x * SS * K, y * SS * K) for x, y in pts], fill=i)

    def line(self, pts, wdt, i):
        self.d.line([(x * SS * K, y * SS * K) for x, y in pts], width=int(wdt * SS * K), fill=i)

    def windows(self, y, x0, x1, step, r=1.4):
        x = x0
        while x <= x1:
            self.ell((x - r, y - r, x + r, y + r), 5)
            x += step

    def set_visor(self, box, r):
        self.rr(box, r, 6)
        self.visor = tuple(v * K for v in box)

    def shade_belly(self):
        px = self.img.load()
        for y in range(int(self.belly * SS), self.h * SS):
            for x in range(self.w * SS):
                if px[x, y] == 1:
                    px[x, y] = 2

    def finish(self):
        """Adds the outline and reduces to (index << 4) | coverage per pixel."""
        mask = self.img.point(lambda v: 255 if v not in (0, 10) else 0)
        grown = mask.filter(ImageFilter.MaxFilter(2 * SS + 1))
        px, gp = self.img.load(), grown.load()
        out_img = self.img.copy()
        op = out_img.load()
        for y in range(self.h * SS):
            for x in range(self.w * SS):
                if px[x, y] == 0 and gp[x, y]:
                    op[x, y] = 11
        data = []
        for y in range(self.h):
            for x in range(self.w):
                counts = {}
                for yy in range(y * SS, y * SS + SS):
                    for xx in range(x * SS, x * SS + SS):
                        v = op[xx, yy]
                        if v:
                            counts[v] = counts.get(v, 0) + 1
                n = sum(counts.values())
                if not n:
                    data.append(0)
                    continue
                idx = max(counts, key=lambda k: counts[k] * (1.6 if k in (5, 6) else 0.6 if k == 11 else 1))
                a = min(15, round(n / (SS * SS) * 15))
                data.append((idx << 4) | a)
        return data


def tailcut(c, x0, ybot, ytop, x1):
    c.poly([(x0 - 1, ybot + 1), (x0 - 1, ytop), (x1, ybot + 1)], 0)


def build_chibis():
    L = []

    c = Chibi("narrow", 100, 46, 33.5)
    c.ell((3, 22, 25, 29), 7)
    c.poly([(9, 17), (15, 2), (26, 2), (37, 17)], 3)
    c.poly([(11.5, 14), (13.8, 9), (30.5, 9), (34, 14)], 4)
    c.rr((8, 12, 97, 41), 14.5, 1)
    tailcut(c, 8, 41, 30, 30)
    c.shade_belly()
    c.rr((22, 14, 70, 16.6), 1.3, 9)
    c.windows(22, 34, 66, 5)
    c.set_visor((71, 14, 93, 31), 7.5)
    c.poly([(40, 33), (64, 33), (58, 45), (47, 45)], 7)
    c.rr((44, 35, 66, 45.5), 5, 8)
    c.ell((62, 36.5, 66.5, 44), 5)
    L.append(c)

    c = Chibi("wide", 118, 50, 37.5)
    c.ell((3, 24, 28, 31), 7)
    c.poly([(9, 18), (16, 1), (29, 1), (42, 18)], 3)
    c.poly([(11.5, 15), (14, 9), (34.5, 9), (38.5, 15)], 4)
    c.rr((8, 12, 115, 45), 16.5, 1)
    tailcut(c, 8, 45, 32, 34)
    c.shade_belly()
    c.rr((24, 14, 84, 16.8), 1.4, 9)
    c.windows(23, 36, 82, 5)
    c.set_visor((86, 15, 111, 33), 8.5)
    c.poly([(46, 37), (74, 37), (67, 49.5), (54, 49.5)], 7)
    c.rr((50, 38, 77, 49.5), 5.5, 8)
    c.ell((72.5, 39.5, 77.5, 48), 5)
    L.append(c)

    c = Chibi("jumbo", 122, 54, 41.5)
    c.ell((3, 28, 28, 35), 7)
    c.poly([(9, 22), (16, 1), (30, 1), (42, 22)], 3)
    c.poly([(11.5, 19), (14, 12), (34.5, 12), (38.5, 19)], 4)
    c.rr((8, 16, 119, 49), 16.5, 1)
    c.rr((58, 6, 116, 30), 11, 1)
    tailcut(c, 8, 49, 36, 34)
    c.shade_belly()
    c.rr((24, 18, 58, 20.6), 1.3, 9)
    c.rr((66, 8, 94, 10.6), 1.3, 9)
    c.windows(28, 34, 92, 5)
    c.windows(16, 66, 88, 5)
    c.set_visor((92, 9, 115, 25), 6.5)
    c.poly([(46, 41), (76, 41), (68, 53.5), (55, 53.5)], 7)
    c.rr((50, 42, 77, 53.5), 5.5, 8)
    c.ell((72.5, 43.5, 77.5, 52), 5)
    L.append(c)

    c = Chibi("super", 124, 58, 45.5)
    c.ell((2, 31, 28, 39), 7)
    c.poly([(9, 14), (17, 0.5), (31, 0.5), (44, 14)], 3)
    c.poly([(11.5, 11), (14, 5), (34, 5), (39.5, 11)], 4)
    c.rr((8, 8, 121, 52), 20, 1)
    tailcut(c, 8, 52, 36, 38)
    c.shade_belly()
    c.rr((26, 10, 92, 12.8), 1.4, 9)
    c.windows(21, 34, 92, 5)
    c.windows(32, 34, 92, 5)
    c.set_visor((95, 12, 119, 30), 7.5)
    c.poly([(48, 44), (80, 44), (71, 57.5), (57, 57.5)], 7)
    c.rr((52, 46, 79, 57.5), 5.5, 8)
    c.ell((74.5, 47.5, 79.5, 56), 5)
    L.append(c)

    c = Chibi("turboprop", 100, 48, 35.5)
    c.rr((4, 1, 30, 6), 2.5, 7)
    c.poly([(10, 22), (14, 3), (24, 3), (34, 22)], 3)
    c.poly([(11.5, 19), (12.8, 13), (28.5, 13), (31, 19)], 4)
    c.rr((8, 17, 95, 41), 12, 1)
    tailcut(c, 8, 41, 31, 28)
    c.shade_belly()
    c.rr((22, 19, 62, 21.4), 1.2, 9)
    c.windows(28, 32, 60, 5)
    c.set_visor((76, 19, 93, 33), 6)
    c.rr((34, 12, 74, 18), 3, 7)
    c.rr((44, 14, 70, 26), 5, 8)
    c.ell((67.5, 17, 74, 23.5), 7)
    c.rr((70, 5, 73, 36), 1.3, 10)
    L.append(c)

    c = Chibi("bizjet", 92, 40, 28.5)
    c.rr((3, 0.5, 26, 4.5), 2, 7)
    c.poly([(8, 18), (13, 2), (22, 2), (30, 18)], 3)
    c.poly([(9.5, 15), (11, 10), (24.5, 10), (26.5, 15)], 4)
    c.rr((8, 14, 89, 33), 9.5, 1)
    tailcut(c, 8, 33, 25, 26)
    c.shade_belly()
    c.rr((16, 8, 38, 17), 4.5, 8)
    c.ell((34, 9.5, 38.5, 15.5), 5)
    c.rr((22, 15.5, 60, 17.6), 1, 9)
    c.windows(22.5, 36, 56, 5.5, 1.5)
    c.set_visor((65, 15.5, 87, 28), 6)
    c.poly([(40, 29), (58, 29), (53, 38.5), (45, 38.5)], 7)
    L.append(c)

    c = Chibi("light", 80, 48, 33)
    c.ell((2, 24, 18, 29), 7)
    c.poly([(4, 24), (6, 8), (14, 8), (20, 22)], 3)
    c.poly([(5, 20), (6, 14), (16, 14), (19, 20)], 4)
    c.poly([(6, 22), (24, 18), (24, 33), (8, 28)], 1)
    c.rr((20, 16, 75, 38), 10, 1)
    c.shade_belly()
    c.rr((26, 18, 42, 20), 1, 9)
    c.set_visor((44, 17, 66, 29), 5)
    c.line([(36, 31), (47, 13)], 1.6, 7)
    c.rr((24, 9, 70, 14), 2.5, 7)
    c.line([(40, 37), (40, 43)], 1.6, 7)
    c.line([(62, 37), (62, 43)], 1.6, 7)
    c.ell((36, 40, 44, 47.5), 5)
    c.ell((58, 40, 66, 47.5), 5)
    c.ell((71, 22, 79, 30), 7)
    c.rr((76.5, 9, 79.2, 43), 1.3, 10)
    L.append(c)

    c = Chibi("heli", 96, 56, 44)
    c.poly([(2, 16), (8, 16), (12, 32), (4, 32)], 3)
    c.poly([(6, 27), (42, 24), (42, 37), (8, 32)], 1)
    c.ell((36, 15, 90, 51), 1)
    c.shade_belly()
    c.rr((44, 18, 62, 20.5), 1.2, 9)
    c.poly([(38, 40), (80, 44), (76, 48), (42, 46.5)], 4)
    c.set_visor((60, 19, 88, 43), 11)
    c.rr((56, 9, 61, 17), 1, 7)
    c.line([(47, 47), (44, 53)], 1.8, 7)
    c.line([(75, 47), (78, 53)], 1.8, 7)
    c.rr((36, 52, 90, 55), 1.5, 7)
    c.rr((6, 7.5, 94, 10.5), 1.5, 10)
    c.ell((0.5, 18, 11, 28.5), 10)
    L.append(c)

    c = Chibi("fighter", 104, 40, 26.5)
    c.poly([(4, 26), (22, 26), (18, 32), (2, 32)], 7)
    c.poly([(8, 18), (14, 2), (24, 2), (36, 18)], 3)
    c.poly([(10, 15), (12.5, 9), (27.5, 9), (31.5, 15)], 4)
    c.poly([(8, 18), (70, 16), (103, 25), (70, 30.5), (8, 30.5)], 1)
    c.shade_belly()
    c.rr((20, 18.4, 58, 20.4), 1, 9)
    c.set_visor((54, 7, 82, 24), 8)
    c.rr((46, 24, 58, 30), 2, 5)
    c.poly([(30, 28), (72, 28), (42, 38.5), (26, 38.5)], 7)
    c.rr((2.5, 20, 9, 28), 2, 8)
    L.append(c)

    c = Chibi("miltransport", 120, 56, 42.5)
    c.rr((4, 0.5, 34, 5.5), 2.5, 7)
    c.poly([(10, 24), (16, 3), (28, 3), (40, 24)], 3)
    c.poly([(11.5, 21), (13, 15), (32.5, 15), (35.5, 21)], 4)
    c.rr((10, 18, 117, 50), 15, 1)
    tailcut(c, 10, 50, 34, 38)
    c.shade_belly()
    c.rr((26, 20, 86, 22.6), 1.3, 9)
    c.windows(31, 58, 80, 6)
    c.set_visor((92, 21, 114, 36), 6.5)
    c.rr((42, 12, 88, 19), 3, 7)
    c.rr((48, 15, 68, 26), 5, 8)
    c.rr((70, 15, 88, 25), 5, 8)
    c.rr((46, 44, 80, 54), 4, 7)
    L.append(c)
    return L


CHIBI_ORDER = ["light", "turboprop", "bizjet", "narrow", "wide", "jumbo", "super", "heli", "fighter", "miltransport"]


# =====================================================================
# Dot-matrix font (5x7, from Adafruit GFX glcdfont.c, BSD licence)
# =====================================================================
def load_font():
    src = open(GLCDFONT, encoding="utf-8", errors="replace").read()
    body = src[src.index("{") + 1: src.index("};")]
    vals = [int(v, 16) for v in re.findall(r"0x[0-9A-Fa-f]{2}", body)]
    return vals[:256 * 5]


# =====================================================================
# Output
# =====================================================================
def main():
    os.makedirs(DESIGN_DIR, exist_ok=True)
    L = ["// Generated by tools/gen_assets.py - do not edit by hand.", "#pragma once", "#include <stdint.h>", ""]

    # ---- font: chars 32..127, 5 columns each, bit 0 = top row ----
    fv = load_font()
    L.append("// 5x7 font from Adafruit GFX (glcdfont.c, BSD licence), chars 32-127")
    L.append("static const uint8_t FONT5X7[96 * 5] = {\n%s\n};\n" %
             c_bytes(["0x%02X" % v for v in fv[32 * 5:128 * 5]], 20))

    # ---- plane mascots ----
    chibis = {c.name: c for c in build_chibis()}
    L.append("struct ChibiDef { const char *name; uint8_t w, h, vx, vy, vw, vh; const uint8_t *px; };")
    packed = {}
    for n in CHIBI_ORDER:
        c = chibis[n]
        data = c.finish()
        packed[n] = data
        L.append("static const uint8_t CHIBI_%s[] = {\n%s\n};" % (n.upper(), c_bytes(["0x%02X" % v for v in data], 24)))
    L.append("enum ChibiId { " + ", ".join("CH_" + n.upper() for n in CHIBI_ORDER) + ", CH_COUNT };")
    L.append("static const ChibiDef CHIBIS[CH_COUNT] = {")
    for n in CHIBI_ORDER:
        c = chibis[n]
        vx, vy, vx1, vy1 = c.visor
        L.append('  { "%s", %d, %d, %d, %d, %d, %d, CHIBI_%s },' % (n, c.w, c.h, round(vx), round(vy),
                                                                    round(vx1 - vx), round(vy1 - vy), n.upper()))
    L.append("};\n")

    # ---- airlines ----
    L.append("struct AirlineDef { char icao[4]; char iata[3]; const char *name; uint16_t color, accent; bool cargo; const uint16_t *logo; };")
    tiles = []
    for icao, iata, name, col, acc, cargo in AIRLINES:
        tile, real = logo_tile(icao)
        tiles.append((icao, name, tile, real))
        vals = ["0x%04X" % rgb565(tile.getpixel((x, y))) for y in range(32) for x in range(32)]
        L.append("static const uint16_t LOGO_%s[1024] = {\n%s\n};" % (icao, c_bytes(vals, 16)))
    L.append("static const AirlineDef AIRLINES[] = {")
    for icao, iata, name, col, acc, cargo in AIRLINES:
        L.append('  { "%s", "%s", "%s", 0x%04X, 0x%04X, %s, LOGO_%s },' %
                 (icao, iata, name, rgb565(hexc(col)), rgb565(hexc(acc)), "true" if cargo else "false", icao))
    L.append("};")
    L.append("static const int AIRLINE_COUNT = sizeof(AIRLINES) / sizeof(AIRLINES[0]);")
    L.append("struct AirlineAlias { char from[4], to[4]; };")
    L.append("static const AirlineAlias AIRLINE_ALIASES[] = {")
    for a, b in ALIASES.items():
        L.append('  { "%s", "%s" },' % (a, b))
    L.append("};")
    with open(OUT_H, "w", newline="\n") as f:
        f.write("\n".join(L) + "\n")

    # ---- preview: logos ----
    cols = 12
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * 84 + 16, rows * 100 + 16), (14, 14, 16))
    d = ImageDraw.Draw(sheet)
    for i, (icao, name, tile, real) in enumerate(tiles):
        x, y = 16 + (i % cols) * 84, 16 + (i // cols) * 100
        sheet.paste(tile.resize((64, 64), Image.NEAREST), (x, y))
        d.text((x, y + 68), icao + ("" if real else " *"), fill=(200, 200, 200), font=font(11))
    sheet.save(os.path.join(DESIGN_DIR, "airline_logos.png"))

    # ---- preview: mascots on day and night sky, with eyes in the visor ----
    pal_day = {1: (247, 247, 242), 2: (214, 218, 228), 3: (26, 31, 113), 4: (255, 255, 255), 5: (42, 51, 80),
               6: (21, 23, 31), 7: (200, 205, 214), 8: (178, 184, 198), 9: (255, 255, 255), 10: (140, 147, 163),
               11: (27, 29, 42)}
    pal_night = dict(pal_day)
    pal_night.update({1: (58, 64, 96), 2: (44, 49, 80), 3: (40, 44, 100), 4: (90, 96, 130), 5: (255, 217, 138),
                      7: (52, 58, 88), 8: (46, 52, 80), 9: (74, 81, 117)})
    Z = 3
    W = sum(chibis[n].w for n in CHIBI_ORDER[:5]) * Z + 120
    H = 2 * (62 * Z + 20) * 2 + 20
    sheet = Image.new("RGB", (W, H), (14, 14, 16))
    for half, (sky, pal) in enumerate((((120, 180, 235), pal_day), ((14, 20, 48), pal_night))):
        for i, n in enumerate(CHIBI_ORDER):
            c = chibis[n]
            row, col = i // 5, i % 5
            ox = 20 + sum(chibis[m].w for m in CHIBI_ORDER[row * 5:row * 5 + col]) * Z + col * 20
            oy = 20 + half * 2 * (62 * Z + 20) + row * (62 * Z + 20)
            cell = Image.new("RGB", (c.w * Z, c.h * Z), sky)
            cp = cell.load()
            data = packed[n]
            for y in range(c.h):
                for x in range(c.w):
                    v = data[y * c.w + x]
                    idx, a = v >> 4, (v & 15) / 15
                    if not a:
                        continue
                    col_ = pal[idx]
                    mix = tuple(int(sky[k] * (1 - a) + col_[k] * a) for k in range(3))
                    for yy in range(Z):
                        for xx in range(Z):
                            cp[x * Z + xx, y * Z + yy] = mix
            # eyes in the visor
            vx, vy, vx1, vy1 = c.visor
            dd = ImageDraw.Draw(cell)
            ew, eh = (vx1 - vx) * 0.24, (vy1 - vy) * 0.62
            for k in (-1, 1):
                ex = (vx + vx1) / 2 + k * (vx1 - vx) * 0.2
                ey = (vy + vy1) / 2
                dd.rounded_rectangle([(ex - ew / 2) * Z, (ey - eh / 2) * Z, (ex + ew / 2) * Z, (ey + eh / 2) * Z],
                                     radius=ew * Z / 2, fill=(255, 255, 255))
            sheet.paste(cell, (ox, oy))
    sheet.save(os.path.join(DESIGN_DIR, "plane_mascots.png"))
    print("assets.h: %d mascots, %d airlines (%d real logos), font ok" %
          (len(CHIBI_ORDER), len(AIRLINES), sum(1 for t in tiles if t[3])))


if __name__ == "__main__":
    main()
