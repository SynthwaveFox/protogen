#pragma once
// ProtoSim stand-in for the Teensy EEPROM library. Saved to protosim_eeprom.bin next to
// the program, so settings survive closing the sim like they survive a power cycle.
#include <cstdio>
#include <cstring>

struct SimEEPROM {
  static const int SIZE = 1080;            // Teensy 4.0 has 1080 bytes
  unsigned char mem[SIZE];
  bool loaded = false;
  void load() {
    if (loaded) return;
    loaded = true;
    memset(mem, 0xFF, SIZE);               // erased EEPROM reads 0xFF
    if (FILE* f = fopen("protosim_eeprom.bin", "rb")) { if (fread(mem, 1, SIZE, f)) {} fclose(f); }
  }
  void store() {
    if (FILE* f = fopen("protosim_eeprom.bin", "wb")) { fwrite(mem, 1, SIZE, f); fclose(f); }
  }
  template <class T> T& get(int addr, T& t) { load(); memcpy(&t, mem + addr, sizeof(T)); return t; }
  template <class T> const T& put(int addr, const T& t) { load(); memcpy(mem + addr, &t, sizeof(T)); store(); return t; }
  int length() { return SIZE; }
};
static SimEEPROM EEPROM;
