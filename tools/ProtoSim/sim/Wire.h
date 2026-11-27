#pragma once
// ProtoSim: stand-in for the Teensy Wire (I2C) library.
// It pretends an SSD1306 128x64 OLED is plugged in at 0x3C/0x3D and decodes what the
// sketch sends to it, so the window can show the chin HUD exactly as the real screen would.
#include <cstdint>
#include <cstddef>
#include <cstring>

struct SimOled {
  uint8_t gram[8][128] = {};
  int colLo = 0, colHi = 127, pageLo = 0, pageHi = 7, col = 0, page = 0;
  int contrast = 127;
  bool on = false, segRemap = false, comFlip = false, inverted = false;
  int pendingCmd = -1, argsLeft = 0;
  uint8_t args[4];

  static int argCount(uint8_t c) {
    switch (c) {
      case 0x81: case 0xD5: case 0xA8: case 0xD3: case 0x8D: case 0x20:
      case 0xDA: case 0xD9: case 0xDB: return 1;
      case 0x21: case 0x22: return 2;
      default: return 0;
    }
  }
  void runCmd(uint8_t c) {
    switch (c) {
      case 0x21: colLo = args[0] & 127; colHi = args[1] & 127; col = colLo; break;
      case 0x22: pageLo = args[0] & 7; pageHi = args[1] & 7; page = pageLo; break;
      case 0x81: contrast = args[0]; break;
      case 0xAE: on = false; break;
      case 0xAF: on = true; break;
      case 0xA0: segRemap = false; break;
      case 0xA1: segRemap = true; break;
      case 0xC0: comFlip = false; break;
      case 0xC8: comFlip = true; break;
      case 0xA6: inverted = false; break;
      case 0xA7: inverted = true; break;
      default: break;
    }
  }
  void command(uint8_t b) {
    if (pendingCmd >= 0) {
      args[argCount((uint8_t)pendingCmd) - argsLeft] = b;
      if (--argsLeft == 0) { runCmd((uint8_t)pendingCmd); pendingCmd = -1; }
      return;
    }
    int n = argCount(b);
    if (n) { pendingCmd = b; argsLeft = n; } else runCmd(b);
  }
  void data(uint8_t b) {
    gram[page][col] = b;
    if (++col > colHi) { col = colLo; if (++page > pageHi) page = pageLo; }
  }
  // pixel as seen on the glass (top-left origin), after the flip settings
  bool pixel(int x, int y) const {
    int cx = segRemap ? x : 127 - x;      // A1 + C8 is the normal, upright orientation
    int ry = comFlip ? y : 63 - y;
    bool v = gram[ry >> 3][cx] >> (ry & 7) & 1;
    return inverted ? !v : v;
  }
};
extern SimOled g_oled;

class TwoWire {
  int addr_ = -1;
  uint8_t buf_[256]; size_t n_ = 0;
 public:
  void begin() {}
  void setClock(uint32_t) {}
  void beginTransmission(int addr) { addr_ = addr; n_ = 0; }
  size_t write(uint8_t b) { if (n_ < sizeof buf_) buf_[n_++] = b; return 1; }
  size_t write(const uint8_t* d, size_t n) { for (size_t i = 0; i < n; i++) write(d[i]); return n; }
  uint8_t endTransmission(bool = true) {
    if (addr_ != 0x3C && addr_ != 0x3D) return 2;      // nothing else on the bus: NACK
    if (n_ == 0) return 0;                             // address probe
    bool isData = buf_[0] & 0x40;
    for (size_t i = 1; i < n_; i++) { if (isData) g_oled.data(buf_[i]); else g_oled.command(buf_[i]); }
    return 0;
  }
};
extern TwoWire Wire;
