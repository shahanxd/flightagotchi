# Changelog

## 0.6.1
- Touch support (XPT2046): tap = next plane, hold = info page, touch wakes the screen.
- Brightness control removed (backlight wired to 3V3). Standby and night-off now blank the screen.
- Display read-back check removed (display SDO is left unconnected so it can't clash with touch on MISO).
- Private values (home location, API key) moved to the uncommitted `config_local.h`.

## 0.6: sealed unit
- Multi-network Wi-Fi with roaming and a self-reopening setup portal.
- Web settings page, ArduinoOTA, `/update` web upload, mDNS `skywatch.local`.
- Two buttons: next plane, standby, sound, info page, Wi-Fi setup, factory reset.
- Watchdogs, daily restart, low-heap and no-data restarts.
- Fix: lwIP assert crash, caused by the SNTP DNS lookup racing the first HTTPS request.

## 0.5: correct routes
- VRS standing-data route source (multi-leg), plus a plausibility check against position, altitude and heading.

## 0.4: accurate tracking
- Dead reckoning, closest-point-of-approach prediction, 3 s polling, hysteresis.
- Display stability: 10 MHz SPI, keepalive, periodic re-init, lower Wi-Fi TX power.

## 0.3: automatic location
- Wi-Fi geolocation (beacondb), IP fallback, detects when the device is moved.

## 0.1–0.2
- Hardware bring-up (display, buzzer), first live data from adsb.fi.
