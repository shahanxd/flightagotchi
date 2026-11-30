// ui_screens.h - what is drawn where.
//
//   menu bar    0-15    name, temperature, clock, live dot (or a toast)
//   sky        16-123   real sky; idle: a dot-matrix clock; plane: the plane mascot + its tag
//   panel     124-239   idle: the eyes on their face plate; plane: a boarding pass
#pragma once

void fmtThousands(char *out, int v) {
  if (v < 0) { sprintf(out, "%d", v); return; }
  if (v >= 1000) sprintf(out, "%d,%03d", v / 1000, v % 1000);
  else sprintf(out, "%d", v);
}
void upperStr(char *s) { for (; *s; s++) *s = toupper((unsigned char)*s); }

bool haveWeather() { return view.wx.ok || skyOv.on; }

int moonLit() { return (int)lroundf((1 - cosf(2 * PI * sky.moonPhase)) / 2 * 100); }

// degree ring after text drawn with the plain font (size s)
void degreeAt(Pen &p, int x, int y, int s, uint16_t c) { p.ring(x + s, y + s, s, c); }

void planeGlyph(Pen &p, int x, int y, uint16_t c) {
  p.fill(x, y - 1, 12, 3, c);
  p.tri(x + 5, y, x + 8, y, x + 3, y - 6, c);
  p.tri(x + 5, y, x + 8, y, x + 3, y + 6, c);
  p.tri(x, y, x + 2, y, x - 1, y - 4, c);
  p.tri(x + 11, y - 1, x + 11, y + 1, x + 13, y, c);
}

// 32x32 logo with rounded corners (or a coloured tile with the airline code)
void drawLogo(Pen &p, int x, int y, int airline, const char *pre, uint16_t bg) {
  if (airline >= 0) p.image(x, y, 32, 32, AIRLINES[airline].logo);
  else {
    p.fill(x, y, 32, 32, pre[0] ? prefixColour(pre) : 0x3186);
    if (pre[0]) p.textC(x + 16, y + 12, 1, C_WHITE, pre);
    else planeGlyph(p, x + 9, y + 16, C_WHITE);
  }
  static const uint8_t K[4] = { 3, 2, 1, 1 };      // rounded corners, radius ~4
  for (int r = 0; r < 4; r++) {
    p.hline(x, y + r, K[r], bg); p.hline(x + 32 - K[r], y + r, K[r], bg);
    p.hline(x, y + 31 - r, K[r], bg); p.hline(x + 32 - K[r], y + 31 - r, K[r], bg);
  }
}

// ================================================================
// Menu bar
// ================================================================
void drawMenuBar(Pen &p) {
  uint32_t now = millis();
  bool toastOn = toastUntil > now;
  p.fill(0, 0, SCR_W, MENU_H, toastOn ? C_AMBER : C_BAR);
  p.hline(0, MENU_H - 1, SCR_W, C_BLACK);
  if (toastOn) { p.text(8, 4, 1, C_BLACK, toastText); return; }
  planeGlyph(p, 7, 7, C_BLACK);
  p.text(24, 4, 1, C_BLACK, "flightagotchi");
  if (!cfg.sound) p.text(106, 4, 1, C_BLACK, "[muted]");
  char t[8] = "--:--";
  struct tm tm;
  if (getLocalTime(&tm, 0)) snprintf(t, sizeof t, "%02d:%02d", tm.tm_hour, tm.tm_min);
  uint16_t dot;
  if (view.netState == NET_OFFLINE) dot = C_RED;
  else if (view.netState != NET_ONLINE || !view.lastOkMs) dot = (now / 500) & 1 ? C_AMBER : C_BAR;
  else dot = now - view.lastOkMs < 15000 ? 0x0560 : C_AMBER;
  p.disc(SCR_W - 9, 7, 3, dot);
  p.textR(SCR_W - 17, 4, 1, C_BLACK, t);
  if (haveWeather()) {
    char b[8];
    snprintf(b, sizeof b, "%d C", (int)lroundf(sky.temp));
    int x = SCR_W - 56 - (int)strlen(b) * 6;
    p.text(x, 4, 1, C_BLACK, b);
    degreeAt(p, x + ((int)strlen(b) - 2) * 6 + 1, 3, 1, C_BLACK);
  }
}

// ================================================================
// Sky overlays: idle clock, weather popup
// ================================================================
const Rect CLOCK_RECT = { 8, SKY_Y + 6, 178, SKY_Y + 82 };
const Rect POPUP_RECT = { 30, SKY_Y + 9, 290, SKY_Y + 99 };

bool clockVisible() { return !plane.on && !ghost.on && wxPopUntil <= millis(); }

void glass(Pen &p, Rect r, int rad) {               // rounded, darkened "glass" card
  for (int y = max((int)r.y0, p.oy); y < min((int)r.y1, p.oy + BAND_H); y++) {
    int dy = y < r.y0 + rad ? r.y0 + rad - y : y >= r.y1 - rad ? y - (r.y1 - rad - 1) : 0;
    int inset = dy ? rad - (int)sqrtf((float)(rad * rad - dy * dy)) : 0;
    p.shade(r.x0 + inset, y, r.w() - 2 * inset, 1, rgb565(8, 10, 16), 22);
  }
}

void drawSkyOverlay(Pen &p, Rect clip) {
  uint32_t now = millis();
  char b[48];
  if (wxPopUntil > now && overlaps(POPUP_RECT, clip)) {
    Rect r = POPUP_RECT;
    glass(p, r, 9);
    if (!haveWeather()) { dotText(p, r.x0 + 14, r.y0 + 36, "NO WEATHER YET", 2, C_SOFT); return; }
    snprintf(b, sizeof b, "%d", (int)lroundf(sky.temp));
    dotText(p, r.x0 + 12, r.y0 + 12, b, 4, C_WHITE);
    int w = dotWidth(b, 4);
    p.ring(r.x0 + 12 + w + 5, r.y0 + 15, 3, C_WHITE);
    strlcpy(b, sky.fog ? "fog" : wxWord(sky.code), sizeof b);
    upperStr(b);
    dotText(p, r.x0 + 34 + w, r.y0 + 14, b, 2, C_WHITE);
    snprintf(b, sizeof b, "WIND %d KM/H %s   CLOUD %d%%", (int)sky.wind, compass(sky.windDir), sky.cloud);
    p.text(r.x0 + 34 + w, r.y0 + 32, 1, C_SOFT, b);
    snprintf(b, sizeof b, "AIR QUALITY %d  %s", sky.aqi, aqiWord(sky.aqi));
    upperStr(b);
    p.text(r.x0 + 12, r.y0 + 52, 1, sky.aqi > 150 ? C_AMBER : C_SOFT, b);
    snprintf(b, sizeof b, "SUN %02d:%02d - %02d:%02d    MOON %d%%", sky.sunrise / 60, sky.sunrise % 60,
             sky.sunset / 60, sky.sunset % 60, moonLit());
    p.text(r.x0 + 12, r.y0 + 66, 1, C_SOFT, b);
    return;
  }
  if (!clockVisible() || !overlaps(CLOCK_RECT, clip)) return;
  glass(p, CLOCK_RECT, 10);
  struct tm t;
  bool have = getLocalTime(&t, 0);
  if (have) snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
  else strcpy(b, "--:--");
  dotText(p, 18, SKY_Y + 13, b, 5, C_WHITE);
  if (have) {
    strftime(b, sizeof b, "%a %d %b", &t);
    upperStr(b);
    p.text(19, SKY_Y + 55, 1, C_SOFT, b);
  }
  if (haveWeather()) {
    snprintf(b, sizeof b, "%d  %s", (int)lroundf(sky.temp), sky.fog ? "fog" : wxWord(sky.code));
    upperStr(b);
    if (sky.aqi > 100) { char a[16]; snprintf(a, sizeof a, "  AQI %d", sky.aqi); strlcat(b, a, sizeof b); }
    p.text(19, SKY_Y + 67, 1, C_WHITE, b);
    int dx = 19 + (snprintf(nullptr, 0, "%d", (int)lroundf(sky.temp))) * 6;
    p.ring(dx + 1, SKY_Y + 68, 1, C_WHITE);
  }
}

// ================================================================
// The tag under the plane ("closest 0.5 km in 0:18")
// ================================================================
Rect tagRect() {
  if (!plane.on || !tagText[0]) return { 0, 0, 0, 0 };
  Rect pr = planeRect(plane);
  int w = strlen(tagText) * 6 + 8, h = 11;
  int x = constrain((int)plane.cx - w / 2, 2, SCR_W - w - 2);
  int y = pr.y1 + 1;
  if (y + h > PANEL_Y - 2) y = pr.y0 - h - 1;
  return mkRect(x, y, w, h);
}

void drawPlaneTag(Pen &p, Rect clip) {
  Rect r = tagRect();
  if (r.empty() || !overlaps(r, clip)) return;
  glass(p, r, 4);
  p.text(r.x0 + 4, r.y0 + 2, 1, tagHot ? C_AMBER : C_WHITE, tagText);
}

// ================================================================
// Panel: idle face, boarding pass
// ================================================================
void drawIdlePanel(Pen &p) {
  drawPlate(p, PANEL_DOCK, true);
  if (eyesAt == AT_PANEL) drawEyes(p, { PANEL_DOCK.cx, PANEL_DOCK.cy, 1.0f }, MAIN_AREA);
  char b[48];
  uint32_t now = millis();
  if (view.netState == NET_CONNECTING) snprintf(b, sizeof b, view.ssid[0] ? "CONNECTING TO %.18s" : "CONNECTING...", view.ssid);
  else if (view.netState == NET_OFFLINE) strcpy(b, "NO WIFI - RETRYING");
  else if (!view.lastOkMs) strcpy(b, "LOOKING FOR PLANES...");
  else {
    float bestD = 1e9;
    int bi = -1;
    for (int i = 0; i < view.n; i++) {
      Geo g = predict(view.p[i], now);
      if (g.age <= STALE_S && g.dist < bestD) { bestD = g.dist; bi = i; }
    }
    if (bi >= 0) {
      Geo g = predict(view.p[bi], now);
      snprintf(b, sizeof b, "NEAREST %s  %.0f KM %s", view.p[bi].callsign[0] ? view.p[bi].callsign : view.p[bi].hex,
               g.dist, compass(g.bearing));
    } else strcpy(b, "QUIET SKY");
  }
  p.text(12, PANEL_Y + 98, 1, C_GREY, b);
  snprintf(b, sizeof b, "%d TODAY", lg.today);
  p.textR(308, PANEL_Y + 98, 1, C_GREY, b);
}

// Boarding pass geometry
const int PASS_X = 6, PASS_Y = PANEL_Y + 4, PASS_W = 308, PASS_H = 108, STUB_X = 222;
const Rect PASS_CODES = { 12, (int16_t)(PANEL_Y + 48), 218, (int16_t)(PANEL_Y + 82) };
const Rect PASS_LIVE_L = { 12, (int16_t)(PANEL_Y + 56), 218, (int16_t)(PANEL_Y + 110) };
const Rect PASS_STUB = { (int16_t)(STUB_X + 4), (int16_t)(PANEL_Y + 8), 314, (int16_t)(PANEL_Y + 110) };

void drawPass(Pen &p) {
  bool night = sky.night;
  uint16_t paper = night ? C_PAPER_N : C_PAPER, ink = night ? rgb565(232, 230, 224) : C_INK;
  uint16_t grey = night ? rgb565(138, 139, 146) : rgb565(128, 128, 134), red = C_RED;
  uint32_t now = millis();
  int P = PANEL_Y;
  p.rrect(PASS_X, PASS_Y, PASS_W, PASS_H, 9, paper);
  p.disc(STUB_X, PASS_Y - 1, 6, C_PANEL);                 // ticket notches + perforation
  p.disc(STUB_X, PASS_Y + PASS_H, 6, C_PANEL);
  for (int y = PASS_Y + 9; y < PASS_Y + PASS_H - 8; y += 5) p.vline(STUB_X, y, 2, grey);

  // airline row
  drawLogo(p, 14, P + 12, fo.airline, ct.pre, paper);
  char b[48];
  strlcpy(b, ct.airline, 14);
  upperStr(b);
  dotText(p, 54, P + 13, b, 2, ink);
  snprintf(b, sizeof b, "%s  %s", ct.kind, ct.type);
  upperStr(b);
  p.text(54, P + 33, 1, grey, b);

  // route: FROM - progress - TO
  char code[12];
  bool flap = now - flapSince < 700;
  if (ct.from[0] || ct.to[0]) {
    const char *A = ct.from[0] ? ct.from : "?", *Bc = ct.to[0] ? ct.to : "?";
    if (flap) flapText(code, A, flapSince, now); else strlcpy(code, A, sizeof code);
    dotText(p, 14, P + 50, code, 4, ink);
    if (flap) flapText(code, Bc, flapSince + 120, now); else strlcpy(code, Bc, sizeof code);
    dotTextR(p, 216, P + 50, code, 4, ink);
    int x0 = 14 + dotWidth(A, 4) + 8, x1 = 216 - dotWidth(Bc, 4) - 8, y = P + 63;
    float f = ct.progress >= 0 ? clampf(ct.progress, 0, 1) : 0.5f;
    int xp = x0 + (int)((x1 - x0) * f);
    for (int x = x0; x < x1; x += 4) p.fill(x, y, 2, 2, grey);
    if (ct.progress >= 0) p.fill(x0, y, xp - x0, 2, red);
    planeGlyph(p, xp - 6, y + 1, red);
    strlcpy(b, ct.fromCity, 15); p.text(14, P + 84, 1, grey, b);
    strlcpy(b, ct.toCity, 15); p.textR(216, P + 84, 1, grey, b);
  } else {
    strlcpy(code, ct.flight, sizeof code);
    if (flap) flapText(b, code, flapSince, now); else strlcpy(b, code, sizeof b);
    dotText(p, 14, P + 50, b, 4, ink);
    p.text(14, P + 84, 1, grey, (!fo.demo && !selRouteLoaded && fo.p.callsign[0]) ? "LOOKING UP ROUTE..." : "ROUTE NOT KNOWN");
  }
  if (ct.kmToGo >= 0) {
    if (ct.etaMin >= 60) snprintf(b, sizeof b, "%d KM TO GO  ~%dH %02dM", ct.kmToGo, ct.etaMin / 60, ct.etaMin % 60);
    else if (ct.etaMin >= 0) snprintf(b, sizeof b, "%d KM TO GO  ~%d MIN", ct.kmToGo, ct.etaMin);
    else snprintf(b, sizeof b, "%d KM TO GO", ct.kmToGo);
    p.text(14, P + 97, 1, ink, b);
  } else if (ct.routeKind == 2) p.text(14, P + 97, 1, ink, "ARRIVING SOON");
  else if (ct.routeKind == 3) p.text(14, P + 97, 1, ink, "JUST TOOK OFF");

  // stub: flight, altitude, distance
  int sx = STUB_X + 8;
  p.text(sx, P + 11, 1, grey, "FLIGHT");
  if (flap) flapText(code, ct.flight, flapSince + 60, now); else strlcpy(code, ct.flight, sizeof code);
  dotText(p, sx, P + 21, code, strlen(code) > 7 ? 1 : 2, ink);
  p.text(sx, P + 41, 1, grey, "ALT FT");
  fmtThousands(b, fo.p.alt);
  dotText(p, sx, P + 51, b, 2, ink);
  if (fo.p.vrate > 300 || fo.p.vrate < -300) {
    int ax = sx + dotWidth(b, 2) + 4;
    if (ax < 308) {
      if (fo.p.vrate > 0) p.tri(ax, P + 59, ax + 6, P + 59, ax + 3, P + 53, red);
      else p.tri(ax, P + 53, ax + 6, P + 53, ax + 3, P + 59, red);
    }
  }
  p.text(sx, P + 71, 1, grey, "DIST KM");
  snprintf(b, sizeof b, "%.1f", fo.g.dist);
  dotText(p, sx, P + 81, b, 2, fo.g.dist <= cfg.overheadKm ? red : ink);
  p.text(sx + dotWidth(b, 2) + 4, P + 88, 1, grey, compass(fo.g.bearing));
  snprintf(b, sizeof b, "%d KM/H", (int)(fo.p.gs * 1.852));
  p.text(sx, P + 99, 1, grey, b);
  if (fo.demo) p.textR(306, P + 99, 1, red, "DEMO");
}

void drawPanel(Pen &p) {
  if (panelMode == PM_PASS) drawPass(p);
  else drawIdlePanel(p);
  if (revealY > PANEL_Y && revealY - 2 >= p.oy && revealY - 2 < p.oy + BAND_H)   // the "printer" line
    p.fill(PASS_X, revealY - 2, PASS_W, 2, C_RED);
}

void drawFlyingEyes(Pen &p, Rect clip) {
  if (eyesAt != AT_FLYING) return;
  Dock d = flightNow(millis());
  Rect r = dockRect(d);
  if (!overlaps(r, clip)) return;
  drawPlate(p, d, false);
  drawEyes(p, { d.cx, d.cy, d.scale }, clip);
}

// ================================================================
// Pages
// ================================================================
void drawPortalPage(Pen &p) {
  dotText(p, 12, 28, "WIFI SETUP", 3, C_AMBER);
  p.text(12, 58, 1, C_WHITE, "No known WiFi here. To add one:");
  p.text(12, 76, 1, C_WHITE, "1. On your phone, join WiFi:");
  dotText(p, 24, 90, "Skywatch-Setup", 2, C_WHITE);
  p.text(12, 114, 1, C_WHITE, "2. A page opens (or visit 192.168.4.1)");
  p.text(12, 130, 1, C_WHITE, "3. 'Configure WiFi' > pick network > Save");
  p.text(12, 154, 1, C_DIM, "Only 2.4 GHz networks. Saved ones are kept.");
  p.text(12, 170, 1, C_DIM, "Retries known WiFi automatically in 5 min.");
  p.text(12, 196, 1, C_DIM, "Right button: cancel and retry now");
}

void drawInfoPage(Pen &p) {
  char b[64];
  dotText(p, 8, 24, "INFO", 3, C_AMBER);
  snprintf(b, sizeof b, "WiFi      %.24s (%d dBm)", view.ssid, WiFi.RSSI());
  p.text(8, 52, 1, C_WHITE, b);
  p.text(8, 64, 1, C_WHITE, "Settings  http://" HOSTNAME ".local");
  snprintf(b, sizeof b, "       or http://%s", view.ip);
  p.text(8, 76, 1, C_WHITE, b);
  snprintf(b, sizeof b, "Password  %s  (user: admin)", devicePw);
  p.text(8, 88, 1, C_AMBER, b);
  snprintf(b, sizeof b, "Location  %.4f, %.4f  %s", homeLat, homeLon, locSource);
  p.text(8, 102, 1, C_SOFT, b);
  snprintf(b, sizeof b, "Firmware %s, up %lu min, %u KB free", FW_VERSION, (unsigned long)(millis() / 60000), ESP.getFreeHeap() / 1024);
  p.text(8, 114, 1, C_DIM, b);
  p.text(8, 132, 1, C_AMBER, "BUTTONS");
  p.text(8, 144, 1, C_BAR, "left   tap: next plane    hold: standby");
  p.text(8, 154, 1, C_BAR, "right  tap: sound on/off  hold: this page");
  p.text(8, 164, 1, C_BAR, "       hold 8 s: add WiFi   both 10 s: reset");
  p.text(8, 180, 1, C_AMBER, "TOUCH");
  p.text(8, 192, 1, C_BAR, "eyes / plane  tap: play    hold: demo");
  p.text(8, 202, 1, C_BAR, "sky           tap: weather hold: this page");
  p.text(8, 212, 1, C_BAR, "pass          tap: next    hold: logbook");
  p.text(8, 226, 1, C_DIM, touchCalibrated() ? "Swipe: pages.  Hold here: recalibrate touch"
                                             : "Touch the screen once to set up touch");
}

void drawLogPage(Pen &p) {
  int y = PAGE_Y;
  char b[64], n1[16];
  dotText(p, 8, y + 8, "LOGBOOK", 3, C_AMBER);
  snprintf(b, sizeof b, "%d/%d", logAirlineCount(), AIRLINE_COUNT);
  dotTextR(p, 312, y + 10, b, 2, C_WHITE);
  p.textR(312, y + 26, 1, C_GREY, "AIRLINES");
  fmtThousands(n1, lg.total);
  snprintf(b, sizeof b, "%s PLANES SPOTTED, %d TODAY", n1, lg.today);
  p.text(8, y + 38, 1, C_WHITE, b);
  if (lg.total) {
    fmtThousands(n1, lg.highest);
    snprintf(b, sizeof b, "CLOSEST %.1f KM %s   HIGHEST %s FT", lg.closestKm, lg.closestCs, n1);
    p.text(8, y + 50, 1, C_GREY, b);
  }
  int shown = 0, x = 8, yy = y + 64;
  for (int i = 0; i < AIRLINE_COUNT && shown < 32; i++) {
    if (!logHasAirline(i)) continue;
    drawLogo(p, x, yy, i, "", C_BLACK);
    shown++;
    x += 38;
    if (x > 280) { x = 8; yy += 38; }
  }
  if (!shown) p.text(8, y + 92, 1, C_GREY, "Airlines appear here as their planes pass by.");
  b[0] = 0;
  for (int k = 1; k < KIND_N; k++) {
    if (!lg.kind[k]) continue;
    char e[20];
    snprintf(e, sizeof e, "%s %lu  ", KIND_SHORT[k], (unsigned long)lg.kind[k]);
    if (strlen(b) + strlen(e) < 52) strlcat(b, e, sizeof b);
  }
  upperStr(b);
  p.text(8, y + 214, 1, C_GREY, b);
}

void drawCalPage(Pen &p) {
  dotText(p, 70, 96, "TOUCH SETUP", 2, C_AMBER);
  p.text(70, 120, 1, C_WHITE, "Press the centre of each +");
  p.text(70, 132, 1, C_WHITE, "firmly, one after another.");
  p.text(70, 146, 1, C_DIM, "(a fingernail works best)");
  char b[16];
  snprintf(b, sizeof b, "%d of 3", min(calStep + 1, 3));
  p.text(70, 164, 1, C_SOFT, b);
  int s = min(calStep, 2);
  int x = CAL_PT[s][0], y = CAL_PT[s][1];
  p.hline(x - 12, y, 25, C_AMBER);
  p.vline(x, y - 12, 25, C_AMBER);
  p.ring(x, y, 6, C_AMBER);
}

DrawFn pageDrawFn() {
  switch (page) {
    case PAGE_LOG: return drawLogPage;
    case PAGE_CAL: return drawCalPage;
  }
  return drawInfoPage;
}
