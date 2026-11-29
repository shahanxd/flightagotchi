// ui_core.h - screen layout, colours and the drawing pipeline.
//
// Nothing is drawn straight onto the display. Every region is rendered row by
// row into a small buffer and streamed out through a Sink, so updates never
// flicker and the same code can stream a screenshot to serial or the web page.
#pragma once

// ---------------- Layout (landscape 320 x 240) ----------------
// The band positions depend on the screen mode (see Layout in ui_app.h).
const int SCR_W = 320, SCR_H = 240;
const int MENU_H = 18;
const int PAGE_Y = MENU_H, PAGE_H = SCR_H - MENU_H; // full pages below the menu bar
const int SKY_MAXH = 152;                           // tallest sky (flyover mode)
const int FACE_H = 70;                              // the face is designed at 320 x 70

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
static inline uint16_t blend565(uint16_t a, uint16_t b, int t) { return to565(mixc(from565(a), from565(b), t)); }
static inline RGB scalec(RGB a, int t) { return { (int16_t)(a.r * t >> 8), (int16_t)(a.g * t >> 8), (int16_t)(a.b * t >> 8) }; }

// UI palette
const uint16_t C_BLACK = 0x0000, C_WHITE = 0xFFFF;
const uint16_t C_BAR = 0xC618;                       // classic Mac grey
const uint16_t C_DIM = 0x8C71;
const uint16_t C_SOFT = 0xBDF7;
const uint16_t C_RED = 0xD0C4;                       // Nothing-style red
const uint16_t C_AMBER = 0xFD20;
const uint16_t C_GREEN = 0x2E8B;
const uint16_t C_YELLOW = 0xFF00;
const uint16_t C_CYAN = 0x5E9F;
const uint16_t C_PINK = 0xFB56;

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

// ---------------- Band renderer for text / static content ----------------
const int BAND_H = 36;
GFXcanvas16 band(SCR_W, BAND_H);
uint16_t lineBuf[SCR_W];

// Draws into the band canvas using screen coordinates.
struct Pen {
  Adafruit_GFX &g;
  int oy;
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
      for (int c = 0; c < w; c++) g.drawPixel(x + c, yy, d[r * w + c]);
    }
  }
  // image scaled down by 2 (2x2 average), dimmed by t (256 = normal)
  void imageHalf(int x, int y, int w, int h, const uint16_t *d, int t) {
    for (int r = 0; r < h / 2; r++) {
      int yy = y + r - oy;
      if (yy < 0 || yy >= BAND_H) continue;
      for (int c = 0; c < w / 2; c++) {
        RGB a = from565(d[(2 * r) * w + 2 * c]), b = from565(d[(2 * r) * w + 2 * c + 1]);
        RGB e = from565(d[(2 * r + 1) * w + 2 * c]), f = from565(d[(2 * r + 1) * w + 2 * c + 1]);
        RGB m = { (int16_t)((a.r + b.r + e.r + f.r) / 4), (int16_t)((a.g + b.g + e.g + f.g) / 4), (int16_t)((a.b + b.b + e.b + f.b) / 4) };
        g.drawPixel(x + c, yy, to565(scalec(m, t)));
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
