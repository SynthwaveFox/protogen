# Phoenix Mizuki

Firmware, electronics and print files for **Phoenix Mizuki**, a protogen fursuit head.

![talking](docs/images/ProtoFace_talk_preview.gif)

**Hardware:** Teensy 4.0 + SmartLED Shield V5, two P3 64x32 HUB75 panels, a 0.96" SSD1306 chin
OLED, a MAX9814 mic, a 433MHz four-button key fob (QIACHIP RX480-E receiver), ear lights, and a
5V 3A USB-C power bank. The head is a printed MK5-style protogen, remade for P3 panels.

## What's here

| Folder | Contents |
| --- | --- |
| `firmware/ProtoFace` | The face: boot animation, expressions, talking mouth, music visualizer, chin HUD, remote and settings menu. Setup steps for a new PC are in `SETUP_NEW_PC.md` |
| `firmware/tests` | Bench test sketches: panels, panel mapping, mic, remote receiver |
| `tools/ProtoSim` | Runs ProtoFace on a PC in a window (SDL2), with keyboard keys standing in for the fob |
| `tools/hudgen` | The chin OLED's pixel font |
| `hardware/wiring-hub-v0.2` | KiCad project for the power and wiring hub (66 x 40 mm). Ordered, in use |
| `hardware/wiring-hub-v0.3` | Test design: the hub with a SmartLED Shield built in, so the Teensy plugs straight in. Not ordered |
| `print` | STL files for the head, ears and visor buck, print notes, and the scripts that made the edits |
| `docs` | Pin map and wiring reference, preview images |

## Quick start

1. Set up the Arduino IDE, Teensyduino and SmartMatrix (including the one-line SmartMatrix patch):
   see `firmware/ProtoFace/SETUP_NEW_PC.md`.
2. Open `firmware/ProtoFace/ProtoFace.ino`, select **Teensy 4.0**, and upload.
3. Wire it up from `docs/wiring-reference.md`.

To try changes without the head: `cd tools/ProtoSim && make run`.

## Fob controls

A = neutral face, B = expression picker (preview on the chin OLED), tap C = confirm,
hold C = settings menu, D = brightness. Expressions: neutral, happy, angry, sad, surprised, love, music.

## Credits and licenses

* **SmartLED Shield circuit** (used in `hardware/wiring-hub-v0.3`): Pixelmatix, CC BY-SA, from
  [pixelmatix/SmartMatrix](https://github.com/pixelmatix/SmartMatrix) `extras/hardware/Teensy4`.
  Anything built from it has to stay CC BY-SA.
* **Head STLs** in `print/Head` and `print/Visor_Buck` are edits of the original MK5 protogen head
  files. Check that design's license before making this repo public or sharing the STLs; if it
  doesn't allow sharing edits, keep the repo private or leave those files out and link to the original.
* **SmartMatrix** library: Pixelmatix.
