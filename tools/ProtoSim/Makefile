# ProtoSim: build a ProtoFace sketch as a PC program with a panel window.
#   make                                  builds ../../firmware/ProtoFace/ProtoFace.ino
#   make SKETCH=../../firmware/tests/MicTest/MicTest.ino    builds another sketch
#   ./protosim                            runs it
SKETCH ?= ../../firmware/ProtoFace/ProtoFace.ino

protosim: protosim.cpp sim/Arduino.h sim/SmartMatrix.h sim/Wire.h sim/EEPROM.h $(SKETCH) $(wildcard $(dir $(SKETCH))*.h)
	g++ -O2 -std=gnu++17 -Isim -DSKETCH='"$(SKETCH)"' protosim.cpp -o protosim $(shell sdl2-config --cflags --libs)

run: protosim
	./protosim

clean:
	rm -f protosim

.PHONY: run clean
