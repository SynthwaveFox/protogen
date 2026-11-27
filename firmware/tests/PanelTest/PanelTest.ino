// PanelTest: first light for a 64x32 P3 HUB75 panel
// Teensy 4.0 + SmartLED Shield for Teensy 4 (V5) + SmartMatrix library
//
// What you should see, looping:
//   1. Solid red, green, blue, white, then orange (1 second each)
//   2. An orange border around the whole panel, a white X corner to corner,
//      and a single white pixel in the top-left corner
// Step 2 is the important one: if the border is broken, rows repeat,
// or the X is chopped up, the scan type setting needs changing.

#include <MatrixHardware_Teensy4_ShieldV5.h>   // SmartLED Shield for Teensy 4
#include <SmartMatrix.h>

#define COLOR_DEPTH 24
const uint16_t kMatrixWidth   = 64;    // change to 128 once both panels are chained
const uint16_t kMatrixHeight  = 32;
const uint8_t  kRefreshDepth  = 36;
const uint8_t  kDmaBufferRows = 4;
const uint8_t  kPanelType     = SM_PANELTYPE_HUB75_32ROW_MOD16SCAN;

// If the panel stays black but has power, swap the line below for:
// const uint32_t kMatrixOptions = (SM_HUB75_OPTIONS_FM6126A_RESET_AT_START);
const uint32_t kMatrixOptions = (SM_HUB75_OPTIONS_NONE);

const uint8_t kBackgroundLayerOptions = (SM_BACKGROUND_OPTIONS_NONE);

SMARTMATRIX_ALLOCATE_BUFFERS(matrix, kMatrixWidth, kMatrixHeight, kRefreshDepth, kDmaBufferRows, kPanelType, kMatrixOptions);
SMARTMATRIX_ALLOCATE_BACKGROUND_LAYER(backgroundLayer, kMatrixWidth, kMatrixHeight, COLOR_DEPTH, kBackgroundLayerOptions);

// Colors
const rgb24 RED    = {255, 0, 0};
const rgb24 GREEN  = {0, 255, 0};
const rgb24 BLUE   = {0, 0, 255};
const rgb24 WHITE  = {255, 255, 255};
const rgb24 ORANGE = {255, 138, 0};    // Fennia orange, #ff8a00
const rgb24 BLACK  = {0, 0, 0};

void showSolid(rgb24 c) {
  backgroundLayer.fillScreen(c);
  backgroundLayer.swapBuffers();
  delay(1000);
}

void setup() {
  matrix.addLayer(&backgroundLayer);
  matrix.begin();
  matrix.setBrightness(40);   // 0-255. Keep it low while testing.
}

void loop() {
  showSolid(RED);
  showSolid(GREEN);
  showSolid(BLUE);
  showSolid(WHITE);
  showSolid(ORANGE);

  // Geometry test
  backgroundLayer.fillScreen(BLACK);
  backgroundLayer.drawRectangle(0, 0, kMatrixWidth - 1, kMatrixHeight - 1, ORANGE);
  backgroundLayer.drawLine(0, 0, kMatrixWidth - 1, kMatrixHeight - 1, WHITE);
  backgroundLayer.drawLine(0, kMatrixHeight - 1, kMatrixWidth - 1, 0, WHITE);
  backgroundLayer.drawPixel(0, 0, WHITE);
  backgroundLayer.swapBuffers();
  delay(4000);
}
