# Firmware architecture

Single sketch: `firmware/flight_tracker/flight_tracker.ino`.

## Two cores, one shared snapshot

```
 core 0: netTask (FreeRTOS)                core 1: loop()
 ---------------------------------         ----------------------------------
 ensureWifi()  - join / roam / portal      handleButtons(), handleTouch()
 updateLocation() every 5 min              serviceNetwork() - web page + OTA
 fetchPlanes() every 3 s                   choosePlane()  - which plane to show
 fetchRoute() + decideRoute()              draw*()        - screen, animation
 writes  Shared  (mutex)   ------------->  copies Shared -> view each frame
```

All slow network work happens on core 0. The UI never waits on the network. The two cores
exchange one `Shared` struct protected by a mutex. The UI copies it whenever `seq` changes.

## Tracking pipeline

1. **Fetch**: adsb.fi `/v3/lat/{lat}/lon/{lon}/dist/10` every 3 s (limit 1 request/s).
   If that fails, adsb.lol `/v2/point`, at most once every 30 s.
2. **Predict**: each position is moved forward by `seen_pos` x ground speed (dead reckoning).
3. **Closest approach (CPA)**: from the track and speed, it calculates *when* (`tcpa`) and
   *how close* (`dcpa`) each plane will pass.
4. **Pick**: `closeness()` scores planes that are near now, or will be near within
   `lookaheadS`. Hysteresis keeps the current plane on screen unless another is clearly
   better. A button or tap pins a chosen plane for 30 s.
5. **Chime**: once per plane, when it comes within `overheadKm`, outside quiet hours.

## Route correctness

Flight numbers get reused for other legs, so a looked-up route is checked before it's shown:

- Sources, in order: VRS standing data (`/routes/{xx}/{CALLSIGN}.json`, handles multi-leg), then adsbdb.
- `decideRoute()` accepts the route if:
  - near the destination, low and *not climbing*, or
  - near the origin, low and *not descending*, or
  - en route: above 8,000 ft, the detour from the great circle is under max(60 km, 15%), and it's heading toward the destination (within 70°).
- If no route fits, it shows "arriving XXX" or "departed XXX" when it's low near an airport,
  otherwise no route.
- Results are cached (32 entries).

## Location

1. Scan Wi-Fi (networks ending in `_nomap` are skipped), then send the BSSIDs to beacondb
   (or Google, if a key is set).
2. Fallback: IP geolocation (city level). It never overrides a better saved location.
3. A fingerprint of nearby BSSIDs is saved. Every 5 min it rescans. If fewer than a third of
   the networks match, the device has moved and it relocates.
4. Optional fixed location or seed: web page, or `config_local.h`.

## Wi-Fi

- Up to 6 networks are stored in Preferences (`wifi` namespace). It joins the strongest known network in range.
- On first boot it migrates any credentials saved by WiFiManager or the system.
- If no known network is around, a non-blocking WiFiManager portal "Skywatch-Setup" opens for 5 min,
  then it retries the known networks.
- NTP uses fixed server IPs, and the first HTTPS request waits for time sync. (A DNS lookup
  racing with SNTP crashed lwIP: `udp_new_ip_type ... Required to lock TCPIP core`.)

## Reliability

| Guard | Action |
|---|---|
| loop watchdog (`enableLoopWDT`) | reboot if the UI hangs |
| network task heartbeat older than 3 min | reboot |
| no plane data for 15 min | reboot |
| free heap below 25 KB | reboot |
| uptime over 20 h at 4 am | daily reboot |
| display (jumper wires + RF noise) | keepalive commands every 1 s, repaint every 60 s, full re-init every 10 min, SPI at 10 MHz, Wi-Fi TX power 11 dBm |

## Storage (Preferences / NVS)

| Namespace | Contents |
|---|---|
| `cfg` | user settings (web page) |
| `wifi` | saved networks |
| `skywatch` | last location, source, BSSID fingerprint |
| `sys` | random device password (web page + OTA) |
| `log` | logbook (counts, records, airlines collected) |
| `touch` | touch calibration |

## Web + OTA

`WebServer` on port 80, mDNS `skywatch.local`, `ArduinoOTA` (IDE network port),
`HTTPUpdateServer` at `/update`. Changes need basic auth (`admin` / device password).

## Inputs

| Input | Tap | Hold |
|---|---|---|
| Left button | next plane | 2 s: standby |
| Right button | sound on/off | 2 s: info page, 8 s: Wi-Fi setup |
| Both buttons | | 10 s: factory reset |
| Touch: idle | weather details | 1.2 s, top half: demo flyover; bottom half: logbook |
| Touch: intro | skip to the details | |
| Touch: details | next plane | same as idle |
| Touch: swipe | pages (main, logbook, info) | |

The touch panel is read directly over SPI (XPT2046, 2 MHz). The IRQ pin is checked first, so the bus is
only used while the screen is pressed.

## Rendering (core 1)

Everything is painted into a 160x120 RGB565 art buffer (38 KB, allocated at boot) and shown at 2x.
Small text, thin rules and dots are not painted into the art. They are kept as a short list of
"screen ops" and drawn at full 320x240 resolution on top, so they stay sharp.

Each frame:
1. the current screen paints its art (sky gradient, clouds, skyline, sprites, text on the art grid)
   and adds its screen ops;
2. `pxPresent` composes the screen in 16-row strips: each art row is doubled, then the ops that
   touch the strip are drawn over it;
3. a hash of each art row is compared with the last frame, and only strips that changed are sent
   to the display. A still scene costs almost nothing.

Wipes paint two screens into the same buffer. Each art row is clipped to one side of a slanted
edge, and each op carries the layer it belongs to.

Planes are stored as material + light level per pixel, run-length encoded per row. `buildLivery`
turns them into colours at run time, from the airline colour, the sky's light and the time of day.

| Piece | File |
|---|---|
| screen size, colours, sinks, easing | `ui_core.h` |
| art buffer, primitives, dithering, text, sprites, liveries, wipes, `pxPresent` | `px.h` |
| moods and palettes, weather, clouds, skyline, rooftop, the B-roll sky | `px_scene.h` |
| idle, B-roll, details, pages, toasts | `px_screens.h` |
| plane choice, choreography, touch, buttons, serial | `ui_app.h` |
| aircraft kinds, which 3D model each one uses (`familyOf`), airlines | `planes_info.h` |
| data model and geometry, shared with the simulator | `model.h` |
| generated art (fonts, plane sprites, logos) | `px_assets.h` |

The choreography is a small state machine: `PH_IDLE → PH_BROLL` (wipe, swoop, hold, zoom off, band)
`→ PH_DETAILS → PH_OUT` (wipe back to idle). A tap during the intro goes through `PH_SKIP`.
A switch to another plane wipes from the old details.

## Desktop simulator

`tools/sim/sim_main.cpp` compiles `model.h`, `weather.h` and `ui_app.h` with g++, against small stand-ins for the Arduino API, Wi-Fi, preferences and FreeRTOS. The display is a framebuffer. A scene script drives the clock, the weather, injected planes and serial commands, and saves frames. A one-minute scene renders in about 1.5 s.
