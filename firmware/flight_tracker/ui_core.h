// ui_core.h - screen size, colour helpers, sinks and small maths helpers.
#pragma once

const int SCR_W = 320, SCR_H = 240;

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

const uint16_t C_BLACK = 0x0000, C_WHITE = 0xFFFF;
const uint16_t C_AMBER = 0xFD20, C_RED = 0xD0C4, C_DIM = 0x8C71, C_YELLOW = 0xFF00, C_GREEN = 0x2E8B;

// ---------------- Sinks (where finished rows go) ----------------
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

// ---------------- Small maths helpers ----------------
static inline uint32_t hash32(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16;
  return x;
}
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float easeInOut(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static inline float easeIn3(float t) { t = clampf(t, 0, 1); return t * t * t; }
static inline float easeOut3(float t) { t = 1 - clampf(t, 0, 1); return 1 - t * t * t; }
static inline float easeOutBack(float t, float c = 1.7f) { t = clampf(t, 0, 1) - 1; return 1 + (c + 1) * t * t * t + c * t * t; }
