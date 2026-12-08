# The UI

Modern pixel art. Every scene is painted on a 160x120 grid and shown at 2x, so each art pixel is a
crisp 2x2 block. The look leans on a few pixel-art techniques: banded gradients with ordered
dithering, cel-shaded 3D, a hand-picked palette for each time of day, and glows made of dithered
pixels instead of blur. Small text is drawn sharp at the panel's own resolution, on top of the art.

![arrival](designs/screens/arrival.gif)

## The story of a plane

1. **Idle.** A rooftop over the city. The sky, the light and the weather are the real ones
   right now. The bottom of the scene shows a big clock, the date, the weather and the nearest plane.
2. **B-roll.** A plane comes near and gets an intro, styled like a Japanese airline advert.
   - A slanted wipe opens onto a bright sky.
   - The plane swoops in from the right, so big that it never fits nose to tail. It settles
     with a little overshoot, bobs while a glint runs along it, then zooms off to the left
     with stepped after-images.
   - The airline's colour band slides in with the name and the flight. "INBOUND 0:40" and
     the aircraft type sit in the corner.
   - It takes about 3 s. A tap skips it.
3. **Details.** A wipe brings back the scene, darkened at the bottom so text reads well.
   - Everything about the plane is written straight onto the scene: airline and logo,
     flight and callsign, the big airport codes, the route progress, km to go and the
     landing time.
   - Four columns below: altitude and climb rate, speed and heading, distance and
     direction, aircraft type and registration.
   - A small side view of the plane crosses the sky along its real pass. Dots show the
     path ahead and a trail shows where it has been. A tag says "closest 0.5 km in 0:20".
4. **Overhead.** At the closest point the tag turns to "overhead! look up", the little plane
   bumps, and a short sound plays for that kind of aircraft.
5. **Gone.** When it leaves range, a wipe returns to the idle scene. Another plane gets its own intro.

| | | |
|---|---|---|
| ![](designs/screens/idle_dusk.png) | ![](designs/screens/broll_enter.png) | ![](designs/screens/broll_hold.png) |
| ![](designs/screens/broll_exit.png) | ![](designs/screens/details_dusk.png) | ![](designs/screens/details_pop.png) |
| ![](designs/screens/details_day.png) | ![](designs/screens/details_night.png) | ![](designs/screens/details_heli.png) |

## The ambient scene

Seven moods blend into each other by the real sunrise and sunset times:

| Mood | When |
|---|---|
| night | until 80 min before sunrise, and from 90 min after sunset |
| pre-dawn | 30 min before sunrise |
| sunrise | 20 min after sunrise |
| day | from 90 min after sunrise to 90 min before sunset |
| golden hour | 40 min before sunset |
| dusk | just after sunset |
| blue hour | 40 min after sunset |

Each mood sets the following:
- the sky gradient;
- two layers of buildings;
- the rooftop and power lines;
- the clouds, in four tones;
- the sun or moon glow;
- the text colours;
- the light on the little plane;
- how many windows are lit.

The weather changes the scene on top of that:
- Cloud cover adds pixel cumulus and thin streaks, which drift with the wind.
- Overcast and rain turn everything grey. Rain falls in streaks, storms flash, and snow drifts down.
- Fog and smog (AQI above 110) lay a dithered veil that is thickest near the horizon.
- The moon shows its real phase. Stars twinkle at night.
- Antenna lights blink. A few windows switch on and off over time.
- String lights on the roof glow from dusk on, and birds cross by day.

| | | |
|---|---|---|
| ![](designs/screens/idle_night.png) | ![](designs/screens/idle_dawn.png) | ![](designs/screens/idle_rain.png) |
| ![](designs/screens/idle_fog.png) | ![](designs/screens/page_log.png) | ![](designs/screens/page_info.png) |

## The planes

Eleven aircraft are modelled in 3D (`tools/plane3d.py`):
- narrowbody;
- widebody;
- jumbo, with a hump;
- double-deck superjumbo;
- high-wing turboprop with a T-tail;
- business jet with rear engines;
- light aircraft: high wing, propeller on the nose;
- fighter: delta wing, bubble canopy, side intakes;
- military transport with four propellers (C-130, An-32, A400M);
- military transport with four jets under a high wing (C-17, IL-76);
- helicopter: see-through main and tail rotors, skids.

Each one is rendered twice, as a big three-quarter view for the B-roll and a small side view for
the details screen. The renders don't store colours. Each pixel holds a material (body, belly, tail,
windows, engine, glint, rim light...) and one of five light levels. The device paints them at run
time:
- the tail and engines take the airline's colour;
- the shadows take the colour of the sky at that moment;
- the windows light up at night;
- propellers are drawn see-through.

Small aircraft are scaled up so they fill the B-roll like the airliners do. Military
airliner conversions (P-8, KC-10, A330 MRTT) use the narrowbody or widebody.

![planes](designs/broll_planes.png)

## Type

The text uses Pixelify Sans (SIL Open Font Licence), sampled exactly on the font's own pixel grid
(`tools/pxfont.py`), so every letter is pixel-perfect. Bold is the pixel-art kind: each stroke is one
pixel thicker. Digits have a fixed width so numbers don't jiggle. A few letters that read badly at
this size are drawn by hand: 1, 5, 7, B, E, G, R and Z.

| Font | Used for |
|---|---|
| `FONT_S` | small text, 7 px capitals |
| `FONT_B` | bold values and headings |
| `FONT_AM` | page titles, on the art grid |
| `FONT_AL` | airport codes, airline name in the B-roll |
| `FONT_AXL` | the clock |

## Touch and buttons

| Where | Tap | Hold |
|---|---|---|
| Idle | weather details | top half: demo flyover, bottom half: logbook |
| B-roll | skip to the details | |
| Details | next nearby plane | top half: demo flyover, bottom half: logbook |
| Pages | back to the main screen | info page: set up touch again |
| Swipe | pages: main, logbook, info | |

The buttons are unchanged: left tap = next plane, left hold = standby; right tap = sound,
right hold = info page, 8 s = Wi-Fi setup.

## Speed

Only art rows that changed are sent to the display. A still scene costs almost nothing, and
drifting clouds cost only their own rows. The B-roll changes the whole screen every frame, so its
smoothness depends on the display clock:
- at the safe default of 10 MHz, a full screen takes about 120 ms (about 8 fps);
- at 27 MHz it takes about 45 ms (about 20 fps).

With short, tidy wires, set "Display speed MHz" to 20-27 on the settings page.
