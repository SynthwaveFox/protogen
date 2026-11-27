#pragma once
// ProtoSim: stand-in for the SmartMatrix library. Drawing goes into a buffer that
// the simulator shows in a window every time the sketch calls swapBuffers().
#include "Arduino.h"

struct rgb24 {
  uint8_t red, green, blue;
  rgb24() : red(0), green(0), blue(0) {}
  rgb24(uint8_t r, uint8_t g, uint8_t b) : red(r), green(g), blue(b) {}
};

#define SM_PANELTYPE_HUB75_32ROW_MOD16SCAN 0
#define SM_PANELTYPE_HUB75_16ROW_MOD8SCAN 1
#define SM_PANELTYPE_HUB75_64ROW_MOD32SCAN 2
#define SM_HUB75_OPTIONS_NONE 0
#define SM_HUB75_OPTIONS_FM6126A_RESET_AT_START 1
#define SM_BACKGROUND_OPTIONS_NONE 0

void sim_present(const rgb24* pixels, int w, int h);   // implemented in protosim.cpp

struct SimLayer {
  int w, h;
  rgb24* buf;
  SimLayer(int w_, int h_) : w(w_), h(h_) { buf = new rgb24[w * h]; }
  void drawPixel(int16_t x, int16_t y, const rgb24& c) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    buf[y * w + x] = c;
  }
  void fillScreen(const rgb24& c) { for (int i = 0; i < w * h; i++) buf[i] = c; }
  void fillRectangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, const rgb24& c) {
    for (int y = std::min(y0, y1); y <= std::max(y0, y1); y++)
      for (int x = std::min(x0, x1); x <= std::max(x0, x1); x++) drawPixel(x, y, c);
  }
  void drawFastVLine(int16_t x, int16_t y0, int16_t y1, const rgb24& c) { fillRectangle(x, y0, x, y1, c); }
  void drawFastHLine(int16_t x0, int16_t x1, int16_t y, const rgb24& c) { fillRectangle(x0, y, x1, y, c); }
  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, const rgb24& c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    while (true) {
      drawPixel(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }
  void drawRectangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, const rgb24& c) {
    drawLine(x0, y0, x1, y0, c); drawLine(x1, y0, x1, y1, c); drawLine(x1, y1, x0, y1, c); drawLine(x0, y1, x0, y0, c);
  }
  void swapBuffers(bool copy = true) { (void)copy; sim_present(buf, w, h); }
};

struct SimMatrix {
  int w, h;
  SimMatrix(int w_, int h_) : w(w_), h(h_) {}
  void addLayer(SimLayer*) {}
  void begin() {}
  void setBrightness(uint8_t) {}
};

#define SMARTMATRIX_ALLOCATE_BUFFERS(name, width, height, depth, rows, ptype, opts) SimMatrix name(width, height);
#define SMARTMATRIX_ALLOCATE_BACKGROUND_LAYER(name, width, height, depth, opts) SimLayer name(width, height);
