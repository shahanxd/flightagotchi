// ui_app.h - everything on core 1: choosing the plane, the choreography
// (idle -> B-roll -> details -> idle), touch, buttons, serial commands and
// screenshots.
#pragma once
#include "ui_core.h"
#include "planes_info.h"
#include "sound.h"
#include "logbook.h"
#include "px_scene.h"

// ================================================================
// Display
// ================================================================
uint32_t tftSpiHz() { return (uint32_t)constrain(cfg.spiMHz, 8, 40) * 1000000UL; }

void startDisplay() {
  tft.begin(tftSpiHz());
  tft.setRotation(1);
  tft.fillScreen(C_BLACK);
}

void displayKeepAlive() {
  uint8_t px = 0x55;
  tft.sendCommand(ILI9341_SLPOUT);
  tft.sendCommand(ILI9341_NORON);
  tft.sendCommand(ILI9341_INVOFF);
  tft.sendCommand(ILI9341_PIXFMT, &px, 1);
  tft.setRotation(1);
  tft.sendCommand(ILI9341_DISPON);
}

// ================================================================
// State
// ================================================================
enum Page { PAGE_MAIN, PAGE_LOG, PAGE_INFO, PAGE_CAL };
enum Phase { PH_IDLE, PH_BROLL, PH_SKIP, PH_DETAILS, PH_OUT };
enum ScreenId { SC_IDLE, SC_BROLL, SC_DETAILS, SC_DETAILS_PREV };

int page = PAGE_MAIN;
uint32_t pageSince = 0;
int phase = PH_IDLE, introFrom = SC_IDLE;
uint32_t phaseT0 = 0;
int  selIdx = -1;
char selHex[8] = "";
uint32_t selSince = 0, pinUntil = 0;
Route selRoute;
bool selRouteLoaded = false;
char toastText[44] = "";
uint32_t toastUntil = 0;
bool forceRedraw = true;
uint32_t wakeUntil = 0;
bool screenBlank = false;
uint32_t wxPopUntil = 0;
uint32_t lastPlaneSeen = 0;
float uiFps = 0;
char tagText[40] = "";
bool tagHot = false;
uint32_t popT0 = 0;
char shownHex[8] = "", flownHex[8] = "";

struct Focus {
  bool on = false, demo = false;
  Plane p;
  Geo g;
  float s = 0, cross = 0;         // along-track km (negative = still coming), sideways km
  int kind = K_UNKNOWN, airline = -1;
  bool cargo = false;
} fo;

struct CardText {
  char flight[12], airline[26], type[8], kind[24];
  char from[6], to[6], fromCity[20], toCity[20];
  char pre[4];
  int routeKind, kmToGo, etaMin;
  float progress;                 // 0..1 along the route, -1 unknown
} ct;

struct Demo { bool on = false; uint32_t t0 = 0; int step = 0; int kind = K_NARROW; int airline = -1; bool cargo = false; } demo;
const uint32_t DEMO_MS = 16000;

struct SkyOverride { bool on = false; int minute = 720, code = 0, cloud = 10, aqi = 40; float temp = 25; } skyOv;

struct TouchCal { uint32_t magic; bool swap; float xa, xb, ya, yb; } tcal;
const uint32_t TCAL_MAGIC = 0x54434131;
int calStep = 0;
int16_t calRaw[3][2];
const int CAL_PT[3][2] = { { 30, 30 }, { 290, 30 }, { 30, 210 } };
bool touchCalibrated() { return tcal.magic == TCAL_MAGIC; }

int flyDir() { return (fo.p.track > 0 && fo.p.track < 180) ? 1 : -1; }

#include "px_screens.h"

// ================================================================
// Small helpers
// ================================================================
bool chimeAllowed() {
  return cfg.sound && !standby && !inHours(localHour(), cfg.quietFrom, cfg.quietTo);
}

bool sleepHours() { return inHours(localHour(), cfg.dimFrom, cfg.dimTo); }

void toast(const char *msg, uint32_t now) {
  strlcpy(toastText, msg, sizeof toastText);
  toastUntil = now + 2200;
}

int findHex(const char *hex) {
  for (int i = 0; i < view.n; i++) if (strcmp(view.p[i].hex, hex) == 0) return i;
  return -1;
}

void alongTrack(const Plane &p, uint32_t now, float &s, float &cross) {
  float dt = clampf((int32_t)(now - p.tPos) / 1000.0f, 0, STALE_S);
  float kx = 111.320f * cosf(radians(homeLat)), ky = 110.574f;
  float x = (p.lon - homeLon) * kx, y = (p.lat - homeLat) * ky;
  float v = p.gs * 1.852f / 3600.0f;
  float vx = v * sinf(radians(p.track)), vy = v * cosf(radians(p.track));
  x += vx * dt;
  y += vy * dt;
  if (v < 1e-4f) { s = 0; cross = sqrtf(x * x + y * y); return; }
  s = (x * vx + y * vy) / v;
  cross = fabsf(x * vy - y * vx) / v;
}

// ================================================================
// Choosing the plane to show
// ================================================================
void selectPlane(int idx, uint32_t now) {
  selIdx = idx;
  if (idx < 0) { selHex[0] = 0; return; }
  if (strcmp(selHex, view.p[idx].hex) != 0) {
    strcpy(selHex, view.p[idx].hex);
    selSince = now;
    selRouteLoaded = false;
  }
}

void celebrateNewAirline(int al, uint32_t now) {
  char m[44];
  snprintf(m, sizeof m, "New airline: %s!", AIRLINES[al].name);
  toast(m, now);
  play(S_NEW);
}

void choosePlane(uint32_t now) {
  int best = -1;
  float bestScore = 1e9;
  for (int i = 0; i < view.n; i++) {
    const Plane &p = view.p[i];
    Geo g = predict(p, now);
    if (g.age > STALE_S) continue;
    if (g.dist <= cfg.nearbyKm) {
      lastPlaneSeen = now;
      int kind = classify(p), al = airlineIndex(p);
      if (logPlane(p, kind, isCargo(p, al), al, g.dist)) celebrateNewAirline(al, now);
    }
    float c = closeness(g);
    if (c > cfg.nearbyKm) continue;
    float score = c + 0.05 * g.dist;
    if (score < bestScore) { bestScore = score; best = i; }
  }
  int cur = selHex[0] ? findHex(selHex) : -1;
  if (cur >= 0) {
    Geo g = predict(view.p[cur], now);
    float c = closeness(g);
    bool pinned = now < pinUntil && g.age <= STALE_S;
    bool stillRelevant = g.age <= STALE_S && c <= cfg.nearbyKm + 1.0;
    float curScore = c + 0.05 * g.dist;
    bool clearlyBetter = best >= 0 && best != cur && bestScore < curScore - 1.0 && now - selSince > 8000;
    bool busy = phase == PH_BROLL || (popT0 && now - popT0 < 4000);
    if (busy || pinned || (stillRelevant && !clearlyBetter)) { selIdx = cur; return; }
  }
  selectPlane(best, now);
}

void nextPlane(uint32_t now) {
  if (demo.on) { demo.on = false; toast("Demo stopped", now); return; }
  int idx[MAXP];
  float sc[MAXP];
  int n = 0;
  for (int i = 0; i < view.n; i++) {
    Geo g = predict(view.p[i], now);
    if (g.age > STALE_S || closeness(g) > cfg.nearbyKm) continue;
    idx[n] = i;
    sc[n] = closeness(g) + 0.05 * g.dist;
    n++;
  }
  for (int a = 0; a < n; a++)
    for (int b = a + 1; b < n; b++)
      if (sc[b] < sc[a]) { float t = sc[a]; sc[a] = sc[b]; sc[b] = t; int u = idx[a]; idx[a] = idx[b]; idx[b] = u; }
  if (n <= 1) { toast(n ? "Only one plane nearby" : "No planes nearby", now); return; }
  int pos = 0;
  for (int k = 0; k < n; k++) if (idx[k] == selIdx) pos = k;
  selectPlane(idx[(pos + 1) % n], now);
  pinUntil = now + 30000;
  char m[32];
  snprintf(m, sizeof m, "Plane %d of %d", (pos + 1) % n + 1, n);
  toast(m, now);
}

// ---------------- demo flyover (for filming) ----------------
struct DemoStep { int kind; const char *airline; bool cargo; };
const DemoStep DEMO_STEPS[] = {
  { K_NARROW, "IGO", false }, { K_SUPER, "UAE", false }, { K_WIDE, "AIC", false }, { K_TURBOPROP, "LLR", false },
  { K_JUMBO, "DLH", false }, { K_HELI, "", false }, { K_WIDE, "FDX", true }, { K_FIGHTER, "MIL", false },
  { K_BIZJET, "", false }, { K_LIGHT, "", false }, { K_NARROW, "AKJ", false }, { K_MILTRANS, "MIL", false },
};
const int DEMO_N = sizeof(DEMO_STEPS) / sizeof(DEMO_STEPS[0]);

int airlineByIcao(const char *icao) {
  for (int i = 0; i < AIRLINE_COUNT; i++) if (!strcmp(AIRLINES[i].icao, icao)) return i;
  return -1;
}

void startDemo(int kind, int airline, bool cargo, uint32_t now) {
  demo.on = true;
  demo.t0 = now;
  demo.kind = kind;
  demo.airline = airline;
  demo.cargo = cargo;
  flownHex[0] = 0;
  page = PAGE_MAIN;
}

void startNextDemo(uint32_t now) {
  const DemoStep &d = DEMO_STEPS[demo.step % DEMO_N];
  demo.step++;
  startDemo(d.kind, d.airline[0] ? airlineByIcao(d.airline) : -1, d.cargo, now);
}

void demoPlane(uint32_t now) {
  static const char *TYPES[KIND_N] = { "A320", "C172", "AT76", "C68A", "A20N", "B789", "B748", "A388", "H145", "SU30", "C17" };
  static const char *DESCS[KIND_N] = { "Airbus A320", "Cessna 172", "ATR 72-600", "Cessna Latitude", "Airbus A320neo",
                                       "Boeing 787-9", "Boeing 747-8", "Airbus A380", "Airbus H145", "Sukhoi Su-30",
                                       "Boeing C-17" };
  static const char *REGS[KIND_N] = { "VT-DMO", "VT-SKY", "VT-RKA", "VT-BIZ", "VT-ISK", "VT-ANP", "D-ABYA", "A6-EUA",
                                      "VT-HEL", "SB-301", "CB-8001" };
  static const int ALT[KIND_N] = { 12000, 3500, 9000, 21000, 14000, 33000, 36000, 35000, 1500, 9000, 16000 };
  static const int GS[KIND_N] = { 300, 105, 250, 420, 330, 480, 500, 490, 120, 520, 380 };
  Plane &p = fo.p;
  memset(&p, 0, sizeof p);
  snprintf(p.hex, sizeof p.hex, "demo%d", demo.step % 10);
  if (demo.airline >= 0 && strcmp(AIRLINES[demo.airline].icao, "MIL"))
    snprintf(p.callsign, sizeof p.callsign, "%s%d", AIRLINES[demo.airline].icao, 2026 + demo.step);
  else strcpy(p.callsign, demo.kind == K_FIGHTER || demo.kind == K_MILTRANS ? "IFC204" : "VTDMO");
  strcpy(p.type, TYPES[demo.kind]);
  strcpy(p.desc, DESCS[demo.kind]);
  strcpy(p.reg, REGS[demo.kind]);
  p.alt = ALT[demo.kind];
  p.gs = GS[demo.kind];
  p.track = demo.step % 2 ? 90 : 270;
  p.vrate = demo.kind == K_NARROW ? -900 : 0;
  p.mil = demo.kind == K_FIGHTER || demo.kind == K_MILTRANS;
  float R = max(cfg.nearbyKm, 3.0f);
  float t = (now - demo.t0) / (float)DEMO_MS;
  fo.s = -R + 2 * R * t;
  fo.cross = 0.5f;
  fo.g.dist = sqrtf(fo.s * fo.s + fo.cross * fo.cross);
  fo.g.bearing = (fo.s < 0) == (p.track < 180) ? 270 : 90;
  fo.g.elev = degrees(atan2f(p.alt * 0.0003048f, max(fo.g.dist, 0.05f)));
  fo.g.tcpa = fo.s < 0 ? -fo.s / (p.gs * 1.852f / 3600) : 0;
  fo.g.dcpa = fo.cross;
  fo.g.age = 0;
  fo.on = true;
  fo.demo = true;
  fo.kind = demo.kind;
  fo.airline = demo.airline;
  fo.cargo = demo.cargo;
  if (now - demo.t0 > DEMO_MS) { demo.on = false; fo.on = selIdx >= 0; }
}

// Fills fo from the selected plane (or the demo) and works out the texts.
void buildFocus(uint32_t now) {
  if (demo.on) demoPlane(now);
  if (!demo.on) {
    if (selIdx < 0) { fo.on = false; return; }
    fo.on = true;
    fo.demo = false;
    fo.p = view.p[selIdx];
    fo.g = predict(fo.p, now);
    alongTrack(fo.p, now, fo.s, fo.cross);
    fo.kind = classify(fo.p);
    fo.airline = airlineIndex(fo.p);
    fo.cargo = isCargo(fo.p, fo.airline);
  }
  const Plane &p = fo.p;
  callsignPrefix(p.callsign, ct.pre);
  bool haveRoute = !fo.demo && selRouteLoaded;
  if (haveRoute && selRoute.iataCs[0]) strlcpy(ct.flight, selRoute.iataCs, sizeof ct.flight);
  else if (fo.demo && fo.airline >= 0 && strcmp(AIRLINES[fo.airline].iata, "--"))
    snprintf(ct.flight, sizeof ct.flight, "%s%d", AIRLINES[fo.airline].iata, 2026 + demo.step);
  else strlcpy(ct.flight, p.callsign[0] ? p.callsign : (p.reg[0] ? p.reg : p.hex), sizeof ct.flight);

  if (fo.airline >= 0) strlcpy(ct.airline, AIRLINES[fo.airline].name, sizeof ct.airline);
  else if (haveRoute && selRoute.airline[0]) strlcpy(ct.airline, selRoute.airline, sizeof ct.airline);
  else if (!fo.demo && !selRouteLoaded && p.callsign[0]) strcpy(ct.airline, "Looking up...");
  else strlcpy(ct.airline, p.desc[0] ? p.desc : "Unknown aircraft", sizeof ct.airline);

  strlcpy(ct.type, p.type[0] ? p.type : "", sizeof ct.type);
  snprintf(ct.kind, sizeof ct.kind, "%s%s", fo.cargo ? "cargo " : "", KIND_NAME[fo.kind]);

  ct.routeKind = 0;
  ct.from[0] = ct.to[0] = ct.fromCity[0] = ct.toCity[0] = 0;
  ct.kmToGo = ct.etaMin = -1;
  ct.progress = -1;
  if (fo.demo) {
    strcpy(ct.from, "DEL"); strcpy(ct.to, "BOM");
    strcpy(ct.fromCity, "Delhi"); strcpy(ct.toCity, "Mumbai");
    ct.routeKind = 1;
    ct.progress = 0.12f + 0.25f * (now - demo.t0) / DEMO_MS;
    ct.kmToGo = 1080;
    ct.etaMin = (int)(1080 / (p.gs * 1.852f) * 60);
    return;
  }
  if (!haveRoute) return;
  RouteView rv = decideRoute(selRoute, p);
  ct.routeKind = rv.kind;
  const Apt *A = rv.a >= 0 ? &selRoute.apt[rv.a] : nullptr;
  const Apt *Bp = rv.b >= 0 ? &selRoute.apt[rv.b] : nullptr;
  if (rv.kind == 1) {
    strlcpy(ct.from, A->code, sizeof ct.from); strlcpy(ct.to, Bp->code, sizeof ct.to);
    strlcpy(ct.fromCity, A->city, sizeof ct.fromCity); strlcpy(ct.toCity, Bp->city, sizeof ct.toCity);
    float dA = distanceKm(p.lat, p.lon, A->lat, A->lon), dB = distanceKm(p.lat, p.lon, Bp->lat, Bp->lon);
    ct.progress = dA / max(1.0f, dA + dB);
    ct.kmToGo = (int)dB;
    float kmh = p.gs * 1.852f;
    if (dB > 250) kmh = max(kmh, 780.0f);          // still climbing: assume a normal cruise speed
    if (p.gs > 80) ct.etaMin = (int)(dB / kmh * 60) + (dB > 60 ? 12 : 3);   // + descent and approach
  } else if (rv.kind == 2) {
    strlcpy(ct.to, A->code, sizeof ct.to); strlcpy(ct.toCity, A->city, sizeof ct.toCity);
  } else if (rv.kind == 3) {
    strlcpy(ct.from, A->code, sizeof ct.from); strlcpy(ct.fromCity, A->city, sizeof ct.fromCity);
  }
}

void updateTag() {
  tagHot = false;
  if (!fo.on) { tagText[0] = 0; return; }
  if (fo.g.dist <= cfg.overheadKm || fabsf(fo.s) < 0.7f) { strcpy(tagText, "overhead! look up"); tagHot = true; }
  else if (fo.s < 0 && fo.g.tcpa > 0)
    snprintf(tagText, sizeof tagText, "closest %.1f km in %d:%02d", fo.g.dcpa, (int)fo.g.tcpa / 60, (int)fo.g.tcpa % 60);
  else snprintf(tagText, sizeof tagText, "%.1f km %s, leaving", fo.g.dist, compass(fo.g.bearing));
}

// ================================================================
// Sky inputs
// ================================================================
void updateSkyInputs() {
  if (skyOv.on) {
    sky.minute = skyOv.minute; sky.code = skyOv.code; sky.cloud = skyOv.cloud;
    sky.aqi = skyOv.aqi; sky.temp = skyOv.temp;
  } else {
    struct tm t;
    if (getLocalTime(&t, 0)) sky.minute = t.tm_hour * 60 + t.tm_min;
    if (view.wx.ok) {
      sky.code = view.wx.code; sky.cloud = view.wx.cloud; sky.aqi = view.wx.aqi;
      sky.temp = view.wx.temp; sky.wind = view.wx.wind; sky.windDir = view.wx.windDir;
      if (view.wx.sunset > view.wx.sunrise) { sky.sunrise = view.wx.sunrise; sky.sunset = view.wx.sunset; }
    }
  }
  computeMood();
}

// ================================================================
// Choreography: idle -> B-roll -> details -> idle
// ================================================================
const float WIPE_IN_END = 0.35f, WIPE_OUT_AT = 2.75f;
const uint32_t SKIP_MS = 520, OUT_MS = 520;

void startIntro(uint32_t now, int from) {
  if (from == SC_DETAILS_PREV && !shownHex[0]) from = SC_IDLE;
  introFrom = from;
  strlcpy(shownHex, fo.p.hex, sizeof shownHex);
  phaseT0 = now;
  if (familyOf(fo.kind, fo.p.type) < 0) { phase = PH_SKIP; return; }      // no 3D model: straight to the details
  phase = PH_BROLL;
  if (fo.demo) sfx(S_DOCK); else play(S_DOCK);
}

void overheadMoment(uint32_t now, bool sound) {
  popT0 = now;
  strlcpy(flownHex, fo.p.hex, sizeof flownHex);
  if (sound) play(soundFor(fo.kind, fo.cargo));
}

void updatePhase(uint32_t now) {
  switch (phase) {
    case PH_IDLE:
      if (fo.on) startIntro(now, SC_IDLE);
      break;
    case PH_BROLL:
      if (now - phaseT0 >= (uint32_t)(BROLL_S * 1000)) { phase = fo.on ? PH_DETAILS : PH_OUT; phaseT0 = now; }
      break;
    case PH_SKIP:
      if (now - phaseT0 >= SKIP_MS) { phase = fo.on ? PH_DETAILS : PH_OUT; phaseT0 = now; }
      break;
    case PH_DETAILS:
      if (!fo.on) { phase = PH_OUT; phaseT0 = now; }
      else if (strcmp(shownHex, fo.p.hex)) startIntro(now, SC_DETAILS_PREV);   // a different plane
      break;
    case PH_OUT:
      if (now - phaseT0 >= OUT_MS) { phase = PH_IDLE; shownHex[0] = 0; }
      break;
  }
  if ((phase == PH_DETAILS || phase == PH_BROLL) && fo.on && strcmp(flownHex, fo.p.hex) && fo.s > -0.5f && fo.s < 1.5f &&
      fo.cross <= cfg.nearbyKm)
    overheadMoment(now, fo.demo || fo.cross <= cfg.overheadKm);
}

// ================================================================
// Drawing a frame
// ================================================================
Focus foOld;
CardText ctOld;

void drawScreen(int id, uint32_t now, float t) {
  switch (id) {
    case SC_IDLE: screenIdle(now); break;
    case SC_BROLL: screenBroll(now, t); break;
    case SC_DETAILS: screenDetails(now); break;
    case SC_DETAILS_PREV: {                                  // the plane we were showing before
      Focus f = fo; CardText c = ct;
      fo = foOld; ct = ctOld;
      screenDetails(now);
      fo = f; ct = c;
      break;
    }
  }
}

void wipeBetween(int a, int b, float u, uint32_t now, float t) {
  setWipe(u);
  clipSide(0); opLayer = 0; drawScreen(a, now, t);
  clipSide(1); opLayer = 1; drawScreen(b, now, t);
  clipAll(); opLayer = 2;
  newOp(OP_EDGE);
}

void drawMain(uint32_t now) {
  float t = (now - phaseT0) / 1000.0f;
  switch (phase) {
    case PH_IDLE: screenIdle(now); break;
    case PH_BROLL:
      if (t < WIPE_IN_END) wipeBetween(introFrom, SC_BROLL, t / WIPE_IN_END, now, t);
      else if (t > WIPE_OUT_AT) wipeBetween(SC_BROLL, SC_DETAILS, (t - WIPE_OUT_AT) / (BROLL_S - WIPE_OUT_AT), now, t);
      else screenBroll(now, t);
      break;
    case PH_SKIP: wipeBetween(introFrom, SC_DETAILS, t * 1000 / SKIP_MS, now, t); break;
    case PH_DETAILS: screenDetails(now); break;
    case PH_OUT: wipeBetween(SC_DETAILS_PREV, SC_IDLE, t * 1000 / OUT_MS, now, t); break;
  }
}

void beginFrame() {
  nOps = 0;
  wipeOn = false;
  opLayer = 2;
  clipAll();
}

void drawFrame(uint32_t now) {
  beginFrame();
  switch (page) {
    case PAGE_MAIN: drawMain(now); break;
    case PAGE_LOG: screenLog(now); break;
    case PAGE_INFO: screenInfo(now); break;
    case PAGE_CAL: screenCal(now); break;
  }
  drawToast(now);
}

void portalFrame(uint32_t now) {
  updateSkyInputs();
  beginFrame();
  screenPortal(now);
  drawToast(now);
  if (forceRedraw) { pxInvalidate(); forceRedraw = false; }
  pxPresent();
}

// ================================================================
// Touch (XPT2046) with calibration and gestures
// ================================================================
void loadTouchCal() {
  memset(&tcal, 0, sizeof tcal);
  Preferences p;
  if (p.begin("touch", true)) {
    if (p.getBytesLength("c") == sizeof tcal) p.getBytes("c", &tcal, sizeof tcal);
    p.end();
  }
}

bool touchToScreen(int16_t rx, int16_t ry, int &sx, int &sy) {
  if (!touchCalibrated()) return false;
  float a = tcal.swap ? ry : rx, b = tcal.swap ? rx : ry;
  sx = constrain((int)((a - tcal.xa) * SCR_W / (tcal.xb - tcal.xa)), 0, SCR_W - 1);
  sy = constrain((int)((b - tcal.ya) * SCR_H / (tcal.yb - tcal.ya)), 0, SCR_H - 1);
  return true;
}

void goPage(int p, uint32_t now) {
  page = p;
  pageSince = now;
}

void startCalibration(uint32_t now) {
  goPage(PAGE_CAL, now);
  calStep = 0;
}

void calibrationPoint(int16_t rx, int16_t ry, uint32_t now) {
  calRaw[calStep][0] = rx;
  calRaw[calStep][1] = ry;
  click();
  calStep++;
  if (calStep < 3) return;
  bool swap = abs(calRaw[1][1] - calRaw[0][1]) > abs(calRaw[1][0] - calRaw[0][0]);
  auto A = [&](int i) { return (float)(swap ? calRaw[i][1] : calRaw[i][0]); };
  auto B = [&](int i) { return (float)(swap ? calRaw[i][0] : calRaw[i][1]); };
  if (fabsf(A(1) - A(0)) < 300 || fabsf(B(2) - B(0)) < 300) {
    toast("Touch: try again, press firmly", now);
    sfx(S_ERR);
    calStep = 0;
    return;
  }
  float kx = (A(1) - A(0)) / 260.0f, ky = (B(2) - B(0)) / 180.0f;
  tcal = { TCAL_MAGIC, swap, A(0) - 30 * kx, A(0) + 290 * kx, B(0) - 30 * ky, B(0) + 210 * ky };
  Preferences p;
  p.begin("touch", false);
  p.putBytes("c", &tcal, sizeof tcal);
  p.end();
  Serial.printf("Touch calibrated: swap %d x %.0f..%.0f y %.0f..%.0f\n", swap, tcal.xa, tcal.xb, tcal.ya, tcal.yb);
  toast("Touch ready!", now);
  sfx(S_OK);
  goPage(PAGE_MAIN, now);
}

static int16_t bestTwoAvg(int16_t a, int16_t b, int16_t c) {
  int16_t ab = abs(a - b), ac = abs(a - c), bc = abs(b - c);
  if (ab <= ac && ab <= bc) return (a + b) / 2;
  if (ac <= ab && ac <= bc) return (a + c) / 2;
  return (b + c) / 2;
}

// Touch sits on its own SPI bus (HSPI), so the display and touch never share wires
SPIClass touchSPI(HSPI);

// Returns pressure (0 = not touched) and raw x / y (0-4095)
int readTouchRaw(int16_t &rx, int16_t &ry) {
  if (digitalRead(TOUCH_IRQ) == HIGH) return 0;      // cheap check, no SPI traffic
  touchSPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
  digitalWrite(TOUCH_CS, LOW);
  touchSPI.transfer(0xB1);
  int16_t z1 = touchSPI.transfer16(0xC1) >> 3;
  int z = z1 + 4095;
  int16_t z2 = touchSPI.transfer16(0x91) >> 3;
  z -= z2;
  int16_t d[6];
  touchSPI.transfer16(0x91);                               // first reading is noisy
  d[0] = touchSPI.transfer16(0xD1) >> 3;
  d[1] = touchSPI.transfer16(0x91) >> 3;
  d[2] = touchSPI.transfer16(0xD1) >> 3;
  d[3] = touchSPI.transfer16(0x91) >> 3;
  d[4] = touchSPI.transfer16(0xD0) >> 3;                   // last one powers down
  d[5] = touchSPI.transfer16(0) >> 3;
  digitalWrite(TOUCH_CS, HIGH);
  touchSPI.endTransaction();
  if (z < 300) return 0;
  rx = bestTwoAvg(d[0], d[2], d[4]);
  ry = bestTwoAvg(d[1], d[3], d[5]);
  return z;
}

void setBlank(bool on) {
  if (on == screenBlank) return;
  screenBlank = on;
  tft.fillScreen(C_BLACK);
  if (!on) forceRedraw = true;
}

void enterStandby(bool on) {
  standby = on;
  if (!on) wakeUntil = millis() + 30000;
  setBlank(on);
}

void wakeScreen(uint32_t now) {
  standby = false;
  wakeUntil = now + 30000;
  setBlank(false);
  sfx(S_YAWN);
}

void toggleWeather(uint32_t now) { wxPopUntil = wxPopUntil > now ? 0 : now + 6000; }

void onTap(int x, int y, uint32_t now) {
  if (page != PAGE_MAIN) { goPage(PAGE_MAIN, now); sfx(S_BACK); return; }
  click();
  if (phase == PH_BROLL) {                                   // skip the intro
    if (now - phaseT0 < (uint32_t)(WIPE_OUT_AT * 1000)) phaseT0 = now - (uint32_t)(WIPE_OUT_AT * 1000);
    return;
  }
  if (phase == PH_DETAILS) { nextPlane(now); return; }
  toggleWeather(now);
}

void onHold(int x, int y, uint32_t now) {
  click();
  if (page == PAGE_INFO) { startCalibration(now); return; }
  if (page != PAGE_MAIN) return;
  if (y < SCR_H / 2) startNextDemo(now);
  else goPage(PAGE_LOG, now);
}

void onSwipe(int dir, uint32_t now) {
  static const int ORDER[] = { PAGE_MAIN, PAGE_LOG, PAGE_INFO };
  int i = 0;
  for (int k = 0; k < 3; k++) if (ORDER[k] == page) i = k;
  click();
  goPage(ORDER[(i + dir + 3) % 3], now);
}

void handleTouch(uint32_t now) {
  static bool down = false, held = false;
  static uint32_t t0 = 0, lastPoll = 0, lastSeen = 0;
  static int sx0, sy0, sx1, sy1;
  static int32_t accX, accY, accN;
  if (now - lastPoll < 20) return;
  lastPoll = now;

  int16_t rx = 0, ry = 0;
  if (readTouchRaw(rx, ry)) {
    lastSeen = now;
    int x = 0, y = 0;
    bool mapped = touchToScreen(rx, ry, x, y);
    if (!down) {
      down = true; held = false; t0 = now;
      sx0 = sx1 = x; sy0 = sy1 = y;
      accX = accY = accN = 0;
      Serial.printf("Touch raw %d,%d -> %d,%d\n", rx, ry, x, y);
    }
    sx1 = x; sy1 = y;
    accX += rx; accY += ry; accN++;
    if (!held && mapped && !screenBlank && page != PAGE_CAL && now - t0 > 1200 &&
        abs(sx1 - sx0) < 25 && abs(sy1 - sy0) < 25) {
      held = true;
      onHold(sx0, sy0, now);
    }
    return;
  }
  if (!down || now - lastSeen <= 80) return;         // released (ignores short dropouts)
  down = false;
  if (screenBlank) { wakeScreen(now); return; }
  if (page == PAGE_CAL) { if (accN) calibrationPoint(accX / accN, accY / accN, now); return; }
  if (!touchCalibrated()) { startCalibration(now); return; }
  if (held || lastSeen - t0 < 30) return;
  int dx = sx1 - sx0, dy = sy1 - sy0;
  if (abs(dx) > 70 && abs(dx) > 2 * abs(dy) && lastSeen - t0 < 900) { onSwipe(dx < 0 ? 1 : -1, now); return; }
  onTap(sx0, sy0, now);
}

// ================================================================
// Buttons
// ================================================================
Btn btnA = { BTN_A, false, 0, false, false };
Btn btnB = { BTN_B, false, 0, false, false };

// returns 0 none, 1 tap, 2 hold 2 s, 3 hold 8 s
int readButton(Btn &b, uint32_t now) {
  bool down = digitalRead(b.pin) == LOW;
  int ev = 0;
  if (down && !b.down) { b.down = true; b.t0 = now; b.longFired = b.vlongFired = false; }
  else if (down && b.down) {
    if (!b.longFired && now - b.t0 > 2000) { b.longFired = true; ev = 2; }
    if (!b.vlongFired && now - b.t0 > 8000) { b.vlongFired = true; ev = 3; }
  } else if (!down && b.down) {
    b.down = false;
    if (now - b.t0 > 40 && !b.longFired) ev = 1;
  }
  return ev;
}

void handleButtons(uint32_t now) {
  int a = readButton(btnA, now);
  int b = readButton(btnB, now);

  if (btnA.down && btnB.down) {                            // both held 10 s: factory reset
    uint32_t held = now - max(btnA.t0, btnB.t0);
    if (held > 3000) {
      char m[44];
      snprintf(m, sizeof m, "Factory reset in %lu s - let go to cancel", (unsigned long)(10 - min<uint32_t>(held / 1000, 10)));
      toast(m, now);
    }
    if (held > 10000) { factoryReset(); }
    return;
  }
  if (!a && !b) return;
  if (screenBlank && (a == 1 || b == 1)) { wakeScreen(now); return; }

  if (a == 1) {
    click();
    if (page != PAGE_MAIN) goPage(PAGE_MAIN, now);
    else if (phase == PH_BROLL) onTap(0, 0, now);
    else nextPlane(now);
  }
  if (a == 2) {
    click();
    if (page == PAGE_INFO) startCalibration(now);
    else enterStandby(!standby);
  }
  if (b == 1) {
    if (view.netState == NET_PORTAL) { portalCancel = true; return; }
    cfg.sound = !cfg.sound;
    saveSettings();
    if (cfg.sound) sfx(S_OK);
    toast(cfg.sound ? "Sound on" : "Sound off", now);
  }
  if (b == 2) {
    click();
    goPage(page == PAGE_INFO ? PAGE_MAIN : PAGE_INFO, now);
    toast("Keep holding 6 s more to add WiFi", now);
  }
  if (b == 3) {
    buzz(1200, 200);
    page = PAGE_MAIN;
    portalRequest = true;
    toast("Opening WiFi setup...", now);
  }
}

// ================================================================
// The frame
// ================================================================
void uiFrame(uint32_t now, bool fresh) {
  static uint32_t lastTick = 0, lastSky = 0, fpsT0 = 0, fpsN = 0;
  if (++fpsN >= 60) { uiFps = fpsN * 1000.0f / max<uint32_t>(1, now - fpsT0); fpsT0 = now; fpsN = 0; }

  if (page == PAGE_INFO && now - pageSince > 30000) goPage(PAGE_MAIN, now);
  if (page == PAGE_LOG && now - pageSince > 60000) goPage(PAGE_MAIN, now);

  // which plane
  if (fresh || now - lastTick >= 250 || forceRedraw) {
    lastTick = now;
    choosePlane(now);
    if (selIdx >= 0 && !selRouteLoaded) {
      xSemaphoreTake(lock, portMAX_DELAY);
      selRouteLoaded = cachedRoute(view.p[selIdx].callsign, selRoute);
      xSemaphoreGive(lock);
      if (!view.p[selIdx].callsign[0]) { selRouteLoaded = true; memset(&selRoute, 0, sizeof selRoute); }
    }
    if (phase == PH_DETAILS || phase == PH_IDLE) { foOld = fo; ctOld = ct; }
    buildFocus(now);
    updateTag();
  } else if (fo.on && !fo.demo) alongTrack(fo.p, now, fo.s, fo.cross);
  else if (fo.demo && demo.on) demoPlane(now);
  if (now - lastSky > 1000 || forceRedraw) { lastSky = now; updateSkyInputs(); }

  updatePhase(now);
  drawFrame(now);
  if (forceRedraw) { pxInvalidate(); forceRedraw = false; }
  pxPresent();
}

// ================================================================
// Screenshots (serial "shot" command and http://skywatch.local/screen.bmp)
// ================================================================
bool captureScreen(RowOut out, void *ctx) {
  if (!art) return false;
  pxPresentTo(out, ctx);
  return true;
}

void serialScreenshot() {
  Serial.println("@SHOT 320 240");
  captureScreen([](int y, const uint16_t *px, void *) { serialShotRow(y, px); }, nullptr);
  Serial.println("@END");
}

void handleScreenBmp() {
  if (needAuth()) return;
  const uint32_t pix = SCR_W * SCR_H * 2, size = 14 + 40 + 12 + pix;
  uint8_t h[66] = { 'B', 'M' };
  auto put32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) h[o + i] = (v >> (8 * i)) & 255; };
  put32(2, size); put32(10, 66); put32(14, 40); put32(18, SCR_W); put32(22, (uint32_t)(-SCR_H));
  h[26] = 1; h[28] = 16; put32(30, 3); put32(34, pix);
  put32(54, 0xF800); put32(58, 0x07E0); put32(62, 0x001F);
  WiFiClient c = server.client();
  c.print("HTTP/1.1 200 OK\r\nContent-Type: image/bmp\r\nContent-Length: ");
  c.print(size);
  c.print("\r\nConnection: close\r\n\r\n");
  c.write(h, 66);
  captureScreen([](int, const uint16_t *px, void *ctx) { ((WiFiClient *)ctx)->write((const uint8_t *)px, SCR_W * 2); }, &c);
  c.stop();
}

void handleDemoWeb() {
  if (needAuth()) return;
  startNextDemo(millis());
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleCalibrateWeb() {
  if (needAuth()) return;
  startCalibration(millis());
  server.sendHeader("Location", "/");
  server.send(303);
}

// ================================================================
// Serial commands (for testing without touching the device)
// ================================================================
void runCommand(char *cmd, uint32_t now) {
  char *arg = strchr(cmd, ' ');
  if (arg) *arg++ = 0;
  if (!strcmp(cmd, "shot")) serialScreenshot();
  else if (!strcmp(cmd, "demo")) {
    if (arg) {
      char k[12] = "", al[5] = "";
      int cargo = 0;
      sscanf(arg, "%11s %4s %d", k, al, &cargo);
      int kind = K_NARROW;
      for (int i = 0; i < KIND_N; i++) if (!strcmp(KIND_SHORT[i], k)) kind = i;
      demo.step++;
      startDemo(kind, al[0] ? airlineByIcao(al) : -1, cargo, now);
    } else startNextDemo(now);
    goPage(PAGE_MAIN, now);
  }
  else if (!strcmp(cmd, "pop")) { if (fo.on) overheadMoment(now, true); }
  else if (!strcmp(cmd, "replay")) { if (fo.on) startIntro(now, phase == PH_DETAILS ? SC_DETAILS_PREV : SC_IDLE); }
  else if (!strcmp(cmd, "sky")) {
    if (arg && !strcmp(arg, "off")) skyOv.on = false;
    else if (arg) {
      int hh = 12, mm = 0;
      sscanf(arg, "%d:%d %d %d %d %f", &hh, &mm, &skyOv.code, &skyOv.cloud, &skyOv.aqi, &skyOv.temp);
      skyOv.minute = hh * 60 + mm;
      skyOv.on = true;
    }
    updateSkyInputs();
  }
  else if (!strcmp(cmd, "tap") && arg) { int x, y; if (sscanf(arg, "%d %d", &x, &y) == 2) onTap(x, y, now); }
  else if (!strcmp(cmd, "hold") && arg) { int x, y; if (sscanf(arg, "%d %d", &x, &y) == 2) onHold(x, y, now); }
  else if (!strcmp(cmd, "swipe") && arg) onSwipe(arg[0] == 'l' ? 1 : -1, now);
  else if (!strcmp(cmd, "page") && arg) {
    if (!strcmp(arg, "log")) goPage(PAGE_LOG, now);
    else if (!strcmp(arg, "info")) goPage(PAGE_INFO, now);
    else if (!strcmp(arg, "cal")) startCalibration(now);
    else goPage(PAGE_MAIN, now);
  }
  else if (!strcmp(cmd, "wx")) wxPopUntil = now + 30000;
  else if (!strcmp(cmd, "toast") && arg) toast(arg, now);
  else if (!strcmp(cmd, "sound") && arg) {
    static const struct { const char *n; const Tone *t; } S[] = {
      { "click", S_CLICK }, { "hello", S_HELLO }, { "yawn", S_YAWN }, { "ok", S_OK }, { "err", S_ERR },
      { "new", S_NEW }, { "dock", S_DOCK }, { "land", S_LAND },
      { "narrow", S_NARROW }, { "wide", S_WIDE }, { "jumbo", S_JUMBO }, { "prop", S_PROP }, { "light", S_LIGHT },
      { "bizjet", S_BIZJET }, { "heli", S_HELI }, { "fighter", S_FIGHTER }, { "mil", S_MIL }, { "cargo", S_CARGO } };
    for (auto &e : S) if (!strcmp(e.n, arg)) sndRaw(e.t);
  }
  else if (!strcmp(cmd, "stat")) Serial.printf("@STAT fps %.1f heap %u min %u largest %u phase %d spi %d MHz\n", uiFps, ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(), phase, cfg.spiMHz);
  else if (!strcmp(cmd, "spi")) {
    if (arg && *arg) { cfg.spiMHz = constrain(atoi(arg), 8, 40); saveSettings(); displaySpeedChanged = true; }
    Serial.printf("Display speed %d MHz (saved; 10 = safe with jumper wires)\n", cfg.spiMHz);
  }
  else if (!strcmp(cmd, "noportal")) { portalSuppressed = true; portalCancel = true; Serial.println("WiFi setup portal off until restart"); }
  else Serial.println("commands: shot | demo [kind icao cargo] | replay | pop | sky hh:mm code cloud aqi temp | sky off | sound <name> | tap x y | hold x y | swipe l|r | page main|log|info|cal | wx | toast <text> | stat | spi [MHz] | noportal");
}

void handleSerial(uint32_t now) {
  static char buf[72];
  static int n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (n) { buf[n] = 0; runCommand(buf, now); n = 0; }
    } else if (n < (int)sizeof buf - 1) buf[n++] = c;
  }
}
