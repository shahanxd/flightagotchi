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
| Touch: sky | weather card | 1.2 s: info page |
| Touch: eyes | poke the mascot | 1.2 s: demo flyover |
| Touch: card | next plane | 1.2 s: logbook |
| Touch: swipe | pages (main, logbook, info) | |

The touch panel is read directly over SPI (XPT2046, 2 MHz). The IRQ pin is checked first, so the bus is
only used while the screen is pressed.

## Rendering (core 1)

Nothing is drawn straight to the display. Each region is rendered row by row into a
320-pixel line buffer and streamed through a `Sink` (the TFT, a serial screenshot, or
the `/screen.bmp` web response), so updates never flicker.

| Region | How | Redraw |
|---|---|---|
| Menu bar, card, pages | Adafruit GFX into a 320x36 band canvas (`renderBands`) | on change, live values every 1 s |
| Sky | computed per pixel (`skyPixel`: gradient, stars, moon, sun, clouds, contrail, plane, rain, haze, skyline) | full every 1 s (110 ms in rain); only the plane's rectangle in between |
| Eyes | two 1-bit canvases (main colour + accent) | every frame, only the changed rectangle |

The frame loop targets about 30 fps at the default 10 MHz SPI. Sky animation time only
advances on full redraws, so partial redraws of the plane always match the rest of the sky.

Files: `ui_core.h` (layout, colours, sinks), `ui_sky.h`, `ui_face.h` (expressions),
`ui_screens.h` (card and pages), `ui_app.h` (plane choice, mood director, touch, buttons,
serial commands), `planes_info.h` (aircraft kinds, airlines), `logbook.h`, `sound.h`,
`weather.h`, `assets.h` (generated by `tools/gen_assets.py`).
