// ui_screens.h - menu bar, flight card and the full pages (logbook, info,
// touch setup, WiFi setup). All draw through a Pen in screen coordinates.
#pragma once

void fmtThousands(char *out, int v) {
  if (v < 0) { sprintf(out, "%d", v); return; }
  if (v >= 1000) sprintf(out, "%d,%03d", v / 1000, v % 1000);
  else sprintf(out, "%d", v);
}

// Temperature right-aligned at xr, e.g. "24°" or "24°C", with a drawn degree ring
// (the font's degree sign is only a dot).
void tempRight(Pen &p, int xr, int y, int size, uint16_t c, float t, bool unit) {
  char n[8];
  snprintf(n, sizeof n, "%d", (int)lroundf(t));
  int r = size, ringW = 2 * r + 2;
  int w = (int)strlen(n) * 6 * size + ringW + (unit ? 6 * size : 0);
  int x = xr - w;
  p.text(x, y, size, c, n);
  int rx = x + (int)strlen(n) * 6 * size + r;
  p.ring(rx, y + r, r, c);
  if (size > 2) p.ring(rx, y + r, r - 1, c);
  if (unit) p.text(rx + r + 2, y, size, c, "C");
}

void lowerStr(char *s) { for (; *s; s++) *s = tolower((unsigned char)*s); }

void planeGlyph(Pen &p, int x, int y, uint16_t c) {
  p.fill(x, y - 1, 12, 3, c);
  p.tri(x + 5, y, x + 8, y, x + 3, y - 6, c);
  p.tri(x + 5, y, x + 8, y, x + 3, y + 6, c);
  p.tri(x, y, x + 2, y, x - 1, y - 4, c);
  p.tri(x + 11, y - 1, x + 11, y + 1, x + 13, y, c);
}

void drawSpriteIcon(Pen &p, int spr, int x, int y, bool dim) {
  const SpriteDef &s = SPRITES[spr];
  int step = s.w > 58 ? 2 : 1;
  static const uint16_t pal[8] = { 0, 0xF7BE, 0xC618, 0x2945, C_AMBER, C_WHITE, 0x2945, 0x8410 };
  for (int yy = 0; yy < s.h; yy += step)
    for (int xx = 0; xx < s.w; xx += step) {
      uint8_t i = sprPix(s, xx, yy);
      if (!i) continue;
      p.px(x + xx / step, y + yy / step, dim ? blend565(pal[i], C_BLACK, 200) : pal[i]);
    }
}

// ---------------- menu bar ----------------
void drawMenuBar(Pen &p) {
  uint32_t now = millis();
  bool toastOn = toastUntil > now;
  p.fill(0, 0, SCR_W, MENU_H, toastOn ? C_AMBER : C_BAR);
  p.hline(0, MENU_H - 1, SCR_W, C_BLACK);
  if (toastOn) { p.text(8, 5, 1, C_BLACK, toastText); return; }
  planeGlyph(p, 7, 8, C_BLACK);
  p.text(24, 5, 1, C_BLACK, "flightagotchi");
  if (!cfg.sound) p.text(106, 5, 1, C_BLACK, "[muted]");

  char b[32] = "", t[8] = "--:--";
  struct tm tm;
  if (getLocalTime(&tm, 0)) snprintf(t, sizeof t, "%02d:%02d", tm.tm_hour, tm.tm_min);
  uint16_t dot;
  if (view.netState == NET_OFFLINE) dot = C_RED;
  else if (view.netState != NET_ONLINE || !view.lastOkMs) dot = (now / 500) & 1 ? C_AMBER : C_BAR;
  else dot = now - view.lastOkMs < 15000 ? 0x0560 : C_AMBER;
  p.disc(SCR_W - 9, 8, 3, dot);
  p.textR(SCR_W - 17, 5, 1, C_BLACK, t);
  if (view.wx.ok || skyOv.on) {
    tempRight(p, SCR_W - 52, 5, 1, C_BLACK, sky.temp, true);
  }
}

// ---------------- flight card ----------------
void drawBadge(Pen &p, int x, int y) {
  if (fo.airline >= 0) { p.image(x, y, 32, 32, AIRLINES[fo.airline].badge); return; }
  uint16_t c = ct.pre[0] ? prefixColour(ct.pre) : 0x3186;
  p.rrect(x, y, 32, 32, 7, c);
  if (ct.pre[0]) p.textC(x + 16, y + 12, 1, C_WHITE, ct.pre);
  else planeGlyph(p, x + 9, y + 16, C_WHITE);
}

void moonText(char *out, size_t n) {
  float ph = sky.moonPhase;
  int lit = (int)lroundf((1 - cosf(2 * PI * ph)) / 2 * 100);
  snprintf(out, n, "moon %d%%", lit);
}

void drawWeatherCard(Pen &p) {
  int y = CARD_Y;
  char b[48], m[16];
  p.text(8, y + 5, 1, C_AMBER, "the sky right now");
  if (!view.wx.ok && !skyOv.on) { p.text(8, y + 24, 2, C_DIM, "no weather yet"); return; }
  tempRight(p, 72, y + 20, 3, C_WHITE, sky.temp, false);
  p.text(80, y + 18, 2, C_WHITE, sky.fog ? "fog" : wxWord(sky.code));
  snprintf(b, sizeof b, "wind %d km/h from %s, clouds %d%%", (int)sky.wind, compass(sky.windDir), sky.cloud);
  p.text(80, y + 38, 1, C_SOFT, b);
  snprintf(b, sizeof b, "air quality %d - %s", sky.aqi, aqiWord(sky.aqi));
  p.text(80, y + 48, 1, sky.aqi > 150 ? C_AMBER : C_SOFT, b);
  moonText(m, sizeof m);
  snprintf(b, sizeof b, "sunrise %02d:%02d  sunset %02d:%02d  %s", sky.sunrise / 60, sky.sunrise % 60,
           sky.sunset / 60, sky.sunset % 60, m);
  p.text(8, y + 59, 1, C_DIM, b);
}

void drawIdleCard(Pen &p, uint32_t now) {
  int y = CARD_Y;
  char b[52];
  struct tm t;
  if (getLocalTime(&t, 0)) {
    snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
    p.text(8, y + 7, 3, C_WHITE, b);
    strftime(b, sizeof b, "%a %d %b", &t);
    lowerStr(b);
    p.text(8, y + 34, 1, C_DIM, b);
  } else p.text(8, y + 7, 3, C_DIM, "--:--");

  if (view.wx.ok || skyOv.on) {
    tempRight(p, 312, y + 7, 3, C_WHITE, sky.temp, false);
    if (sky.aqi > 100) snprintf(b, sizeof b, "%s, aqi %d", sky.fog ? "fog" : wxWord(sky.code), sky.aqi);
    else snprintf(b, sizeof b, "%s", sky.fog ? "fog" : wxWord(sky.code));
    p.textR(312, y + 34, 1, sky.aqi > 150 ? C_AMBER : C_SOFT, b);
  }

  if (view.netState == NET_CONNECTING) snprintf(b, sizeof b, "connecting to %.24s...", view.ssid);
  else if (view.netState == NET_OFFLINE) strcpy(b, "no known WiFi here - retrying");
  else if (!view.lastOkMs) strcpy(b, "getting plane data...");
  else {
    float bestD = 1e9;
    int bi = -1;
    for (int i = 0; i < view.n; i++) {
      Geo g = predict(view.p[i], now);
      if (g.age <= STALE_S && g.dist < bestD) { bestD = g.dist; bi = i; }
    }
    if (bi >= 0) {
      Geo g = predict(view.p[bi], now);
      const Plane &pl = view.p[bi];
      snprintf(b, sizeof b, "nearest: %s  %.1f km %s", pl.callsign[0] ? pl.callsign : pl.hex, g.dist, compass(g.bearing));
    } else snprintf(b, sizeof b, "quiet sky - no planes within %d km", (int)(SEARCH_NM * 1.852));
  }
  p.text(8, y + 48, 1, C_SOFT, b);
  char m[16];
  moonText(m, sizeof m);
  snprintf(b, sizeof b, "sunrise %02d:%02d  sunset %02d:%02d  %s", sky.sunrise / 60, sky.sunrise % 60,
           sky.sunset / 60, sky.sunset % 60, m);
  p.text(8, y + 59, 1, C_DIM, b);
}

void drawCard(Pen &p) {
  uint32_t now = millis();
  int y = CARD_Y;
  p.hline(0, y, SCR_W, 0x2104);
  if (wxCardUntil > now) { drawWeatherCard(p); return; }
  if (!fo.on) { drawIdleCard(p, now); return; }

  drawBadge(p, 8, y + 5);
  p.text(48, y + 5, 2, C_WHITE, ct.flight);
  p.textR(312, y + 5, 2, C_SOFT, ct.type);
  char b[52];
  strlcpy(b, ct.airline, 23);
  p.text(48, y + 24, 1, C_SOFT, b);
  p.textR(312, y + 24, 1, C_DIM, ct.kind);

  if (ct.route[0]) p.text(8, y + 41, 2, C_AMBER, ct.route);
  else p.text(8, y + 45, 1, C_DIM, (!fo.demo && !selRouteLoaded && fo.p.callsign[0]) ? "route: looking up..." : "route unknown");

  char alt[16];
  fmtThousands(alt, fo.p.alt);
  snprintf(b, sizeof b, "%s ft %s", alt, fo.p.vrate > 300 ? "\x18" : fo.p.vrate < -300 ? "\x19" : "");
  p.textR(312, y + 41, 1, C_WHITE, b);
  snprintf(b, sizeof b, "%.1f km %s  %d km/h", fo.g.dist, compass(fo.g.bearing), (int)(fo.p.gs * 1.852));
  p.textR(312, y + 51, 1, C_SOFT, b);

  uint16_t c = C_DIM;
  if (fo.g.dist <= cfg.overheadKm || fabsf(fo.s) < 0.7f) {
    snprintf(b, sizeof b, "OVERHEAD! look %s, %d deg up", compass(fo.g.bearing), (int)fo.g.elev);
    c = C_AMBER;
  } else if (fo.s < 0 && fo.g.tcpa > 0 && fo.g.tcpa <= max(cfg.lookaheadS, 120)) {
    snprintf(b, sizeof b, "coming: closest %.1f km in %d:%02d", fo.g.dcpa, (int)fo.g.tcpa / 60, (int)fo.g.tcpa % 60);
    c = C_YELLOW;
  } else if (ct.cities[0]) strlcpy(b, ct.cities, sizeof b);
  else snprintf(b, sizeof b, "moving away, %s of you", compass(fo.g.bearing));
  p.text(8, y + 60, 1, c, b);
}

// ---------------- pages ----------------
void drawPortalPage(Pen &p) {
  p.text(12, 30, 2, C_AMBER, "WiFi setup");
  p.text(12, 58, 1, C_WHITE, "No known WiFi here. To add one:");
  p.text(12, 76, 1, C_WHITE, "1. On your phone, join WiFi:");
  p.text(24, 90, 2, C_WHITE, "Skywatch-Setup");
  p.text(12, 114, 1, C_WHITE, "2. A page opens (or visit 192.168.4.1)");
  p.text(12, 130, 1, C_WHITE, "3. 'Configure WiFi' > pick network > Save");
  p.text(12, 154, 1, C_DIM, "Only 2.4 GHz networks. Saved ones are kept.");
  p.text(12, 170, 1, C_DIM, "Retries known WiFi automatically in 5 min.");
  p.text(12, 196, 1, C_DIM, "Right button: cancel and retry now");
}

void drawInfoPage(Pen &p) {
  char b[64];
  p.text(8, 24, 2, C_AMBER, "info");
  snprintf(b, sizeof b, "WiFi      %.24s (%d dBm)", view.ssid, WiFi.RSSI());
  p.text(8, 46, 1, C_WHITE, b);
  p.text(8, 58, 1, C_WHITE, "Settings  http://" HOSTNAME ".local");
  snprintf(b, sizeof b, "       or http://%s", view.ip);
  p.text(8, 70, 1, C_WHITE, b);
  snprintf(b, sizeof b, "Password  %s  (user: admin)", devicePw);
  p.text(8, 82, 1, C_AMBER, b);
  snprintf(b, sizeof b, "Location  %.4f, %.4f  %s", homeLat, homeLon, locSource);
  p.text(8, 96, 1, C_SOFT, b);
  snprintf(b, sizeof b, "Firmware %s, up %lu min, %u KB free", FW_VERSION, (unsigned long)(millis() / 60000), ESP.getFreeHeap() / 1024);
  p.text(8, 108, 1, C_DIM, b);

  p.text(8, 126, 1, C_AMBER, "BUTTONS");
  p.text(8, 138, 1, C_BAR, "left   tap: next plane    hold: standby");
  p.text(8, 148, 1, C_BAR, "right  tap: sound on/off  hold: this page");
  p.text(8, 158, 1, C_BAR, "       hold 8 s: add WiFi   both 10 s: reset");
  p.text(8, 174, 1, C_AMBER, "TOUCH");
  p.text(8, 186, 1, C_BAR, "tap    sky: weather  face: poke  card: next");
  p.text(8, 196, 1, C_BAR, "hold   sky: info  face: demo  card: logbook");
  p.text(8, 206, 1, C_BAR, "swipe  left / right: pages");
  p.text(8, 222, 1, C_DIM, touchCalibrated() ? "Hold here (or left button) to recalibrate touch"
                                             : "Touch the screen once to set up touch");
}

void drawLogPage(Pen &p) {
  int y = PAGE_Y;
  char b[64], n1[16];
  p.text(8, y + 6, 2, C_AMBER, "logbook");
  snprintf(b, sizeof b, "%d/%d airlines", logAirlineCount(), AIRLINE_COUNT);
  p.textR(312, y + 10, 1, C_SOFT, b);
  fmtThousands(n1, lg.total);
  snprintf(b, sizeof b, "%s planes spotted, %d today", n1, lg.today);
  p.text(8, y + 28, 1, C_WHITE, b);
  if (lg.total) {
    fmtThousands(n1, lg.highest);
    snprintf(b, sizeof b, "closest %.1f km %s  highest %s ft", lg.closestKm, lg.closestCs, n1);
    p.text(8, y + 40, 1, C_DIM, b);
  }
  for (int i = 0; i < 10; i++) {
    int kind = i + 1;
    int cx = 6 + (i % 5) * 63, cy = y + 54 + (i / 5) * 37;
    drawSpriteIcon(p, KIND_SPRITE[kind], cx, cy, lg.kind[kind] == 0);
    snprintf(b, sizeof b, "%s %lu", KIND_SHORT[kind], (unsigned long)lg.kind[kind]);
    p.text(cx, cy + 25, 1, lg.kind[kind] ? C_WHITE : C_DIM, b);
  }
  for (int i = 0; i < AIRLINE_COUNT; i++) {
    int bx = 7 + (i % 18) * 17, by = y + 130 + (i / 18) * 17;
    p.imageHalf(bx, by, 32, 32, AIRLINES[i].badge, logHasAirline(i) ? 256 : 55);
  }
  p.text(8, y + 206, 1, C_DIM, "tap: back    swipe: pages");
}

void drawCalPage(Pen &p) {
  p.text(70, 96, 2, C_AMBER, "touch setup");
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
