# Phoenix Mizuki wiring hub v0.3 (test board)

The v0.2 power and peripheral hub with a **SmartLED Shield for Teensy 4 (V5) built in**.
The Teensy plugs straight into this board, so the separate shield is no longer needed.
Board: 88 x 64 mm, 2 layers.

## Where the shield circuit comes from

Pixelmatix publishes the SmartLED Shield as open source hardware (CC BY-SA) in the SmartMatrix
library repo: `github.com/pixelmatix/SmartMatrix`, folder `extras/hardware/Teensy4`.
This board copies the V5 schematic part for part. Its solder jumpers are wired in their factory
(default) positions, so it should behave like a stock shield and SmartMatrix and ProtoFace
should run without changes:

| Shield option | Default used here |
|---|---|
| JP4, panel clock pin | Teensy pin 7 (pin 8 stays free) |
| JP2 / JP3, APA102 pins | Teensy pins 4 and 5 feed the APA102 buffers (these are also receiver D2/D3; harmless) |
| JP5, USB to VEXT bridge | open: D1 feeds the Teensy from 5V, and USB can't push power back into the panels |
| JP1 / R1 / R2, LED enable | R1 47k fitted, APA102 buffers always on, pin 22 free |
| C5 optional bulk cap | left off; the 470uF C1 covers it |

The board netlist was checked against the official Eagle schematic: every shield net lands on
exactly one net here, with 0 mismatches.

## What's on it

* **Teensy 4.0 sockets** (J14, J15). The USB end faces the left edge.
* **Spare rows** (J16, J17): every Teensy pin is repeated beside its socket row, like the shield's
  expansion rows. Pins the panel uses (2, 3, 6, 7, 9, 10, 11, 12, 13) have a short line by their label.
  Free pins: 8, 17, 20, 21, 22, 23. (0, 1, 4, 5, 14, 15, 16, 18, 19 are free too but
  already run to the receiver, mic, boop, button and I2C headers.)
* **HUB75 OUT** (J18): a keyed 2x8 box header. Your ribbon cable goes here and on to Panel 1.
* **APA102** (J19): 5V, DAT, CLK, GND, the same as the shield's JST (spare, for later).
* **Same as v0.2:** USB-C IN, the 470uF cap, screw terminals for PANEL 1, PANEL 2, EARS and FAN,
  plus the RECEIVER, MIC, BOOP, BUTTON, OLED and I2C headers. The SHIELD terminal is gone
  because the shield is now built in.

## Ordering

The small chips are surface mount, so order **with assembly** and let the factory solder them.

* Gerbers: `WiringHub_v0.3_gerbers.zip`
* Assembly BOM: `assembly/WiringHub_v0.3_BOM.csv`
* Placement file: `assembly/WiringHub_v0.3_CPL.csv` (JLC column names). The KiCad original is
  `assembly/WiringHub_v0.3_positions.csv`.
* Check the factory's placement preview. If a chip is turned the wrong way, fix it there
  (pin 1 dots are on the silkscreen).

You solder the through-hole parts yourself: 2x 1x14 female sockets, 2x 1x14 male headers
(optional), a 2x8 box header, the 470uF cap, 4 screw terminals and the small headers.

## Checks run

KiCad's own DRC: 0 errors, 0 unconnected pads (all clearances 0.2 mm, including power and ground).
Schematic and board netlists match, and all silkscreen text is at least 0.8 mm tall.
Expect KiCad 10's usual "footprint does not match library" warnings; they are harmless.

The ground pours use thermal spokes on through-hole pads and solid connections on the small
surface-mount pads, and remove any copper islands.

## Files

`make_hub.py` builds the schematic and board, `route.py` lays the +5V bus and autoroutes the rest
with Freerouting 2.1, and `stitch.py` adds vias so every ground pin and every scrap of ground pour joins the main pour.
`check_connections.py` and `check_clearance.py` are the checks above.
