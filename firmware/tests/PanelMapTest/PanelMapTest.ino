// PanelMapTest: shows exactly where each group of 8 columns lands.
// No remapping at all, so we see what the hardware really does.
//
// Each panel is split into 8 vertical bands, 8 pixels wide, in this order
// from left to right:
//   RED, ORANGE, YELLOW, GREEN, CYAN, BLUE, PURPLE, WHITE
//
// Logical panel 1 (x 0-63):   bands fill the WHOLE height
// Logical panel 2 (x 64-127): bands fill only the TOP half, bottom half dark
//
// Take one photo of both panels with this running.

#include <MatrixHardware_Teensy4_ShieldV5.h>
#include <SmartMatrix.h>

#define COLOR_DEPTH 24
const uint16_t kMatrixWidth   = 128;
const uint16_t kMatrixHeight  = 32;
const uint8_t  kRefreshDepth  = 36;
const uint8_t  kDmaBufferRows = 4;
const uint8_t  kPanelType     = SM_PANELTYPE_HUB75_32ROW_MOD16SCAN;
const uint32_t kMatrixOptions = (SM_HUB75_OPTIONS_NONE);
const uint8_t  kBackgroundLayerOptions = (SM_BACKGROUND_OPTIONS_NONE);

SMARTMATRIX_ALLOCATE_BUFFERS(matrix, kMatrixWidth, kMatrixHeight, kRefreshDepth, kDmaBufferRows, kPanelType, kMatrixOptions);
SMARTMATRIX_ALLOCATE_BACKGROUND_LAYER(backgroundLayer, kMatrixWidth, kMatrixHeight, COLOR_DEPTH, kBackgroundLayerOptions);

const rgb24 bands[8] = {
  {255,   0,   0},   // red
  {255, 100,   0},   // orange
  {255, 255,   0},   // yellow
  {  0, 255,   0},   // green
  {  0, 255, 255},   // cyan
  {  0,   0, 255},   // blue
  {160,   0, 255},   // purple
  {255, 255, 255},   // white
};

void setup() {
  matrix.addLayer(&backgroundLayer);
  matrix.begin();
  matrix.setBrightness(30);

  backgroundLayer.fillScreen({0, 0, 0});
  for (int x = 0; x < kMatrixWidth; x++) {
    int panel = x / 64;            // 0 = logical panel 1, 1 = logical panel 2
    rgb24 c = bands[(x % 64) / 8];
    int rows = (panel == 0) ? 32 : 16;
    for (int y = 0; y < rows; y++) {
      backgroundLayer.drawPixel(x, y, c);
    }
  }
  backgroundLayer.swapBuffers();
}

void loop() {
}
