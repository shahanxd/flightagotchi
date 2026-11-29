# Wiring

All grounds go to a common GND rail. Everything runs from the ESP32's 3V3 pin.

## Display (ILI9341 + XPT2046 touch)

The display and the touch chip share one SPI bus (SCK / MOSI / MISO). Each has its own CS pin.

| Display pin | ESP32 | Notes |
|---|---|---|
| VCC | 3V3 | |
| GND | GND | |
| CS | D15 | |
| RESET | D4 | |
| DC | D2 | |
| SDI (MOSI) | D23 | |
| SCK | D18 | |
| LED | 3V3 | backlight always on (no brightness control by design) |
| SDO (MISO) | **not connected** | some boards don't release this line and would clash with touch |
| T_CLK | D18 | shared with SCK |
| T_CS | D22 | |
| T_DIN | D23 | shared with SDI |
| T_DO | D19 | |
| T_IRQ | D27 | goes LOW while the screen is pressed |

## Buzzer (3-pin module, low-level trigger)

| Buzzer | ESP32 |
|---|---|
| VCC | 3V3 |
| I/O | D21 |
| GND | GND |

## Buttons (4-pin 12 mm tactile)

Each button connects a GPIO to GND. The firmware uses the internal pull-ups, so no resistors are needed.

| Button | Pin A | Pin B |
|---|---|---|
| Left (A) | D16 | GND |
| Right (B) | D17 | GND |

The 4 legs are two internally joined pairs. Using two **diagonally opposite** legs
always works, whichever way the button is turned. To check with a multimeter, find two legs that only beep while the button is pressed.

## Free pins (for later)

D5, D13, D14, D25, D26, D32, D33, D34*, D35* (*input only)

## Notes for the final build

- Female-to-female jumpers (Dupont) are fine. Keep them short (10 cm), keep the SPI
  wires together and away from the antenna end of the ESP32, and put a dab of hot glue on each connector so nothing
  shakes loose.
- The display SPI clock is 10 MHz, which is safe on jumpers. Faster (smoother animation) will be tested
  on the final wiring.
- Power: micro-USB into the ESP32. For a real on/off switch, use a USB cable with an inline switch.
- The display speed is a setting on the web page ("Display speed MHz"). Once the case is closed, try 20 and then 27.
  If the screen glitches or goes white, go back to 10.

## Two wires on one pin (D18 and D23)

Touch shares the clock (D18) and data (D23) lines with the display, so each of those ESP32
pins feeds two wires. You can't stack two female jumpers on one pin. Options:

| Option | Cost | Notes |
|---|---|---|
| **170-point mini breadboard** (SYB-170) | about Rs 20 | Recommended. Adhesive back, fits in the case. One male-to-female jumper from each ESP32 pin into a row, then two jumpers from that row to the display. Also gives spare GND / 3V3 rows. Sold by Robu.in, Robocraze, Quartz Components and similar shops. |
| ESP32 30-pin expansion / breakout board | Rs 120-270 | Screw terminals and extra GND / 3V3 pins. Check it matches the 30-pin DevKit V1 and really doubles each GPIO. |
| WAGO 221 lever connectors | about Rs 50 each | Rock solid, but bulky for jumper wires. |

You'll also want a pack of **10 cm male-to-female jumpers** for the mini breadboard.
