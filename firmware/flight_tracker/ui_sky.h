// ui_sky.h - the sky strip: colours follow the real sun (sunrise / sunset from
// the weather service), clouds / rain / fog / smog follow the real weather, the
// moon shows its real phase, and the plane overhead flies across it.
// Every pixel is computed on the fly, so any rectangle can be redrawn cheaply.
#pragma once

struct Cloud { int16_t x, yc, w; uint8_t n; int8_t px[4], py[4]; uint8_t pr[4]; };

struct Sky {
  // where it is on screen (set by the layout)
  int   y0 = MENU_H, h = 92;
  bool  caption = false;            // flight caption drawn over the sky (flyover)
  // inputs
  int   minute = 720;               // local time, minutes since midnight
  int   sunrise = 390, sunset = 1080;
  int   code = 0, cloud = 15, aqi = 0;
  float temp = 25, wind = 6;
  int   windDir = 270;
  float moonPhase = 0.5;            // 0 new, 0.5 full
  // derived
  RGB   row[SKY_MAXH];
  uint8_t hazeRow[SKY_MAXH];
  RGB   hazeCol;
  int   starA = 0;
  bool  sunUp = false, moonUp = false;
  int   sunX = 0, sunY = 0, sunDim = 0;
  RGB   sunCol;
  int   moonX = 0, moonY = 0;
  RGB   cloudCol, cloudShade, groundCol;
  int   rain = 0;                   // 0 none, 1 light, 2 heavy, 3 storm
  bool  snow = false, fog = false, overcast = false;
  bool  night = false;
  float daylight = 1;               // 0 night .. 1 full day
  int   nCloud = 0;
  Cloud cl[7];
  int   cloudKey = -1;
  uint32_t animT = 0;               // advances only on full redraws (keeps partial redraws seamless)
  bool  flash = false;
} sky;

uint8_t skyline[SCR_W], skyKind[SCR_W];

// Caption (flight number etc.) drawn over the sky during a flyover
const int CAP_H = 36;
GFXcanvas1 capCanvas(SCR_W, CAP_H);
static inline bool capBit(int x, int y) {
  if (x < 0 || y < 0 || x >= SCR_W || y >= CAP_H) return false;
  return capCanvas.getBuffer()[y * ((SCR_W + 7) / 8) + (x >> 3)] & (0x80 >> (x & 7));
}

struct SkyPlane {
  bool on = false;
  int x = 0, y = 0;                 // top-left, sky coordinates
  uint8_t spr = 0;
  int sc = 1;                       // 2 = big (flyover)
  bool flip = false;                // true = flying left
  uint16_t pal[8];
  bool lights = false;
  int beaconX = 0, beaconY = 0, strobeX = 0, strobeY = 0;
  int trailLen = 0, trailY = 0;
  uint32_t t = 0;
} sp;

// ---------------- setup ----------------
void buildSkyline() {
  uint32_t s = 0xC0FFEE;
  auto rnd = [&](int n) { s = s * 1664525 + 1013904223; return (int)((s >> 8) % n); };
  int x = 0;
  while (x < SCR_W) {
    int r = rnd(100);
    int w, h, k;
    if (r < 70) { w = 6 + rnd(12); h = 5 + rnd(11); k = 1; }
    else if (r < 93) { w = 5 + rnd(5); h = 4 + rnd(4); k = 0; }
    else { w = 3; h = 17 + rnd(4); k = 2; }
    for (int i = 0; i < w && x + i < SCR_W; i++) {
      int hh = h;
      if (k == 0) { float u = (i + 0.5f) / w * 2 - 1; hh = (int)(h * sqrtf(fmaxf(0, 1 - u * u)) + 1.5f); }
      skyline[x + i] = hh;
      skyKind[x + i] = k;
    }
    x += w;
  }
}

static void makeClouds() {
  int n = sky.overcast || sky.rain ? 7 : min(7, sky.cloud / 14);
  int key = n * 100 + sky.code + sky.h * 10000;
  if (key == sky.cloudKey) return;
  sky.cloudKey = key;
  sky.nCloud = n;
  uint32_t s = 12345 + key;
  auto rnd = [&](int m) { s = s * 1664525 + 1013904223; return (int)((s >> 8) % m); };
  for (int i = 0; i < n; i++) {
    Cloud &c = sky.cl[i];
    c.w = 30 + rnd(46);
    c.x = (i * (SCR_W + 100)) / max(n, 1) + rnd(40);
    c.yc = 12 + rnd(max(4, sky.h - 46));
    c.n = 3 + rnd(2);
    for (int k = 0; k < c.n; k++) {
      c.px[k] = (int8_t)(c.w * (k + 0.5f) / c.n);
      c.pr[k] = 7 + rnd(8);
      c.py[k] = -(int8_t)rnd(6);
    }
  }
}

float moonPhaseNow() {
  time_t now = time(nullptr);
  if (now < 1600000000) return 0.5;
  double days = (now - 947182440.0) / 86400.0;          // since the new moon of 6 Jan 2000
  double p = fmod(days / 29.530588853, 1.0);
  return p < 0 ? p + 1 : p;
}

// ---------------- derive colours from time + weather ----------------
struct KF { int m; RGB top, bot; };

void computeSky() {
  const RGB NT = { 5, 8, 26 }, NB = { 18, 26, 58 };
  int sr = sky.sunrise, ss = sky.sunset, noon = (sr + ss) / 2, m = sky.minute;
  KF k[] = {
    { sr - 90, NT, NB },
    { sr - 30, { 28, 34, 86 }, { 110, 80, 120 } },
    { sr, { 50, 70, 140 }, { 250, 160, 110 } },
    { sr + 50, { 70, 140, 225 }, { 180, 215, 240 } },
    { noon, { 45, 125, 230 }, { 150, 205, 248 } },
    { ss - 60, { 70, 125, 210 }, { 245, 205, 140 } },
    { ss, { 60, 55, 125 }, { 250, 125, 85 } },
    { ss + 35, { 22, 24, 62 }, { 95, 55, 95 } },
    { ss + 90, NT, NB },
  };
  RGB top = NT, bot = NB;
  for (int i = 0; i < 8; i++) {
    if (m >= k[i].m && m < k[i + 1].m) {
      int t = (m - k[i].m) * 256 / max(1, k[i + 1].m - k[i].m);
      top = mixc(k[i].top, k[i + 1].top, t);
      bot = mixc(k[i].bot, k[i + 1].bot, t);
    }
  }
  sky.daylight = clampf(min((m - (sr - 30)) / 80.0f, (ss + 30 - m) / 80.0f), 0, 1);
  sky.night = m < sr - 20 || m > ss + 30;

  int c = sky.code;
  sky.rain = c >= 95 ? 3 : ((c >= 63 && c <= 67) || (c >= 81 && c <= 82)) ? 2 : ((c >= 51 && c <= 61) || c == 80) ? 1 : 0;
  sky.snow = (c >= 71 && c <= 77) || c == 85 || c == 86;
  sky.fog = c == 45 || c == 48;
  sky.overcast = c == 3 || sky.cloud >= 85;

  int greyMix = sky.rain ? 200 : sky.overcast ? 150 : sky.cloud > 60 ? 70 : 0;
  int darken = sky.rain >= 2 ? 170 : sky.rain ? 200 : 256;
  for (int y = 0; y < sky.h; y++) {
    int t = y * 256 / (sky.h - 1);
    t = t * t / 256 + t / 4;
    if (t > 256) t = 256;
    RGB col = mixc(top, bot, t);
    if (greyMix) {
      int l = (col.r * 77 + col.g * 150 + col.b * 29) >> 8;
      col = mixc(col, { (int16_t)l, (int16_t)l, (int16_t)(l + 6) }, greyMix);
    }
    sky.row[y] = scalec(col, darken);
  }

  // smog / fog veil, thicker near the ground
  int haze = sky.aqi > 100 ? min(170, (sky.aqi - 100) * 9 / 10) : 0;
  sky.hazeCol = mixc({ 60, 52, 52 }, { 206, 186, 150 }, (int)(sky.daylight * 256));
  if (sky.fog) { haze = max(haze, 190); sky.hazeCol = mixc({ 42, 44, 54 }, { 196, 198, 200 }, (int)(sky.daylight * 256)); }
  for (int y = 0; y < sky.h; y++) sky.hazeRow[y] = haze * (90 + 166 * y / sky.h) / 256;

  // sun
  sky.sunUp = m > sr - 8 && m < ss + 8;
  if (sky.sunUp) {
    float f = clampf((m - sr) / (float)(ss - sr), 0, 1);
    float h = sinf(PI * f);
    sky.sunX = 24 + (int)(f * 272);
    sky.sunY = (sky.h - 22) - (int)(h * (sky.h - 40));
    sky.sunCol = mixc({ 255, 140, 60 }, { 255, 246, 220 }, (int)(clampf(h * 2.2f, 0, 1) * 256));
    sky.sunDim = sky.rain || sky.overcast ? 215 : sky.fog ? 170 : sky.cloud > 50 ? 90 : 0;
  }
  // moon (only shown at night)
  int nightStart = ss + 20, span = (sr - 20 + 1440) - nightStart;
  int into = (m - nightStart + 1440) % 1440;
  sky.moonUp = sky.night && into < span;
  if (sky.moonUp) {
    float f = into / (float)span;
    sky.moonX = 24 + (int)(f * 272);
    sky.moonY = (sky.h - 26) - (int)(sinf(PI * f) * (sky.h - 44));
  }
  sky.moonPhase = moonPhaseNow();

  sky.starA = sky.night ? 255 : 0;
  if (!sky.night && (m < sr || m > ss)) sky.starA = 110;
  if (sky.overcast || sky.rain) sky.starA = 0;
  else if (sky.cloud > 50 || haze > 80) sky.starA /= 2;

  RGB cd = { 250, 250, 252 }, cdS = { 210, 216, 228 };
  RGB cn = { 52, 58, 84 }, cnS = { 34, 38, 60 };
  int dl = (int)(sky.daylight * 256);
  sky.cloudCol = mixc(cn, cd, dl);
  sky.cloudShade = mixc(cnS, cdS, dl);
  int twi = min(abs(m - sr), abs(m - ss));
  if (twi < 70 && !sky.night) {
    int g = (70 - twi) * 200 / 70;
    sky.cloudCol = mixc(sky.cloudCol, { 255, 200, 170 }, g);
    sky.cloudShade = mixc(sky.cloudShade, { 190, 120, 140 }, g);
  }
  if (sky.overcast || sky.rain) {
    int l = 70 + (int)(sky.daylight * 100);
    sky.cloudCol = mixc(sky.cloudCol, { (int16_t)l, (int16_t)(l + 3), (int16_t)(l + 10) }, 190);
    sky.cloudShade = scalec(sky.cloudCol, 200);
  }
  sky.groundCol = mixc({ 10, 12, 24 }, { 56, 66, 84 }, dl);
  makeClouds();
}

// ---------------- the plane ----------------
static inline uint8_t sprPix(const SpriteDef &s, int x, int y) {
  uint8_t b = s.px[y * ((s.w + 1) / 2) + x / 2];
  return (x & 1) ? (b & 15) : (b >> 4);
}

// Picks colours for the plane: livery by day, a dark shape with lit windows and
// blinking lights at night.
void setSkyPlane(int spr, bool flip, uint16_t tail, uint16_t tailAccent, bool noWindows, bool military) {
  sp.spr = spr;
  sp.flip = flip;
  bool night = sky.night;
  RGB body = military ? RGB{ 132, 140, 118 } : RGB{ 246, 246, 248 };
  RGB shade = military ? RGB{ 100, 108, 92 } : RGB{ 196, 200, 210 };
  RGB win = { 44, 52, 72 };
  RGB tl = from565(tail), ta = from565(tailAccent);
  RGB cockpit = { 30, 38, 58 };
  if (night) {
    body = military ? RGB{ 40, 44, 40 } : RGB{ 44, 50, 74 };
    shade = scalec(body, 190);
    win = { 255, 214, 120 };
    cockpit = { 255, 230, 160 };
    tl = scalec(tl, 120);
    ta = scalec(ta, 120);
  }
  if (noWindows) win = body;
  sp.pal[0] = 0;
  sp.pal[1] = to565(body);
  sp.pal[2] = to565(shade);
  sp.pal[3] = to565(win);
  sp.pal[4] = to565(tl);
  sp.pal[5] = to565(ta);
  sp.pal[6] = to565(cockpit);
  sp.pal[7] = night ? to565({ 70, 76, 100 }) : to565({ 130, 132, 140 });
  sp.lights = night;
  const SpriteDef &s = SPRITES[spr];
  // beacon on top of the body at mid length, strobe at the tail tip
  int mx = s.w / 2;
  sp.beaconY = 0;
  for (int y = 0; y < s.h; y++) if (sprPix(s, mx, y) == 1) { sp.beaconY = y - 1; break; }
  sp.beaconX = flip ? s.w - 1 - mx : mx;
  int tx = 1, ty = 0;
  for (int y = 0; y < s.h && !ty; y++)
    for (int x = 0; x < s.w / 3; x++) if (sprPix(s, x, y)) { tx = x; ty = y; break; }
  sp.strobeX = flip ? s.w - 1 - tx : tx;
  sp.strobeY = ty;
}

// ---------------- one pixel of sky ----------------
static inline RGB skyPixel(int x, int y) {
  RGB c = sky.row[y];
  int gh = sky.h >= 90 ? skyline[x] : skyline[x] * sky.h / 90;
  if (y >= sky.h - gh) {                                   // buildings and trees
    c = sky.groundCol;
    if (skyKind[x] == 2 && y == sky.h - gh && sky.night && ((sky.animT / 700) & 1)) c = { 255, 40, 40 };
    else if (skyKind[x] == 1 && sky.night && (x % 3 == 1) && (y % 3 == 1) && (hash32(x * 131 + y * 977) % 5 == 0))
      c = { 255, 205, 110 };
  } else {
    if (sky.starA && y < sky.h - 20) {
      uint32_t h = hash32(x * 7919 + y * 104729);
      if ((h & 1023) < 2) {
        int b = 110 + ((h >> 12) + sky.animT / 160) % 146;
        c = mixc(c, { 255, 255, 236 }, b * sky.starA >> 8);
      }
    }
    if (sky.moonUp) {
      int dx = x - sky.moonX, dy = y - sky.moonY;
      int d2 = dx * dx + dy * dy;
      if (d2 <= 36) {
        float p = sky.moonPhase;
        float k = (1 - cosf(2 * PI * p)) / 2;               // lit fraction
        float off = 12 * k * (p < 0.5f ? -1 : 1);
        float sx = dx - off;
        bool lit = sx * sx + dy * dy > 36 || k > 0.97f;
        c = lit ? RGB{ 236, 236, 214 } : mixc(c, { 46, 50, 70 }, 140);
      } else if (d2 < 150) {
        c = mixc(c, { 200, 210, 230 }, (150 - d2) / 4);
      }
    }
    if (sky.sunUp) {
      int dx = x - sky.sunX, dy = y - sky.sunY;
      int d2 = dx * dx + dy * dy;
      if (d2 < 400) {
        int vis = 256 - sky.sunDim;
        if (d2 <= 49) c = mixc(c, sky.sunCol, vis);
        else c = mixc(c, sky.sunCol, (int)((1 - (sqrtf(d2) - 7) / 13) * 120) * vis >> 8);
      }
    }
    // clouds (drift with the wind)
    if (sky.nCloud) {
      float speed = 0.35f + sky.wind / 18.0f;
      int dir = (sky.windDir > 0 && sky.windDir < 180) ? -1 : 1;
      int off = (int)(sky.animT / 1000.0f * speed) * dir;
      for (int i = 0; i < sky.nCloud; i++) {
        const Cloud &cl = sky.cl[i];
        int cx = ((cl.x + off) % (SCR_W + 100) + (SCR_W + 100)) % (SCR_W + 100) - 70;
        if (x < cx - 15 || x > cx + cl.w + 15 || y < cl.yc - 24 || y > cl.yc + 5) continue;
        bool in = (y >= cl.yc - 4 && y <= cl.yc + 4 && x >= cx && x <= cx + cl.w);
        for (int k = 0; k < cl.n && !in; k++) {
          int dx = x - (cx + cl.px[k]), dy = y - (cl.yc + cl.py[k] - cl.pr[k] / 2);
          in = dx * dx + dy * dy <= cl.pr[k] * cl.pr[k];
        }
        if (in) { c = y > cl.yc + 1 ? sky.cloudShade : sky.cloudCol; break; }
      }
    }
  }
  // contrail behind the plane
  if (sp.on && sp.trailLen > 0 && y >= sp.trailY && y <= sp.trailY + sp.sc) {
    const SpriteDef &s = SPRITES[sp.spr];
    int d = sp.flip ? x - (sp.x + s.w * sp.sc) : sp.x - x;
    if (d >= 0 && d < sp.trailLen) {
      int a = (sp.trailLen - d) * (y < sp.trailY + sp.sc ? 190 : 90) / sp.trailLen;
      c = mixc(c, { 250, 250, 255 }, a);
    }
  }
  // the plane
  if (sp.on) {
    const SpriteDef &s = SPRITES[sp.spr];
    int lx = x - sp.x, ly = y - sp.y;
    if (lx >= 0 && ly >= 0 && lx < s.w * sp.sc && ly < s.h * sp.sc) {
      lx /= sp.sc;
      ly /= sp.sc;
      int sx = sp.flip ? s.w - 1 - lx : lx;
      uint8_t i = sprPix(s, sx, ly);
      if (i == 7 && ((sp.t / 60) & 1)) i = 0;              // spinning rotor / propeller
      if (i) c = from565(sp.pal[i]);
      if (sp.lights) {
        if (lx == sp.beaconX && ly == sp.beaconY && ((sp.t / 450) & 1)) c = { 255, 40, 30 };
        if (lx == sp.strobeX && ly == sp.strobeY && (sp.t % 1300) < 120) c = { 255, 255, 255 };
      }
    }
  }
  // rain / snow
  if (sky.rain || sky.snow) {
    int spc = sky.snow ? 9 : sky.rain >= 2 ? 4 : 7;
    int col = x / spc;
    uint32_t h = hash32(col * 2654435761u);
    if (sky.snow) {
      int fx = col * spc + (int)(sinf(sky.animT / 700.0f + col) * 2) + 4;
      int head = (int)((sky.animT / 40 + h % 300) % (sky.h + 10)) - 5;
      if (x == fx && (y == head || y == head - 37 || y == head + 41)) c = { 255, 255, 255 };
    } else if (x == col * spc + (int)(h % spc)) {
      int len = sky.rain >= 2 ? 7 : 5;
      int head = (int)((sky.animT / 7 + h % 300) % (sky.h + 16)) - 8;
      if (y <= head && y > head - len) c = mixc(c, sky.night ? RGB{ 110, 120, 150 } : RGB{ 200, 214, 236 }, 150);
    }
  }
  if (sky.flash) c = mixc(c, { 255, 255, 255 }, 150);
  if (sky.hazeRow[y]) c = mixc(c, sky.hazeCol, sky.hazeRow[y]);
  if (sky.caption && y < CAP_H) {
    if (capBit(x, y)) c = { 255, 255, 255 };
    else if (capBit(x - 1, y - 1) || capBit(x - 2, y - 1)) c = mixc(c, { 0, 0, 0 }, 170);
  }
  return c;
}

void renderSkyRect(Sink &s, int x0, int y0, int w, int h) {
  if (x0 < 0) { w += x0; x0 = 0; }
  if (y0 < 0) { h += y0; y0 = 0; }
  if (x0 + w > SCR_W) w = SCR_W - x0;
  if (y0 + h > sky.h) h = sky.h - y0;
  if (w <= 0 || h <= 0) return;
  s.begin(x0, sky.y0 + y0, w, h);
  for (int y = y0; y < y0 + h; y++) {
    for (int x = 0; x < w; x++) lineBuf[x] = to565(skyPixel(x0 + x, y));
    s.row(lineBuf, w);
  }
  s.end();
}
