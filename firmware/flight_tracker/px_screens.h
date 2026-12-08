// px_screens.h - what each screen shows.
//
//   idle      the ambient scene, a big clock, date and weather, the nearest plane
//   B-roll    a plane comes near: it swoops in big over a bright sky, holds, zooms off
//   details   everything about it written over the scene, a small plane crossing
//   pages     logbook, info, touch setup, WiFi setup
#pragma once

static inline uint16_t C(RGB c) { return to565(c); }

void fmtThousands(char *out, int v) {
  if (v < 0) { sprintf(out, "%d", v); return; }
  if (v >= 1000000) sprintf(out, "%d,%03d,%03d", v / 1000000, v / 1000 % 1000, v % 1000);
  else if (v >= 1000) sprintf(out, "%d,%03d", v / 1000, v % 1000);
  else sprintf(out, "%d", v);
}

bool haveWeather() { return view.wx.ok || skyOv.on; }

void clockText(char *b, size_t n) {
  struct tm t;
  if (getLocalTime(&t, 0)) snprintf(b, n, "%02d:%02d", t.tm_hour, t.tm_min);
  else strlcpy(b, "--:--", n);
}

const char *weatherWord() {
  static char w[20];
  strlcpy(w, sky.fog ? "fog" : (sky.aqi > 150 && sky.code <= 3) ? "haze" : wxWord(sky.code), sizeof w);
  w[0] = toupper((unsigned char)w[0]);
  return w;
}

int moonLit() { return (int)lroundf((1 - cosf(2 * PI * sky.moonPhase)) / 2 * 100); }

// "6E2145" -> "6E 2145", "IGO2145" -> "IGO 2145"
void spacedFlight(char *out, size_t n, const char *f) {
  auto A = [&](int i) { return isalpha((unsigned char)f[i]) != 0; };
  auto D = [&](int i) { return isdigit((unsigned char)f[i]) != 0; };
  int k = 0;
  if (strlen(f) >= 4 && A(0) && A(1) && A(2) && D(3)) k = 3;
  else if (strlen(f) >= 3 && isalnum((unsigned char)f[0]) && isalnum((unsigned char)f[1]) && D(2) && (A(0) || A(1))) k = 2;
  if (k) snprintf(out, n, "%.*s %s", k, f, f + k);
  else strlcpy(out, f, n);
}

// "Airbus A320neo" -> "A320neo"
const char *shortType() {
  const char *d = fo.p.desc;
  if (!d[0]) return ct.type[0] ? ct.type : "unknown";
  static const char *MAKERS[] = { "Airbus ", "Boeing ", "Embraer ", "Bombardier ", "Cessna ", "ATR ", "Dassault ",
                                  "Gulfstream ", "Beechcraft ", "Piper ", "De Havilland Canada ", "Pilatus ", "Sukhoi " };
  for (auto m : MAKERS) if (!strncmp(d, m, strlen(m))) return d + strlen(m);
  return d;
}

// ================================================================
// Lighting and livery
// ================================================================
RGB airlineRGB(bool accent) {
  if (fo.airline >= 0) return from565(accent ? AIRLINES[fo.airline].accent : AIRLINES[fo.airline].color);
  if (accent) return { 255, 255, 255 };
  return ct.pre[0] ? from565(prefixColour(ct.pre)) : RGB{ 96, 110, 140 };
}

void liveryBroll() {
  Lighting L = { { 108, 118, 200 }, { 271, 264, 246 }, { 204, 230, 255 }, { 22, 30, 78 }, false };
  buildLivery(airlineRGB(false), airlineRGB(true), fo.p.mil, L);
}
void liveryScene() {
  Lighting L = { mood.litShadow, mood.litWarm, mood.sky.c[2], mixc(mood.ink, mood.far, 70), sky.night };
  buildLivery(airlineRGB(false), airlineRGB(true), fo.p.mil, L);
}

// little helicopter (no 3D model for these)
void drawHeli(int cx, int cy, bool flip, uint32_t now) {
  uint16_t body = C(fo.airline >= 0 ? airlineRGB(false) : RGB{ 210, 64, 60 });
  uint16_t dark = C(mixc(mood.ink, mood.far, 70)), glass = C(mixc(mood.sky.c[3], { 255, 255, 255 }, 80));
  int d = flip ? -1 : 1;                              // nose to the left unless flipped
  for (int y = -3; y <= 3; y++) {
    int w = y == -3 || y == 3 ? 3 : y == -2 || y == 2 ? 5 : 6;
    hspan(cx - w, cx + w + 1, cy + y, body);
  }
  for (int k = 0; k < 12; k++) P(cx + d * (6 + k), cy - 1 + (k > 8 ? -1 : 0), body);   // tail boom
  for (int y = -3; y <= 1; y++) P(cx + d * 17, cy + y, body);                        // fin
  for (int y = -2; y <= 0; y++) { P(cx - d * 4, cy + y, glass); P(cx - d * 3, cy + y, glass); }
  hspan(cx - 5, cx + 6, cy + 5, dark);                                               // skids
  P(cx - 3, cy + 4, dark); P(cx + 3, cy + 4, dark);
  P(cx, cy - 4, dark); P(cx, cy - 5, dark);
  int r = (now / 60) & 1 ? 13 : 9;                                                   // rotor blur
  hspan(cx - r, cx + r + 1, cy - 6, dark);
  if ((now / 45) & 1) for (int y = -2; y <= 2; y++) P(cx + d * 17 + (y & 1), cy - 1 + y, dark);
}

// ================================================================
// Idle
// ================================================================
static const char *DAYS[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char *MONTHS[12] = { "January", "February", "March", "April", "May", "June", "July", "August",
                                  "September", "October", "November", "December" };

void screenIdle(uint32_t now) {
  drawAmbient(now);
  scrim(75, 118, C(mood.ink), 180);
  uint16_t hi = C(mood.hi), mid = C(mood.mid), ink = C(mood.ink);
  char b[56];
  clockText(b, sizeof b);
  atext(FONT_AXL, 6, 104, b, hi, ink);
  struct tm t;
  if (getLocalTime(&t, 0)) {
    snprintf(b, sizeof b, "%s, %d %s", DAYS[t.tm_wday % 7], t.tm_mday, MONTHS[t.tm_mon % 12]);
    stext(FONT_S, 14, 222, b, hi, ink);
  }
  if (haveWeather()) {
    int n = snprintf(b, sizeof b, "%d" DEG "  %s", (int)lroundf(sky.temp), weatherWord());
    if (sky.aqi > 100) snprintf(b + n, sizeof b - n, "  " MID "  AQI %d", sky.aqi);
    stext(FONT_S, 14, 235, b, mid, ink);
  }
  // right side: weather details (after a tap), the nearest plane, or what we're doing
  char l1[48] = "", l2[48] = "";
  if (wxPopUntil > now && haveWeather()) {
    snprintf(l1, sizeof l1, "Wind %d km/h %s  " MID "  cloud %d%%", (int)sky.wind, compass(sky.windDir), sky.cloud);
    snprintf(l2, sizeof l2, "Sun %02d:%02d-%02d:%02d  " MID "  moon %d%%", sky.sunrise / 60, sky.sunrise % 60,
             sky.sunset / 60, sky.sunset % 60, moonLit());
  } else if (view.netState == NET_CONNECTING) {
    strcpy(l1, "Connecting");
    snprintf(l2, sizeof l2, "to %.22s...", view.ssid[0] ? view.ssid : "WiFi");
  } else if (view.netState == NET_OFFLINE) {
    strcpy(l1, "No WiFi");
    strcpy(l2, "trying again soon");
  } else if (!view.lastOkMs) {
    strcpy(l1, "Looking for planes...");
  } else {
    float bestD = 1e9;
    int bi = -1;
    for (int i = 0; i < view.n; i++) {
      Geo g = predict(view.p[i], now);
      if (g.age <= STALE_S && g.dist < bestD) { bestD = g.dist; bi = i; }
    }
    if (bi >= 0) {
      Geo g = predict(view.p[bi], now);
      const Plane &p = view.p[bi];
      snprintf(l1, sizeof l1, "Nearest  %s", p.callsign[0] ? p.callsign : p.hex);
      bool coming = g.tcpa > 0 && g.dcpa < g.dist - 0.5f;
      snprintf(l2, sizeof l2, "%.0f km %s  " MID "  %s", g.dist, compass(g.bearing), coming ? "inbound" : "passing");
    } else {
      strcpy(l1, "Quiet sky");
      snprintf(l2, sizeof l2, "%d planes today", lg.today);
    }
  }
  stext(FONT_S, 306, 222, l1, mid, ink, 1);
  stext(FONT_S, 306, 235, l2, mid, ink, 1);
}

// ================================================================
// B-roll (t in seconds, 0 .. BROLL_S)
// ================================================================
const float BROLL_S = 3.25f;

void heroPos(float t, int &x, int &y, int &scale) {   // screen coordinates of the sprite's top-left
  float bob = 6 + 3 * sinf(t * 2.2f);
  scale = 256;
  if (t < 0.95f) { x = (int)(330 + (-8 - 330) * easeOutBack((t - 0.25f) / 0.7f, 1.2f)); y = (int)bob; }
  else if (t < 2.35f) { x = (int)(-8 - 18 * (t - 0.95f) / 1.4f); y = (int)bob; }
  else {
    float e = easeIn3((t - 2.35f) / 0.6f);
    x = (int)(-26 - 640 * e);
    y = (int)(bob - 10 * e);
    scale = (int)(256 * (1 + 0.5f * e));
  }
}

void brollStatus(char *b, size_t n) {
  if (tagHot) strlcpy(b, "OVERHEAD", n);
  else if (fo.s < 0 && fo.g.tcpa > 0) snprintf(b, n, "INBOUND  %d:%02d", (int)fo.g.tcpa / 60, (int)fo.g.tcpa % 60);
  else snprintf(b, n, "PASSING  %.1f KM", fo.g.dist);
}

void screenBroll(uint32_t now, float t) {
  drawBrollSky(t);
  if (t > 0.6f) {
    int a = (int)(14 * clampf((t - 0.6f) / 0.4f, 0, 1));
    atextOutline(FONT_AXL, (300 - (int)(40 * t)) / 2, 64, ct.flight, 0xFFFF, a, 1);
  }
  int fam = familyOf(fo.kind, fo.p.type);
  int x = 0, y = 0, sc = 256;
  if (fam >= 0 && t >= 0.25f) {
    liveryBroll();
    heroPos(t, x, y, sc);
    const PxSprite &sp = *HEROES[fam];
    if (t > 2.4f)                                    // stepped ghosts as it zooms away
      for (int k = 3; k >= 1; k--) blitSprite(sp, x / 2 + k * 18, y / 2, sc, false, k == 1 ? 6 : k == 2 ? 3 : 1);
    blitSprite(sp, x / 2, y / 2, sc);
    if (t > 0.9f && t < 1.6f) {                      // a glint runs along the fuselage
      int gx = x + 60 + (int)(260 * (t - 0.9f) / 0.7f);
      for (int k = -3; k <= 3; k++) srect(gx + 2 * k, 40 - 2 * k, 2, 2, C_WHITE);
    }
  }
  // the airline band
  if (t > 1.0f) {
    float uIn = easeOutBack((t - 1.0f) / 0.45f, 1.1f), uOut = t > 2.35f ? easeIn3((t - 2.35f) / 0.4f) : 0;
    int off = (int)(-220 + 220 * uIn - 260 * uOut) & ~1, oa = off / 2;
    RGB bc = airlineRGB(false);
    int lum = (bc.r * 77 + bc.g * 150 + bc.b * 29) >> 8;
    if (lum > 215) { bc = airlineRGB(true); lum = (bc.r * 77 + bc.g * 150 + bc.b * 29) >> 8; }
    if (lum > 215) { bc = { 40, 48, 90 }; lum = 50; }
    const char *name = ct.airline;
    const PxFont &fa = textW(FONT_AL, name) <= 136 ? FONT_AL : FONT_AM;
    int bw = max(98, textW(fa, name) + 22);
    uint16_t band = C(bc), text = lum > 170 ? C(RGB{ 20, 22, 34 }) : C_WHITE;
    slant(oa - 10, 91, 113, oa + bw, oa + bw - 9, band);
    stripe(91, 113, oa + bw + 2, oa + bw - 7, 5, C_WHITE);
    hspan(oa - 10, oa + bw, 91, C(mixc(bc, { 255, 255, 255 }, 90)));
    atext(fa, oa + 7, 112, name, text, C(scalec(bc, 150)));
    if (t > 1.25f && uOut < 0.5f) {
      char f[16], b[44];
      spacedFlight(f, sizeof f, ct.flight);
      if (ct.from[0] && ct.to[0]) snprintf(b, sizeof b, "%s   %s " ARROW " %s", f, ct.from, ct.to);
      else if (ct.to[0]) snprintf(b, sizeof b, "%s   " ARROW " %s", f, ct.to);
      else snprintf(b, sizeof b, "%s   %s", f, ct.kind);
      stext(FONT_S, off + 16, 192, b, lum > 170 ? C(scalec(bc, 90)) : C(mixc(bc, { 255, 255, 255 }, 190)));
    }
  }
  if (t > 1.4f && t < 2.6f) {
    char b[32];
    brollStatus(b, sizeof b);
    uint16_t sh = C(RGB{ 20, 70, 150 });
    stext(FONT_B, 306, 22, b, C_WHITE, sh, 1);
    stext(FONT_S, 306, 36, fo.p.desc[0] ? fo.p.desc : KIND_NAME[fo.kind], C(RGB{ 230, 244, 255 }), sh, 1);
  }
}

// ================================================================
// Details
// ================================================================
void screenDetails(uint32_t now) {
  drawAmbient(now);
  scrim(47, 76, C(mood.ink), 225);
  uint16_t hi = C(mood.hi), mid = C(mood.mid), low = C(mood.low), ink = C(mood.ink), acc = C(mood.accent);
  char b[56], f[16];

  // the small plane crossing, on its path (dots ahead, a fading trail behind)
  float R = max(cfg.nearbyKm, 3.0f);
  float tp = 0.5f + 0.5f * tanhf(fo.s / (R * 0.55f));
  bool right = flyDir() > 0;
  int px = 150 - (int)(130 * tp);
  float frac = powf(clampf(fo.p.alt / 38000.0f, 0, 1), 0.6f);
  auto pathY = [&](int xx) { return (int)(52 - 12 * frac - 10 * sinf(PI * xx / 160.0f)); };
  auto X = [&](int xx) { return right ? AW - 1 - xx : xx; };
  int py = pathY(px);
  uint16_t dotC = C(mixc(mood.hi, mood.sky.c[2], 80)), trailC = C(mixc(mood.hi, mood.sky.c[3], 50));
  for (int xx = 1; xx < px - 26; xx += 3) P(X(xx), pathY(xx), dotC);
  for (int k = 0; k < 18; k++) PB(X(px + 26 + k), py + 1, trailC, 26 - k * 26 / 18);
  int sc = 256;
  if (popT0 && now - popT0 < 1500) {
    float u = (now - popT0) / 1500.0f;
    sc = 256 + (int)(70 * (u < 0.3f ? easeOutBack(u / 0.3f) : 1 - easeInOut((u - 0.3f) / 0.7f)));
  }
  int fam = familyOf(fo.kind, fo.p.type);
  int cx = X(px + 2);
  if (fam >= 0) {
    liveryScene();
    const PxSprite &sp = *SIDES[fam];
    int w = sp.w * sc >> 8, h = sp.h * sc >> 8;
    blitSprite(sp, cx - w / 2, py - 1 - h / 2, sc, right);
  } else drawHeli(cx, py - 1, right, now);

  // tag under the plane
  if (tagText[0]) {
    int tw = textW(FONT_S, tagText) + 10;
    int tx = constrain(cx * 2 - tw / 2, 4, SCR_W - 4 - tw), ty = (py + 9) * 2;
    if (tagHot) { srect(tx, ty, tw, 14, acc); stext(FONT_S, tx + 5, ty + 11, tagText, ink); }
    else {
      srect(tx, ty, tw, 14, C(mixc(mood.ink, mood.far, 50)));
      srect(tx, ty, tw, 1, C(mixc(mood.ink, mood.accent, 120)));
      stext(FONT_S, tx + 5, ty + 11, tagText, C(mixc(mood.hi, mood.accent, 60)));
    }
  }

  // header: logo, airline, flight, clock, weather
  if (fo.airline >= 0) logo12(6, 5, AIRLINES[fo.airline].logo);
  else {
    uint16_t tc = C(airlineRGB(false));
    rect(7, 5, 10, 12, tc); rect(6, 6, 12, 10, tc);
    hspan(9, 15, 11, C_WHITE); P(12, 9, C_WHITE); P(12, 10, C_WHITE); P(12, 12, C_WHITE); P(9, 10, C_WHITE);
  }
  stext(FONT_B, 42, 20, ct.airline, hi, ink);
  spacedFlight(f, sizeof f, ct.flight);
  if (fo.p.callsign[0] && strcmp(fo.p.callsign, ct.flight)) snprintf(b, sizeof b, "%s  " MID "  %s", f, fo.p.callsign);
  else snprintf(b, sizeof b, "%s  " MID "  %s", f, ct.kind);
  stext(FONT_S, 42, 33, b, mid, ink);
  clockText(b, sizeof b);
  stext(FONT_B, 308, 20, b, hi, ink, 1);
  if (haveWeather()) { snprintf(b, sizeof b, "%d" DEG "  %s", (int)lroundf(sky.temp), weatherWord()); stext(FONT_S, 308, 33, b, mid, ink, 1); }
  if (fo.demo) stext(FONT_S, 308, 46, "demo", acc, ink, 1);

  // route
  if (ct.from[0] || ct.to[0]) {
    const char *A = ct.from[0] ? ct.from : "?", *Bc = ct.to[0] ? ct.to : "?";
    atext(FONT_AL, 6, 82, A, hi, ink);
    atext(FONT_AL, 154, 82, Bc, hi, ink, 1);
    int x0 = max(84, 12 + 2 * textW(FONT_AL, A) + 14), x1 = min(236, 308 - 2 * textW(FONT_AL, Bc) - 14);
    sdots(x0, 148, x1 - x0, 2, 4, 2, C(mixc(mood.low, mood.ink, 60)));
    if (ct.progress >= 0) {
      int xp = x0 + (int)((x1 - x0) * clampf(ct.progress, 0, 1));
      srect(x0, 148, xp - x0, 2, acc);
      srect(xp - 2, 146, 6, 6, C(mixc(mood.accent, { 255, 255, 255 }, 110)));
    }
    if (ct.kmToGo >= 0) { fmtThousands(f, ct.kmToGo); snprintf(b, sizeof b, "%s km to go", f); }
    else strcpy(b, ct.routeKind == 2 ? "arriving" : ct.routeKind == 3 ? "just took off" : "");
    stext(FONT_S, (x0 + x1) / 2, 141, b, mid, ink, 2);
    b[0] = 0;
    if (ct.etaMin >= 0) {
      struct tm t;
      if (getLocalTime(&t, 0)) {
        int m = (t.tm_hour * 60 + t.tm_min + ct.etaMin) % 1440;
        if (ct.etaMin >= 60) snprintf(b, sizeof b, "lands %02d:%02d  " MID "  %dh %02dm", m / 60, m % 60, ct.etaMin / 60, ct.etaMin % 60);
        else snprintf(b, sizeof b, "lands %02d:%02d  " MID "  %d min", m / 60, m % 60, ct.etaMin);
      }
    }
    if (b[0]) stext(FONT_S, (x0 + x1) / 2, 162, b, low, ink, 2);
    stext(FONT_S, 13, 176, ct.fromCity, mid, ink);
    stext(FONT_S, 308, 176, ct.toCity, mid, ink, 1);
  } else {
    atext(FONT_AL, 6, 82, f, hi, ink);
    stext(FONT_S, 13, 176, (!fo.demo && !selRouteLoaded && fo.p.callsign[0]) ? "looking up the route..." : "route not known", mid, ink);
  }
  sdots(12, 184, 296, 1, 2, 1, C(mixc(mood.ink, mood.low, 110)));

  // four columns of numbers
  char val[4][20], sub[4][28];
  fmtThousands(f, fo.p.alt);
  snprintf(val[0], 20, "%s ft", f);
  if (abs(fo.p.vrate) >= 300) { fmtThousands(f, abs(fo.p.vrate)); snprintf(sub[0], 28, "%s%s ft/min", fo.p.vrate > 0 ? "+" : "-", f); }
  else strcpy(sub[0], "level");
  snprintf(val[1], 20, "%d km/h", (int)(fo.p.gs * 1.852f));
  snprintf(sub[1], 28, "%d kt  " MID "  %03d" DEG, (int)fo.p.gs, (int)fo.p.track);
  snprintf(val[2], 20, fo.g.dist < 10 ? "%.1f km" : "%.0f km", fo.g.dist);
  snprintf(sub[2], 28, "%s of you", compass(fo.g.bearing));
  strlcpy(val[3], shortType(), 20);
  strlcpy(sub[3], fo.p.reg[0] && strcmp(fo.p.reg, "demo") ? fo.p.reg : (fo.cargo ? "cargo" : KIND_NAME[fo.kind]), 28);
  static const char *LAB[4] = { "ALTITUDE", "SPEED", "DISTANCE", "AIRCRAFT" };
  for (int i = 0; i < 4; i++) {
    int x = 12 + i * 76;
    stext(FONT_S, x, 196, LAB[i], low);
    stext(FONT_B, x, 211, val[i], i == 2 && fo.g.dist <= cfg.overheadKm ? acc : hi, ink);
    stext(FONT_S, x, 226, sub[i], mid);
  }
}

// ================================================================
// Pages
// ================================================================
void pageBackground(uint32_t now, const char *title) {
  drawAmbient(now);
  scrim(0, 40, C(mood.ink), 236);
  atext(FONT_AM, 6, 14, title, C(mood.hi), C(mood.ink));
}

void screenLog(uint32_t now) {
  pageBackground(now, "Logbook");
  uint16_t hi = C(mood.hi), mid = C(mood.mid), low = C(mood.low), ink = C(mood.ink);
  char b[64], n1[16];
  snprintf(b, sizeof b, "%d of %d airlines", logAirlineCount(), AIRLINE_COUNT);
  stext(FONT_B, 308, 27, b, hi, ink, 1);
  fmtThousands(n1, lg.total);
  snprintf(b, sizeof b, "%s planes spotted  " MID "  %d today", n1, lg.today);
  stext(FONT_S, 12, 58, b, hi, ink);
  if (lg.total) {
    fmtThousands(n1, lg.highest);
    snprintf(b, sizeof b, "closest %.1f km %s  " MID "  highest %s ft", lg.closestKm, lg.closestCs, n1);
    stext(FONT_S, 12, 72, b, mid, ink);
  }
  int shown = 0;
  for (int i = 0; i < AIRLINE_COUNT && shown < 40; i++) {
    if (!logHasAirline(i)) continue;
    logo12(6 + (shown % 10) * 15, 43 + (shown / 10) * 15, AIRLINES[i].logo);
    shown++;
  }
  if (!shown) stext(FONT_S, 12, 120, "Airlines appear here as their planes pass by.", mid, ink);
  b[0] = 0;
  for (int k = 1; k < KIND_N; k++) {
    if (!lg.kind[k]) continue;
    char e[24];
    snprintf(e, sizeof e, "%s%s %lu", b[0] ? "  " MID "  " : "", KIND_SHORT[k], (unsigned long)lg.kind[k]);
    if (textW(FONT_S, b) + textW(FONT_S, e) < 296) strlcat(b, e, sizeof b);
  }
  stext(FONT_S, 12, 228, b, low, ink);
}

void screenInfo(uint32_t now) {
  pageBackground(now, "Info");
  uint16_t hi = C(mood.hi), mid = C(mood.mid), low = C(mood.low), ink = C(mood.ink), acc = C(mood.accent);
  char b[72];
  int y = 46;
  auto L = [&](const char *s, uint16_t c) { stext(FONT_S, 12, y, s, c, ink); y += 13; };
  snprintf(b, sizeof b, "WiFi  %.24s  (%d dBm)", view.ssid, WiFi.RSSI()); L(b, hi);
  L("Settings  http://" HOSTNAME ".local", hi);
  snprintf(b, sizeof b, "      or  http://%s", view.ip); L(b, hi);
  snprintf(b, sizeof b, "Password  %s   (user: admin)", devicePw); L(b, acc);
  snprintf(b, sizeof b, "Location  %.4f, %.4f  %s", homeLat, homeLon, locSource); L(b, mid);
  snprintf(b, sizeof b, "Firmware %s  " MID "  up %lu min  " MID "  %u KB free", FW_VERSION, (unsigned long)(millis() / 60000), ESP.getFreeHeap() / 1024); L(b, low);
  y += 4;
  stext(FONT_B, 12, y, "Buttons", hi, ink); y += 13;
  L("left    tap: next plane    hold: standby", mid);
  L("right   tap: sound    hold: this page    8 s: WiFi", mid);
  y += 4;
  stext(FONT_B, 12, y, "Touch", hi, ink); y += 13;
  L("tap: weather / next plane / skip the intro", mid);
  L("hold: top half demo, bottom half logbook", mid);
  L("swipe: logbook and this page", mid);
  stext(FONT_S, 12, 232, touchCalibrated() ? "Hold here to set up touch again" : "Touch the screen once to set up touch", low, ink);
}

void screenCal(uint32_t now) {
  pageBackground(now, "Touch");
  uint16_t hi = C(mood.hi), mid = C(mood.mid), ink = C(mood.ink), acc = C(mood.accent);
  stext(FONT_B, 70, 108, "Touch setup", hi, ink);
  stext(FONT_S, 70, 126, "Press the centre of each +", mid, ink);
  stext(FONT_S, 70, 139, "firmly, one after another.", mid, ink);
  stext(FONT_S, 70, 152, "(a fingernail works best)", mid, ink);
  char b[16];
  snprintf(b, sizeof b, "%d of 3", min(calStep + 1, 3));
  stext(FONT_S, 70, 170, b, acc, ink);
  int s = min(calStep, 2), x = CAL_PT[s][0], y = CAL_PT[s][1];
  srect(x - 12, y, 25, 1, acc);
  srect(x, y - 12, 1, 25, acc);
  srect(x - 2, y - 2, 5, 1, acc); srect(x - 2, y + 2, 5, 1, acc); srect(x - 2, y - 2, 1, 5, acc); srect(x + 2, y - 2, 1, 5, acc);
}

void screenPortal(uint32_t now) {
  pageBackground(now, "WiFi setup");
  uint16_t hi = C(mood.hi), mid = C(mood.mid), low = C(mood.low), ink = C(mood.ink), acc = C(mood.accent);
  stext(FONT_S, 12, 60, "No known WiFi here. To add one:", hi, ink);
  stext(FONT_S, 12, 80, "1.  On your phone, join the WiFi", mid, ink);
  stext(FONT_B, 30, 98, "Skywatch-Setup", acc, ink);
  stext(FONT_S, 12, 120, "2.  A page opens (or visit 192.168.4.1)", mid, ink);
  stext(FONT_S, 12, 136, "3.  Configure WiFi, pick your network, Save", mid, ink);
  stext(FONT_S, 12, 162, "Only 2.4 GHz networks. Saved ones are kept.", low, ink);
  stext(FONT_S, 12, 176, "Known WiFi is tried again in 5 minutes.", low, ink);
  stext(FONT_S, 12, 200, "Right button: cancel and retry now", low, ink);
}

// a small message at the top, over anything
void drawToast(uint32_t now) {
  if (toastUntil <= now) return;
  int tw = textW(FONT_S, toastText) + 18, x = SCR_W / 2 - tw / 2;
  uint8_t keep = opLayer;
  opLayer = 2;
  srect(x, 6, tw, 17, C(mixc(mood.ink, { 0, 0, 0 }, 80)));
  srect(x, 6, tw, 1, C(mood.accent));
  stext(FONT_S, SCR_W / 2, 19, toastText, C(mood.hi), -1, 2);
  opLayer = keep;
}
