// Minimal Arduino API for running the firmware UI on a PC (tools/sim).
#pragma once
#ifndef ARDUINO
#define ARDUINO 10800
#endif
#ifndef FLIGHTAGOTCHI_SIM
#define FLIGHTAGOTCHI_SIM 1
#endif
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <cmath>
#include <ctime>
#include <cctype>
#include <algorithm>
#include <string>
using std::min;
using std::max;

typedef uint8_t byte;
typedef bool boolean;
#define PROGMEM
#define F(s) (s)
#ifndef pgm_read_byte
#define pgm_read_byte(a) (*(const uint8_t *)(a))
#define pgm_read_word(a) (*(const uint16_t *)(a))
#define pgm_read_dword(a) (*(const uint32_t *)(a))
#endif
#define PI 3.1415926535897932384626433832795
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2

uint32_t millis();
void delay(uint32_t ms);
int digitalRead(int pin);
void digitalWrite(int pin, int v);
void pinMode(int pin, int mode);
void tone(int pin, unsigned f);
void noTone(int pin);
bool ledcAttach(int pin, uint32_t f, int res);
uint32_t ledcChangeFrequency(int pin, uint32_t f, int res);
bool ledcWrite(int pin, uint32_t duty);
bool ledcDetach(int pin);
uint32_t esp_random();
void feedLoopWDT();
bool getLocalTime(struct tm *t, uint32_t ms = 5000);

inline size_t strlcpy(char *d, const char *s, size_t n) {
  size_t l = strlen(s);
  if (n) { size_t c = l < n - 1 ? l : n - 1; memcpy(d, s, c); d[c] = 0; }
  return l;
}
inline size_t strlcat(char *d, const char *s, size_t n) {
  size_t dl = strlen(d);
  if (dl >= n) return dl + strlen(s);
  return dl + strlcpy(d + dl, s, n - dl);
}

class __FlashStringHelper;
class String {
 public:
  std::string s;
  String(const char *c = "") : s(c ? c : "") {}
  const char *c_str() const { return s.c_str(); }
  unsigned length() const { return (unsigned)s.size(); }
};

class Print {
 public:
  virtual ~Print() {}
  virtual size_t write(uint8_t c) = 0;
  virtual size_t write(const uint8_t *b, size_t n) { for (size_t i = 0; i < n; i++) write(b[i]); return n; }
  size_t write(const char *s) { return write((const uint8_t *)s, strlen(s)); }
  size_t print(const char *s) { return write(s); }
  size_t print(const String &s) { return write(s.c_str()); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t print(int v) { char b[16]; snprintf(b, 16, "%d", v); return write(b); }
  size_t print(unsigned v) { char b[16]; snprintf(b, 16, "%u", v); return write(b); }
  size_t print(long v) { char b[24]; snprintf(b, 24, "%ld", v); return write(b); }
  size_t print(unsigned long v) { char b[24]; snprintf(b, 24, "%lu", v); return write(b); }
  size_t print(double v) { char b[32]; snprintf(b, 32, "%.2f", v); return write(b); }
  size_t println() { return write("\n"); }
  template <typename T> size_t println(T v) { size_t n = print(v); return n + println(); }
  size_t printf(const char *fmt, ...) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    return write(b);
  }
};

class SimSerial : public Print {
 public:
  void begin(int) {}
  int available() { return 0; }
  int read() { return -1; }
  size_t write(uint8_t c) override { fputc(c, stdout); return 1; }
  using Print::write;
};
extern SimSerial Serial;
