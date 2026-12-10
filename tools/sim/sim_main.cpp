// Desktop simulator: runs the real firmware UI code (firmware/flight_tracker/ui_*.h)
// against a 320x240 framebuffer and saves frames as images.
//
//   tools/sim/build.ps1                       builds build/sim.exe
//   build/sim.exe tools/sim/scenes/tour.txt build/sim_out
//
// A scene file is a list of commands, one per line:
//   time 10:30            set the clock
//   online | offline      network state
//   cmd <serial command>  anything the device accepts over USB serial (demo, sky, tap, mood...)
//   wait <ms>             let time pass (30 fps)
//   shot <name>           save the screen as <name>.ppm
//   rec <name> <ms> <every_ms>   save frames <name>_0000.ppm ... while time passes
//   seedlog               fill the logbook with sample data
#include <Arduino.h>
#include <Adafruit_GFX.h>

// ---------------- hardware stand-ins ----------------
SimSerial Serial;
static uint32_t simNow = 1000;
static int simMinutes = 10 * 60 + 30;
uint32_t millis() { return simNow; }
void delay(uint32_t) {}
int digitalRead(int) { return HIGH; }
void digitalWrite(int, int) {}
void pinMode(int, int) {}
void tone(int, unsigned) {}
void noTone(int) {}
bool ledcAttach(int, uint32_t, int) { return true; }
uint32_t ledcChangeFrequency(int, uint32_t f, int) { return f; }
bool ledcWrite(int, uint32_t) { return true; }
bool ledcDetach(int) { return true; }
uint32_t esp_random() { return (uint32_t)rand() * 2654435761u ^ (uint32_t)rand(); }
void feedLoopWDT() {}
bool getLocalTime(struct tm *t, uint32_t) {
  memset(t, 0, sizeof *t);
  int m = simMinutes + (int)(simNow / 60000);
  t->tm_year = 126; t->tm_mon = 10; t->tm_mday = 30; t->tm_wday = 1; t->tm_yday = 333;
  t->tm_hour = (m / 60) % 24; t->tm_min = m % 60;
  return true;
}

typedef void *SemaphoreHandle_t;
typedef void *QueueHandle_t;
typedef int BaseType_t;
#define portMAX_DELAY 0xFFFFFFFF
#define pdTRUE 1
#define pdMS_TO_TICKS(x) (x)
inline bool xSemaphoreTake(SemaphoreHandle_t, uint32_t) { return true; }
inline void xSemaphoreGive(SemaphoreHandle_t) {}
inline QueueHandle_t xQueueCreate(int, int) { return (void *)1; }
inline BaseType_t xQueueReceive(QueueHandle_t, void *, uint32_t) { return 0; }
inline void xQueueOverwrite(QueueHandle_t, const void *) {}
inline int uxQueueMessagesWaiting(QueueHandle_t) { return 0; }
inline void vTaskDelay(uint32_t) {}
inline void xTaskCreatePinnedToCore(void (*)(void *), const char *, int, void *, int, void *, int) {}

struct EspClass {
  uint32_t getFreeHeap() { return 120000; }
  uint32_t getMinFreeHeap() { return 100000; }
  uint32_t getMaxAllocHeap() { return 80000; }
} ESP;

#define MSBFIRST 1
#define SPI_MODE0 0
struct SPISettings { SPISettings(uint32_t, int, int) {} };
#define HSPI 2
struct SPIClass {
  SPIClass(int = 0) {}
  void begin(int, int, int, int) {}
  void beginTransaction(SPISettings) {}
  void endTransaction() {}
  uint8_t transfer(uint8_t) { return 0; }
  uint16_t transfer16(uint16_t) { return 0; }
} SPI;

struct Preferences {
  bool begin(const char *, bool = false) { return false; }
  void end() {}
  size_t getBytesLength(const char *) { return 0; }
  size_t getBytes(const char *, void *, size_t) { return 0; }
  size_t putBytes(const char *, const void *, size_t n) { return n; }
};

struct WiFiClass { int RSSI() { return -52; } } WiFi;
struct WiFiClient : Print {
  size_t write(uint8_t) override { return 1; }
  using Print::write;
  void stop() {}
};
struct WebServer {
  WiFiClient c;
  WebServer(int) {}
  WiFiClient &client() { return c; }
  void sendHeader(const char *, const char *) {}
  void send(int, const char * = "", const char * = "") {}
};
WebServer server(80);

// The display: a framebuffer that the renderer streams into
#define ILI9341_SLPOUT 0x11
#define ILI9341_NORON 0x13
#define ILI9341_INVOFF 0x20
#define ILI9341_PIXFMT 0x3A
#define ILI9341_DISPON 0x29
struct Adafruit_ILI9341 : public GFXcanvas16 {
  int wx = 0, wy = 0, ww = 1, wh = 1, cx = 0, cy = 0;
  Adafruit_ILI9341(int, int, int) : GFXcanvas16(320, 240) {}
  void begin(uint32_t = 0) {}
  void setRotation(uint8_t) {}
  void sendCommand(uint8_t, const uint8_t * = nullptr, uint8_t = 0) {}
  void startWrite() override {}
  void endWrite() override {}
  void setAddrWindow(int x, int y, int w, int h) { wx = x; wy = y; ww = w; wh = h; cx = cy = 0; }
  void writePixels(uint16_t *c, uint32_t n, bool = true, bool = false) {
    uint16_t *fb = getBuffer();
    for (uint32_t i = 0; i < n; i++) {
      int x = wx + cx, y = wy + cy;
      if (x >= 0 && x < 320 && y >= 0 && y < 240) fb[y * 320 + x] = c[i];
      if (++cx >= ww) { cx = 0; cy++; }
    }
  }
};
Adafruit_ILI9341 tft(15, 2, 4);

// ---------------- the firmware's model and UI ----------------
#define SEED_LAT 28.6f
#define SEED_LON 77.2f
#include "model.h"
Shared shared, view;
SemaphoreHandle_t lock;
char devicePw[12] = "sim12345";
char locSource[24] = "simulator";
volatile bool standby = false, portalRequest = false, portalCancel = false, portalSuppressed = false;
bool needAuth() { return false; }
void factoryReset() {}
void saveSettings() {}
volatile bool displaySpeedChanged = false;
// Fake route database for injected planes
struct SimApt { const char *code, *city; float lat, lon; };
static const SimApt SIM_APTS[] = {
  { "DEL", "Delhi", 28.556f, 77.100f }, { "BOM", "Mumbai", 19.089f, 72.868f }, { "BLR", "Bengaluru", 13.198f, 77.706f },
  { "DXB", "Dubai", 25.253f, 55.364f }, { "LHR", "London", 51.470f, -0.454f }, { "CCU", "Kolkata", 22.654f, 88.447f },
  { "HYD", "Hyderabad", 17.240f, 78.430f }, { "SIN", "Singapore", 1.364f, 103.991f }, { "DOH", "Doha", 25.273f, 51.608f } };
static Route simRoutes[8];
static int simRouteN = 0;
bool cachedRoute(const char *cs, Route &r) {
  for (int i = 0; i < simRouteN; i++) if (!strcmp(simRoutes[i].callsign, cs)) { r = simRoutes[i]; return true; }
  return false;
}
static void addSimRoute(const char *cs, const char *iata, const char *from, const char *to) {
  Route &r = simRoutes[simRouteN++ % 8];
  memset(&r, 0, sizeof r);
  strlcpy(r.callsign, cs, sizeof r.callsign);
  strlcpy(r.iataCs, iata, sizeof r.iataCs);
  for (const char *c : { from, to })
    for (auto &a : SIM_APTS)
      if (!strcmp(a.code, c)) {
        Apt &x = r.apt[r.nApt++];
        strlcpy(x.code, a.code, sizeof x.code); strlcpy(x.city, a.city, sizeof x.city); x.lat = a.lat; x.lon = a.lon;
      }
  if (r.nApt == 2) { r.nLeg = 1; r.legA[0] = 0; r.legB[0] = 1; r.known = true; }
}
#include "weather.h"
#include "ui_app.h"

// ---------------- driver ----------------
static std::string outDir = ".";

static void savePPM(const std::string &name) {
  std::string path = outDir + "/" + name + ".ppm";
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) { fprintf(stderr, "cannot write %s\n", path.c_str()); return; }
  fprintf(f, "P6\n320 240\n255\n");
  uint16_t *fb = tft.getBuffer();
  for (int i = 0; i < 320 * 240; i++) {
    uint16_t v = fb[i];
    uint8_t px[3] = { (uint8_t)(((v >> 11) & 31) * 255 / 31), (uint8_t)(((v >> 5) & 63) * 255 / 63), (uint8_t)((v & 31) * 255 / 31) };
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

static void step() {
  simNow += 33;
  uiFrame(simNow, false);
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: sim <scene.txt> [outdir]\n"); return 1; }
  if (argc > 2) outDir = argv[2];
  srand(7);
  memset(&view, 0, sizeof view);
  view.netState = NET_ONLINE;
  view.lastOkMs = 1;
  strcpy(view.ssid, "home");
  homeLat = 28.6f; homeLon = 77.2f;
  logLoad();
  tcal.magic = TCAL_MAGIC;                         // pretend touch is calibrated
  pxBegin();
  sceneBegin();
  startDisplay();
  forceRedraw = true;
  FILE *f = fopen(argv[1], "r");
  if (!f) { fprintf(stderr, "cannot open %s\n", argv[1]); return 1; }
  char line[256];
  while (fgets(line, sizeof line, f)) {
    line[strcspn(line, "\r\n")] = 0;
    if (!line[0] || line[0] == '#') continue;
    char *arg = strchr(line, ' ');
    if (arg) *arg++ = 0;
    if (!strcmp(line, "time")) { int h = 0, m = 0; sscanf(arg, "%d:%d", &h, &m); simMinutes = h * 60 + m - (int)(simNow / 60000); }
    else if (!strcmp(line, "online")) view.netState = NET_ONLINE;
    else if (!strcmp(line, "offline")) view.netState = NET_OFFLINE;
    else if (!strcmp(line, "cmd")) { runCommand(arg, simNow); }
    else if (!strcmp(line, "wait")) { int ms = atoi(arg); for (int t = 0; t < ms; t += 33) step(); }
    else if (!strcmp(line, "shot")) { step(); savePPM(arg); printf("shot %s\n", arg); }
    else if (!strcmp(line, "rec")) {
      char name[64]; int ms = 1000, every = 66;
      sscanf(arg, "%63s %d %d", name, &ms, &every);
      int n = 0;
      for (int t = 0, next = 0; t < ms; t += 33) {
        step();
        if (t >= next) { char nm[96]; snprintf(nm, sizeof nm, "%s_%04d", name, n++); savePPM(nm); next += every; }
      }
      printf("rec %s %d frames\n", name, n);
    }
    else if (!strcmp(line, "plane")) {
      // plane CALLSIGN IATA TYPE ALT GS TRACK KM_BEFORE_CLOSEST SIDEWAYS_KM FROM TO [VRATE] [CAT]
      char cs[10], iata[10], type[6], from[5], to[5], cat[3] = "A3";
      int alt, gs, trk, vr = 0;
      float before, side;
      int n = sscanf(arg, "%9s %9s %5s %d %d %d %f %f %4s %4s %d %2s", cs, iata, type, &alt, &gs, &trk, &before, &side, from, to, &vr, cat);
      if (n < 10) { fprintf(stderr, "plane: bad args\n"); continue; }
      Plane &p = view.p[view.n++];
      memset(&p, 0, sizeof p);
      snprintf(p.hex, sizeof p.hex, "%06x", (unsigned)(rand() & 0xFFFFFF));
      strlcpy(p.callsign, cs, sizeof p.callsign); strlcpy(p.type, type, sizeof p.type); strlcpy(p.cat, cat, sizeof p.cat);
      p.alt = alt; p.gs = gs; p.track = trk; p.vrate = vr;
      float kx = 111.320f * cosf(radians(homeLat)), ky = 110.574f;
      float ux = sinf(radians(trk)), uy = cosf(radians(trk));
      float x = -ux * before + uy * side, y = -uy * before - ux * side;
      p.lon = homeLon + x / kx; p.lat = homeLat + y / ky;
      p.tPos = simNow;
      view.lastOkMs = simNow;
      addSimRoute(cs, iata, from, to);
    }
    else if (!strcmp(line, "clear")) { view.n = 0; }
    else if (!strcmp(line, "seedlog")) {
      lg.total = 1284; lg.today = 23;
      static const char *got[] = { "IGO", "AIC", "AXB", "SEJ", "AKJ", "UAE", "QTR", "ETD", "FDB", "BAW", "DLH", "THY",
                                   "SIA", "THA", "AFR", "KLM", "FDX", "LLR", "ABY", "SVA", "VIR", "KAC" };
      for (auto g : got) { int i = airlineByIcao(g); if (i >= 0) lg.airlines[i >> 3] |= 1 << (i & 7); }
      lg.kind[K_NARROW] = 980; lg.kind[K_WIDE] = 212; lg.kind[K_TURBOPROP] = 61; lg.kind[K_JUMBO] = 4; lg.kind[K_HELI] = 9;
      lg.closestKm = 0.4f; strcpy(lg.closestCs, "IGO2145"); lg.highest = 41000;
    }
    else fprintf(stderr, "unknown scene command: %s\n", line);
  }
  fclose(f);
  return 0;
}
