// px.h - the pixel-art engine.
//
// Scenes are painted into a 160x120 "art" buffer and shown at 2x, so every art
// pixel is a crisp 2x2 block. Small UI text is drawn on top at the panel's own
// resolution ("screen ops"), so it stays sharp. Each frame the screen is put
// together in 16-row strips; only art rows whose pixels changed are sent to the
// display, so still scenes cost almost nothing.
//
// Transitions (wipes) paint two scenes into the same buffer: each one is clipped
// to its side of a slanted edge.
#pragma once
#include "px_assets.h"

const int AW = 160, AH = 120;
uint16_t *art = nullptr;
int16_t clipA[AH], clipB[AH];                        // allowed x range per art row: [clipA, clipB)

static const uint8_t BAYER4[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static inline int bayer(int x, int y) { return BAYER4[((y & 3) << 2) | (x & 3)]; }   // 0..15

// special characters in strings
#define DEG "\001"
#define MID "\002"
#define ARROW "\003"
#define UPA "\004"
#define DNA "\005"

// ================================================================
// Wipes
// ================================================================
bool wipeOn = false;
int wipeEdge = 0;                                    // screen x of the edge at mid height

static inline int edgeArtX(int ay) { return (wipeEdge + 54 - 108 * (2 * ay + 1) / 240) >> 1; }

void clipAll() { for (int y = 0; y < AH; y++) { clipA[y] = 0; clipB[y] = AW; } }
// side 0: the outgoing scene (left of the edge), 1: the incoming one (right of it)
void clipSide(int side) {
  if (!wipeOn) { clipAll(); return; }
  for (int y = 0; y < AH; y++) {
    int e = constrain(edgeArtX(y), 0, AW);
    clipA[y] = side ? e : 0;
    clipB[y] = side ? AW : e;
  }
}
// u = 0..1, the edge sweeps from right to left
void setWipe(float u) {
  wipeOn = true;
  wipeEdge = (int)(380 - 500 * easeInOut(u)) & ~1;
}

// ================================================================
// Art primitives (all respect the clip)
// ================================================================
static inline void P(int x, int y, uint16_t c) {
  if ((unsigned)y < (unsigned)AH && x >= clipA[y] && x < clipB[y]) art[y * AW + x] = c;
}
static inline void PB(int x, int y, uint16_t c, int a) {
  if ((unsigned)y < (unsigned)AH && x >= clipA[y] && x < clipB[y]) art[y * AW + x] = blend565(art[y * AW + x], c, a);
}
static inline uint16_t G(int x, int y) { return ((unsigned)x < (unsigned)AW && (unsigned)y < (unsigned)AH) ? art[y * AW + x] : 0; }

void hspan(int x0, int x1, int y, uint16_t c) {
  if ((unsigned)y >= (unsigned)AH) return;
  x0 = max(x0, (int)clipA[y]); x1 = min(x1, (int)clipB[y]);
  uint16_t *d = art + y * AW;
  for (int x = x0; x < x1; x++) d[x] = c;
}
void rect(int x, int y, int w, int h, uint16_t c) { for (int r = y; r < y + h; r++) hspan(x, x + w, r, c); }
void rectBlend(int x, int y, int w, int h, uint16_t c, int a) {
  for (int r = y; r < y + h; r++) for (int k = x; k < x + w; k++) PB(k, r, c, a);
}
// pixels drawn where the Bayer value is below level (0 = none, 16 = all)
void ditherRect(int x, int y, int w, int h, uint16_t c, int level) {
  for (int r = y; r < y + h; r++) for (int k = x; k < x + w; k++) if (bayer(k, r) < level) P(k, r, c);
}
void line(int x0, int y0, int x1, int y1, uint16_t c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
  for (;;) {
    P(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * e;
    if (e2 >= dy) { e += dy; x0 += sx; }
    if (e2 <= dx) { e += dx; y0 += sy; }
  }
}
void disc(int cx, int cy, int r, uint16_t c) {
  for (int y = -r; y <= r; y++) {
    int w = (int)sqrtf((float)(r * r - y * y) + 0.3f);
    hspan(cx - w, cx + w + 1, cy + y, c);
  }
}
// a strip whose right edge is slanted: x from xl to xr(y), xr going from xrTop to xrBot
void slant(int xl, int y0, int y1, int xrTop, int xrBot, uint16_t c) {
  for (int y = y0; y < y1; y++) {
    int xr = xrTop + (xrBot - xrTop) * (y - y0) / max(1, y1 - y0 - 1);
    hspan(xl, xr, y, c);
  }
}
// a parallelogram stripe: left edge also slanted
void stripe(int y0, int y1, int xlTop, int xlBot, int w, uint16_t c) {
  for (int y = y0; y < y1; y++) {
    int xl = xlTop + (xlBot - xlTop) * (y - y0) / max(1, y1 - y0 - 1);
    hspan(xl, xl + w, y, c);
  }
}

// Banded vertical gradient with ordered dithering between bands (5 stops, fixed positions)
static const int GPOS[5] = { 0, 80, 146, 205, 256 };
struct Grad { RGB c[5]; };
RGB gradAt(const Grad &g, int t) {                   // t 0..256
  for (int i = 0; i < 4; i++)
    if (t <= GPOS[i + 1]) return mixc(g.c[i], g.c[i + 1], (t - GPOS[i]) * 256 / (GPOS[i + 1] - GPOS[i]));
  return g.c[4];
}
void vgrad(int y0, int y1, int yEnd, const Grad &g, int bands) {
  uint16_t lut[24];
  bands = min(bands, 23);
  for (int b = 0; b <= bands; b++) lut[b] = to565(gradAt(g, b * 256 / bands));
  for (int y = y0; y < yEnd; y++) {
    int t16 = (y - y0) * bands * 16 / max(1, y1 - y0);        // band position in 1/16ths
    for (int x = clipA[y]; x < clipB[y]; x++) {
      int b = (t16 + bayer(x, y) - 8) >> 4;
      art[y * AW + x] = lut[constrain(b, 0, bands)];
    }
  }
}
// Dithered darkening (keeps the pixel look): from y0 (none) to y1 (amax), amax 0..256
void scrim(int y0, int y1, uint16_t col, int amax) {
  for (int y = max(0, y0); y < AH; y++) {
    int t = y >= y1 ? amax : amax * (y - y0) / max(1, y1 - y0);
    for (int x = clipA[y]; x < clipB[y]; x++) {
      int lv = (t * 5 + bayer(x, y) * 16) >> 8;              // 0..5 steps
      if (lv) art[y * AW + x] = blend565(art[y * AW + x], col, lv * 32 / 5);
    }
  }
}

// ================================================================
// Fonts
// ================================================================
static inline const PxGlyph &glyphOf(const PxFont &f, char ch) {
  uint8_t c = ch;
  int i = (c >= 32 && c < 127) ? c - 32 : (c >= 1 && c <= 5) ? 95 + c - 1 : 0;
  return f.g[i];
}
int textW(const PxFont &f, const char *s) {
  int w = 0;
  for (; *s; s++) w += glyphOf(f, *s).adv;
  return w;
}
template <typename F> void glyphRun(const PxFont &f, int x, int y, const char *s, F put) {
  for (; *s; s++) {
    const PxGlyph &g = glyphOf(f, *s);
    int bpr = (g.w + 7) >> 3;
    const uint8_t *b = f.bits + g.off;
    for (int r = 0; r < g.h; r++, b += bpr)
      for (int c = 0; c < g.w; c++)
        if (b[c >> 3] >> (c & 7) & 1) put(x + g.xo + c, y + g.yo + r);
    x += g.adv;
  }
}
static inline int alignX(const PxFont &f, int x, const char *s, int align) {
  return align == 1 ? x - textW(f, s) : align == 2 ? x - textW(f, s) / 2 : x;
}
// text on the art grid (chunky); y = baseline; shadow < 0 = none
void atext(const PxFont &f, int x, int y, const char *s, uint16_t col, int32_t shadow = -1, int align = 0) {
  x = alignX(f, x, s, align);
  if (shadow >= 0) glyphRun(f, x + 1, y + 1, s, [&](int px, int py) { P(px, py, (uint16_t)shadow); });
  glyphRun(f, x, y, s, [&](int px, int py) { P(px, py, col); });
}
// only the outline of the letters, blended (a 0..32)
void atextOutline(const PxFont &f, int x, int y, const char *s, uint16_t col, int a, int align = 0) {
  static uint32_t m[AW + 8];                          // one bit per row, one word per column
  x = alignX(f, x, s, align);
  int top = y - f.ascent - 2;
  memset(m, 0, sizeof m);
  glyphRun(f, x, y, s, [&](int px, int py) {
    int mx = px - x + 2, my = py - top;
    if (mx >= 0 && mx < AW + 8 && my >= 0 && my < 32) m[mx] |= 1u << my;
  });
  for (int mx = 1; mx < AW + 7; mx++) {
    uint32_t edge = (m[mx - 1] | m[mx + 1] | (m[mx] << 1) | (m[mx] >> 1)) & ~m[mx];
    for (int my = 1; my < 31; my++)
      if (edge >> my & 1) PB(x + mx - 2, top + my, col, a);
  }
}

// ================================================================
// Screen ops: crisp text and lines drawn over the 2x art
// ================================================================
enum { OP_TEXT, OP_RECT, OP_DOTS, OP_EDGE };
struct Op {
  uint8_t type, layer;
  int16_t x, y, w, h;
  uint16_t col;
  int32_t sh;
  const PxFont *f;
  char s[64];
};
const int MAXOPS = 96;
Op ops[MAXOPS];
int nOps = 0;
uint8_t opLayer = 2;                                 // 0 outgoing scene, 1 incoming scene, 2 always on top

Op *newOp(uint8_t type) {
  if (nOps >= MAXOPS) return nullptr;
  Op *o = &ops[nOps++];
  o->type = type;
  o->layer = opLayer;
  o->sh = -1;
  o->f = nullptr;
  o->s[0] = 0;
  return o;
}
// y = baseline
void stext(const PxFont &f, int x, int y, const char *s, uint16_t col, int32_t shadow = -1, int align = 0) {
  Op *o = newOp(OP_TEXT);
  if (!o) return;
  strlcpy(o->s, s, sizeof o->s);
  o->f = &f;
  o->x = alignX(f, x, o->s, align);
  o->y = y;
  o->w = textW(f, o->s);
  o->h = f.height;
  o->col = col;
  o->sh = shadow;
}
void srect(int x, int y, int w, int h, uint16_t col) {
  Op *o = newOp(OP_RECT);
  if (!o) return;
  o->x = x; o->y = y; o->w = w; o->h = h; o->col = col;
}
// dotted horizontal line: a w2 x h dot every step pixels
void sdots(int x, int y, int w, int h, int step, int dotW, uint16_t col) {
  Op *o = newOp(OP_DOTS);
  if (!o) return;
  o->x = x; o->y = y; o->w = w; o->h = h; o->col = col;
  o->sh = step * 256 + dotW;
}

// ================================================================
// Aircraft sprites: material + light level, coloured at run time
// ================================================================
enum { MAT_NONE, MAT_BODY, MAT_BELLY, MAT_TAIL, MAT_ACCENT, MAT_WINDOW, MAT_COCKPIT, MAT_WING, MAT_ENGINE, MAT_LIP,
       MAT_INTAKE, MAT_OUTLINE, MAT_GLINT, MAT_RIM, MAT_PROP, MAT_N };
uint16_t spal[MAT_N][5];

struct Lighting {
  RGB shadow;          // x256: colour of the shade side
  RGB warm;            // x256: colour of the sunlit highlights
  RGB sky;             // reflected in the rim light
  RGB outline;
  bool night;
};

void buildLivery(RGB tail, RGB accent, bool mil, const Lighting &L) {
  RGB base[MAT_N] = {
    { 0, 0, 0 }, { 240, 241, 244 }, { 200, 204, 216 }, tail, accent, { 18, 22, 38 }, { 12, 14, 22 },
    { 190, 194, 204 }, tail, { 210, 212, 218 }, { 10, 11, 16 }, L.outline, { 255, 255, 246 }, { 0, 0, 0 }, { 150, 155, 170 } };
  if (mil) { base[MAT_BODY] = { 150, 160, 150 }; base[MAT_BELLY] = { 128, 138, 132 }; base[MAT_WING] = { 136, 146, 138 }; }
  if (L.night) base[MAT_WINDOW] = { 255, 214, 150 };
  RGB rim = { (int16_t)((220 * 6 + L.sky.r * 4) / 10), (int16_t)((226 * 6 + L.sky.g * 4) / 10), (int16_t)((240 * 6 + L.sky.b * 4) / 10) };
  for (int m = 0; m < MAT_N; m++)
    for (int lv = 0; lv < 5; lv++) {
      RGB c = base[m];
      if (m == MAT_RIM) c = rim;
      else if (m != MAT_OUTLINE && m != MAT_GLINT && m != MAT_WINDOW && m != MAT_COCKPIT && m != MAT_INTAKE) {
        RGB t;
        if (lv >= 4) t = L.warm;
        else {
          int k = min(lv, 3) * 256 / 3;
          t = mixc(L.shadow, { 256, 256, 256 }, k);
        }
        c = { (int16_t)(c.r * t.r >> 8), (int16_t)(c.g * t.g >> 8), (int16_t)(c.b * t.b >> 8) };
      }
      spal[m][lv] = to565(c);
    }
}

static void decodeRow(const PxSprite &sp, int r, uint8_t *out) {
  const uint8_t *p = sp.rle + sp.rows[r];
  for (int x = 0; x < sp.w;) {
    int n = p[0];
    memset(out + x, p[1], min(n, sp.w - x));
    x += n;
    p += 2;
  }
}

// x, y: top-left on the art grid; scale256: 256 = 1x; ghost: 0 solid, else Bayer level (1..16)
void blitSprite(const PxSprite &sp, int x, int y, int scale256 = 256, bool flip = false, int ghost = 0) {
  static uint8_t rowv[256];
  int dw = sp.w * scale256 >> 8, dh = sp.h * scale256 >> 8;
  int last = -1;
  for (int dy = 0; dy < dh; dy++) {
    int yy = y + dy;
    if (yy < 0 || yy >= AH) continue;
    int sr = dy * 256 / scale256;
    if (sr >= sp.h) break;
    if (sr != last) { decodeRow(sp, sr, rowv); last = sr; }
    int xa = max(x, (int)clipA[yy]), xb = min(x + dw, (int)clipB[yy]);
    uint16_t *d = art + yy * AW;
    for (int xx = xa; xx < xb; xx++) {
      int sx = (xx - x) * 256 / scale256;
      if (flip) sx = sp.w - 1 - sx;
      uint8_t v = rowv[sx];
      int m = v >> 3;
      if (!m) continue;
      if (ghost && bayer(xx, yy) >= ghost) continue;
      if (m == MAT_PROP && ((xx + yy) & 1)) continue;   // spinning propeller: see-through
      d[xx] = spal[m][min(v & 7, 4)];
    }
  }
}

// 12x12 logo with rounded corners
void logo12(int x, int y, const uint16_t *px) {
  for (int r = 0; r < 12; r++)
    for (int c = 0; c < 12; c++) {
      bool corner = (r == 0 || r == 11) && (c == 0 || c == 11);
      if (!corner) P(x + c, y + r, px[r * 12 + c]);
    }
}

// ================================================================
// Putting the screen together
// ================================================================
const int STRIP = 4;                 // rows per strip; small to leave heap for HTTPS
uint16_t *stripBuf = nullptr;
uint32_t rowHash[AH];
bool hashValid = false;

static inline bool opVisible(const Op &o, int x, int y) {
  if (!wipeOn || o.layer == 2) return true;
  int e = edgeArtX(y >> 1);
  return o.layer == 0 ? (x >> 1) < e : (x >> 1) >= e;
}

static void drawOp(const Op &o, int sy0) {
  auto put = [&](int x, int y, uint16_t c) {
    if ((unsigned)x < (unsigned)SCR_W && y >= sy0 && y < sy0 + STRIP && opVisible(o, x, y)) stripBuf[(y - sy0) * SCR_W + x] = c;
  };
  switch (o.type) {
    case OP_TEXT:
      if (o.y - o.f->ascent - 2 >= sy0 + STRIP || o.y + o.f->height + 2 < sy0) return;
      if (o.sh >= 0) glyphRun(*o.f, o.x + 1, o.y + 1, o.s, [&](int x, int y) { put(x, y, (uint16_t)o.sh); });
      glyphRun(*o.f, o.x, o.y, o.s, [&](int x, int y) { put(x, y, o.col); });
      break;
    case OP_RECT:
      for (int y = max((int)o.y, sy0); y < min(o.y + o.h, sy0 + STRIP); y++)
        for (int x = o.x; x < o.x + o.w; x++) put(x, y, o.col);
      break;
    case OP_DOTS: {
      int step = o.sh >> 8, dw = o.sh & 255;
      for (int y = max((int)o.y, sy0); y < min(o.y + o.h, sy0 + STRIP); y++)
        for (int x = o.x; x < o.x + o.w; x += step)
          for (int k = 0; k < dw; k++) put(x + k, y, o.col);
      break;
    }
    case OP_EDGE:                                    // the white line along a wipe
      for (int y = sy0; y < sy0 + STRIP; y++) {
        int e = edgeArtX(y >> 1) * 2;
        for (int k = -1; k <= 0; k++) if ((unsigned)(e + k) < (unsigned)SCR_W) stripBuf[(y - sy0) * SCR_W + e + k] = C_WHITE;
      }
      break;
  }
}

static void composeStrip(int sy0) {
  for (int r = 0; r < STRIP / 2; r++) {
    const uint16_t *s = art + (sy0 / 2 + r) * AW;
    uint16_t *d = stripBuf + 2 * r * SCR_W;
    uint32_t *d32 = (uint32_t *)d;
    for (int x = 0; x < AW; x++) d32[x] = s[x] * 0x10001u;
    memcpy(d + SCR_W, d, SCR_W * 2);
  }
  for (int i = 0; i < nOps; i++) {
    const Op &o = ops[i];
    if (o.type == OP_TEXT || o.type == OP_EDGE) { drawOp(o, sy0); continue; }
    if (o.y >= sy0 + STRIP || o.y + o.h <= sy0) continue;
    drawOp(o, sy0);
  }
}

void pxInvalidate() { hashValid = false; }

// Sends the changed rows to the display
void pxPresent() {
  // One strip is re-sent every frame even if unchanged, so a pixel garbled on the wires heals
  // within a couple of seconds instead of staying until the next full repaint.
  static int healY = 0;
  healY = (healY + STRIP) % SCR_H;
  for (int sy0 = 0; sy0 < SCR_H; sy0 += STRIP) {
    composeStrip(sy0);
    int run = -1;
    for (int r = 0; r <= STRIP / 2; r++) {
      bool changed = false;
      if (r < STRIP / 2) {
        const uint32_t *w = (const uint32_t *)(stripBuf + 2 * r * SCR_W);
        uint32_t h = 2166136261u;
        for (int i = 0; i < SCR_W; i++) h = (h ^ w[i]) * 16777619u;
        int ar = sy0 / 2 + r;
        changed = !hashValid || h != rowHash[ar] || sy0 == healY;
        rowHash[ar] = h;
      }
      if (changed && run < 0) run = r;
      if (!changed && run >= 0) {
        int n = (r - run) * 2;
        tftSink.begin(0, sy0 + run * 2, SCR_W, n);
        tftSink.row(stripBuf + run * 2 * SCR_W, SCR_W * n);
        tftSink.end();
        run = -1;
      }
    }
  }
  hashValid = true;
}

typedef void (*RowOut)(int y, const uint16_t *px, void *ctx);
void pxPresentTo(RowOut out, void *ctx) {
  for (int sy0 = 0; sy0 < SCR_H; sy0 += STRIP) {
    composeStrip(sy0);
    for (int r = 0; r < STRIP; r++) out(sy0 + r, stripBuf + r * SCR_W, ctx);
  }
}

bool pxBegin() {
  if (!art) art = (uint16_t *)malloc(AW * AH * 2);
  if (!stripBuf) stripBuf = (uint16_t *)malloc(SCR_W * STRIP * 2);
  clipAll();
  if (art) memset(art, 0, AW * AH * 2);
  return art && stripBuf;
}
