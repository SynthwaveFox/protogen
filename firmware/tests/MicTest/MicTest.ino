// MicTest: check an analog microphone module on pin 14 (A0)
//
// Wiring:  mic OUT -> pin 14    mic VCC -> 3V    mic GND -> GND
//
// What it does, 50 times a second:
//   - samples the mic for 20 ms and measures how big the sound wave is
//     (peak-to-peak: loudest point minus quietest point)
//   - shows that level as an orange bar across both panels
//   - prints the numbers so you can watch them in Tools > Serial Plotter
//
// What to look for:
//   quiet room  -> small, steady number (the noise floor)
//   talking     -> clearly bigger numbers that jump with your words
// Send me the quiet and talking numbers and I'll set the thresholds.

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

const int MIC_PIN = 14;           // A0
const int FULL_SCALE = 600;       // level that fills the bar completely (adjust if needed)

const rgb24 ORANGE = {255, 138, 0};
const rgb24 WHITE  = {255, 255, 255};
const rgb24 DIM    = {40, 18, 0};
const rgb24 BLACK  = {0, 0, 0};

float smoothed = 0;
float peakHold = 0;

void setup() {
  Serial.begin(115200);
  matrix.addLayer(&backgroundLayer);
  matrix.begin();
  matrix.setBrightness(40);
}

void loop() {
  // Sample for 20 ms
  int lo = 1023, hi = 0;
  long sum = 0;
  int n = 0;
  uint32_t start = millis();
  while (millis() - start < 20) {
    int v = analogRead(MIC_PIN);
    if (v < lo) lo = v;
    if (v > hi) hi = v;
    sum += v;
    n++;
  }
  int level = hi - lo;               // peak-to-peak
  int center = n ? sum / n : 0;      // average reading (the mic's resting voltage)

  smoothed = smoothed * 0.7f + level * 0.3f;
  if (smoothed > peakHold) peakHold = smoothed;
  else peakHold *= 0.97f;

  // Serial Plotter: three lines (raw level, smoothed, center)
  Serial.print("level:");    Serial.print(level);
  Serial.print(" smooth:");  Serial.print((int)smoothed);
  Serial.print(" center:");  Serial.println(center);

  // Panel display: bar grows from the left of each panel
  backgroundLayer.fillScreen(BLACK);
  int barW  = constrain((int)(smoothed * 64 / FULL_SCALE), 0, 64);
  int peakX = constrain((int)(peakHold * 64 / FULL_SCALE), 0, 63);
  for (int p = 0; p < 2; p++) {
    int ox = p * 64;
    backgroundLayer.fillRectangle(ox, 8, ox + 63, 23, DIM);          // empty bar track
    if (barW > 0) backgroundLayer.fillRectangle(ox, 8, ox + barW - 1, 23, ORANGE);
    backgroundLayer.drawFastVLine(ox + peakX, 6, 25, WHITE);         // peak marker
  }
  backgroundLayer.swapBuffers();
}
