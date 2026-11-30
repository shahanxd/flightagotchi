# flightagotchi

A desk gadget that tells you which plane is flying over you right now. An ESP32 and a
2.8" screen in a little case, with a mascot that lives in it.

When a plane comes near:
- **The mascot boards it.** Its eyes jump up and become the face of a chibi plane in the airline's colours.
- **The plane flies its real pass** across a live sky: real time of day, weather, sun and moon.
- **A boarding pass prints** with the real airline logo, the route, its progress and the live numbers.
- **At the closest point it pops,** reacting to what it is: star eyes for an A380, heart eyes for a Cessna, red eyes for a fighter jet.

![arrival](docs/designs/screens/arrival.gif) ![overhead](docs/designs/screens/overhead.gif)

| | | |
|---|---|---|
| ![](docs/designs/screens/idle_day.png) | ![](docs/designs/screens/pass_day.png) | ![](docs/designs/screens/pass_night.png) |
| ![](docs/designs/screens/pass_rain_cargo.png) | ![](docs/designs/screens/weather_popup.png) | ![](docs/designs/screens/logbook.png) |

Live data comes from free public ADS-B feeds. There are no API keys, no SD card and
no app to install. Once it's sealed in the case it configures, updates and repairs itself.

## Features

- **A mascot that becomes the plane.** Nothing-style eyes with 30 expressions, 10 chibi
  aircraft, smooth transitions, particles and soft sounds. See [docs/mascot.md](docs/mascot.md).
- **A boarding pass.** Real airline logos, big dot-matrix airport codes, route progress, ETA and live numbers.
- **Live sky.** Sunrise/sunset colours, clouds, rain, storms, smog, sun and moon (Open-Meteo).
- **Touch everything.** Tap the plane, poke the eyes, tap the sky for weather, swipe pages.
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
- **Controls.** Two buttons plus touch (tap, hold, swipe, poke).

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
  flight_tracker/      main firmware (Arduino sketch); ui_*.h = the UI, model.h = data model
    config_local.example.h   copy to config_local.h for private values
  display_test/        hardware test sketch (screen colours, buzzer)
tools/
  gen_assets.py        plane mascots, logo tiles, dot font -> assets.h
  sim/                 desktop simulator: runs the real UI code on a PC, renders PNG / GIF
  serial_cmd.ps1       sends test commands over USB and saves the reply
  serial_to_png.py     turns serial screenshots / expression dumps into PNGs
assets/
  airline_logos/       real airline logos (<ICAO>.png)
docs/
  architecture.md      how the firmware works
  mascot.md            the UI: story of a plane, boarding pass, mascots, touch, sounds
  designs/             expressions, plane mascots, logos, screens/ (simulator renders)
  wiring.md            pin map and wiring notes
  roadmap.md           what's next (mascot UI, case)
CHANGELOG.md
```

## Earlier designs (for the build video)

| Tag | What |
|---|---|
| `reel/original-ui` | v0.6.1, the first text-only screen |
| `reel/mascot-v1` | v0.7.0, the first mascot layout |
| `reel/info-first` | v0.8.0, big info + full-screen flyover |

`git checkout reel/original-ui`, build and upload as below, then `git checkout main` to come back.

## Building

1. Arduino IDE 2.x with the **esp32 by Espressif** core (3.x).
2. Libraries: Adafruit ILI9341, Adafruit GFX, Adafruit BusIO, ArduinoJson 7, WiFiManager (tzapu).
3. Board: **ESP32 Dev Module**, Partition scheme: **Minimal SPIFFS (1.9MB APP with OTA)**.
4. Optional: copy `config_local.example.h` to `config_local.h` and set a starting location.
5. Upload over USB the first time. After that, use the `skywatch` network port
   (the password is on the device's info page).

Or with arduino-cli:

```
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs firmware/flight_tracker
arduino-cli upload  --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs -p COM3 firmware/flight_tracker
```

## Simulator

```
powershell -File tools/sim/build.ps1                      # needs g++ (e.g. WinLibs) and Adafruit GFX
build/sim.exe tools/sim/scenes/tour.txt build/sim_out
python tools/sim/render.py build/sim_out build/sim_png    # PNGs and GIFs
```

## Data sources (all free, no key)

- [adsb.fi](https://github.com/adsbfi/opendata): live positions (main source)
- [adsb.lol](https://api.adsb.lol): live positions (fallback)
- [adsbdb](https://www.adsbdb.com) and the [VRS standing data](https://github.com/vradarserver/standing-data): routes
- [Open-Meteo](https://open-meteo.com): weather, sunrise/sunset, air quality
- [beacondb](https://beacondb.net): Wi-Fi geolocation, with [ipwho.is](https://ipwho.is) as a fallback
