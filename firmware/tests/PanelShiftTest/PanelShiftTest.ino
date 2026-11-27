// PanelShiftTest: two chained 64x32 panels, with a software fix for
// the second panel being shifted sideways.
//
// Everything is drawn into our own framebuffer (fb), then copied to the
// panels with the second panel's columns remapped by PANEL2_SHIFT.
//
// What you should see: each panel gets its own orange border, a white X,
// and a white dot in its top-left corner. Both panels should look identical.
//
// Tuning PANEL2_SHIFT:
//   - Try 8 first.
//   - If panel 2 now looks shifted by 16 instead of fixed, use 56.
//   - Set it to 0 to see the original problem again.

#include <MatrixHardware_Teensy4_ShieldV5.h>   // SmartLED Shield for Teensy 4
#include <SmartMatrix.h>

#define COLOR_DEPTH 24
const uint16_t kMatrixWidth   = 128;   // two 64x32 panels chained
const uint16_t kMatrixHeight  = 32;
const uint8_t  kRefreshDepth  = 36;
const uint8_t  kDmaBufferRows = 4;
const uint8_t  kPanelType     = SM_PANELTYPE_HUB75_32ROW_MOD16SCAN;
const uint32_t kMatrixOptions = (SM_HUB75_OPTIONS_NONE);
const uint8_t  kBackgroundLayerOptions = (SM_BACKGROUND_OPTIONS_NONE);

SMARTMATRIX_ALLOCATE_BUFFERS(matrix, kMatrixWidth, kMatrixHeight, kRefreshDepth, kDmaBufferRows, kPanelType, kMatrixOptions);
SMARTMATRIX_ALLOCATE_BACKGROUND_LAYER(backgroundLayer, kMatrixWidth, kMatrixHeight, COLOR_DEPTH, kBackgroundLayerOptions);

// ---- Panel layout ----
const int PANEL_W = 64;
const int PANEL_H = 32;
const int PANEL2_SHIFT = 8;   // <-- tune this (8 or 56)

// ---- Colors ----
const rgb24 WHITE  = {255, 255, 255};
const rgb24 ORANGE = {255, 138, 0};    // #ff8a00
const rgb24 BLACK  = {0, 0, 0};

// ---- Our framebuffer: draw here, not on backgroundLayer directly ----
rgb24 fb[kMatrixHeight][kMatrixWidth];

void setPx(int x, int y, rgb24 c) {
  if (x < 0 || y < 0 || x >= kMatrixWidth || y >= kMatrixHeight) return;
  fb[y][x] = c;
}

void clearFb(rgb24 c) {
  for (int y = 0; y < kMatrixHeight; y++)
    for (int x = 0; x < kMatrixWidth; x++)
      fb[y][x] = c;
}

void line(int x0, int y0, int x1, int y1, rgb24 c) {   // Bresenham
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    setPx(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void rect(int x0, int y0, int x1, int y1, rgb24 c) {
  line(x0, y0, x1, y0, c);
  line(x1, y0, x1, y1, c);
  line(x1, y1, x0, y1, c);
  line(x0, y1, x0, y0, c);
}

// Copy fb to the panels, remapping panel 2's columns
void show() {
  for (int y = 0; y < kMatrixHeight; y++) {
    for (int x = 0; x < kMatrixWidth; x++) {
      int px = x;
      if (x >= PANEL_W) {
        px = PANEL_W + ((x - PANEL_W + PANEL2_SHIFT) % PANEL_W);
      }
      backgroundLayer.drawPixel(px, y, fb[y][x]);
    }
  }
  backgroundLayer.swapBuffers();
}

void drawPanelTest(int ox) {   // ox = left edge of the panel
  rect(ox, 0, ox + PANEL_W - 1, PANEL_H - 1, ORANGE);
  line(ox, 0, ox + PANEL_W - 1, PANEL_H - 1, WHITE);
  line(ox, PANEL_H - 1, ox + PANEL_W - 1, 0, WHITE);
  setPx(ox + 2, 2, WHITE);     // corner marker
}

void setup() {
  matrix.addLayer(&backgroundLayer);
  matrix.begin();
  matrix.setBrightness(40);

  clearFb(BLACK);
  drawPanelTest(0);          // panel 1
  drawPanelTest(PANEL_W);    // panel 2
  show();
}

void loop() {
}
