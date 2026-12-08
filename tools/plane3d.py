"""
Tiny software 3D renderer for the B-roll planes (numpy).

Builds an aircraft from parametric surfaces, rasterises it into a G-buffer
(position, normal, part) and classifies every pixel into a material and a
light level. The device then colours it at runtime (airline livery, time of
day), so one render serves every airline.

  material (0-15): see MAT_* below
  shade    (0-4) : 0 deep shadow .. 3 lit .. 4 warm highlight
"""
import math
import numpy as np

# parts
FUS, WING, HSTAB, FIN, NAC, INTAKE, PYLON, WLET, PROP, CANOPY = range(1, 11)
# materials
MAT_NONE, MAT_BODY, MAT_BELLY, MAT_TAIL, MAT_ACCENT, MAT_WINDOW, MAT_COCKPIT, MAT_WING, MAT_ENGINE, MAT_LIP, \
    MAT_INTAKE, MAT_OUTLINE, MAT_GLINT, MAT_RIM, MAT_PROP = range(15)

FAMILIES = {
    # radius, y-stretch, engines (z positions), engine radius, wing chord, hump, two decks, high wing, rear engines, T-tail
    "narrow":    dict(R=2.0, ys=1.04, eng=[6.1], er=1.08, chord=7.0, span=16.8),
    "wide":      dict(R=2.5, ys=1.04, eng=[7.0], er=1.45, chord=8.4, span=18.5),
    "jumbo":     dict(R=2.45, ys=1.06, eng=[5.6, 10.4], er=1.15, chord=8.4, span=18.5, hump=True),
    "super":     dict(R=2.75, ys=1.28, eng=[5.9, 10.6], er=1.2, chord=9.0, span=19.0, decks=2),
    "turboprop": dict(R=1.75, ys=1.04, eng=[4.6], er=0.75, chord=4.6, span=15.5, high=True, ttail=True, prop=True),
    "bizjet":    dict(R=1.45, ys=1.04, eng=[], er=0.75, chord=4.8, span=12.5, rear=True, ttail=True),
    # Cessna-like: high straight wing, propeller on the nose, slim tail boom
    "light":     dict(R=1.55, ys=1.12, eng=[], er=0.6, chord=3.8, span=10.5, high=True, noseprop=True, scale=1.5,
                      nose0=8.6, nosel=3.0, nosep=1.4, tail0=2.0, taill=14.0, tailr=0.22, rise=0.42,
                      win=(4.6, 8.0, 1.15, 0.62), ck=(8.2, 10.2), wingx=5.6, fin=0.8),
    # delta-wing jet: pointed nose, bubble canopy, side intakes, no windows
    "fighter":   dict(R=1.3, ys=1.0, eng=[], er=0.55, chord=11.5, span=8.8, nowin=True, nowlet=True, scale=1.6,
                      nose0=4.0, nosel=8.6, ogive=True, tail0=-7.0, taill=4.0, tailr=0.95, rise=0.0, tailp=1.0,
                      wing=dict(xle0=3.4, xle1=-8.2, c0=11.6, c1=1.0, y0=-0.35, y1=-0.15, t0=0.45, t1=0.12),
                      nohs=True, fin=1.1, canopy=2.6, nozzle=True,
                      nacelles=[(5.4, -0.45, 1.45, 0.55, 9.5)]),
    # C-130-like: wide body, high wing, four propellers, T-tail, upswept rear
    "miltrans":  dict(R=2.35, ys=1.0, eng=[5.2, 10.2], er=0.8, chord=5.8, span=19.0, high=True, ttail=True, prop=True,
                      nowin=True, tail0=-8.0, taill=12.0, tailr=0.45, rise=1.25, wingx=3.0),
    # C-17 / IL-76-like: high swept wing with four jets hanging below, T-tail, upswept rear
    "miljet":    dict(R=2.6, ys=1.0, eng=[], er=1.0, chord=7.2, span=19.5, high=True, ttail=True, nowin=True,
                      tail0=-8.0, taill=12.0, tailr=0.5, rise=1.3, wingx=2.4, wing=dict(xle1=-3.6, c1=2.4),
                      nacelles=[(6.6, 0.75, 5.8, 1.0, 5.4), (5.0, 1.05, 10.0, 0.95, 5.2)], npylon=True),
    # helicopter: own build, see build_heli()
    "heli":      dict(R=2.1, ys=1.1, heli=True, scale=1.45),
}
FAMILY_OF_KIND = {"light": "light", "fighter": "fighter", "mil": "miltrans", "heli": "heli"}


class Mesh:
    def __init__(self):
        self.V, self.N, self.T, self.P = [], [], [], []
        self.nv = 0

    def grid(self, P, part):
        P = np.asarray(P, dtype=np.float64)
        nu, nv = P.shape[0], P.shape[1]
        n = np.cross(np.gradient(P, axis=0), np.gradient(P, axis=1))
        n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9)
        idx = np.arange(nu * nv).reshape(nu, nv) + self.nv
        a, b, c, d = idx[:-1, :-1], idx[1:, :-1], idx[1:, 1:], idx[:-1, 1:]
        T = np.concatenate([np.stack([a, b, c], -1).reshape(-1, 3), np.stack([a, c, d], -1).reshape(-1, 3)])
        self.V.append(P.reshape(-1, 3)); self.N.append(n.reshape(-1, 3)); self.T.append(T)
        self.P.append(np.full(len(T), part, np.int16))
        self.nv += nu * nv

    def build(self):
        return tuple(np.concatenate(x) for x in (self.V, self.N, self.T, self.P))


def foil(u):
    return 2.6 * math.sqrt(max(u, 0.0)) * (1 - u)


def surface(m, part, s_n, u_n, f, mirror=True):
    for zs in ((1, -1) if mirror else (1,)):
        for side in (1, -1):
            P = np.zeros((s_n, u_n, 3))
            for i in range(s_n):
                for j in range(u_n):
                    p = f(i / (s_n - 1), j / (u_n - 1), side)
                    P[i, j] = (p[0], p[1], p[2] * zs)
            m.grid(P, part)


def disc(m, part, c, r, normal_axis, n=40, rings=8):
    """Flat disc (propeller blur, rotor, nozzle)."""
    th = np.linspace(0, 2 * math.pi, n)
    rr = np.linspace(0, r, rings)
    P = np.zeros((rings, n, 3))
    for i, q in enumerate(rr):
        a, b = q * np.cos(th), q * np.sin(th)
        if normal_axis == 0: P[i, :, 0], P[i, :, 1], P[i, :, 2] = c[0], c[1] + b, c[2] + a
        elif normal_axis == 1: P[i, :, 0], P[i, :, 1], P[i, :, 2] = c[0] + a, c[1], c[2] + b
        else: P[i, :, 0], P[i, :, 1], P[i, :, 2] = c[0] + a, c[1] + b, c[2]
    m.grid(P, part)


def tube(m, part, x0, x1, y, z, r, n=12, rise=0.0):
    th = np.linspace(0, 2 * math.pi, n)
    xs = np.linspace(x0, x1, 6)
    P = np.zeros((len(xs), n, 3))
    for i, x in enumerate(xs):
        t = i / (len(xs) - 1)
        P[i, :, 0] = x
        P[i, :, 1] = y + rise * t + r * np.sin(th)
        P[i, :, 2] = z + r * np.cos(th)
    m.grid(P, part)


def build_heli(F):
    R, ys = F["R"], F["ys"]
    m = Mesh()

    def profile(x):
        if x > 4.0:                                   # rounded glass nose
            t = min(1.0, (x - 4.0) / 5.2)
            return R * max(0.0, 1 - t ** 2.2) ** 0.5, -0.35 * t * R
        if x < -2.5:                                  # into the tail boom
            t = min(1.0, (-2.5 - x) / 5.0)
            r = R - (R - 0.5) * (1 - (1 - t) ** 2)
            boom = max(0.0, (-7.5 - x) / 12.5)
            return (r if x > -7.5 else 0.5 - 0.2 * boom), 0.55 * (R - min(r, R)) + 0.9 * boom
        return R, 0.0

    xs = np.concatenate([np.linspace(-20.0, -7.5, 18), np.linspace(-7.5, -2.5, 12)[1:], np.linspace(-2.5, 4.0, 14)[1:],
                         np.linspace(4.0, 9.2, 24)[1:]])
    th = np.linspace(0, 2 * math.pi, 64)
    P = np.zeros((len(xs), len(th), 3))
    for i, x in enumerate(xs):
        r, yc = profile(x)
        s = np.sin(th)
        P[i, :, 0] = x
        P[i, :, 1] = yc + r * ys * (s if x > -7.5 else s) + (0.35 * R * np.clip(s, 0, 1) if -3.5 < x < 3.0 else 0)
        P[i, :, 2] = r * np.cos(th) * (1.0 if x < -7.5 else 0.92)
    m.grid(P, FUS)
    top = R * ys * 1.35
    tube(m, NAC, -3.4, 2.6, top - 0.1, 0.0, 0.85, n=24)     # engine housing on the roof
    tube(m, PYLON, 0.2, 0.2001, top + 0.7, 0.0, 0.25)       # mast (tiny)
    disc(m, PROP, (0.3, top + 1.0, 0.0), 11.5, 1, n=64, rings=10)   # main rotor blur
    # tail fin and tail rotor
    for side in (1, -1):
        P = np.zeros((8, 6, 3))
        for i in range(8):
            s_ = i / 7
            y = 1.0 + 3.2 * s_
            xle = -17.6 - 1.6 * s_
            c = 2.6 - 1.0 * s_
            for j in range(6):
                u = j / 5
                P[i, j] = (xle - u * c, y, side * 0.12 * foil(u))
        m.grid(P, FIN)
    disc(m, PROP, (-19.2, 3.4, 0.45), 2.4, 2, n=32, rings=5)
    # small tail stabiliser
    def hstab(s_, u, side):
        th_ = 0.15 * foil(u)
        return (-15.6 - u * 1.8, 1.0 + (th_ if side > 0 else -th_), 0.4 + 2.2 * s_)
    surface(m, HSTAB, 5, 5, hstab)
    # skids
    for zs in (1, -1):
        tube(m, PYLON, -4.2, 4.8, -R * ys - 1.3, 1.55 * zs, 0.16, rise=0.0)
        for xs_ in (-2.4, 2.6):
            P = np.zeros((2, 8, 3)); thq = np.linspace(0, 2 * math.pi, 8)
            for i, (yy, zz) in enumerate(((-R * ys * 0.7, 0.9 * zs), (-R * ys - 1.3, 1.55 * zs))):
                P[i, :, 0] = xs_ + 0.12 * np.cos(thq); P[i, :, 1] = yy; P[i, :, 2] = zz + 0.12 * np.sin(thq)
            m.grid(P, PYLON)
    return m.build(), F


def build(family="narrow"):
    F = FAMILIES[family]
    if F.get("heli"):
        return build_heli(F)
    R, ys = F["R"], F["ys"]
    m = Mesh()
    nose0, nosel, nosep = F.get("nose0", 13.0), F.get("nosel", 7.2), F.get("nosep", 2.1)
    tail0, taill, tailr, rise = F.get("tail0", -11.0), F.get("taill", 9.0), F.get("tailr", 0.32), F.get("rise", 0.86)
    tailp = F.get("tailp", 1.25)

    def profile(x):
        if x > nose0:
            t = min(1.0, (x - nose0) / nosel)
            if F.get("ogive"):
                return R * max(0.0, 1 - t) ** 0.72, -0.1 * t * R / 2
            return R * max(0.0, 1 - t ** nosep) ** 0.5, -0.28 * t * R / 2
        if x < tail0:
            t = min(1.0, (tail0 - x) / taill)
            r = R - (R - tailr) * t ** tailp
            return r, rise * (R - r) * ys
        return R, 0.0

    nose_end = nose0 + nosel
    xs = np.concatenate([np.linspace(tail0 - taill, tail0, 26), np.linspace(tail0, nose0, 44)[1:],
                         np.linspace(nose0, nose_end, 34)[1:]])
    th = np.linspace(0, 2 * math.pi, 72)
    P = np.zeros((len(xs), len(th), 3))
    for i, x in enumerate(xs):
        r, yc = profile(x)
        hump = 0.0
        if F.get("hump"):
            u = (x - 1.0) / 4.0
            hump = 1.25 * (0 if u < 0 else min(1, u) ** 0.6) * (1 if x < 15.5 else max(0, 1 - (x - 15.5) / 2.6))
        s = np.sin(th)
        P[i, :, 0] = x
        P[i, :, 1] = yc + r * ys * s + hump * np.clip(s, 0, 1) ** 1.6
        P[i, :, 2] = r * np.cos(th)
    m.grid(P, FUS)

    chord, span = F["chord"], F["span"]
    high = F.get("high", False)
    sweep = 0.35 if high else 1.0
    wy0, wy1 = ((R * 0.95, R * 0.95 + 0.2) if high else (-R * 0.58, 0.35))
    wx = F.get("wingx", 0.0)
    W = dict(xle0=2.6 + wx, xle1=2.6 + wx - 9.8 * sweep, c0=chord, c1=chord * 0.26, y0=wy0, y1=wy1, t0=0.62, t1=0.16)
    W.update(F.get("wing", {}))
    if F.get("light_wing", False) or family == "light":
        W.update(xle1=W["xle0"] - 0.6, c1=chord * 0.8)          # straight, almost rectangular wing

    def wing(s, u, side):
        xle = W["xle0"] + (W["xle1"] - W["xle0"]) * s
        c = W["c0"] + (W["c1"] - W["c0"]) * s
        z = R * 0.85 + (span - R * 0.85) * s
        y = W["y0"] + (W["y1"] - W["y0"]) * s
        t = W["t0"] + (W["t1"] - W["t0"]) * s
        th_ = t * foil(u)
        return (xle - u * c, y + (th_ * 0.62 if side > 0 else -th_ * 0.38), z)
    surface(m, WING, 18, 12, wing)
    if not high and not F.get("nowlet"):
        def winglet(s, u, side):
            return (-9.8 * sweep + 2.6 - 0.3 * s - u * (chord * 0.26 - 0.9 * s), wy1 + 2.3 * s, span + 0.25 * s + (0.05 if side > 0 else -0.05))
        surface(m, WLET, 6, 6, winglet)

    ttail = F.get("ttail", False)
    finS = F.get("fin", 1.0)
    fin_top = 8.8 * (R / 2.0) ** 0.6 * finS + (1.3 * R / 2.0) * (1 - finS)
    tail_end = tail0 - taill
    tx = tail_end + 20.0                               # tail surfaces follow the tail end
    fin_shift = rise * (R - tailr) * ys * 0.6 if family in ("light", "miltrans", "miljet") else 0.0
    HS = dict(dx=0.0, scale=1.0, y=None)
    HS.update(F.get("hs", {}))

    def hstab(s, u, side):
        xle = -14.2 + tx + HS["dx"] + (-17.9 + 14.2) * s + (-3.4 if ttail else 0)
        c = (3.8 + (1.3 - 3.8) * s) * HS["scale"]
        z = 0.5 + (6.3 - 0.5) * s * (R / 2.0) ** 0.5 * HS["scale"]
        y0_ = HS["y"] if HS["y"] is not None else (fin_top + 0.1 + fin_shift if ttail else 0.95 * R / 2.0)
        if HS["y"] is None and not ttail:
            y0_ += rise * (R - tailr) * ys * 0.55 if family in ("light", "miltrans", "miljet") else 0.0
        y = y0_ + 0.45 * s
        t = 0.32 + (0.1 - 0.32) * s
        th_ = t * foil(u)
        return (xle - u * c, y + (th_ * 0.5 if side > 0 else -th_ * 0.5), z)
    if not F.get("nohs"):
        surface(m, HSTAB, 10, 8, hstab)

    fin_y0 = 1.3 * R / 2.0 + fin_shift
    for side in (1, -1):
        P = np.zeros((14, 10, 3))
        for i in range(14):
            s = i / 13
            y = fin_y0 + (fin_top + (fin_y0 - 1.3 * R / 2.0) - fin_y0) * s
            xle = -11.3 + tx + (-18.2 + 11.3) * s ** 0.9
            c = 6.6 + (2.6 if ttail else 2.1) * s - 6.6 * s
            t = 0.34 + (0.09 - 0.34) * s
            for j in range(10):
                u = j / 9
                P[i, j] = (xle - u * c, y, side * t * foil(u) * 0.5)
        m.grid(P, FIN)

    er = F["er"]
    th2 = np.linspace(0, 2 * math.pi, 40)
    nacelles = []
    for ze in F["eng"]:
        for zs in (1, -1):
            if high:
                nacelles.append((2.2 + wx, R * 0.75, ze * zs, er, 4.6, True))
            else:
                ye = wy0 + (wy1 - wy0) * ((ze - R * 0.85) / (span - R * 0.85)) - er * 1.35
                xf = 2.6 - 9.8 * sweep * ((ze - R * 0.85) / (span - R * 0.85)) + 3.6
                nacelles.append((xf, ye, ze * zs, er, 5.8 * er / 1.08, False))
    if F.get("rear"):
        for zs in (1, -1):
            nacelles.append((-6.5, R * 0.55, (R + 0.95) * zs, er, 4.4, False))
    for xf, ye, ze, er_, ln in F.get("nacelles", []):
        for zs in (1, -1):
            nacelles.append((xf, ye, ze * zs, er_, ln, False))
    for xf, ye, ze, er_, ln, prop in nacelles:
        xe = np.linspace(xf - ln, xf, 22)
        P = np.zeros((len(xe), len(th2), 3))
        for i, x in enumerate(xe):
            u = (x - (xf - ln)) / ln
            r = er_ * (0.58 + 0.42 * math.sin(min(1, u * 1.25) * math.pi / 2)) - er_ * 0.06 * max(0, (u - 0.85) / 0.15)
            if prop:
                r = er_ * (0.5 + 0.5 * math.sin(min(1, u * 1.6) * math.pi / 2)) * (1 - 0.6 * max(0, (u - 0.8) / 0.2))
            P[i, :, 0] = x
            P[i, :, 1] = ye + r * np.sin(th2)
            P[i, :, 2] = ze + r * np.cos(th2)
        m.grid(P, NAC)
        rr = np.linspace(0, er_ * (3.4 if prop else 0.93), 8)
        P = np.zeros((len(rr), len(th2), 3))
        for i, r in enumerate(rr):
            P[i, :, 0] = xf + (0.25 if prop else -0.3)
            P[i, :, 1] = ye + r * np.sin(th2)
            P[i, :, 2] = ze + r * np.cos(th2)
        m.grid(P, PROP if prop else INTAKE)
        if not prop and not F.get("rear") and (not F.get("nacelles") or F.get("npylon")):
            under = W["y0"] - 0.15 if F.get("npylon") else wy0 + 0.2
            P = np.zeros((6, 2, 3))
            for i in range(6):
                x = xf - ln * 0.75 + i * 0.75
                P[i, 0] = (x, ye + er_ * 0.85, ze)
                P[i, 1] = (x - 0.5, under, ze * 0.98)
            m.grid(P, PYLON)

    if F.get("noseprop"):
        _, yc = profile(nose_end)
        tube(m, NAC, nose_end - 0.4, nose_end + 0.9, yc, 0.0, 0.42, n=16)    # spinner
        disc(m, PROP, (nose_end + 0.5, yc, 0.0), 3.3, 0)
    if F.get("canopy"):
        thc = np.linspace(0, math.pi, 24)
        xc = np.linspace(-1, 1, 20)
        P = np.zeros((len(xc), len(thc), 3))
        for i, q in enumerate(xc):
            w = max(0.0, 1 - q * q) ** 0.5
            P[i, :, 0] = F["canopy"] + 3.4 * q
            P[i, :, 1] = R * ys * 0.62 + 1.0 * w * np.sin(thc)
            P[i, :, 2] = 0.78 * w * np.cos(thc)
        m.grid(P, CANOPY)
    if F.get("nozzle"):
        disc(m, INTAKE, (tail_end - 0.05, 0.0, 0.0), tailr * 0.92, 0)
    return m.build(), F


def rot_x(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def look_at(eye, target, up=(0, 1, 0)):
    eye, target, up = map(lambda v: np.asarray(v, float), (eye, target, up))
    f = target - eye
    f /= np.linalg.norm(f)
    r = np.cross(f, up)
    r /= np.linalg.norm(r)
    u = np.cross(r, f)
    return np.stack([r, u, -f]), eye


def rasterise(mesh, W, H, eye, target, fov_deg, model_rot=None):
    V, N, T, Pt = mesh
    Rm = model_rot if model_rot is not None else np.eye(3)
    Vw, Nw = V @ Rm.T, N @ Rm.T
    M, e = look_at(eye, target)
    Vc = (Vw - e) @ M.T
    f = (H / 2) / math.tan(math.radians(fov_deg) / 2)
    zc = -Vc[:, 2]
    iw = 1.0 / np.maximum(zc, 1e-3)
    sx = W / 2 + Vc[:, 0] * f * iw
    sy = H / 2 - Vc[:, 1] * f * iw
    zbuf = np.zeros((H, W), np.float32)
    gpos = np.zeros((H, W, 3), np.float32)
    gnrm = np.zeros((H, W, 3), np.float32)
    gpart = np.zeros((H, W), np.int16)
    attr = np.concatenate([V, Nw], 1) * iw[:, None]
    for t, part in zip(T, Pt):
        i0, i1, i2 = t
        if min(zc[i0], zc[i1], zc[i2]) < 0.05:
            continue
        x0, y0, x1, y1, x2, y2 = sx[i0], sy[i0], sx[i1], sy[i1], sx[i2], sy[i2]
        minx, maxx = max(0, int(math.floor(min(x0, x1, x2)))), min(W - 1, int(math.ceil(max(x0, x1, x2))))
        miny, maxy = max(0, int(math.floor(min(y0, y1, y2)))), min(H - 1, int(math.ceil(max(y0, y1, y2))))
        if minx > maxx or miny > maxy:
            continue
        area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if abs(area) < 1e-8:
            continue
        X, Y = np.meshgrid(np.arange(minx, maxx + 1) + 0.5, np.arange(miny, maxy + 1) + 0.5)
        w0 = ((x1 - X) * (y2 - Y) - (x2 - X) * (y1 - Y)) / area
        w1 = ((x2 - X) * (y0 - Y) - (x0 - X) * (y2 - Y)) / area
        w2 = 1 - w0 - w1
        inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
        if not inside.any():
            continue
        iwp = w0 * iw[i0] + w1 * iw[i1] + w2 * iw[i2]
        zsub = zbuf[miny:maxy + 1, minx:maxx + 1]
        msk = inside & (iwp > zsub)
        if not msk.any():
            continue
        zsub[msk] = iwp[msk]
        a = (w0[..., None] * attr[i0] + w1[..., None] * attr[i1] + w2[..., None] * attr[i2]) / iwp[..., None]
        gpos[miny:maxy + 1, minx:maxx + 1][msk] = a[msk][:, :3]
        gnrm[miny:maxy + 1, minx:maxx + 1][msk] = a[msk][:, 3:]
        gpart[miny:maxy + 1, minx:maxx + 1][msk] = part
    ys_, xs_ = np.mgrid[0:H, 0:W]
    dirc = np.stack([(xs_ + 0.5 - W / 2) / f, -(ys_ + 0.5 - H / 2) / f, -np.ones((H, W))], -1)
    vdir = -(dirc @ M)
    vdir /= np.linalg.norm(vdir, axis=2, keepdims=True)
    return gpos, gnrm, gpart, vdir


BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0


def classify(gpos, gnrm, gpart, vdir, F, sun=(-0.3, 0.75, -0.6), dither=0.3):
    """Material + light level per pixel."""
    H, W = gpart.shape
    cov = gpart > 0
    n = gnrm / np.maximum(np.linalg.norm(gnrm, axis=2, keepdims=True), 1e-6)
    facing = (n * vdir).sum(2)
    n[facing < 0] *= -1
    x, y, z = gpos[..., 0], gpos[..., 1], gpos[..., 2]
    R = F["R"]
    mat = np.zeros((H, W), np.uint8)
    fm = gpart == FUS
    mat[fm] = MAT_BODY
    ny0 = gnrm[..., 1] / np.maximum(np.linalg.norm(gnrm, axis=2), 1e-6)
    mat[fm & (ny0 < -0.42)] = MAT_BELLY
    if not F.get("heli"):
        tx = F.get("tail0", -11.0) - F.get("taill", 9.0) + 20.0
        mat[fm & (x < -12.5 + tx) & (y > 0.2 * R / 2 + (x + 12.5 - tx) * -0.32 + F.get("rise", 0.86) * 0.0)] = MAT_TAIL
    rows = [(0.19, 0.39)] if F.get("decks", 1) == 1 else [(0.08, 0.24), (0.50, 0.66)]
    wx0, wx1, wpitch, wfrac = F.get("win", (-9.5, 12.2, 0.78, 0.34 / 0.78))
    for a, b in ([] if F.get("nowin") or F.get("heli") else rows):
        side = fm & (np.abs(z) > R * 0.62) & (y > R * a * 2) & (y < R * b * 2) & (x > wx0) & (x < wx1)
        mat[side & (np.mod(x + 20, wpitch) < wpitch * wfrac)] = MAT_WINDOW
    if F.get("hump"):
        up = fm & (np.abs(z) > R * 0.45) & (y > R * 1.15) & (y < R * 1.38) & (x > 6) & (x < 13)
        mat[up & (np.mod(x + 20, 0.78) < 0.34)] = MAT_WINDOW
    ck_y = (1.0 + (0.6 if F.get("hump") else 0) + (0.35 if F.get("decks", 1) > 1 else 0)) * R / 2.0
    cx0, cx1 = F.get("ck", (15.0, 16.9))
    if F.get("heli"):
        cock = fm & (x > 3.2) & (y > -0.55 * R - (x - 3.2) * 0.25)
        frame = (np.abs(z) < 0.16) | (np.abs(x - 6.3) < 0.12)
        mat[cock & ~frame] = MAT_COCKPIT
        side = fm & (np.abs(z) > R * 0.7) & (x > -1.8) & (x < 2.2) & (y > -0.1 * R) & (y < 0.75 * R)
        mat[side] = MAT_WINDOW
    elif not F.get("canopy"):
        cock = fm & (x > cx0) & (x < cx1) & (y > ck_y * 0.66 - (x - cx0) * 0.22) & (y < ck_y * 1.02 - (x - cx0) * 0.36) & (np.abs(z) > 0.18)
        frame = (np.mod(x - cx0, 0.62) < 0.07) | (np.abs(z) < 0.32)
        mat[cock & ~frame] = MAT_COCKPIT
    mat[gpart == CANOPY] = MAT_COCKPIT
    mat[(gpart == WING) | (gpart == HSTAB) | (gpart == PYLON)] = MAT_WING
    fin = (gpart == FIN) | (gpart == WLET)
    mat[fin] = MAT_TAIL
    if not F.get("heli"):
        tx = F.get("tail0", -11.0) - F.get("taill", 9.0) + 20.0
        mat[fin & (np.abs((y - 2.6) - (x + 14.5 - tx) * -0.95) < 0.75)] = MAT_ACCENT
    nm = gpart == NAC
    mat[nm] = MAT_ENGINE
    mat[(gpart == INTAKE)] = MAT_INTAKE
    mat[(gpart == PROP)] = MAT_PROP
    L = np.array(sun, float)
    L /= np.linalg.norm(L)
    ndl = np.clip((n * L).sum(2), 0, 1)
    hemi = n[..., 1] * 0.5 + 0.5
    light = 0.34 * hemi + 0.92 * ndl
    Bt = np.tile(BAYER, (H // 4 + 1, W // 4 + 1))[:H, :W]
    lv = np.clip(np.floor(np.clip(light, 0, 1.24) * 3 + (Bt - 0.5) * dither), 0, 4).astype(np.uint8)
    Hh = L + vdir
    Hh /= np.linalg.norm(Hh, axis=2, keepdims=True)
    spec = np.clip((n * Hh).sum(2), 0, 1) ** 60
    gl = cov & (spec > 0.22) & np.isin(mat, [MAT_BODY, MAT_BELLY, MAT_ENGINE, MAT_TAIL])
    rim = cov & ((1 - np.abs(facing)) ** 3 > 0.62) & ~gl
    mat[gl] = MAT_GLINT
    rim &= mat != MAT_WINDOW
    if F.get("noseprop") or F.get("heli"):           # keep rotor and nose-prop blur see-through
        rim &= mat != MAT_PROP
    mat[rim] = MAT_RIM
    mat[~cov] = MAT_NONE
    # outline ring
    M = mat > 0
    ring = np.zeros_like(M)
    ring[1:, :] |= M[:-1, :]; ring[:-1, :] |= M[1:, :]; ring[:, 1:] |= M[:, :-1]; ring[:, :-1] |= M[:, 1:]
    ring &= ~M
    mat[ring] = MAT_OUTLINE
    lv[ring] = 0
    lv[mat == MAT_NONE] = 0
    return mat, lv


HERO_VIEW = dict(eye=(15, -5.5, -27), target=(1.5, -0.6, 0), fov_deg=44, rot=-8)
SIDE_VIEW = dict(eye=(0, 3, -250), target=(0, 0.4, 0), fov_deg=9.5)


def render_family(family, W, H, view):
    mesh, F = build(family)
    if F.get("scale", 1.0) != 1.0:                    # small aircraft fill the frame like the airliners
        mesh = (mesh[0] * F["scale"],) + tuple(mesh[1:])
    rot = rot_x(math.radians(view.get("rot", 0)))
    g = rasterise(mesh, W, H, view["eye"], view["target"], view["fov_deg"], rot)
    gpos = g[0] / F.get("scale", 1.0)                 # material rules work in unscaled model units
    return classify(gpos, *g[1:], F, dither=view.get("dither", 0.3))
