# The UI

The screen is a little world with one character. The design language mixes three things:
- a living pixel-art sky;
- Nothing-style eyes;
- dot-matrix type, with one red accent.

![arrival](designs/screens/arrival.gif) ![overhead](designs/screens/overhead.gif)

## Layout

| Band | Rows | Idle | A plane is near |
|---|---|---|---|
| Menu bar | 0-15 | name, temperature, clock, live dot | same (toasts appear here) |
| Sky | 16-123 | real sky, a glass clock card | the plane mascot flying its real pass, with a tag ("closest 0.5 km in 0:20") |
| Panel | 124-239 | the eyes on their face plate | a boarding pass |

## The story of a plane

1. **Arrival.** A plane comes within range. The eyes' face plate lifts off the panel, flies up and docks into the plane's visor. The plane is now the mascot: a chibi aircraft of the right kind, painted in the airline's colours.
2. **Printing.** The boarding pass prints top to bottom behind a red line. The airport codes and the flight number flip like a departure board.
3. **Tracking.** The plane's position across the sky is its real progress through the pass, with the middle being the closest point. Its height is its altitude. It faces the way it is really flying, gently bobs, and keeps its eyes on the road.
4. **Overhead.** At the closest point the plane "pops": it grows, sparkles burst, and its face shows a reaction for its kind (star eyes for a 747 or A380, heart eyes for a Cessna, red determined eyes for a fighter). It looks down at you, and a short sound plays if it's passing close.
5. **Departure.** The plane flies off, the pass reprints back to the idle panel, and the eyes drop home with a little bounce.

Tapping the pass switches to the next nearby plane: the old plane puffs away and the pass reprints.

## The boarding pass

```
[logo]  AIRLINE NAME                 | FLIGHT
        KIND  TYPE                   | 6E2145
DEL  ✈─────────·········  BOM        | ALT FT   14,000 ▲
Delhi                      Mumbai    | DIST KM  3.1 NE
1,150 KM TO GO  ~2H 05M              | 611 KM/H
```

| Part | What it shows |
|---|---|
| Logo | the real airline logo |
| Route line | progress along the route: distance flown ÷ (flown + to go) |
| ETA | distance to go at cruise speed, plus descent |
| Stub (right) | the live numbers, refreshed every second |
| Colours | cream paper by day, dark card at night |

If the route isn't known, the callsign is shown big instead.

## The plane mascots

There are 10 chibi aircraft, shown in [plane_mascots.png](designs/plane_mascots.png): light, turboprop, bizjet, narrowbody, widebody, 747, A380, helicopter, fighter and military transport.
- **Drawing:** they are drawn smoothly (anti-aliased) with an outline and belly shading.
- **Livery:** the tail and stripe come from the airline's colours.
- **Cargo and military:** these have no windows, and military planes are olive.
- **Night:** the body is dark, windows glow, a red beacon blinks and the tail strobe flashes.
- **Moving parts:** helicopter rotors and propellers spin.
- **Contrails:** above 26,000 ft in daylight the plane leaves a contrail.

## The eyes

There are 30 expressions, shown in [expressions.png](designs/expressions.png):
- **Movement:** the eyes ease between expressions, blink on their own, and always move together at the same size.
- **On the panel:** they are full size.
- **In a plane's visor:** they're drawn smaller and anti-aliased, with closer spacing.

| When | Mood |
|---|---|
| idle, day | looks around, glances at the clock, the sun or the moon |
| rain / hot / cold / smog | wet / sweating / shivering / squinting |
| night hours | sleepy, then asleep with floating z's |
| no Wi-Fi | sad, with "..." |
| no plane for 15 min | bored |
| new airline in the logbook | starstruck and confetti |

## Touch

| Touch | Does |
|---|---|
| **The plane** (tap) | it hops, with hearts or notes and a giggle |
| **The plane** (hold) | demo flyover |
| **The eyes** (tap) | poke: wink, laugh, shock, love... Five quick pokes make it dizzy, eight make it grumpy |
| **The eyes** (hold) | demo flyover |
| **The sky** (tap) | weather card |
| **The sky** (hold) | info page |
| **The boarding pass / panel** (tap) | next plane |
| **The boarding pass / panel** (hold) | logbook |
| **Swipe** | pages: main, logbook, info |

The first touch runs a 3-point touch setup. On the info page, hold the screen (or hold the left button) to run it again.

## Sounds

Short and soft. A background task plays them with pitch glides, and the buzzer is driven gently.

| Sound | When |
|---|---|
| blip | a tap or button |
| boing | tapping the plane |
| boo-ip, he-he-he, pew, hmph | pokes |
| a tune per aircraft kind | at the closest point, if it passes within the chime distance |
| sparkle arpeggio | new airline |
| whoop-tick / whee-tup | eyes docking and landing (demo only) |

Flyover sounds respect the sound switch and quiet hours. To hear any sound over USB serial, send `sound <name>`.

## Logbook

It counts every plane that comes within range, once each:
- planes in total and today, plus the closest and highest;
- the airline logos you've collected;
- counts per aircraft kind.

## Desktop simulator

`tools/sim` compiles the real UI code on a PC and renders frames to PNG or GIF. Every screenshot here comes from it.

```
powershell -File tools/sim/build.ps1
build/sim.exe tools/sim/scenes/tour.txt build/sim_out
python tools/sim/render.py build/sim_out build/sim_png
```

Scene files can do all of the following:
- set the time and weather;
- inject planes with routes;
- send any serial command (`demo`, `tap`, `hop`, `pop`, `mood`...);
- save frames.

## Serial commands (USB, 115200)

| Command | Does |
|---|---|
| `shot` | streams a screenshot (`tools/serial_to_png.py` turns it into a PNG) |
| `sheet` | streams every expression |
| `demo` / `demo jumbo UAE` / `demo wide FDX 1` | demo flyover (the last form is cargo) |
| `pop`, `hop` | overhead moment, plane hop |
| `mood wow` | holds one expression for 20 s |
| `sky 19:10 61 90 180 24` | previews time, weather code, cloud %, AQI and temperature; `sky off` ends it |
| `sound jumbo` | plays a sound |
| `tap x y`, `hold x y`, `swipe l` | pretend touches |
| `page log` / `page info` / `page cal` | open a page |
| `stat` | frame rate and memory |

## Airline logos

`assets/airline_logos/<ICAO>.png` holds real logos. They came from Google Flights' public 70 px icons, or from Aviasales where Google had none. `tools/gen_assets.py` scales them to 32x32 tiles. Airlines without a PNG (currently UPS, DHL and military) get a drawn badge.
