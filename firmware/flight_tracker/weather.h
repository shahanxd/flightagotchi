// weather.h - current weather, sunrise / sunset and air quality from Open-Meteo
// (free, no key). Fetched by the network task every 15 minutes.
#pragma once

static int hhmmToMinutes(const char *iso) {        // "2026-11-29T06:58" -> 418
  const char *t = strchr(iso, 'T');
  if (!t || strlen(t) < 6) return -1;
  return atoi(t + 1) * 60 + atoi(t + 4);
}

#ifndef FLIGHTAGOTCHI_SIM   // the desktop simulator has no network
bool fetchWeather(float lat, float lon, Wx &w) {
  char url[260];
  snprintf(url, sizeof url,
           "https://api.open-meteo.com/v1/forecast?latitude=%.3f&longitude=%.3f"
           "&current=temperature_2m,weather_code,cloud_cover,wind_speed_10m,wind_direction_10m"
           "&daily=sunrise,sunset&forecast_days=1&timezone=auto", lat, lon);
  String body;
  int code;
  if (!httpGet(url, body, code)) { Serial.printf("Weather HTTP %d\n", code); return false; }
  JsonDocument doc;
  if (deserializeJson(doc, body)) return false;
  JsonObject c = doc["current"];
  if (c.isNull()) return false;
  w.temp = c["temperature_2m"] | 25.0f;
  w.code = c["weather_code"] | 0;
  w.cloud = c["cloud_cover"] | 0;
  w.wind = c["wind_speed_10m"] | 0.0f;
  w.windDir = c["wind_direction_10m"] | 0;
  int sr = hhmmToMinutes(doc["daily"]["sunrise"][0] | "");
  int ss = hhmmToMinutes(doc["daily"]["sunset"][0] | "");
  if (sr > 0 && ss > sr) { w.sunrise = sr; w.sunset = ss; }

  snprintf(url, sizeof url,
           "https://air-quality-api.open-meteo.com/v1/air-quality?latitude=%.3f&longitude=%.3f&current=us_aqi",
           lat, lon);
  if (httpGet(url, body, code)) {
    JsonDocument d2;
    if (!deserializeJson(d2, body)) w.aqi = d2["current"]["us_aqi"] | 0;
  }
  w.ok = true;
  w.at = millis();
  Serial.printf("Weather: %.1f C, code %d, cloud %d%%, wind %.0f km/h, AQI %d, sun %02d:%02d-%02d:%02d\n",
                w.temp, w.code, w.cloud, w.wind, w.aqi, w.sunrise / 60, w.sunrise % 60, w.sunset / 60, w.sunset % 60);
  return true;
}
#endif

const char *wxWord(int code) {
  if (code == 0) return "clear";
  if (code <= 2) return "few clouds";
  if (code == 3) return "overcast";
  if (code == 45 || code == 48) return "fog";
  if (code >= 51 && code <= 57) return "drizzle";
  if (code >= 61 && code <= 67) return "rain";
  if (code >= 71 && code <= 77) return "snow";
  if (code >= 80 && code <= 82) return "showers";
  if (code >= 85 && code <= 86) return "snow showers";
  if (code >= 95) return "thunderstorm";
  return "";
}

const char *aqiWord(int aqi) {
  if (aqi <= 50) return "good";
  if (aqi <= 100) return "moderate";
  if (aqi <= 150) return "poor";
  if (aqi <= 200) return "unhealthy";
  if (aqi <= 300) return "very bad";
  return "hazardous";
}
