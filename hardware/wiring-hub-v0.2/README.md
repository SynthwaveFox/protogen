# Phoenix Mizuki wiring hub v0.2 (compact, 66 x 40 mm)

A fully routed board that replaces the 4 lever nuts. Made in KiCad 7, finished in KiCad 10.

**Status:** ordered from PCBWay on Nov 27, 2026 (5 boards, blue mask, HASL lead free).
DRC in KiCad 10: 0 errors; only the harmless "footprint does not match library" warnings.

## Files
- **WiringHub.kicad_pro**: open this in KiCad.
- **board_preview.png / schematic_preview.png**: pictures of both (from before the final hand fixes).
- make_hub.py / route.py: the scripts that first built and routed it.

The board file has hand fixes made in KiCad after the scripts ran: a GND via beside the OLED's
GND pin, 0.8 mm silkscreen text, and the GitHub text. **Don't rerun make_hub.py on this folder**:
it would overwrite them. Gerbers aren't kept here; export them from KiCad
(File > Fabrication Outputs > Gerbers, then Generate Drill Files, and zip the folder).

## Before ordering
1. Open WiringHub.kicad_pro, open the PCB, run **Inspect > Design Rules Checker**.
   Your KiCad is newer than the one this was made in: its check is the one that counts.
   It should show no errors and **no unconnected items**. If it complains about silkscreen
   overlapping pads, that's fine: the board house trims it.
2. If you move anything, press **B** to refill the ground pours, then run the check again.
3. Re-export Gerbers from your KiCad (File > Fabrication Outputs) if you changed anything.

## Ordering (JLCPCB defaults are fine)
2 layers, 1.6 mm, 1 oz copper, any colour. 5 boards is the minimum.

## Parts to solder
| Ref | Part | Notes |
|---|---|---|
| J1 | 6-pin male header, or solder the USB-C breakout straight on | VBUS, GND, CC1, D-, D+, CC2 |
| J2 to J6 | 2-pin screw terminal, 3.5 mm pitch (Phoenix PT 1.5 style) | square pad = +5V |
| C1 | 470 uF, 10 V or more, 8 mm electrolytic, 3.5 mm leg spacing | long leg in the square pad |
| J7 | 11-pin male header | to the Teensy/shield, one Dupont per pin |
| J8, J12 | 4-pin male header | OLED, spare I2C (compass) |
| J10 | 7-pin male header | receiver plugs straight on (same pin order) |
| J9, J13 | 3-pin male header | mic, boop |
| J11 | 2-pin male header | screen button |
Every header pin is labelled on the board.

## Wiring
- Panel 1, Panel 2, ears, fan: their red/black leads into the screw terminals (square = +).
- SHIELD terminal: the shield's JST red (+) and black (GND). Tape off its yellow and green wires.
- TEENSY header: 3V3 to the shield's 3V pin, G to GND, then pins 18, 19, 14, 16, 15, 0, 1, 4, 5
  to the matching Teensy pins. The labels under the header say which.
