# The mascot UI

The main screen has three modes. The flight information always comes first; the eyes and the sky are there for character.

| Mode | When | Layout |
|---|---|---|
| **Idle** | no plane nearby | sky (18-109), big eyes (110-179), big clock + weather (180-239) |
| **Track** | a plane is within range | flight number, airline and badge, a **big route**, type (18-121) with the eyes in a small panel at the top right; altitude / speed / distance (122-157); a sky strip where the plane moves along its pass (158-219); status line (220-239) |
| **Flyover** | the plane reaches its closest point (about 8 s) | the whole top becomes sky with the plane at **2x size** sweeping across, a caption (flight, airline, type, route, altitude), and the big eyes reacting underneath, with a sound |

Screens: [idle](designs/screen_v2_idle.png), [track](designs/screen_v2_track.png), [flyover at night](designs/screen_v2_flyby.png), [flyover by day](designs/screen_v2_flyby_day.png).

Both eyes always stay the same size and move together. The small eye panel is drawn by sampling the full-size eyes, so every expression also works small.

## The sky

- **Colours** follow the real sun. Sunrise and sunset come from Open-Meteo, and the gradient eases through night, dawn, morning, day, golden hour, sunset and dusk.
- **The sun** arcs across the sky through the day. **The moon** appears at night, showing its real phase.
- **The weather**:
  - clouds match the cloud cover and drift with the wind;
  - drizzle and rain show as streaks;
  - thunderstorms flash, and the eyes jump;
  - fog and smog (when AQI is above 100) add a brownish haze near the ground.
- **The plane** is drawn as the right silhouette for its type, painted in its airline's colours:
  - Its position across the screen is how far along its pass it is. It crosses the middle at its closest point, and flies left or right to match its real heading.
  - Its height on screen comes from its altitude.
  - Above 26,000 ft by day it leaves a contrail.
  - At night it turns dark with lit windows, a red beacon and a white strobe.

## Aircraft kinds

These are worked out from the ICAO type code, falling back to the ADS-B category and the military flag.

| Kind | Examples | While watching | When it is overhead | Sound |
|---|---|---|---|---|
| narrowbody | A320, 737 | focused | joy (^ ^, blush, notes) | chime |
| widebody | 787, 777, A350 | focused | wow (big eyes, o mouth) | rising chime |
| jumbo / superjumbo | 747, A380 | wow | starstruck (star eyes, sparkles) | fanfare |
| turboprop | ATR, Q400 | happy | laugh (> <) | bouncy |
| business jet | Citation, Gulfstream | smug | wink | posh |
| light aircraft | Cessna 172 | cute | love (heart eyes) | tweet |
| helicopter | H145, Dhruv | curious | dizzy (spiral eyes) | whup-whup |
| cargo | FedEx, DHL, Blue Dart | curious (?) | curious | boxy |
| fighter | Su-30, Rafale | determined (red eyes) | alert (!) | alarm |
| military transport | C-17, C-130 | suspicious | grumpy | march |

## Sounds

Short and soft. The buzzer is only driven for a small part of each cycle, and notes glide in pitch for chirps and whooshes. A background task plays them, so the animation never pauses.

| Sound | When |
|---|---|
| tiny blip | a tap or button |
| boo-ip, he-he-he, pew, hmph | poking the eyes (hmph after 8 pokes) |
| ding-dong up | narrowbody flyover |
| three-note rise | widebody |
| fanfare with a sparkle | 747 / A380 |
| bip-bop-bip | turboprop |
| tweet tweet | light aircraft |
| posh two-note | business jet |
| soft whup-whup | helicopter |
| whoosh (a falling glide) | fighter |
| two calm notes | military transport |
| bo-bo-bip | cargo |
| sparkle arpeggio | a new airline in the logbook |
| bweep! / yawn | startup / waking the screen |

Flyover sounds only play for planes within the chime distance, and never in quiet hours or when sound is off. Interface blips follow the sound switch. To try them all over USB serial, send `sound <name>` (for example `sound jumbo`).

## Moods without a plane

| Situation | Mood |
|---|---|
| default | idle: looks around, blinks, glances at the sun or moon |
| rain or drizzle | wet: raindrops fall on the eyes |
| above 38 °C | hot: sweat and steam |
| below 8 °C | cold: shivering |
| AQI 200+ or fog | squint |
| no plane for 15 minutes | bored |
| night hours | sleepy, then asleep with floating z's |
| morning (end of night hours) and wake-up | yawn |
| no Wi-Fi | sad, with "..." |
| new airline added to the logbook | starstruck |

Poking the eyes (tapping them) gives a random reaction: poked, wink, laugh, shock, love or happy. Five quick pokes make it dizzy. Eight make it grumpy.

The full set of expressions is in [designs/expressions.png](designs/expressions.png).

## Touch

The first time you touch the screen, it runs a 3-point touch setup. It's resistive touch, so press firmly.

| Where | Tap | Hold 1.2 s |
|---|---|---|
| Sky | idle: weather card; track: replay the flyover | info page |
| Eyes | poke | demo flyover (cycles through 12 aircraft and airlines; good for filming) |
| Info / clock | next plane | logbook |
| Anything during a flyover | ends it early | |

- **Swipe left or right** to move between pages: main, logbook and info.
- **On the info page,** holding the screen, or holding the left button, runs the touch setup again.

## Logbook

It counts every plane that comes within the "show planes within" distance. Each plane is counted once:

- planes in total and today, plus the closest, highest and fastest;
- counts per aircraft kind;
- an airline sticker book, where badges light up as you spot each airline.

The logbook is stored in flash and survives restarts and updates. A factory reset clears it.

## Testing from a computer (USB serial, 115200)

| Command | Does |
|---|---|
| `shot` | streams a screenshot (`tools/serial_to_png.py` turns it into a PNG) |
| `sheet` | streams every expression (for `docs/designs/expressions.png`) |
| `mood wow` | holds one expression for 20 s |
| `demo` / `demo jumbo UAE` / `demo wide FDX 1` | a demo flyover; the third form is cargo |
| `fly` | replays the big flyover for the current plane |
| `sound jumbo` | plays a sound effect |
| `sky 19:10 61 90 180 24` | previews the sky at a time with a weather code, cloud %, AQI and temperature; `sky off` ends it |
| `tap x y`, `hold x y`, `swipe l` | pretend touches |
| `page log`, `page info`, `page cal` | open a page |

On the web page (`http://skywatch.local`), the **Fun** section has a screenshot of the display (`/screen.bmp`), a demo flyover button and touch recalibration.

## Airline badges

`tools/gen_assets.py` draws 59 simplified airline badges and generates `assets.h`. To use an official logo instead, save it as a square PNG at `assets/airline_logos/<ICAO>.png` (for example `IGO.png`) and run the script again.
