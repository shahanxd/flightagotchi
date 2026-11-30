// ui_core.h - screen layout, colours, pixel sinks and the band renderer.
//
// Nothing is drawn straight onto the display. Regions are rendered row by row
// into a small buffer and streamed out through a Sink, so updates never
// flicker and the same code can stream a screenshot to serial or the web page.
#pragma once

// ---------------- Layout (landscape 320 x 240) ----------------
const int SCR_W = 320, SCR_H = 240;
const int MENU_H = 16;
const int SKY_Y = MENU_H, SKY_H = 108;               // 16 .. 123  the sky window
const int PANEL_Y = SKY_Y + SKY_H, PANEL_H = SCR_H - PANEL_Y;   // 124 .. 239 the device face / boarding pass
const int PAGE_Y = MENU_H, PAGE_H = SCR_H - MENU_H;  // full pages below the menu bar
const int SKY_MAXH = SKY_H;
const int FACE_H = 70;                               // the eyes are designed at 320 x 70

struct Rect {
  int16_t x0, y0, x1, y1;                            // x1 / y1 exclusive
  bool empty() const { return x1 <= x0 || y1 <= y0; }
  int w() const { return x1 - x0; }
  int h() const { return y1 - y0; }
};
static inline Rect mkRect(int x, int y, int w, int h) { return { (int16_t)x, (int16_t)y, (int16_t)(x + w), (int16_t)(y + h) }; }
static inline Rect unite(Rect a, Rect b) {
  if (a.empty()) return b;
  if (b.empty()) return a;
  return { min(a.x0, b.x0), min(a.y0, b.y0), max(a.x1, b.x1), max(a.y1, b.y1) };
}
static inline Rect clipR(Rect a, Rect b) {
  return { max(a.x0, b.x0), max(a.y0, b.y0), min(a.x1, b.x1), min(a.y1, b.y1) };
}
static inline bool overlaps(Rect a, Rect b, int pad = 0) {
  return a.x0 < b.x1 + pad && b.x0 < a.x1 + pad && a.y0 < b.y1 + pad && b.y0 < a.y1 + pad;
}

// ---------------- Colour helpers ----------------
struct RGB { int16_t r, g, b; };

static inline uint16_t rgb565(int r, int g, int b) {
  r = constrain(r, 0, 255); g = constrain(g, 0, 255); b = constrain(b, 0, 255);
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t to565(RGB c) { return rgb565(c.r, c.g, c.b); }
static inline RGB from565(uint16_t c) {
  return { (int16_t)(((c >> 11) & 31) * 255 / 31), (int16_t)(((c >> 5) & 63) * 255 / 63), (int16_t)((c & 31) * 255 / 31) };
}
static inline RGB mixc(RGB a, RGB b, int t) {          // t: 0 = a, 256 = b
  return { (int16_t)(a.r + (((b.r - a.r) * t) >> 8)), (int16_t)(a.g + (((b.g - a.g) * t) >> 8)),
           (int16_t)(a.b + (((b.b - a.b) * t) >> 8)) };
}
static inline RGB scalec(RGB a, int t) { return { (int16_t)(a.r * t >> 8), (int16_t)(a.g * t >> 8), (int16_t)(a.b * t >> 8) }; }

// Fast 565 blend, a = 0..32
static inline uint16_t blend565(uint16_t bg, uint16_t fg, int a) {
  if (a <= 0) return bg;
  if (a >= 32) return fg;
  uint32_t b = (bg | ((uint32_t)bg << 16)) & 0x07E0F81F;
  uint32_t f = (fg | ((uint32_t)fg << 16)) & 0x07E0F81F;
  uint32_t r = ((((f - b) * a) >> 5) + b) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}

// ---------------- Palette ----------------
const uint16_t C_BLACK = 0x0000, C_WHITE = 0xFFFF;
const uint16_t C_BAR = 0xC618;                       // classic Mac grey
const uint16_t C_DIM = 0x8C71;
const uint16_t C_SOFT = 0xBDF7;
const uint16_t C_RED = 0xD0C4;                       // Nothing-style red (#D71921)
const uint16_t C_AMBER = 0xFD20;
const uint16_t C_GREEN = 0x2E8B;
const uint16_t C_YELLOW = 0xFF00;
const uint16_t C_CYAN = 0x5E9F;
const uint16_t C_PINK = 0xFB56;
const uint16_t C_PANEL = 0x0841;                     // the device face (#0A0A0C)
const uint16_t C_PLATE = 0x10A3;                     // the eyes' face plate (#14161C)
const uint16_t C_PLATE_EDGE = 0x2967;
const uint16_t C_INK = 0x10A3;                       // text on the boarding pass
const uint16_t C_PAPER = 0xF7BC;                     // boarding pass (#F2EFE6)
const uint16_t C_PAPER_N = 0x2104;                   // boarding pass at night
const uint16_t C_GREY = 0x8C51;

// ---------------- Sinks ----------------
struct Sink {
  virtual void begin(int x, int y, int w, int h) = 0;
  virtual void row(const uint16_t *px, int w) = 0;
  virtual void end() {}
};

struct TftSink : Sink {
  void begin(int x, int y, int w, int h) override { tft.startWrite(); tft.setAddrWindow(x, y, w, h); }
  void row(const uint16_t *px, int w) override { tft.writePixels((uint16_t *)px, w, true, false); }
  void end() override { tft.endWrite(); }
};
TftSink tftSink;

// Screenshots: the screen is rendered again strip by strip into a small buffer
// (CaptureSink keeps only the rows of the current strip, wherever they are drawn),
// then each full row goes out over serial or the web server.
const int CAP_ROWS = 12;
struct CaptureSink : Sink {
  uint16_t *buf = nullptr;                          // SCR_W * CAP_ROWS, allocated only while capturing
  int y0 = 0, cx = 0, cy = 0, cw = 0;
  void begin(int x, int y, int w, int) override { cx = x; cy = y; cw = w; }
  void row(const uint16_t *px, int w) override {
    if (buf && cy >= y0 && cy < y0 + CAP_ROWS && cx >= 0 && cx + w <= SCR_W)
      memcpy(buf + (cy - y0) * SCR_W + cx, px, w * 2);
    cy++;
  }
};

void serialShotRow(int y, const uint16_t *px) {     // "@S <y> <hex pixels>"
  static char line[12 + SCR_W * 4];
  static const char *H = "0123456789ABCDEF";
  int n = snprintf(line, 12, "@S %d ", y);
  for (int i = 0; i < SCR_W; i++) {
    uint16_t v = px[i];
    line[n++] = H[v >> 12]; line[n++] = H[(v >> 8) & 15]; line[n++] = H[(v >> 4) & 15]; line[n++] = H[v & 15];
  }
  line[n++] = '\n';
  Serial.write((const uint8_t *)line, n);
  feedLoopWDT();
}

// ---------------- Band canvas ----------------
const int BAND_H = 36;
GFXcanvas16 band(SCR_W, BAND_H);
uint16_t lineBuf[SCR_W];

// Draws into the band canvas using screen coordinates. Also does alpha blending.
struct Pen {
  Adafruit_GFX &g;
  int oy;
  uint16_t *buf() { return band.getBuffer(); }
  bool inBand(int y) const { return y >= oy && y < oy + BAND_H; }
  void fill(int x, int y, int w, int h, uint16_t c) { g.fillRect(x, y - oy, w, h, c); }
  void rrect(int x, int y, int w, int h, int r, uint16_t c) { g.fillRoundRect(x, y - oy, w, h, r, c); }
  void frame(int x, int y, int w, int h, int r, uint16_t c) { g.drawRoundRect(x, y - oy, w, h, r, c); }
  void hline(int x, int y, int w, uint16_t c) { g.drawFastHLine(x, y - oy, w, c); }
  void vline(int x, int y, int h, uint16_t c) { g.drawFastVLine(x, y - oy, h, c); }
  void line(int x0, int y0, int x1, int y1, uint16_t c) { g.drawLine(x0, y0 - oy, x1, y1 - oy, c); }
  void disc(int x, int y, int r, uint16_t c) { g.fillCircle(x, y - oy, r, c); }
  void ring(int x, int y, int r, uint16_t c) { g.drawCircle(x, y - oy, r, c); }
  void tri(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) { g.fillTriangle(x0, y0 - oy, x1, y1 - oy, x2, y2 - oy, c); }
  void px(int x, int y, uint16_t c) { g.drawPixel(x, y - oy, c); }
  // a = 0..32
  void blend(int x, int y, uint16_t c, int a) {
    int yy = y - oy;
    if (x < 0 || x >= SCR_W || yy < 0 || yy >= BAND_H) return;
    uint16_t &d = buf()[yy * SCR_W + x];
    d = blend565(d, c, a);
  }
  // darken / tint a rectangle (glass panels)
  void shade(int x, int y, int w, int h, uint16_t c, int a) {
    int ya = max(y, oy), yb = min(y + h, oy + BAND_H), xa = max(0, x), xb = min(SCR_W, x + w);
    for (int yy = ya; yy < yb; yy++) {
      uint16_t *r = buf() + (yy - oy) * SCR_W;
      for (int xx = xa; xx < xb; xx++) r[xx] = blend565(r[xx], c, a);
    }
  }
  void text(int x, int y, int s, uint16_t c, const char *t) {
    g.setTextSize(s); g.setTextColor(c); g.setCursor(x, y - oy); g.print(t);
  }
  void textR(int xr, int y, int s, uint16_t c, const char *t) { text(xr - (int)strlen(t) * 6 * s, y, s, c, t); }
  void textC(int xc, int y, int s, uint16_t c, const char *t) { text(xc - (int)strlen(t) * 3 * s, y, s, c, t); }
  void image(int x, int y, int w, int h, const uint16_t *d) {
    if (y + h <= oy || y >= oy + BAND_H) return;
    for (int r = 0; r < h; r++) {
      int yy = y + r - oy;
      if (yy < 0 || yy >= BAND_H) continue;
      uint16_t *dst = buf() + yy * SCR_W;
      for (int c = 0; c < w; c++) {
        int xx = x + c;
        if (xx >= 0 && xx < SCR_W) dst[xx] = d[r * w + c];
      }
    }
  }
};

typedef void (*DrawFn)(Pen &p);

// Renders rows y0 .. y0+h of the screen with fn and streams them to the sink.
void renderBands(Sink &s, int y0, int h, DrawFn fn, uint16_t bg = C_BLACK) {
  band.setTextWrap(false);
  for (int by = y0; by < y0 + h; by += BAND_H) {
    int bh = min(BAND_H, y0 + h - by);
    band.fillScreen(bg);
    Pen p{ band, by };
    fn(p);
    s.begin(0, by, SCR_W, bh);
    for (int r = 0; r < bh; r++) s.row(band.getBuffer() + r * SCR_W, SCR_W);
    s.end();
  }
}

// ---------------- Small maths helpers ----------------
static inline uint32_t hash32(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16;
  return x;
}
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float approach(float cur, float target, float k) { return cur + (target - cur) * k; }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float easeInOut(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static inline float easeOutBack(float t) { t = clampf(t, 0, 1); float c = 1.7f; t -= 1; return 1 + (c + 1) * t * t * t + c * t * t; }
