"""Airline table and drawn fallback badges (used by gen_assets.py)."""
import math, os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOGO_DIR = os.path.join(ROOT, "assets", "airline_logos")
FONT_BOLD = "C:/Windows/Fonts/arialbd.ttf"


def font(size):
    return ImageFont.truetype(FONT_BOLD, size) if os.path.exists(FONT_BOLD) else ImageFont.load_default()


def hexc(s):
    s = s.lstrip("#")
    return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))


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


