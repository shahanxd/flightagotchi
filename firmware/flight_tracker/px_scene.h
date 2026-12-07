// px_scene.h - the ambient scene: a rooftop view over the city whose sky,
// light and weather follow the real time of day (sunrise / sunset from the
// weather service) and the real weather. Also the bright sky of the B-roll.
#pragma once
#include "px.h"

// ================================================================
// Moods: the palette at a moment of the day
// ================================================================
struct Mood {
  Grad sky;
  RGB far, farSide, near, nearSide, roof, roofEdge, wire;
  RGB cl[4];                      // clouds: rim light, body, shade, deep shade
  RGB halo[3], core;              // sun (or moon) glow rings and disc
  RGB ink;                        // darkest colour: scrims and text shadows
  RGB hi, mid, low, accent;       // text colours
  RGB litShadow, litWarm;         // lighting of the little plane (x256)
  RGB lights;                     // .r = how many windows are lit (0..256)
};
const int MOOD_RGBS = sizeof(Mood) / sizeof(RGB);

static const Mood M_NIGHT = {
  { { { 10, 12, 34 }, { 16, 20, 50 }, { 24, 28, 66 }, { 36, 38, 84 }, { 52, 48, 96 } } },
  { 34, 34, 66 }, { 44, 44, 80 }, { 16, 16, 38 }, { 26, 26, 52 }, { 10, 9, 22 }, { 40, 34, 66 }, { 8, 8, 20 },
  { { 90, 96, 140 }, { 58, 62, 100 }, { 42, 46, 80 }, { 32, 34, 64 } },
  { { 40, 44, 84 }, { 54, 58, 100 }, { 72, 76, 120 } }, { 232, 232, 212 },
  { 8, 8, 20 }, { 236, 240, 255 }, { 178, 186, 226 }, { 120, 128, 176 }, { 255, 196, 120 },
  { 70, 76, 130 }, { 180, 184, 220 }, { 210, 0, 0 } };
static const Mood M_PREDAWN = {
  { { { 26, 30, 76 }, { 60, 52, 112 }, { 124, 82, 132 }, { 204, 122, 124 }, { 240, 164, 132 } } },
  { 90, 60, 104 }, { 110, 74, 120 }, { 40, 28, 64 }, { 58, 40, 82 }, { 20, 14, 30 }, { 66, 44, 80 }, { 24, 16, 36 },
  { { 240, 170, 170 }, { 200, 130, 150 }, { 150, 96, 130 }, { 120, 76, 114 } },
  { { 255, 170, 130 }, { 255, 190, 150 }, { 255, 210, 170 } }, { 255, 236, 210 },
  { 16, 10, 26 }, { 255, 242, 236 }, { 232, 204, 210 }, { 180, 146, 170 }, { 255, 160, 120 },
  { 130, 100, 160 }, { 262, 236, 226 }, { 150, 0, 0 } };
static const Mood M_SUNRISE = {
  { { { 70, 110, 190 }, { 130, 160, 215 }, { 236, 176, 160 }, { 255, 200, 150 }, { 255, 226, 180 } } },
  { 150, 140, 170 }, { 170, 160, 186 }, { 80, 76, 110 }, { 100, 96, 130 }, { 34, 32, 50 }, { 100, 90, 116 }, { 40, 36, 56 },
  { { 255, 246, 236 }, { 250, 220, 206 }, { 220, 184, 184 }, { 190, 160, 170 } },
  { { 255, 206, 150 }, { 255, 220, 170 }, { 255, 234, 196 } }, { 255, 246, 224 },
  { 20, 18, 36 }, { 255, 250, 244 }, { 236, 222, 222 }, { 176, 160, 180 }, { 255, 170, 90 },
  { 120, 118, 190 }, { 272, 256, 240 }, { 40, 0, 0 } };
static const Mood M_DAY = {
  { { { 30, 112, 222 }, { 58, 146, 238 }, { 104, 186, 250 }, { 150, 212, 254 }, { 190, 230, 255 } } },
  { 128, 160, 200 }, { 148, 178, 214 }, { 64, 86, 128 }, { 84, 108, 150 }, { 32, 40, 64 }, { 86, 98, 130 }, { 36, 42, 62 },
  { { 255, 255, 255 }, { 238, 246, 255 }, { 198, 222, 248 }, { 170, 200, 238 } },
  { { 150, 206, 255 }, { 196, 228, 255 }, { 232, 244, 255 } }, { 255, 252, 236 },
  { 10, 22, 48 }, { 255, 255, 255 }, { 206, 226, 250 }, { 150, 176, 214 }, { 255, 200, 80 },
  { 108, 118, 200 }, { 271, 264, 246 }, { 0, 0, 0 } };
static const Mood M_GOLDEN = {
  { { { 64, 104, 190 }, { 124, 150, 206 }, { 232, 178, 156 }, { 255, 196, 136 }, { 255, 222, 160 } } },
  { 176, 140, 150 }, { 196, 158, 160 }, { 96, 70, 96 }, { 120, 88, 110 }, { 40, 28, 44 }, { 110, 76, 92 }, { 48, 32, 52 },
  { { 255, 240, 220 }, { 255, 214, 190 }, { 226, 170, 164 }, { 196, 140, 146 } },
  { { 255, 190, 130 }, { 255, 206, 150 }, { 255, 224, 176 } }, { 255, 242, 210 },
  { 24, 14, 30 }, { 255, 246, 236 }, { 240, 214, 206 }, { 190, 154, 164 }, { 255, 160, 100 },
  { 140, 110, 160 }, { 276, 250, 226 }, { 40, 0, 0 } };
static const Mood M_DUSK = {
  { { { 48, 36, 90 }, { 124, 58, 110 }, { 214, 98, 96 }, { 250, 158, 106 }, { 255, 198, 136 } } },
  { 150, 80, 112 }, { 176, 98, 122 }, { 74, 36, 66 }, { 104, 52, 80 }, { 30, 16, 32 }, { 84, 44, 72 }, { 40, 20, 44 },
  { { 252, 170, 140 }, { 232, 128, 120 }, { 190, 100, 136 }, { 150, 74, 120 } },
  { { 255, 178, 120 }, { 255, 196, 136 }, { 255, 214, 160 } }, { 255, 238, 204 },
  { 18, 8, 20 }, { 255, 244, 232 }, { 236, 206, 200 }, { 186, 146, 160 }, { 255, 150, 110 },
  { 141, 92, 141 }, { 276, 246, 220 }, { 200, 0, 0 } };
static const Mood M_BLUE = {
  { { { 20, 22, 60 }, { 46, 40, 98 }, { 92, 60, 122 }, { 152, 86, 122 }, { 192, 112, 122 } } },
  { 62, 46, 92 }, { 78, 58, 108 }, { 30, 22, 52 }, { 44, 32, 68 }, { 16, 10, 26 }, { 52, 36, 68 }, { 16, 12, 30 },
  { { 190, 110, 130 }, { 140, 80, 120 }, { 96, 60, 106 }, { 70, 48, 92 } },
  { { 60, 52, 100 }, { 80, 70, 120 }, { 110, 100, 144 } }, { 236, 232, 214 },
  { 10, 6, 20 }, { 244, 240, 255 }, { 204, 190, 226 }, { 140, 124, 176 }, { 255, 170, 120 },
  { 100, 80, 140 }, { 220, 200, 220 }, { 220, 0, 0 } };

Mood mood;                        // the current one (blended)

void mixMood(Mood &out, const Mood &a, const Mood &b, int t) {
  const RGB *pa = (const RGB *)&a, *pb = (const RGB *)&b;
  RGB *po = (RGB *)&out;
  for (int i = 0; i < MOOD_RGBS; i++) po[i] = mixc(pa[i], pb[i], t);
}

static inline RGB greyOf(RGB c, int amt) {
  int l = (c.r * 77 + c.g * 150 + c.b * 29) >> 8;
  return mixc(c, { (int16_t)l, (int16_t)(l + 2), (int16_t)(l + 8) }, amt);
}

// ================================================================
// Inputs and derived state
// ================================================================
struct Sky {
  int minute = 18 * 60 + 10;
  int sunrise = 390, sunset = 1080;
  int code = 0, cloud = 15, aqi = 40;
  float temp = 25, wind = 6;
  int windDir = 270;
  // derived
  int rain = 0;                   // 0 none, 1 light, 2 heavy, 3 storm
  bool snow = false, fog = false, overcast = false, night = false;
  float daylight = 1;             // 0 night .. 1 day
  int haze = 0;                   // 0..256 smog / fog veil
  RGB hazeCol;
  bool sunUp = false, moonUp = false;
  int sunX = 0, sunY = 0, moonX = 0, moonY = 0;
  float moonPhase = 0.5;
  uint32_t flashUntil = 0, nextFlash = 0;
} sky;

float moonPhaseNow() {
  time_t now = time(nullptr);
  if (now < 1600000000) return 0.5;
  double days = (now - 947182440.0) / 86400.0;          // since the new moon of 6 Jan 2000
  double p = fmod(days / 29.530588853, 1.0);
  return p < 0 ? p + 1 : p;
}

void computeMood() {
  int sr = sky.sunrise, ss = sky.sunset, m = sky.minute;
  struct K { int at; const Mood *md; } k[] = {
    { sr - 80, &M_NIGHT }, { sr - 30, &M_PREDAWN }, { sr + 20, &M_SUNRISE }, { sr + 90, &M_DAY },
    { ss - 90, &M_DAY }, { ss - 40, &M_GOLDEN }, { ss + 5, &M_DUSK }, { ss + 40, &M_BLUE }, { ss + 90, &M_NIGHT } };
  const int N = sizeof k / sizeof k[0];
  if (m < k[0].at || m >= k[N - 1].at) mood = M_NIGHT;
  for (int i = 0; i < N - 1; i++)
    if (m >= k[i].at && m < k[i + 1].at) mixMood(mood, *k[i].md, *k[i + 1].md, (m - k[i].at) * 256 / max(1, k[i + 1].at - k[i].at));

  sky.daylight = clampf(min((m - (sr - 30)) / 80.0f, (ss + 30 - m) / 80.0f), 0, 1);
  sky.night = m < sr - 20 || m > ss + 30;
  int c = sky.code;
  sky.rain = c >= 95 ? 3 : ((c >= 63 && c <= 67) || (c >= 81 && c <= 82)) ? 2 : ((c >= 51 && c <= 61) || c == 80) ? 1 : 0;
  sky.snow = (c >= 71 && c <= 77) || c == 85 || c == 86;
  sky.fog = c == 45 || c == 48;
  sky.overcast = c == 3 || sky.cloud >= 85;

  // grey, darker weather
  int grey = sky.rain ? 190 : sky.overcast ? 150 : sky.cloud > 60 ? 60 : 0;
  if (grey) {
    for (int i = 0; i < 5; i++) mood.sky.c[i] = greyOf(mood.sky.c[i], grey);
    for (int i = 0; i < 4; i++) mood.cl[i] = greyOf(mood.cl[i], grey);
    mood.far = greyOf(mood.far, grey / 2);
    mood.farSide = greyOf(mood.farSide, grey / 2);
  }
  if (sky.rain) {
    int d = sky.rain >= 2 ? 170 : 205;
    for (int i = 0; i < 5; i++) mood.sky.c[i] = scalec(mood.sky.c[i], d);
    for (int i = 0; i < 4; i++) mood.cl[i] = scalec(mood.cl[i], d + 20);
  }
  // smog and fog
  sky.haze = sky.aqi > 110 ? min(150, (sky.aqi - 110) * 3 / 4) : 0;
  sky.hazeCol = mixc({ 70, 60, 58 }, { 214, 192, 156 }, (int)(sky.daylight * 256));
  if (sky.fog) { sky.haze = max(sky.haze, 190); sky.hazeCol = mixc({ 44, 46, 58 }, { 200, 202, 206 }, (int)(sky.daylight * 256)); }

  // sun and moon
  sky.sunUp = m > sr - 6 && m < ss + 6 && !sky.rain && !sky.overcast;
  if (sky.sunUp) {
    float f = clampf((m - sr) / (float)(ss - sr), 0, 1);
    sky.sunX = 18 + (int)(f * 124);
    sky.sunY = 80 - (int)(sinf(PI * f) * 62);
  }
  int nightStart = ss + 20, span = (sr - 20 + 1440) - nightStart;
  int into = (m - nightStart + 1440) % 1440;
  sky.moonUp = sky.night && into < span && !sky.rain && !sky.overcast;
  if (sky.moonUp) {
    float f = into / (float)span;
    sky.moonX = 18 + (int)(f * 124);
    sky.moonY = 66 - (int)(sinf(PI * f) * 52);
  }
  sky.moonPhase = moonPhaseNow();
}

// ================================================================
// Clouds: pixel cumulus in four tones, built once
// ================================================================
struct CloudShape { uint8_t W, H, cx, cy; uint8_t *tone; };   // 4 bits a pixel: 0 rim .. 3 deep shade, 4 empty
CloudShape cshape[5];
struct CloudDef { uint8_t x, y, w, h, speed; };
static const CloudDef BCLOUDS[5] = { { 20, 24, 50, 10, 70 }, { 110, 14, 36, 7, 50 }, { 150, 62, 60, 12, 110 },
                                     { 60, 92, 76, 14, 150 }, { 180, 104, 80, 15, 170 } };

static uint32_t lcg = 12345;
static int rnd(int n) { lcg = lcg * 1664525 + 1013904223; return (int)((lcg >> 8) % (uint32_t)n); }
static float rndf(float a, float b) { return a + (b - a) * rnd(10000) / 10000.0f; }

void makeCloud(CloudShape &c, int w, int h, uint32_t seed) {
  lcg = seed;
  c.W = w + 12;
  c.cy = (int)(1.35f * h) + 2;
  c.H = c.cy + (int)(0.45f * h) + 3;
  c.cx = c.W / 2;
  c.tone = (uint8_t *)malloc((c.W * c.H + 1) / 2);
  uint8_t *M = (uint8_t *)calloc(c.W * c.H, 1);      // shape mask, only while building
  if (!c.tone || !M) { free(c.tone); free(M); c.tone = nullptr; return; }
  float bx[4], by = c.cy - 0.2f * h, br[4];
  for (int k = 0; k < 4; k++) {
    bx[k] = c.cx - w * 0.32f + w * 0.64f * k / 3 + rndf(-2, 2);
    br[k] = h * (0.5f + 0.5f * sinf(PI * (k + 0.5f) / 4)) * rndf(0.85f, 1.1f);
  }
  float rx0 = c.cx - w / 2.0f, rx1 = c.cx + w / 2.0f, ry0 = c.cy - h * 0.25f, ry1 = c.cy + h * 0.45f, rr = h * 0.35f;
  for (int y = 0; y < c.H; y++)
    for (int x = 0; x < c.W; x++) {
      float px = x + 0.5f, py = y + 0.5f;
      bool in = false;
      if (px >= rx0 && px <= rx1 && py >= ry0 && py <= ry1) {
        float qx = px < rx0 + rr ? rx0 + rr - px : px > rx1 - rr ? px - (rx1 - rr) : 0;
        float qy = py < ry0 + rr ? ry0 + rr - py : py > ry1 - rr ? py - (ry1 - rr) : 0;
        in = qx * qx + qy * qy <= rr * rr;
      }
      for (int k = 0; k < 4 && !in; k++) in = (px - bx[k]) * (px - bx[k]) + (py - by) * (py - by) <= br[k] * br[k];
      M[y * c.W + x] = in;
    }
  auto m = [&](int x, int y) { return x >= 0 && x < c.W && y >= 0 && y < c.H && M[y * c.W + x]; };
  int sh = max(2, (int)(h * 0.28f));
  for (int y = 0; y < c.H; y++)
    for (int x = 0; x < c.W; x++) {
      uint8_t t = 4;
      if (m(x, y)) {
        t = 1;
        if (!m(x, y + sh)) t = 2;
        if (!m(x, y + 1)) t = 3;
        if (!m(x, y - 1)) t = 0;
      }
      int i = y * c.W + x;
      if (i & 1) c.tone[i >> 1] |= t << 4; else c.tone[i >> 1] = t;
    }
  free(M);
}

void drawCloud(const CloudShape &c, int cx, int cy, const uint16_t pal[4]) {
  if (!c.tone) return;
  int x0 = cx - c.cx, y0 = cy - c.cy;
  for (int y = 0; y < c.H; y++)
    for (int x = 0; x < c.W; x++) {
      int i = y * c.W + x;
      uint8_t t = (c.tone[i >> 1] >> ((i & 1) * 4)) & 15;
      if (t < 4) P(x0 + x, y0 + y, pal[t]);
    }
}

// ================================================================
// The city skyline (built once)
// ================================================================
struct Bld { int16_t x; uint8_t w, h, ant, box; };
Bld farB[24], nearB[24];
int nFar = 0, nNear = 0;

void makeSkyline(Bld *b, int &n, int hmin, int hmax, uint32_t seed, bool extras) {
  lcg = seed;
  n = 0;
  int x = -2;
  while (x < AW + 2 && n < 24) {
    Bld &d = b[n++];
    d.x = x;
    d.w = 5 + rnd(9);
    d.h = hmin + rnd(hmax - hmin + 1);
    d.ant = (extras && rnd(100) < 25) ? 3 + rnd(5) + (rnd(100) < 60 ? 100 : 0) : 0;   // +100: has a red light
    d.box = extras && rnd(100) < 15;
    x += d.w + rnd(2);
  }
}

// speed lines of the B-roll
struct SpeedLine { int16_t y, x0, speed; uint8_t len, alt; };
SpeedLine speedL[18];

void sceneBegin() {
  for (int i = 0; i < 5; i++) makeCloud(cshape[i], BCLOUDS[i].w, BCLOUDS[i].h, 1000 + 77 * i);
  makeSkyline(farB, nFar, 6, 18, 3, false);
  makeSkyline(nearB, nNear, 5, 28, 9, true);
  lcg = 7;
  for (int i = 0; i < 18; i++) {
    speedL[i] = { (int16_t)(4 + rnd(112)), (int16_t)rnd(300), (int16_t)(260 + rnd(160)), (uint8_t)(14 + rnd(26)), (uint8_t)(i % 3 == 0) };
  }
}

// ================================================================
// Painting the ambient scene
// ================================================================
static inline int catY(int x, int x0, int y0, int x1, int y1, int sag) {
  float t = (x - x0) / (float)(x1 - x0);
  return (int)lroundf(y0 + (y1 - y0) * t + sag * 4 * t * (1 - t));
}
void catenary(int x0, int y0, int x1, int y1, int sag, uint16_t c) {
  int prev = catY(x0, x0, y0, x1, y1, sag);
  for (int x = x0; x <= x1; x++) {
    int y = catY(x, x0, y0, x1, y1, sag);
    P(x, y, c);
    if (abs(y - prev) > 1) for (int k = min(y, prev) + 1; k < max(y, prev); k++) P(x, k, c);
    prev = y;
  }
}

void haloRings(int cx, int cy, int scale256, const RGB *ring, RGB core, int coreR) {
  static const int RR[3] = { 22, 15, 10 }, TH[3] = { 12, 8, 4 };
  for (int i = 0; i < 3; i++) {
    int r = RR[i] * scale256 >> 8;
    uint16_t c = to565(ring[i]);
    for (int y = -r; y <= r; y++)
      for (int x = -r; x <= r; x++)
        if (x * x + y * y < r * r && bayer(cx + x, cy + y) >= TH[i]) P(cx + x, cy + y, c);
  }
  disc(cx, cy, coreR, to565(core));
}

void drawMoon() {
  int cx = sky.moonX, cy = sky.moonY;
  haloRings(cx, cy, 128, mood.halo, mood.halo[2], 0);
  float p = sky.moonPhase;
  float k = (1 - cosf(2 * PI * p)) / 2;                  // lit fraction
  float off = 10 * k * (p < 0.5f ? -1 : 1);
  uint16_t lit = to565(mood.core), dark = to565(mixc(mood.sky.c[1], { 60, 64, 90 }, 120));
  for (int y = -4; y <= 4; y++)
    for (int x = -4; x <= 4; x++) {
      if (x * x + y * y > 18) continue;
      float sx = x - off;
      bool on = sx * sx + y * y > 18 || k > 0.97f;
      P(cx + x, cy + y, on ? lit : dark);
    }
  if (k > 0.5f) { P(cx - 1, cy - 1, to565(mixc(mood.core, { 180, 180, 170 }, 120))); P(cx + 1, cy + 2, to565(mixc(mood.core, { 180, 180, 170 }, 120))); }
}

void drawStars(uint32_t now) {
  int a = sky.night ? 256 : (sky.daylight < 0.15f ? 120 : 0);
  if (!a || sky.overcast || sky.rain) return;
  if (sky.cloud > 50 || sky.haze > 80) a /= 2;
  for (int y = 0; y < 70; y++)
    for (int x = 0; x < AW; x++) {
      uint32_t h = hash32(x * 7919 + y * 104729);
      if ((h & 1023) >= 4) continue;
      int tw = ((h >> 12) + now / 180) % 24;
      int b = (tw < 3 ? 32 : 20) * a >> 8;
      if ((h >> 20) % 7 == 0) b = 32 * a >> 8;
      PB(x, y, 0xFFFC, b);
    }
}

void drawStreaks(uint32_t now) {
  int n = sky.overcast ? 6 : 1 + sky.cloud / 22;
  static const uint8_t SX[6] = { 30, 110, 70, 140, 10, 90 }, SY[6] = { 28, 18, 44, 38, 12, 54 }, SW[6] = { 46, 40, 60, 30, 34, 50 };
  for (int i = 0; i < min(n, 6); i++) {
    int x = ((SX[i] + (int)(now / (1400 + 300 * i)) + 200) % 200) - 20;
    int y = SY[i], w = SW[i];
    bool high = y < 30;
    uint16_t body = to565(high ? mood.cl[3] : mood.cl[1]), hl = to565(high ? mood.cl[2] : mood.cl[0]);
    hspan(x - w / 2 + 1, x + w / 2, y, body);
    hspan(x - w / 2, x + w / 2 + 1, y + 1, body);
    hspan(x - w / 2 + 2, x + w / 2 - 1, y + 2, body);
    hspan(x - w / 2 + 3, x + w / 2 - 6, y, hl);
  }
}

void drawCumulus(uint32_t now) {
  int n = sky.overcast || sky.rain ? 5 : sky.cloud / 18;
  if (!n) return;
  uint16_t pal[4];
  for (int i = 0; i < 4; i++) pal[i] = to565(mood.cl[i]);
  float speed = 0.25f + sky.wind / 30.0f;                 // art pixels per second
  int dir = (sky.windDir > 0 && sky.windDir < 180) ? -1 : 1;
  static const int8_t CY[5] = { 22, 12, 36, 30, 16 };
  static const uint8_t ORDER[5] = { 1, 0, 2, 4, 3 };
  for (int k = 0; k < min(n, 5); k++) {
    int i = ORDER[k];
    int span = AW + 100;
    int x = (int)(i * 53 + now / 1000.0f * speed * (0.7f + 0.15f * i)) * dir;
    x = ((x % span) + span) % span - 50;
    drawCloud(cshape[i], x, CY[i], pal);
  }
}

void drawBirds(uint32_t now) {
  if (sky.daylight < 0.25f || sky.rain) return;
  uint32_t cyc = now % 52000;
  if (cyc > 30000) return;
  int x = 170 - (int)(cyc * 7 / 1000);
  uint16_t c = to565(mixc(mood.near, mood.ink, 120));
  bool up = (now / 220) & 1;
  static const int8_t BX[3] = { 0, 6, 12 }, BY[3] = { 34, 31, 35 };
  for (int i = 0; i < 3; i++) {
    int bx = x + BX[i], by = BY[i] + ((now / 900 + i) & 1);
    bool u = up ^ (i == 1);
    P(bx, by, c);
    P(bx - 1, by - (u ? 1 : 0), c);
    P(bx + 1, by - (u ? 1 : 0), c);
  }
}

void drawSkyline(uint32_t now) {
  uint16_t far = to565(mood.far), farS = to565(mood.farSide);
  for (int i = 0; i < nFar; i++) {
    const Bld &b = farB[i];
    rect(b.x, 86 - b.h, b.w, 120, far);
    for (int y = 86 - b.h; y <= 86; y++) P(b.x + b.w - 1, y, farS);
  }
  // smog / fog thickest near the ground
  if (sky.haze) {
    uint16_t hc = to565(sky.hazeCol);
    for (int y = 0; y < 96; y++) {
      int a = sky.haze * (30 + 70 * y / 96) / 100;
      for (int x = clipA[y]; x < clipB[y]; x++) {
        int lv = (a * 5 + bayer(x, y) * 16) >> 8;
        if (lv) art[y * AW + x] = blend565(art[y * AW + x], hc, lv * 32 / 6);
      }
    }
  }
  uint16_t nr = to565(mood.near), nrS = to565(mood.nearSide);
  int lit = mood.lights.r;
  static const RGB WARM[3] = { { 255, 194, 118 }, { 255, 214, 150 }, { 255, 176, 110 } };
  uint16_t warm[3], refl = to565(mixc(mood.near, mood.sky.c[4], 70));
  for (int i = 0; i < 3; i++) warm[i] = to565(WARM[i]);
  uint32_t slot = now / 45000;
  for (int i = 0; i < nNear; i++) {
    const Bld &b = nearB[i];
    int top = 94 - b.h;
    rect(b.x, top, b.w, 120 - top, nr);
    for (int y = top; y <= 94; y++) P(b.x + b.w - 1, y, nrS);
    if (b.box) rect(b.x + 1, top - 3, 4, 3, nr);
    if (b.ant) {
      int ah = b.ant % 100, ax = b.x + b.w / 2;
      for (int y = top - ah; y < top; y++) P(ax, y, nr);
      if (b.ant >= 100 && sky.daylight < 0.6f && ((now / 900 + i) % 3)) {
        P(ax, top - ah, 0xFA49);
        PB(ax - 1, top - ah, 0xF800, 8); PB(ax + 1, top - ah, 0xF800, 8); PB(ax, top - ah - 1, 0xF800, 8);
      }
    }
    for (int wy = top + 3; wy < 93; wy += 3)
      for (int wx = b.x + 1; wx < b.x + b.w - 2; wx += 2) {
        uint32_t h = hash32(wx * 2654435761u + wy * 40503u + 17);
        int chance = h & 255;
        if ((h >> 8) % 23 == 0) chance = hash32(h + slot) & 255;      // a few windows switch on / off over time
        if (lit > 20) { if (chance * 256 < lit * 30) P(wx, wy, warm[(h >> 16) % 3]); }
        else if (chance < 20) P(wx, wy, refl);
      }
  }
}

void drawRoof(uint32_t now) {
  uint16_t roof = to565(mood.roof), edge = to565(mood.roofEdge), wire = to565(mood.wire);
  catenary(-2, 46, 162, 54, 6, wire);
  catenary(-2, 50, 162, 58, 6, wire);
  rect(0, 96, AW, 24, roof);
  hspan(0, AW, 96, edge);
  rect(118, 84, 23, 12, roof);                             // water tank housing
  hspan(118, 141, 84, edge);
  rect(124, 79, 11, 5, roof);
  hspan(124, 135, 79, edge);
  // planter with plants
  int dl = (int)(sky.daylight * 256);
  uint16_t leaf = to565(mixc({ 24, 40, 34 }, { 46, 92, 62 }, dl)), leafHi = to565(mixc({ 54, 84, 62 }, { 96, 150, 96 }, dl));
  uint16_t box = to565(mixc({ 52, 28, 34 }, { 120, 80, 64 }, dl));
  static const int8_t PX[3] = { 10, 16, 22 }, PR[3] = { 4, 5, 3 };
  for (int i = 0; i < 3; i++) {
    int r = PR[i], top = 90 - (int)(r * 1.4f);
    for (int y = top; y <= 94; y++) {
      float v = (y - (top + 94) / 2.0f) / ((94 - top) / 2.0f + 0.01f);
      int w = (int)(r * sqrtf(fmaxf(0, 1 - v * v)) + 0.5f);
      hspan(PX[i] - w, PX[i] + w + 1, y, leaf);
    }
    P(PX[i] - 1, 90 - (int)(r * 1.2f), leafHi);
    P(PX[i] - 2, 91 - (int)(r * 1.0f), leafHi);
  }
  rect(6, 92, 21, 5, box);
  hspan(6, 27, 92, to565(mixc(mood.roofEdge, { 160, 110, 90 }, 100)));
  // string lights
  uint16_t sw = to565(mixc(mood.roof, mood.roofEdge, 140));
  catenary(30, 86, 112, 88, 5, sw);
  static const RGB BULB[3] = { { 255, 214, 140 }, { 255, 180, 120 }, { 255, 230, 170 } };
  bool on = mood.lights.r > 60;
  for (int k = 0, x = 31; x < 112; x += 6, k++) {
    int y = catY(x, 30, 86, 112, 88, 5) + 1;
    if (!on) { P(x, y, to565(mixc(mood.roofEdge, { 200, 190, 170 }, 90))); continue; }
    RGB c = BULB[k % 3];
    if (((now / 1300) + k * 7) % 11 == 0) c = mixc(c, { 120, 70, 50 }, 110);   // a gentle flicker
    uint16_t cc = to565(c);
    PB(x - 1, y, cc, 9); PB(x + 1, y, cc, 9); PB(x, y - 1, cc, 7); PB(x, y + 1, cc, 9);
    PB(x - 1, y + 1, cc, 4); PB(x + 1, y + 1, cc, 4);
    P(x, y, cc);
  }
}

void drawPrecip(uint32_t now) {
  if (sky.rain) {
    uint16_t c = to565(sky.night ? RGB{ 110, 120, 160 } : mixc(mood.sky.c[3], { 220, 230, 245 }, 150));
    int spc = sky.rain >= 2 ? 3 : 5, len = sky.rain >= 2 ? 5 : 4;
    for (int col = 0; col < AW + 20; col += spc) {
      uint32_t h = hash32(col * 2654435761u);
      int head = (int)((now / 9 + h % 400) % 150) - 10;
      int x = col + (int)(h % spc);
      for (int k = 0; k < len; k++) PB(x - (head - k) / 4, head - k, c, 20 - k * 3);
    }
  } else if (sky.snow) {
    for (int col = 0; col < AW; col += 7) {
      uint32_t h = hash32(col * 2654435761u + 3);
      for (int j = 0; j < 3; j++) {
        int y = (int)((now / 60 + h % 300 + j * 47) % 130) - 5;
        int x = col + (int)(sinf(now / 900.0f + col + j) * 2) + (h % 5);
        P(x, y, 0xFFFF);
      }
    }
  }
  if (sky.rain == 3) {
    if (now > sky.nextFlash) {
      if (sky.nextFlash) sky.flashUntil = now + 140;
      sky.nextFlash = now + 5000 + esp_random() % 9000;
    }
    if (now < sky.flashUntil) {
      for (int y = 0; y < AH; y++) for (int x = clipA[y]; x < clipB[y]; x++) art[y * AW + x] = blend565(art[y * AW + x], 0xFFFF, 12);
      int x = 40 + (sky.nextFlash % 80), y = 0;
      while (y < 70) { int nx = x + (int)(hash32(y * 31 + x) % 5) - 2; line(x, y, nx, y + 6, 0xFFFF); x = nx; y += 6; }
    }
  }
}

// The whole ambient scene into the art buffer (within the current clip)
void drawAmbient(uint32_t now) {
  vgrad(0, AH, 96, mood.sky, 12);
  drawStars(now);
  if (sky.moonUp) drawMoon();
  if (sky.sunUp) {
    float f = clampf((sky.minute - sky.sunrise) / (float)max(1, sky.sunset - sky.sunrise), 0, 1);
    int sc = 256 - (int)(sinf(PI * f) * 90);
    haloRings(sky.sunX, sky.sunY, sc, mood.halo, mood.core, sc > 220 ? 7 : 5);
  }
  drawStreaks(now);
  drawCumulus(now);
  drawBirds(now);
  drawSkyline(now);
  drawRoof(now);
  drawPrecip(now);
}

// ================================================================
// The B-roll sky: bright, fast clouds, speed lines
// ================================================================
static const Grad G_BROLL = { { { 28, 120, 232 }, { 50, 146, 242 }, { 84, 176, 250 }, { 124, 200, 253 }, { 164, 222, 255 } } };

void drawBrollSky(float t) {
  vgrad(0, AH, AH, G_BROLL, 10);
  static const uint16_t CP[4] = { 0xFFFF, 0xEFBF, 0xC6FF, 0xAE5D };
  for (int i = 0; i < 5; i++) {
    const CloudDef &d = BCLOUDS[i];
    int x = (int)fmodf(d.x + d.speed * t + 60, 280) - 60;
    drawCloud(cshape[i], x, d.y, CP);
  }
  for (int i = 0; i < 18; i++) {
    const SpeedLine &s = speedL[i];
    int x = (int)fmodf(s.x0 + t * s.speed, 340) - 100;
    hspan(x, x + s.len, s.y, s.alt ? 0xDF7F : 0xFFFF);
  }
}
