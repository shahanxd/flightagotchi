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

The main screen is a small 2D scene (`ui_scene.h`). Each frame, only the rectangles that changed are re-rendered:
- the plane, its tag and contrail;
- the eyes, particles, and flipping text;
- one strip of sky, as clouds drift;
- the live numbers, once a second.

For each rectangle, rows are built in a 320x36 band buffer. The layers are composited with alpha in this order:
1. sky pixels (computed, `ui_sky.h`) or the panel colour;
2. sky overlays (the glass clock, the weather card);
3. the plane mascot, with its eyes in the visor;
4. the plane tag;
5. panel content (the face plate or the boarding pass);
6. the eyes in flight;
7. particles.

The finished band is streamed to the display. Nothing flickers, and moving things only cost their own area.

| Piece | File |
|---|---|
| layout, colours, sinks, band canvas, blending | `ui_core.h` |
| dot-matrix text, plane mascot layer, eyes flight, particles, dirty rectangles, `renderScene` | `ui_scene.h` |
| what is drawn where (menu, clock, weather card, tag, face plate, boarding pass, pages) | `ui_screens.h` |
| the eyes (expressions, easing, blinking, anti-aliased sampling at any size) | `ui_face.h` |
| sky colours, weather, sun, moon, skyline, contrail | `ui_sky.h` |
| plane choice, choreography (lift, print, track, unprint, drop), moods, touch, buttons, serial | `ui_app.h` |
| aircraft kinds, airlines | `planes_info.h` |
| data model and geometry, shared with the simulator | `model.h` |
| generated art (mascots, logos, font) | `assets.h` |

The choreography is a small state machine: `PH_IDLE → PH_LIFT` (eyes fly into the plane) `→ PH_PRINT` (pass reveal) `→ PH_TRACK → PH_UNPRINT → PH_DROP` (eyes fly home). A switch to another plane goes back to `PH_PRINT`.

## Desktop simulator

`tools/sim/sim_main.cpp` compiles `model.h`, `weather.h` and `ui_app.h` with g++, against small stand-ins for the Arduino API, Wi-Fi, preferences and FreeRTOS. The display is a framebuffer. A scene script drives the clock, the weather, injected planes and serial commands, and saves frames. A one-minute scene renders in about 1.5 s.
