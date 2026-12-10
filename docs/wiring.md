# Wiring

Every wire is a plain female-to-female jumper from one ESP32 pin to one part pin, except one 3-way wire on 3V3 (see the end). No breadboard and no soldering needed.

## Display (ILI9341 + XPT2046 touch)

The display and the touch chip each get their own SPI pins, so no ESP32 pin has to feed two wires.

| Display pin | ESP32 | Notes |
|---|---|---|
| VCC | 3V3 | via the 3-way 3V3 wire |
| GND | GND (pin next to VIN) | |
| CS | D15 | |
| RESET | D4 | |
| DC | D2 | |
| SDI (MOSI) | D23 | |
| SCK | D18 | |
| LED | 3V3 | via the 3-way 3V3 wire; backlight always on |
| SDO (MISO) | **not connected** | some boards don't release this line and would clash with touch |
| T_CLK | D14 | |
| T_CS | D22 | |
| T_DIN | D13 | |
| T_DO | D19 | |
| T_IRQ | D27 | goes LOW while the screen is pressed |

## Buzzer (3-pin module, low-level trigger)

| Buzzer | ESP32 |
|---|---|
| VCC | 3V3 (via the 3-way 3V3 wire) |
| I/O | D21 |
| GND | GND (the second GND pin, next to 3V3) |

## Buttons (4-pin 12 mm tactile)

Each button connects an input pin to a pin the firmware holds LOW, which acts as that button's own ground. The ESP32 only has two GND pins, so this saves splitting them. The internal pull-ups mean no resistors are needed.

| Button | Pin A | Pin B |
|---|---|---|
| Left (A) | D16 | D25 |
| Right (B) | D17 | D26 |

The 4 legs are two internally joined pairs. Using two **diagonally opposite** legs
always works, whichever way the button is turned. To check with a multimeter, find two legs that only beep while the button is pressed.

## Free pins (for later)

D5, D32, D33, D34*, D35* (*input only)

## Notes for the final build

- Female-to-female jumpers (Dupont) are fine. Keep them short (10 cm), keep the SPI
  wires together and away from the antenna end of the ESP32, and put a dab of hot glue on each connector so nothing
  shakes loose.
- The display SPI clock is 10 MHz, which is safe on jumpers. Faster (smoother animation) will be tested
  on the final wiring.
- Power: micro-USB into the ESP32. For a real on/off switch, use a USB cable with an inline switch.
- The display speed is a setting on the web page ("Display speed MHz"). Once the case is closed, try 20 and then 27.
  If the screen glitches or goes white, go back to 10.

## The one split: 3V3 to three places

The ESP32 has one 3V3 pin, and three things need it: display VCC, display LED and buzzer VCC. Make one 3-way jumper:

1. Take four female-to-female jumpers. Cut one end off each, about 5 cm from the plug.
2. Strip about 1 cm of insulation off each cut end (scissors scored gently, or a blade).
3. Twist all four bare ends tightly together.
4. Fold the twist flat along one wire and wrap it well with electrical tape (or heat-shrink).

You now have one wire with four plugs: one goes on the ESP32's 3V3 pin, the others on display VCC, display LED and buzzer VCC.

If you'd rather not cut wires, a 170-point mini breadboard (about Rs 20 at a local shop) does the same job: one jumper from 3V3 into a row, three jumpers out of that row.
