# flightagotchi

A desk gadget that tells you which plane is flying over you right now. An ESP32 and a
2.8" screen in a little case, drawn in modern pixel art.

- **A living rooftop scene.** The sky, light and weather are the real ones outside: sunrise and
  sunset colours, clouds, rain, storms, fog and smog, the sun, the moon's phase, lit windows at night.
- **A B-roll for every plane.** When one comes near, it swoops across a bright sky like an airline
  advert, too big to fit on screen. It holds for a moment, then zooms off, and the airline's band slides in.
- **Then everything about it.** Airline and logo, flight, route and progress, landing time,
  altitude, speed, distance and aircraft, all written over the scene. A small side view of the
  plane crosses the sky along its real pass.

![arrival](docs/designs/screens/arrival.gif)

| | | |
|---|---|---|
| ![](docs/designs/screens/idle_dusk.png) | ![](docs/designs/screens/broll_hold.png) | ![](docs/designs/screens/details_dusk.png) |
| ![](docs/designs/screens/idle_night.png) | ![](docs/designs/screens/details_day.png) | ![](docs/designs/screens/idle_rain.png) |

Live data comes from free public ADS-B feeds. There are no API keys, no SD card and
no app to install. Once it's sealed in the case it configures, updates and repairs itself.

## Features

- **Pixel art that follows the day.** Seven palettes (night to blue hour) blend by the real
  sunrise and sunset, and the weather from Open-Meteo changes the scene. See [docs/ui.md](docs/ui.md).
- **3D planes, coloured live.** Six aircraft families, cel-shaded and painted in the airline's
  colours and the sky's light, with lit windows at night.
- **Real airline logos** (69 airlines) on the details screen and in the logbook.
- **Touch.** Tap for weather or the next plane, skip the intro, hold for a demo flyover, swipe pages.
- **Logbook.** Planes spotted, aircraft kinds, records and the airlines you've collected.
- **Real-time tracking.** It polls the nearest planes every 3 s and predicts where
  each one will be, so it shows a plane *before* it reaches you, not after.
- **Correct routes.** Two route databases are checked against the plane's actual
  position, altitude and heading, so wrong routes (a reused flight number on another leg) are rejected.
- **Finds its own location.** It works out where it is from nearby Wi-Fi networks and notices when you move it.
- **Hands-off Wi-Fi.** It remembers up to 6 networks, joins the strongest one, and opens a
  setup hotspot if none are around.
- **Settings in the browser.** Open `http://skywatch.local` from any phone or PC on the same Wi-Fi.
- **Wireless updates.** Arduino IDE network port or `/update`, so the case never has to be opened again.
- **Self-healing.** Watchdogs, a display keepalive, low-memory restarts and a daily fresh start at 4 am.
- **Controls.** Two buttons plus touch (tap, hold, swipe).

## Hardware

| Part | Notes |
|---|---|
| ESP32 DevKit V1 (DOIT, 30 pin) | |
| 2.8" ILI9341 SPI TFT, 320x240, with XPT2046 touch | |
| Buzzer module, 3 pin, low-level trigger | LOW = sound |
| 2 x 12 mm tactile push buttons | |
| Micro-USB 5 V supply | about 1 W |

Wiring: [docs/wiring.md](docs/wiring.md).

## Repo layout

```
firmware/
  flight_tracker/      main firmware (Arduino sketch); px*.h + ui_*.h = the UI, model.h = data model
    config_local.example.h   copy to config_local.h for private values
  display_test/        hardware test sketch (screen colours, buzzer)
tools/
  gen_assets.py        fonts, plane sprites, logo tiles -> px_assets.h
  plane3d.py           the 3D aircraft and their pixel shading
  pxfont.py            pixel-exact glyphs from Pixelify Sans
  airlines.py          airline list, colours and logo tiles
  sim/                 desktop simulator: runs the real UI code on a PC, renders PNG / GIF
  serial_cmd.ps1       sends test commands over USB and saves the reply
  serial_to_png.py     turns serial screenshots / expression dumps into PNGs
assets/
  airline_logos/       real airline logos (<ICAO>.png)
  fonts/               Pixelify Sans (SIL Open Font Licence)
docs/
  architecture.md      how the firmware works
  ui.md                the UI: the scene, the B-roll, the details, planes, type, touch
  designs/             plane sheet, logos, screens/ (simulator renders)
  wiring.md            pin map and wiring notes
  roadmap.md           what's next
CHANGELOG.md
```

## Earlier designs (for the build video)

| Tag | What |
|---|---|
| `reel/original-ui` | v0.6.1, the first text-only screen |
| `reel/mascot-v1` | v0.7.0, the first mascot layout |
| `reel/info-first` | v0.8.0, big info + full-screen flyover |
| `reel/boarding-pass` | v0.9.0, the mascot boards a chibi plane, boarding pass |

`git checkout reel/original-ui`, build and upload as below, then `git checkout main` to come back.

## Building

1. Arduino IDE 2.x with the **esp32 by Espressif** core (3.x).
2. Libraries: Adafruit ILI9341, Adafruit GFX, Adafruit BusIO, ArduinoJson 7, WiFiManager (tzapu).
3. Board: **ESP32 Dev Module**, Partition scheme: **Minimal SPIFFS (1.9MB APP with OTA)**.
4. Optional: copy `config_local.example.h` to `config_local.h` and set a starting location.
5. Upload over USB the first time. After that, use the `skywatch` network port
   (the password is on the device's info page).
6. With short wires, raise "Display speed MHz" on the settings page to 20-27 for a smooth B-roll.

Or with arduino-cli:

```
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs firmware/flight_tracker
arduino-cli upload  --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs -p COM3 firmware/flight_tracker
```

## Simulator

```
powershell -File tools/sim/build.ps1                      # needs g++ (e.g. WinLibs) and Adafruit GFX
build/sim.exe tools/sim/scenes/px.txt build/sim_out
python tools/sim/render.py build/sim_out build/sim_png    # PNGs and GIFs
```

## Data sources (all free, no key)

- [adsb.fi](https://github.com/adsbfi/opendata): live positions (main source)
- [adsb.lol](https://api.adsb.lol): live positions (fallback)
- [adsbdb](https://www.adsbdb.com) and the [VRS standing data](https://github.com/vradarserver/standing-data): routes
- [Open-Meteo](https://open-meteo.com): weather, sunrise/sunset, air quality
- [beacondb](https://beacondb.net): Wi-Fi geolocation, with [ipwho.is](https://ipwho.is) as a fallback
