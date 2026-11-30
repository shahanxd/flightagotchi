// ui_scene.h - the main screen as a small 2D scene.
//
// Each frame only the rectangles that changed are re-rendered. For each one,
// rows are built in the band buffer layer by layer - sky (or the panel), the
// plane mascot, the panel content, the flying eyes, particles - with alpha
// blending, then streamed to the display. Nothing ever flickers, and moving
// things cost only their own area.
#pragma once

// ================================================================
// Dot-matrix text (the 5x7 font drawn as round dots)
// ================================================================
static uint8_t dotMask[7][36];                 // [cell size][pixel] -> alpha 0..32

void buildDotMasks() {
  for (int c = 1; c <= 6; c++) {
    float r = c <= 2 ? c * 0.62f : c * 0.45f, m = c / 2.0f;
    for (int y = 0; y < c; y++)
      for (int x = 0; x < c; x++) {
        int n = 0;
        for (int j = 0; j < 4; j++)
          for (int i = 0; i < 4; i++) {
            float px = x + (i + 0.5f) / 4 - m, py = y + (j + 0.5f) / 4 - m;
            if (px * px + py * py <= r * r) n++;
          }
        dotMask[c][y * c + x] = n * 2;
      }
  }
}

int dotWidth(const char *s, int c) { int n = strlen(s); return n ? n * 6 * c - c : 0; }

void dotGlyph(Pen &p, int x, int y, char ch, int c, uint16_t col, int alpha) {
  int idx = (uint8_t)ch;
  if (idx < 32 || idx > 127) idx = '?';
  const uint8_t *g = FONT5X7 + (idx - 32) * 5;
  const uint8_t *m = dotMask[c];
  for (int i = 0; i < 5; i++) {
    uint8_t bits = g[i];
    for (int j = 0; j < 7; j++) {
      if (!(bits & (1 << j))) continue;
      int px = x + i * c, py = y + j * c;
      if (py + c <= p.oy || py >= p.oy + BAND_H) continue;
      for (int dy = 0; dy < c; dy++)
        for (int dx = 0; dx < c; dx++) {
          int a = m[dy * c + dx];
          if (a) p.blend(px + dx, py + dy, col, a * alpha >> 5);
        }
    }
  }
}

void dotText(Pen &p, int x, int y, const char *s, int c, uint16_t col, int alpha = 32) {
  if (y + 7 * c <= p.oy || y >= p.oy + BAND_H) return;
  for (; *s; s++, x += 6 * c) if (*s != ' ') dotGlyph(p, x, y, *s, c, col, alpha);
}
void dotTextR(Pen &p, int xr, int y, const char *s, int c, uint16_t col) { dotText(p, xr - dotWidth(s, c), y, s, c, col); }
void dotTextC(Pen &p, int xc, int y, const char *s, int c, uint16_t col) { dotText(p, xc - dotWidth(s, c) / 2, y, s, c, col); }

// Text with a soft shadow, for writing over the sky
void skyText(Pen &p, int x, int y, const char *s, int c, uint16_t col) {
  dotText(p, x + 2, y + 2, s, c, rgb565(0, 10, 40), 9);
  dotText(p, x + 1, y + 1, s, c, rgb565(0, 10, 40), 18);
  dotText(p, x, y, s, c, col);
}

// Split-flap effect: characters spin through random letters, settling left to right
void flapText(char *out, const char *target, uint32_t since, uint32_t now) {
  static const char *POOL = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
  int i = 0;
  for (; target[i]; i++) {
    uint32_t settle = 160 + i * 70;
    if (now - since >= settle || target[i] == ' ') out[i] = target[i];
    else out[i] = POOL[hash32((now / 55) * 31 + i * 977 + since) % 36];
  }
  out[i] = 0;
}

// ================================================================
// The plane mascot
// ================================================================
struct PlaneObj {
  bool on = false;
  int chibi = CH_NARROW;
  float cx = 0, cy = 0, scale = 1;
  int dir = 1;                                   // +1 flying right, -1 left
  uint16_t pal[12];
  bool lights = false, eyes = false;
  uint32_t t = 0;
};
PlaneObj plane, ghost;
const float PLANE_SPACING = 0.55f;               // eye spacing inside a visor

void setPlanePalette(PlaneObj &o, uint16_t tail, uint16_t acc, bool cargo, bool mil, bool night) {
  RGB body = mil ? RGB{ 150, 158, 132 } : RGB{ 247, 247, 242 };
  RGB belly = mil ? RGB{ 122, 130, 106 } : RGB{ 212, 217, 228 };
  RGB win = { 42, 51, 80 }, visor = { 21, 23, 31 }, wing = mil ? RGB{ 120, 128, 106 } : RGB{ 200, 205, 214 };
  RGB eng = mil ? RGB{ 104, 112, 92 } : RGB{ 178, 184, 198 }, hi = { 255, 255, 255 }, rotor = { 140, 147, 163 };
  RGB line = { 27, 29, 42 }, tl = from565(tail), ac = from565(acc);
  if (night) {
    body = mil ? RGB{ 52, 58, 50 } : RGB{ 58, 64, 96 };
    belly = scalec(body, 200);
    win = { 255, 217, 138 };
    visor = { 14, 15, 22 };
    wing = { 52, 58, 88 }; eng = { 46, 52, 80 }; hi = { 82, 90, 128 }; rotor = { 90, 96, 128 };
    line = { 10, 12, 20 };
    tl = scalec(tl, 130);
    ac = scalec(ac, 130);
  }
  if (cargo || mil) win = body;
  RGB p[12] = { {0,0,0}, body, belly, tl, ac, win, visor, wing, eng, hi, rotor, line };
  for (int i = 0; i < 12; i++) o.pal[i] = to565(p[i]);
  o.lights = night;
}

static inline float planeX0(const PlaneObj &o) { return o.cx - CHIBIS[o.chibi].w * o.scale / 2; }
static inline float planeY0(const PlaneObj &o) { return o.cy - CHIBIS[o.chibi].h * o.scale / 2; }

Rect planeRect(const PlaneObj &o) {
  if (!o.on) return { 0, 0, 0, 0 };
  const ChibiDef &c = CHIBIS[o.chibi];
  return mkRect((int)planeX0(o) - 2, (int)planeY0(o) - 2, (int)(c.w * o.scale) + 5, (int)(c.h * o.scale) + 5);
}

// The plane's visor (where the eyes sit) as an eyes view
EyesView visorView(const PlaneObj &o) {
  const ChibiDef &c = CHIBIS[o.chibi];
  float vx = o.dir > 0 ? c.vx : c.w - c.vx - c.vw;
  float cx = planeX0(o) + (vx + c.vw / 2.0f) * o.scale, cy = planeY0(o) + (c.vy + c.vh / 2.0f) * o.scale;
  float sw = (c.vw * o.scale * 0.80f) / (2 * 58 * PLANE_SPACING + 48), sh = (c.vh * o.scale * 0.80f) / 60;
  return { cx, cy, min(sw, sh) };
}
Rect visorRect(const PlaneObj &o) {
  const ChibiDef &c = CHIBIS[o.chibi];
  float vx = o.dir > 0 ? c.vx : c.w - c.vx - c.vw;
  return mkRect((int)(planeX0(o) + vx * o.scale), (int)(planeY0(o) + c.vy * o.scale), (int)(c.vw * o.scale) + 1, (int)(c.vh * o.scale) + 1);
}

void drawPlane(Pen &p, const PlaneObj &o, Rect clip) {
  if (!o.on) return;
  Rect r = clipR(clipR(planeRect(o), clip), { 0, (int16_t)p.oy, SCR_W, (int16_t)(p.oy + BAND_H) });
  if (r.empty()) return;
  const ChibiDef &c = CHIBIS[o.chibi];
  float inv = 1.0f / o.scale, x0 = planeX0(o), y0 = planeY0(o);
  bool spin = (o.t / 45) & 1;
  for (int y = r.y0; y < r.y1; y++) {
    int sy = (int)floorf((y + 0.5f - y0) * inv);
    if (sy < 0 || sy >= c.h) continue;
    uint16_t *row = p.buf() + (y - p.oy) * SCR_W;
    const uint8_t *src = c.px + sy * c.w;
    for (int x = r.x0; x < r.x1; x++) {
      int sx = (int)floorf((x + 0.5f - x0) * inv);
      if (sx < 0 || sx >= c.w) continue;
      if (o.dir < 0) sx = c.w - 1 - sx;
      uint8_t v = src[sx];
      int a = v & 15;
      if (!a) continue;
      int idx = v >> 4;
      if (idx == 10) a = spin ? a : a / 3;         // spinning rotor / propeller
      row[x] = blend565(row[x], o.pal[idx], a * 2 + (a >> 3));
    }
  }
  if (o.lights) {                                  // red beacon on top, white strobe on the tail
    int bx = (int)o.cx, by = (int)(y0 + 2 * o.scale);
    if ((o.t / 500) & 1) for (int k = 0; k < 4; k++) p.blend(bx + (k & 1), by + (k >> 1), rgb565(255, 50, 40), 32);
    int tx = (int)(o.dir > 0 ? x0 + 8 * o.scale : x0 + (c.w - 8) * o.scale), ty = (int)(y0 + 3 * o.scale);
    if (o.t % 1300 < 110) for (int k = 0; k < 4; k++) p.blend(tx + (k & 1), ty + (k >> 1), C_WHITE, 32);
  }
  if (o.eyes) drawEyes(p, visorView(o), clipR(clip, visorRect(o)));   // eyes never spill out of the visor
}

// ================================================================
// The eyes travelling between the panel and a plane
// ================================================================
struct Dock {                                    // a face plate: where the eyes live
  float cx, cy, w, h, r, scale, spacing;
};
struct EyesFlight {
  bool on = false;
  uint32_t t0 = 0, ms = 600;
  Dock a, b;
  bool bounce = false;
} flight;

// panel home of the eyes
const Dock PANEL_DOCK = { 160, PANEL_Y + 44, 182, 76, 26, 1.0f, 1.0f };

Dock planeDock(const PlaneObj &o) {
  Rect v = visorRect(o);
  EyesView e = visorView(o);
  return { e.cx, e.cy, (float)v.w(), (float)v.h(), min(v.w(), v.h()) / 2.2f, e.scale, PLANE_SPACING };
}

Dock flightNow(uint32_t now) {
  float u = clampf((now - flight.t0) / (float)flight.ms, 0, 1);
  float e = easeInOut(u);
  Dock d;
  d.cx = lerpf(flight.a.cx, flight.b.cx, e);
  d.cy = lerpf(flight.a.cy, flight.b.cy, e) - sinf(PI * u) * 22;     // a little arc
  if (flight.bounce && u > 0.7f) d.cy += sinf((u - 0.7f) / 0.3f * PI) * -6;
  d.w = lerpf(flight.a.w, flight.b.w, e);
  d.h = lerpf(flight.a.h, flight.b.h, e);
  d.r = lerpf(flight.a.r, flight.b.r, e);
  d.scale = lerpf(flight.a.scale, flight.b.scale, e);
  d.spacing = lerpf(flight.a.spacing, flight.b.spacing, e);
  return d;
}

Rect dockRect(const Dock &d) { return mkRect((int)(d.cx - d.w / 2) - 2, (int)(d.cy - d.h / 2) - 2, (int)d.w + 5, (int)d.h + 5); }

void drawPlate(Pen &p, const Dock &d, bool edge) {
  int x = (int)(d.cx - d.w / 2), y = (int)(d.cy - d.h / 2), w = (int)d.w, h = (int)d.h, r = (int)min(d.r, min(d.w, d.h) / 2 - 1);
  p.rrect(x, y, w, h, r, C_PLATE);
  if (edge) p.frame(x, y, w, h, r, C_PLATE_EDGE);
}

// ================================================================
// Particles (sparkles, hearts, notes, confetti, puffs)
// ================================================================
enum PType : uint8_t { P_SPARK, P_HEART, P_NOTE, P_CONFETTI, P_PUFF };
struct Particle { float x, y, vx, vy; uint16_t age, life; uint8_t type; uint16_t col; };
const int PMAX = 30;
Particle parts[PMAX];
int nParts = 0;
Rect partsPrev = { 0, 0, 0, 0 };

void emit(uint8_t type, float x, float y, float vx, float vy, uint16_t life, uint16_t col) {
  if (nParts >= PMAX) return;
  parts[nParts++] = { x, y, vx, vy, 0, life, type, col };
}

static float frand(float a, float b) { return a + (b - a) * (esp_random() % 10000) / 10000.0f; }

void burst(float x, float y, int n, uint8_t type, const uint16_t *cols, int ncol, float speed, uint16_t life) {
  for (int i = 0; i < n; i++) {
    float ang = frand(0, 2 * PI), sp = frand(speed * 0.4f, speed);
    emit(type, x, y, cosf(ang) * sp, sinf(ang) * sp - (type == P_CONFETTI ? speed * 0.6f : 0), life + (esp_random() % 200),
         cols[i % ncol]);
  }
}

void updateParticles(float dt) {
  int k = 0;
  for (int i = 0; i < nParts; i++) {
    Particle &q = parts[i];
    q.age += (uint16_t)(dt * 1000);
    if (q.age >= q.life) continue;
    q.x += q.vx * dt;
    q.y += q.vy * dt;
    if (q.type == P_CONFETTI) q.vy += 140 * dt;
    if (q.type == P_HEART || q.type == P_NOTE) { q.vy -= 10 * dt; q.vx *= 0.98f; }
    if (q.type == P_SPARK || q.type == P_PUFF) { q.vx *= 0.92f; q.vy *= 0.92f; }
    parts[k++] = q;
  }
  nParts = k;
}

Rect particlesRect() {
  Rect r = { 0, 0, 0, 0 };
  for (int i = 0; i < nParts; i++) r = unite(r, mkRect((int)parts[i].x - 7, (int)parts[i].y - 7, 15, 15));
  return r;
}

void drawParticles(Pen &p, Rect clip) {
  for (int i = 0; i < nParts; i++) {
    const Particle &q = parts[i];
    int x = (int)q.x, y = (int)q.y;
    if (x < clip.x0 - 7 || x > clip.x1 + 7 || y < clip.y0 - 7 || y > clip.y1 + 7) continue;
    float life = 1 - q.age / (float)q.life;
    int a = (int)(32 * min(1.0f, life * 2.5f));
    auto put = [&](int px, int py, int aa) {
      if (px >= clip.x0 && px < clip.x1 && py >= clip.y0 && py < clip.y1) p.blend(px, py, q.col, aa);
    };
    switch (q.type) {
      case P_SPARK: {
        int s = life > 0.5f ? 3 : 2;
        for (int k = -s; k <= s; k++) { put(x + k, y, a * (s + 1 - abs(k)) / (s + 1)); put(x, y + k, a * (s + 1 - abs(k)) / (s + 1)); }
        put(x, y, a);
        break;
      }
      case P_HEART: {
        static const uint8_t H[5] = { 0x36, 0x7F, 0x7F, 0x3E, 0x1C };   // 7 wide
        for (int r = 0; r < 5; r++) for (int b = 0; b < 7; b++) if (H[r] & (0x40 >> b)) put(x - 3 + b, y - 2 + r, a);
        break;
      }
      case P_NOTE: {
        for (int r = 0; r < 6; r++) put(x + 2, y - 5 + r, a);
        put(x + 3, y - 5, a); put(x + 4, y - 4, a);
        for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 3; dx++) put(x + dx, y + dy, a);
        break;
      }
      case P_CONFETTI:
        put(x, y, a); put(x + 1, y, a); put(x, y + 1, a); put(x + 1, y + 1, a);
        break;
      case P_PUFF: {
        int rr = 2 + (int)((1 - life) * 6);
        for (int dy = -rr; dy <= rr; dy++)
          for (int dx = -rr; dx <= rr; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= rr * rr) put(x + dx, y + dy, a * 9 / 32);
          }
        break;
      }
    }
  }
}

// ================================================================
// Dirty rectangles
// ================================================================
const int DMAX = 14;
Rect dirtyList[DMAX];
int nDirty = 0;
const Rect MAIN_AREA = { 0, (int16_t)SKY_Y, SCR_W, SCR_H };

void markDirty(Rect r) {
  r = clipR(r, MAIN_AREA);
  if (r.empty()) return;
  for (bool merged = true; merged;) {              // merge with anything it touches
    merged = false;
    for (int i = 0; i < nDirty; i++)
      if (overlaps(dirtyList[i], r, 4)) {
        r = unite(r, dirtyList[i]);
        dirtyList[i] = dirtyList[--nDirty];
        merged = true;
        break;
      }
  }
  if (nDirty < DMAX) dirtyList[nDirty++] = r;
  else dirtyList[DMAX - 1] = unite(dirtyList[DMAX - 1], r);
}

// Panel rows below this line keep what is on screen (used by the "printing" reveal)
int revealY = 0;

// Provided by ui_screens.h
void drawSkyOverlay(Pen &p, Rect clip);
void drawPanel(Pen &p);
void drawPlaneTag(Pen &p, Rect clip);
void drawFlyingEyes(Pen &p, Rect clip);

// Renders one rectangle of the main screen (sky + panel) to the sink.
void renderScene(Sink &s, Rect r) {
  r = clipR(r, MAIN_AREA);
  if (revealY > 0 && r.y1 > PANEL_Y) r.y1 = max((int)r.y0, max(PANEL_Y, revealY));
  if (r.empty()) return;
  band.setTextWrap(false);
  uint16_t *buf = band.getBuffer();
  for (int by = r.y0; by < r.y1; by += BAND_H) {
    int bh = min(BAND_H, r.y1 - by);
    for (int k = 0; k < bh; k++) {
      int Y = by + k;
      uint16_t *row = buf + k * SCR_W;
      if (Y < PANEL_Y) for (int x = r.x0; x < r.x1; x++) row[x] = to565(skyPixel(x, Y - SKY_Y));
      else for (int x = r.x0; x < r.x1; x++) row[x] = C_PANEL;
    }
    Pen p{ band, by };
    Rect bandR = { r.x0, (int16_t)by, r.x1, (int16_t)(by + bh) };
    if (by < PANEL_Y) {
      drawSkyOverlay(p, bandR);
      drawPlane(p, ghost, bandR);
      drawPlane(p, plane, bandR);
      drawPlaneTag(p, bandR);
    }
    if (by + bh > PANEL_Y) drawPanel(p);
    drawFlyingEyes(p, bandR);
    drawParticles(p, bandR);
    s.begin(r.x0, by, r.w(), bh);
    for (int k = 0; k < bh; k++) s.row(buf + k * SCR_W + r.x0, r.w());
    s.end();
  }
}
