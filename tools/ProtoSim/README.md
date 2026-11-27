# ProtoSim

Runs your ProtoFace sketch on your PC and shows both HUB75 panels in a window,
with the chin OLED HUD underneath, so you can see changes without uploading to the Teensy.

## Setup (Arch, once)

    sudo pacman -S sdl2-compat base-devel

(On older Arch installs the package is just `sdl2`.)

## Folder layout

In this repo, ProtoSim builds the sketch in `firmware/ProtoFace` by default:

    firmware/ProtoFace/   ProtoFace.ino, Boot.h, Logo.h, HUD.h, Remote.h, Expressions.h
    tools/ProtoSim/       this folder

## Run

    cd tools/ProtoSim
    make run

`make` rebuilds automatically when ProtoFace.ino or any of its .h files change, so the
loop is: edit in the Arduino IDE, save, `make run`. To run a different sketch:

    make run SKETCH=../../firmware/tests/MicTest/MicTest.ino

## Keys

| Key        | Does                                                  |
|------------|-------------------------------------------------------|
| Space / 1  | screen button (pin 16), held                          |
| B          | boop sensor (pin 15), held                            |
| Z X C V    | key fob buttons A B C D, held (hold C for the menu)   |
| Up / Down  | mic gain                                              |
| M          | mic on / off                                          |
| R / T      | flip the left / right panel 180 degrees in the window |
| Esc        | quit                                                  |

Your PC microphone stands in for the MAX9814, so talking and music mode work.

## Good to know

- Settings saved from the remote menu go in protosim_eeprom.bin next to the program.
  Delete it to start fresh.
- PROTOSIM_FOB="5000:C:900,7000:B:50" presses fob buttons on a timer
  (start ms : button : hold ms), handy with PROTOSIM_SHOT for screenshots.

- The window shows the same pixels the panels would. Timing is real-time, so
  animations run at the same speed as on the head.
- The OLED is drawn with the yellow/blue split of your module and dims with
  HUD_CONTRAST like the real one. The "CPU" temperature is faked: it slowly warms
  from about 38C to 47C.
- It doesn't simulate panel quirks (scan-type issues, the 8-pixel shift we fixed,
  brightness), so do a final check on the real panels.
- Anything Teensy-specific the sketch uses that isn't in sim/Arduino.h will be a
  compile error here; tell Claude and it can add it.
