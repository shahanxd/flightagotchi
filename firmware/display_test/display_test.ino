/*
  Flight tracker - hardware test
  ESP32 + 2.8" ILI9341 SPI display + buzzer module (low level trigger)

  Libraries: "Adafruit ILI9341" (+ Adafruit GFX + BusIO)
  Board: "ESP32 Dev Module"

  Wiring:
    ESP32 3V3 -> + rail          ESP32 GND -> - rail
    Display VCC  -> + rail       Display GND   -> - rail
    Display CS   -> D15          Display RESET -> D4
    Display DC   -> D2           Display SDI   -> D23
    Display SCK  -> D18          Display LED   -> + rail
    Display SDO + T_ pins -> nothing
    Buzzer VCC -> + rail   Buzzer I/O -> D21   Buzzer GND -> - rail
*/

#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

// ---- Pins ----
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST   4
#define SD_CS     5
#define SD_SCK   14
#define SD_MISO  27
#define SD_MOSI  13
#define BUZZER   21

// Display uses the default hardware SPI bus (SCK 18, MOSI 23)
Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);
// SD card gets its own SPI bus (not wired yet - optional)
SPIClass sdSPI(HSPI);

// ---- Colours (retro Mac-ish) ----
#define BG       ILI9341_BLACK
#define FG       ILI9341_WHITE
#define BAR      0xC618   // light grey
#define ACCENT   0xFD20   // orange
#define SKY      0x0010   // dark navy

// Off-screen strip for flicker-free plane animation
const int LANE_Y = 160;
const int LANE_H = 32;
GFXcanvas16 lane(320, LANE_H);

String sdStatus = "SD: not checked";

// Buzzer module is "low level trigger": pin LOW = sound, HIGH = quiet
void buzz(int freq, int ms) {
  tone(BUZZER, freq);
  delay(ms);
  noTone(BUZZER);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH);   // silence
}

void beep() {
  buzz(1000, 120);
  delay(40);
  buzz(1500, 120);
}

void colourTest() {
  struct { uint16_t c; const char *name; uint16_t text; } steps[] = {
    { ILI9341_RED,   "RED",   ILI9341_WHITE },
    { ILI9341_GREEN, "GREEN", ILI9341_BLACK },
    { ILI9341_BLUE,  "BLUE",  ILI9341_WHITE },
    { ILI9341_WHITE, "WHITE", ILI9341_BLACK },
  };
  for (auto &s : steps) {
    tft.fillScreen(s.c);
    tft.setTextColor(s.text);
    tft.setTextSize(4);
    tft.setCursor(20, 100);
    tft.print(s.name);
    Serial.printf("Showing %s\n", s.name);
    delay(700);
  }
}

void testSD() {
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, sdSPI)) {
    sdStatus = "SD: no card / not wired";
    Serial.println(sdStatus);
    return;
  }
  uint64_t mb = SD.cardSize() / (1024 * 1024);
  sdStatus = "SD: OK (" + String((uint32_t)mb) + " MB)";
  Serial.println(sdStatus);
}

void drawPlane(Adafruit_GFX &g, int x, int y, uint16_t c) {
  g.fillRect(x, y - 2, 24, 5, c);                                  // body
  g.fillTriangle(x + 24, y - 2, x + 24, y + 2, x + 30, y, c);      // nose
  g.fillTriangle(x + 10, y - 2, x + 16, y - 2, x + 6, y - 14, c);  // wing
  g.fillTriangle(x + 10, y + 2, x + 16, y + 2, x + 6, y + 14, c);  // wing
  g.fillTriangle(x, y - 2, x + 5, y - 2, x - 2, y - 8, c);         // tail
  g.fillTriangle(x, y + 2, x + 5, y + 2, x - 2, y + 8, c);         // tail
}

void drawLayout() {
  tft.fillScreen(BG);

  // Top menu bar
  tft.fillRect(0, 0, 320, 20, BAR);
  tft.setTextColor(ILI9341_BLACK);
  tft.setTextSize(1);
  tft.setCursor(8, 6);
  tft.print("SKYWATCH  v0.1          HARDWARE TEST");

  // Fake flight card
  tft.setTextColor(ACCENT);
  tft.setTextSize(3);
  tft.setCursor(12, 32);
  tft.print("AI 101");

  tft.setTextColor(FG);
  tft.setTextSize(2);
  tft.setCursor(200, 38);
  tft.print("B77W");

  tft.setTextSize(3);
  tft.setCursor(12, 70);
  tft.print("DEL > JFK");

  tft.setTextSize(1);
  tft.setCursor(12, 108);
  tft.print("ALT 35,000 ft    SPD 480 kt    HDG 310");
  tft.setCursor(12, 124);
  tft.setTextColor(BAR);
  tft.print("(test data - not a real flight)");

  // Status line
  tft.drawFastHLine(0, 214, 320, BAR);
  tft.setTextColor(FG);
  tft.setCursor(8, 222);
  tft.print(sdStatus);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n--- Flight tracker hardware test ---");

  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH);    // quiet at start
  beep();

  tft.begin();
  tft.setRotation(1);            // landscape, 320 x 240
  Serial.printf("Display: %d x %d\n", tft.width(), tft.height());

  colourTest();
  testSD();
  drawLayout();
  Serial.println("Running plane animation...");
}

void loop() {
  static int x = -40;

  lane.fillScreen(SKY);
  drawPlane(lane, x, LANE_H / 2, ILI9341_WHITE);
  tft.drawRGBBitmap(0, LANE_Y, lane.getBuffer(), 320, LANE_H);

  x += 3;
  if (x > 330) {
    x = -40;
    buzz(1200, 60);             // short blip each pass
  }
  delay(16);                    // ~60 fps cap
}
