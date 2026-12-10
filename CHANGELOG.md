# Changelog

## 0.11.1
- No-solder wiring: touch moved to its own pins (T_CLK D14, T_DIN D13) and each button gets its own ground pin (D25, D26), so only 3V3 needs a split. See docs/wiring.md.

## 0.11.0
- Five new 3D models: a light aircraft, a fighter, a helicopter, and two military transports (four propellers like the C-130, or four jets like the C-17). Helicopters now get the B-roll too.
- Military airliner conversions (P-8, KC-10, A330 MRTT) use the narrowbody or widebody.
- Real logos for UPS and DHL.
- Serial `spi <MHz>` sets the display speed without the web page.

## 0.10.3
- Fix: the screen could look garbled. Only changed rows were sent, so pixels scrambled on the wires stayed wrong until the 10-minute display reset. Four rows are now re-sent every frame, so glitches heal within about 2 s.
- `stat` shows the display speed.

## 0.10.2
- Fix: the board restarted every few minutes, which looked like Wi-Fi reconnecting. The network watchdog could read a heartbeat newer than its own clock and wrap around to "stuck for 49 days".

## 0.10.1
- Fix: weather and planes failed to load (HTTPS ran out of memory). The UI now uses about 20 KB less RAM: a smaller display strip, packed cloud shapes and a bit-mask for outlined text. It looks exactly the same.
- Failed requests now log the TLS error and free memory.

## 0.10.0: pixel art
- New look: modern pixel art, painted on a 160x120 grid shown at 2x, with dithered gradients, cel-shaded 3D and hand-picked palettes. No menu bar and no eyes.
- Idle is a rooftop over the city. Seven moods (night, pre-dawn, sunrise, day, golden hour, dusk, blue hour) blend by the real sunrise and sunset. Weather adds clouds, rain, storms, snow, fog and smog. The moon shows its phase, windows light up at night, and string lights glow on the roof.
- A B-roll for each plane: it swoops in big over a bright sky, holds, and zooms off. Then the airline band slides in. A tap skips it.
- A details screen written over the scene: airline, flight, route, progress, landing time, altitude, speed, distance and aircraft. A small side view of the plane crosses along its real pass.
- Six 3D aircraft families, coloured on the device per airline and time of day. Helicopters get a hand-drawn one.
- Pixel-exact text from Pixelify Sans (OFL), with a few letters redrawn for legibility.
- Only changed rows are sent to the display. Raise the display clock to 20-27 MHz for a smooth B-roll.
- Tag `reel/boarding-pass` keeps the 0.9 design.

## 0.9.0: the mascot boards the plane
- New UI: a living sky above, the eyes or a boarding pass below. When a plane comes, the eyes' face plate flies up and docks into a chibi plane-mascot in the airline's colours. The pass prints top-down, with flipping codes. When it leaves, everything reverses.
- Real airline logos (66 airlines) on the boarding pass and in the logbook.
- 10 chibi aircraft, drawn anti-aliased with outlines, shading, spinning rotors, night lights and contrails.
- Dot-matrix typography, a glass clock card, a weather card and a tag under the plane.
- The boarding pass shows route progress, km to go and ETA; it's cream by day and dark at night.
- Overhead "pop" with sparkles. Tap the plane to make it hop with hearts or notes; poke the eyes; tap the sky for weather.
- New sounds: hop, dock, land.
- Scene compositor with dirty rectangles and alpha blending.
- Desktop simulator (`tools/sim`) that runs the real UI code on a PC.
- Removed: the full-screen flyover mode, drawn airline badges and the old sprites.

## 0.8.0: info first
- Three screen modes:
  - **Idle:** sky, big eyes and a big clock.
  - **Track:** the flight info is big and primary, the eyes sit in a small panel, and a sky strip shows the plane's pass.
  - **Flyover:** at the closest point, the plane fills the sky at 2x size for about 8 s with a caption, while the big eyes react.
- Both eyes always stay the same size: the lopsided "parallax" look is gone, and "curious" is symmetric.
- New sound engine (background task, soft volume, pitch glides) and a new set of short, gentle sounds.
- Screenshots are composed strip by strip, so partial regions come out right.
- Tags `reel/original-ui` (v0.6.1) and `reel/mascot-v1` (v0.7.0) keep the earlier designs for the reel.

## 0.7.0: flightagotchi
- New mascot UI: two expressive eyes with 30 expressions, smooth easing, blinking and glyph eyes (hearts, stars, spirals). See [docs/mascot.md](docs/mascot.md).
- The sky band follows the real time of day (sunrise and sunset from Open-Meteo) and weather (clouds, rain, storms, fog, smog). It also shows the sun, the moon with its real phase, and a city skyline.
- The plane flies across the sky as one of 10 aircraft silhouettes, painted in airline colours, with contrails and night lights.
- Reactions and tunes depend on the aircraft kind: narrowbody, widebody, jumbo, turboprop, bizjet, light, helicopter, cargo, fighter or military transport.
- 59 airline badges (tools/gen_assets.py; drop-in PNGs for official logos).
- Logbook: planes spotted, kinds, records, and an airline sticker book.
- Touch: 3-point calibration, tap / hold / swipe gestures, poke the mascot, demo flyover for filming.
- Flicker-free renderer: every region streams through a small buffer. Screenshots are available over serial (`shot`) and at `/screen.bmp`.
- Display SPI speed is now a setting (default 10 MHz).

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
