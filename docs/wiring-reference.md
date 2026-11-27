# Phoenix Mizuki Protogen: Pins and Wiring Reference

Teensy 4.0 + SmartLED Shield V5, two P3 64x32 HUB75 panels, powered from a 5V 3A USB-C power bank.
(Updated Nov 27, 2026. The live copy of this doc is on claude.ai; this file is the repo snapshot.)

## Shield pin map

The SmartLED Shield V5 uses 9 Teensy pins for the panels. Both expansion rows run alongside the Teensy:

- **Top row (pin 0 side):** 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, GND
- **Bottom row (USB side at the right):** 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 3V, AG, V+

| Pin | Used by | Notes |
| --- | --- | --- |
| 2, 3, 6, 7, 9, 10, 11, 12, 13 | HUB75 panels (shield) | Don't use for anything else. Pin 7 is the panel clock (shield default) |
| 0, 1, 4, 5 | 433MHz remote receiver | Fob A = 5, B = 1, C = 4, D = 0; outputs go HIGH while pressed |
| 14 (A0) | Mic OUT (MAX9814) | `MIC_PIN` |
| 15 | Reserved: boop sensor | Space for a TTP223 later; ProtoSim's B key pretends it's pressed |
| 16 | Screen button | Button to GND, internal pull-up; reads 3.2V when idle, that's normal |
| 18 (SDA) | I2C bus | OLED now; BNO085 compass and VCNL4040 can share it later |
| 19 (SCL) | I2C bus | Same as above |
| 3V | 3.3V out | OLED, mic and remote receiver power |
| AG, GND | Ground | AG is a normal ground on the Teensy 4.0 |
| V+ | 5V | Never to the OLED, mic or any signal pin |
| 8, 17, 20, 21, 22, 23 | Free | |

(The shield's clock jumper can move the panel clock to pin 8, which frees pin 7. It's at the
default, pin 7, and SmartMatrix expects that.)

## Power

Everything runs from one 5V bus. No power switch: unplug at the power bank.

Power bank (5V 3A) → USB-C cable (60W = 3A) → USB-C breakout (5.1k CC resistors) → **wiring hub**.

### Wiring hub v0.2 (replaces the lever nuts)

| Hub connector | Goes to |
| --- | --- |
| USB-C IN (VBUS, GND, CC1, D-, D+, CC2) | The USB-C breakout. Only VBUS and GND are used |
| PANEL 1 terminal | The panels' power harness (one harness feeds both panels). Square pad = +5V |
| PANEL 2 terminal | Spare, or the second pair if your harness ends in two pairs |
| SHIELD terminal | Shield JST red (+) and black (GND). Tape off yellow and green |
| EARS terminal | Both ears' reds joined into one wire (+), both blacks joined (GND) |
| FAN terminal | Fans, later |
| TEENSY header (3V3, G, SDA, SCL, 14, 16, 15, 0, 1, 4, 5) | Dupont leads to the shield's expansion rows |
| OLED header (G, VCC, SCL, SDA) | Chin OLED |
| I2C header | Spare, for the compass later |
| RECEIVER header (VT, D3, D2, D1, D0, +V, G) | The RX480-E plugs straight on |
| MIC header (3V3, G, OUT) | MAX9814 |
| BOOP header (3V3, G, SIG) | Boop sensor, later |
| BUTTON header (16, G) | Screen button |

The 470uF capacitor on the hub steadies the 5V bus when the panels switch.
Screw terminals: square pad = +5V on every one.

### Ears

Each ear's three strips are bridged + to + and − to − inside the ear, so one pair leaves each ear
through a JST SM 2-pin plug. JST male on the ear side, female (covered contacts) on the power side.

## Device wiring

### Panels (HUB75)

A flat ribbon cable can't be used from the shield's socket: the socket faces the other way, so a
ribbon lands every wire on the mirrored pin. Use 16 separate Dupont wires, each from a shield label
to the same signal on the panel's **input** header (the end the arrows on the back point away
from). Panel 1's output then chains to panel 2's input with a normal ribbon.

| HUB75 pin | Signal | Shield label |
| --- | --- | --- |
| 1 | R1 | R1 (next to RED WIRE) |
| 2 | G1 | G1 |
| 3 | B1 | B1 |
| 4 | GND | GND |
| 5 | R2 | R2 |
| 6 | G2 | G2 |
| 7 | B2 | B2 |
| 8 | E (or GND) | A4 |
| 9 | A | A0 |
| 10 | B | A1 |
| 11 | C | A2 |
| 12 | D | A3 |
| 13 | CLK | CK |
| 14 | LAT | LT |
| 15 | OE | OE |
| 16 | GND | GND |

Odd pins (R1, B1, R2 and so on) are one row of the header, even pins the other.

### Mic (MAX9814)

| Mic pin | Connects to |
| --- | --- |
| VDD | 3.3V |
| GND | GND |
| OUT | Teensy 14 |
| GAIN, AR | Leave unconnected (60 dB default) |

### Chin HUD OLED (0.96" SSD1306, I2C address 0x3C)

| OLED pin | Connects to |
| --- | --- |
| VCC | 3.3V |
| GND | GND |
| SCL | Teensy 19 |
| SDA | Teensy 18 |

### Screen button

One side to **pin 16**, the other to **GND**. No resistor needed.

### 433MHz remote receiver (QIACHIP RX480-E)

| Receiver pin | Teensy pin | Fob button |
| --- | --- | --- |
| +V | 3.3V | |
| GND | GND | |
| D0 | 0 | D |
| D1 | 1 | B |
| D2 | 4 | C |
| D3 | 5 | A |
| VT | Leave unconnected | |

- **Mode:** momentary, so an output stays HIGH only while its button is held. The firmware reads the pins with pull-downs, so no resistors are needed.
- **Pairing:** press the receiver's learn button once, then any fob button; all four buttons pair together.
- **Antenna:** works without one on the bench. If range is short in the head, solder a wire into the ANT hole.
- **Fob controls:** A = back to the neutral face, B = expression picker (preview on the OLED), tap C = confirm, hold C = settings menu, D = brightness low / medium / high. Expressions: neutral, happy, angry, sad, surprised, love, music. In the menu, A and B move, C and D change the value, and it saves after 5 seconds idle.
- **Troubleshooting:** if the receiver's light blinks but a button does nothing, check that output's wire first. RemoteTest shows which output each button lands on.

### Planned, not wired yet

| Device | Connection |
| --- | --- |
| BNO085 compass (Adafruit or SparkFun, STEMMA QT) | 3.3V, GND, SDA 18, SCL 19, shared with the OLED |
| Boop sensor: TTP223 | 3.3V, GND, signal to pin 15 |
| Boop sensor: VCNL4040 | 3.3V, GND, SDA 18, SCL 19 (no extra pin) |
| Chin fan, exhaust fan | Hub FAN terminal |

## Firmware settings tied to the wiring

These live at the top of each file; change the number, then upload again.

| Setting | File | Current | What it does |
| --- | --- | --- | --- |
| `PANEL_ROTATE180` | ProtoFace.ino | { false, false } | Flips a panel upside down |
| `PANEL_MIRROR` | ProtoFace.ino | { true, false } | Mirrors a panel left to right |
| `ENABLE_MIC` | ProtoFace.ino | true | false while the mic isn't plugged in (a floating pin makes the mouth flap) |
| `MIC_PIN` | ProtoFace.ino | 14 | Mic OUT pin |
| `SCREEN_BUTTON_PIN` | ProtoFace.ino | 16 | Face / music screen button (-1 = none) |
| `REMOTE_PINS` | Remote.h | { 5, 1, 4, 0 } | Teensy pins for fob A, B, C, D, in that order |
| `ENABLE_HUD` | HUD.h | true | Chin OLED on or off |
| `HUD_ADDR` | HUD.h | 0x3C | OLED address (0x3D on some modules) |
| `HUD_ROTATE180` | HUD.h | false | Flips the OLED if it's mounted upside down |
| `HUD_SIDE_PANEL` | HUD.h | 1 | Which panel the HUD copies; swap 0/1 if HUD glances go the wrong way |
| `BOOT_CRT`, `BOOT_MATERIALIZE` | Boot.h | both on | Which boot animation stages play |

Tuned face settings (keep these): `HIDE_OUTER_COLS = 5`, `TALK_GATE = 200`, `MIC_THRESHOLD = 30`,
`MOUTH_FILL = 1.0`, `BEAT_FLASH = 0`, `BEAT_GLOW = 0`, `BEAT_KICK = 0.35`.
Brightness, talk gate, mic threshold and HUD brightness can also be changed from the fob's
settings menu; those are saved in EEPROM.

Board: Teensy 4.0. Files: everything in `firmware/ProtoFace` together in one folder named ProtoFace.

## Rules and gotchas

- **V+ is 5V.** Anything with a signal wire (OLED, mic, sensors) gets **3V**. The Teensy 4.0's pins are not 5V tolerant.
- **Never power from a button pin.** Pin 16 reads 3.2V only because of its pull-up; it can't supply current.
- **Unplug the head's power before plugging the Teensy into the computer,** unless the VIN/VUSB trace under the Teensy has been cut.
- **Swap connectors with the power off,** especially the HUB75 wires.
- **Red = + everywhere.** On JST plugs, the female side (covered contacts) goes on the power side.
- **The OLED reconnects by itself** within 2 seconds of being plugged in or reseated; no reset needed.
- **All grounds must join.** Panels, Teensy and every 3.3V part share ground, or the panels show garbage and I2C fails.
- **Don't power the ear lights from V+.** They run from the hub's EARS terminal.
- **Hot glue every Dupont end** in the HUB75 harness once it works, at both ends; one loose wire = garbage on the panels.
