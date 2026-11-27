// ProtoFace v2: neutral protogen face for Phoenix Mizuki
// Teensy 4.0 + SmartLED Shield for Teensy 4 + two chained 64x32 P3 panels
//
// Each panel shows one side of the face (mirrored): semicircle eye,
// small nose, zigzag mouth.
//
// Animations (each can be switched off in SETTINGS):
//   - Blinking, with the occasional double blink
//   - Gentle floating bob of the whole face
//   - Eyes glancing left/right now and then
//   - A slow wave rippling along the mouth
//   - Every so often a happy "^" squint, like the ref sheet, swapped in mid-blink
//
// Microphone (MAX9814 on pin 14):
//   - Face screen: the jaw opens when you talk
//   - Spectrum screen: a full-screen audio spectrum visualizer
// For now a button on pin 16 flips between the two screens (a proper screen menu comes later).
//
// Chin HUD (0.96" SSD1306 OLED on I2C pins 18/19): see HUD.h. Runs fine without it plugged in.
//
// Panel numbering (from the stripe test):
//   panel 0 = x 0-63    = the panel at the END of the chain
//   panel 1 = x 64-127  = the panel the Teensy is plugged into

#include <MatrixHardware_Teensy4_ShieldV5.h>
#include <SmartMatrix.h>
#include "Expressions.h"   // the expression list (in its own file so Arduino sees it first)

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

// ======================== SETTINGS ========================
const uint8_t BRIGHTNESS = 40;               // 0-255. Bench: 30-60. Starting value: the remote can change it live
                                             // (button D or the menu), and changing it here overrides the saved one.
const rgb24   FACE_COLOR = {255, 138, 0};    // #ff8a00
const rgb24   BG_COLOR   = {0, 0, 0};

// Panel orientation. On the bench right now, panel 0 is turned 180 degrees.
const bool PANEL_ROTATE180[2] = { false, false };
const bool PANEL_MIRROR[2]    = { true,  false };

// Hidden margins: LEDs covered by the head shell. They're never lit, so they can't make
// the shell glow from inside. Counted per side of the face, in LEDs:
//   OUTER = the cheek edge, INNER = the snout edge (where the two panels meet)
// Set MARGIN_TEST to true, upload, and adjust until no red glows through the shell
// and the white outline sits right at the shell's edge. Then set it back to false.
const int  HIDE_OUTER_COLS  = 5;
const int  HIDE_INNER_COLS  = 0;
const int  HIDE_TOP_ROWS    = 0;
const int  HIDE_BOTTOM_ROWS = 0;
const bool MARGIN_TEST      = false;

// Animation switches
const bool ENABLE_BOB         = true;
const bool ENABLE_GLANCE      = true;
const bool ENABLE_MOUTH_WAVE  = true;
const bool ENABLE_HAPPY_SQUINT = true;

// Blink timing (ms)
const uint32_t BLINK_MIN_GAP   = 2500;
const uint32_t BLINK_MAX_GAP   = 6000;
const uint32_t BLINK_DURATION  = 180;
const int      DOUBLE_BLINK_PCT = 20;        // % chance of a quick second blink

// Bob: how far (pixels) and how slow (seconds per cycle)
const float BOB_PIXELS = 1.0f;
const float BOB_PERIOD = 3.5f;

// Glance: max sideways eye shift (pixels) and time between glances (ms)
const int      GLANCE_PIXELS  = 3;
const uint32_t GLANCE_MIN_GAP = 3000;
const uint32_t GLANCE_MAX_GAP = 8000;

// Mouth wave
const float MOUTH_WAVE_PIXELS = 1.0f;
const float MOUTH_WAVE_SPEED  = 3.0f;        // higher = faster ripple

// Happy squint: how often (ms) and how long it lasts (ms)
const uint32_t HAPPY_MIN_GAP  = 20000;
const uint32_t HAPPY_MAX_GAP  = 40000;
const uint32_t HAPPY_DURATION = 3000;

// Microphone (analog mic module, OUT on pin 14 / A0)
const bool  ENABLE_MIC       = true;
const int   MIC_PIN          = 14;
const float MIC_THRESHOLD    = 30;      // how far above the background noise counts as talking
const float MIC_FULL         = 250;     // sound level (above threshold) that opens the mouth fully
const int   MOUTH_OPEN_PX    = 6;       // how far the jaw drops when fully open
const float MOUTH_FILL       = 1.0f;    // inside of the open mouth: 0 = hollow, 1 = solid, in between = dimmer fill
const bool  TALK_VOICE_FILTER = true;   // only listen to the voice range (~250 Hz to 3 kHz)
const uint32_t TALK_START_MS  = 60;     // sound must last this long to start talking (ignores clicks and puffs)
const uint32_t TALK_HOLD_MS   = 250;    // quiet must last this long to stop (no flicker between words)
const float TALK_GATE         = 200;    // noise gate: the minimum loudness that can ever count as talking,
                                        // no matter how quiet the room. Your voice is inches from the mic,
                                        // other people are feet away, so set it above the crowd and below
                                        // you. Tune with MIC_DEBUG (the "level" line). 0 = gate off.
// MIC_THRESHOLD, TALK_GATE and BRIGHTNESS are starting values. The remote menu changes them
// live and saves them. Changing one here and uploading again overrides the saved value.
float liveBrightness   = BRIGHTNESS;
float liveMicThreshold = MIC_THRESHOLD;
float liveTalkGate     = TALK_GATE;
const bool  MIC_DEBUG        = false;   // true = print levels to Serial Plotter for tuning

// Spectrum screen
const bool  START_ON_SPECTRUM   = false;  // true = boot straight into the spectrum screen (handy for testing)
const int   SCREEN_BUTTON_PIN   = 16;     // momentary button from pin 16 to GND flips screens (-1 = none)
const int   SPECTRUM_BARS       = 16;     // bars per panel
const bool  SPECTRUM_MIRRORED   = false;  // false = one spectrum across the whole face, bass on the left
                                          // true  = each side mirrored, bass meeting at the snout
const int   SPECTRUM_LEFT_PANEL = 0;      // which panel is on the LEFT when you look at the face
                                          // (0 = end of chain, 1 = Teensy panel). Bass on the right? Change it.
const float MUSIC_NOISE_LOG     = 2.0f;   // raise if bars dance in a quiet room, lower if music barely shows
const float MUSIC_MIN_RANGE     = 1.6f;   // the quietest the auto gain may get; higher = background never fills the bars
const float MUSIC_FLOOR_MARGIN  = 0.35f;  // how far above its own learned background a band must be to show
const float BEAT_SENSITIVITY    = 1.7f;   // bass must jump this much above its recent average to count as a beat
const float PEAK_FALL           = 0.012f; // how fast the white peak caps drop (per frame, 0-1 scale)
// What a beat does (0 = off). Turn these up for a punchier show.
const float BEAT_FLASH          = 0.0f;   // bars flash toward white
const float BEAT_KICK           = 0.35f;  // all bars jump up (0.35 = 35% taller for an instant)
const float BEAT_GLOW           = 0.0f;   // the empty space behind the bars glows orange
const float BEAT_DECAY          = 0.80f;  // how fast it fades (lower = shorter, snappier hits)
const uint32_t BEAT_MIN_GAP_MS  = 280;    // no two beats closer than this (280 ms = up to ~210 BPM)
// ==========================================================

const int PW = 64;
const int PH = 32;

rgb24 fb[kMatrixHeight][kMatrixWidth];

// ---------- drawing in "side" coordinates ----------
// x = 0 is the CENTER of the face (snout), x = 63 is the outer edge.
// faceDY is a vertical offset applied to everything (used by the bob).
int faceDY = 0;

bool sideHidden(int x, int y) {
  return x < HIDE_INNER_COLS || x >= PW - HIDE_OUTER_COLS || y < HIDE_TOP_ROWS || y >= PH - HIDE_BOTTOM_ROWS;
}

void sidePxRaw(int panel, int x, int y, rgb24 c) {   // ignores the hidden margins (margin test only)
  if (x < 0 || y < 0 || x >= PW || y >= PH) return;
  int lx = PANEL_MIRROR[panel] ? (PW - 1 - x) : x;
  int ly = y;
  if (PANEL_ROTATE180[panel]) { lx = PW - 1 - lx; ly = PH - 1 - ly; }
  fb[ly][panel * PW + lx] = c;
}

void sidePx(int panel, int x, int y, rgb24 c) {
  y += faceDY;
  if (x < 0 || y < 0 || x >= PW || y >= PH) return;
  if (sideHidden(x, y)) return;                      // covered by the shell: stays dark
  int lx = PANEL_MIRROR[panel] ? (PW - 1 - x) : x;
  int ly = y;
  if (PANEL_ROTATE180[panel]) {
    lx = PW - 1 - lx;
    ly = PH - 1 - ly;
  }
  fb[ly][panel * PW + lx] = c;
}

void sideLine(int p, int x0, int y0, int x1, int y1, rgb24 c) {   // Bresenham
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    sidePx(p, x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void sideThickLine(int p, int x0, int y0, int x1, int y1, rgb24 c) {
  sideLine(p, x0, y0, x1, y1, c);
  sideLine(p, x0, y0 + 1, x1, y1 + 1, c);
}

// Neutral eye: filled dome, flat side at the bottom.
// open = 1.0 fully open, ~0 closed.
void sideEyeDome(int p, int cx, int baseY, int r, float open) {
  if (open < 0.08f) open = 0.08f;
  float rf = r + 0.5f;                       // +0.5 rounds off the top (no stray pixel)
  int h = (int)(r * open + 0.5f);
  for (int i = 0; i <= h; i++) {
    float dy = (open > 0) ? (float)i / open : 0;
    if (dy > r) dy = r;
    int w = (int)(sqrtf(rf * rf - dy * dy) + 0.5f);
    sideLine(p, cx - w, baseY - i, cx + w, baseY - i, FACE_COLOR);
  }
}

// Happy eye: thick "^" arc, like the ref sheet.
void sideEyeHappy(int p, int cx, int baseY, int r, float open) {
  if (open < 0.08f) open = 0.08f;
  for (int thick = 0; thick < 3; thick++) {
    float rr = r - thick;
    int lastX = -999, lastY = -999;
    for (int a = 0; a <= 180; a += 3) {
      float rad = a * PI / 180.0f;
      int x = cx + (int)roundf(rr * cosf(rad));
      int y = baseY - (int)roundf(rr * sinf(rad) * open);
      if (lastX != -999) sideLine(p, lastX, lastY, x, y, FACE_COLOR);
      lastX = x; lastY = y;
    }
  }
}

// ---------- expressions ----------
// Picked from the key fob (B scrolls, C confirms, A goes back to neutral). An expression
// stays until another one is picked. The face swaps to it in the middle of a blink.
// (the list of expressions is in Expressions.h)
const rgb24 HEART_COLOR = {255, 40, 110};     // love eyes
const rgb24 TEAR_COLOR  = {110, 180, 255};    // sad tear
Expr expr = EX_NEUTRAL;          // showing now
Expr exprTarget = EX_NEUTRAL;    // asked for (swaps in at the next blink)

// Is the eye pixel at (dx, dy) lit? dx = across (+ toward the cheek), dy = up from the eye's base.
bool eyeInside(Expr e, float dx, float dy, float t) {
  float dome = dx * dx + dy * dy;
  switch (e) {
    case EX_ANGRY:    return dy >= 0 && fabsf(dx) <= 10.5f && dome <= 121.0f && dy <= 6.0f + 0.35f * dx;   // wedge, low at the snout
    case EX_SAD:      return dy >= 0 && fabsf(dx) <= 10.5f && dome <= 121.0f && dy <= 6.0f - 0.35f * dx;   // wedge, low at the cheek
    case EX_SURPRISED: { float d = dx * dx + (dy - 6) * (dy - 6); return d >= 20.0f && d <= 56.0f; }   // wide ring
    case EX_LOVE: {
      float sc = 7.0f * (1.0f + 0.08f * sinf(t * 7.5f));                            // heartbeat pulse
      float X = dx / sc, Y = (dy - 5) / sc;
      float a = X * X + Y * Y - 1;
      return a * a * a - X * X * Y * Y * Y <= 0;
    }
    default:          return dy >= 0 && dome <= 110.25f;
  }
}

// Draw any expression's eye, squashed toward its base while blinking
void sideEyeShape(int p, int cx, int baseY, float open, Expr e, float t) {
  if (open < 0.08f) open = 0.08f;
  rgb24 c = (e == EX_LOVE) ? HEART_COLOR : FACE_COLOR;
  for (int yt = -4; yt <= 15; yt++) {
    float dy = yt / open;
    if (dy < -4 || dy > 15) continue;
    for (int dx = -13; dx <= 13; dx++)
      if (eyeInside(e, dx, dy, t)) sidePx(p, cx + dx, baseY - yt, c);
  }
}

// Sad: a tear drips from the outer corner every couple of seconds
void sideTear(int p, int x, float t) {
  float ph = fmodf(t, 2.6f) / 2.6f;
  if (ph > 0.55f) return;
  float k = ph / 0.55f;
  int y = 15 + (int)roundf(k * 4);
  float fade = k < 0.75f ? 1.0f : (1.0f - k) * 4;
  rgb24 c((uint8_t)(TEAR_COLOR.red * fade), (uint8_t)(TEAR_COLOR.green * fade), (uint8_t)(TEAR_COLOR.blue * fade));
  sidePx(p, x, y, c); sidePx(p, x, y + 1, c); sidePx(p, x - 1, y + 1, c); sidePx(p, x + 1, y + 1, c); sidePx(p, x, y + 2, c);
}

// Surprised: a small "O" mouth in the middle of the face (each side draws half of it)
void sideMouthO(int p, float open) {
  float ro = 4.5f + open * 2.5f, ri = ro - 2.0f;
  for (int y = 15; y < 32; y++)
    for (int x = 0; x < 9; x++) {
      float d = (x + 0.5f) * (x + 0.5f) + (y - 23) * (y - 23);
      if (d <= ro * ro && d >= ri * ri) sidePx(p, x, y, FACE_COLOR);
    }
}

// ---------- the face shape ----------
const int EYE_CX   = 42;
const int EYE_BASE = 14;
const int EYE_R    = 10;

const int MOUTH_N = 11;
const int mouthX[MOUTH_N] = { 0,  5, 10, 15, 20, 25, 30, 35, 40, 46, 52 };
const int mouthY[MOUTH_N] = {25, 22, 25, 22, 25, 22, 25, 22, 24, 21, 19 };

// ---------- animation state ----------
uint32_t nextBlinkAt = 0, blinkStart = 0;
bool     blinking = false;
int      blinksLeft = 1;   // blinks remaining in the current set (1 = single, 2 = double)

float    glanceCur = 0, glanceTarget = 0;
uint32_t nextGlanceAt = 0;

bool     happy = false, happyPending = false;
uint32_t nextHappyAt = 0, happyEndsAt = 0;

void startBlink(uint32_t now) {
  blinking = true;
  blinkStart = now;
}

float eyeOpenness(uint32_t now) {
  if (!blinking && now >= nextBlinkAt) startBlink(now);
  if (!blinking) return 1.0f;

  uint32_t t = now - blinkStart;
  if (t >= BLINK_DURATION) {
    blinking = false;
    blinksLeft--;
    if (blinksLeft > 0) {
      nextBlinkAt = now + 120;                          // quick second blink
    } else {
      // Schedule the next set, and decide now whether it's a single or a double.
      // A double never chains into another double.
      nextBlinkAt = now + random(BLINK_MIN_GAP, BLINK_MAX_GAP);
      blinksLeft = ((int)random(100) < DOUBLE_BLINK_PCT) ? 2 : 1;
    }
    return 1.0f;
  }
  float half = BLINK_DURATION / 2.0f;
  float phase = (t < half) ? (t / half) : ((BLINK_DURATION - t) / half);
  return 1.0f - phase;
}

void updateExpression(uint32_t now, float open) {
  if (exprTarget == expr) return;
  if (!blinking) startBlink(now);
  if (open < 0.25f) {
    expr = exprTarget;
    happy = false; happyPending = false;
    nextHappyAt = now + random(HAPPY_MIN_GAP, HAPPY_MAX_GAP);
  }
}

void updateHappy(uint32_t now, float open) {
  if (!ENABLE_HAPPY_SQUINT) return;
  if (expr != EX_NEUTRAL || exprTarget != EX_NEUTRAL) return;   // the random squint is only for the neutral face

  // Time to switch mood? Ask for a blink and swap while the eyes are shut.
  if (!happyPending && !happy && now >= nextHappyAt) {
    happyPending = true;
    if (!blinking) startBlink(now);
  }
  if (!happyPending && happy && now >= happyEndsAt) {
    happyPending = true;
    if (!blinking) startBlink(now);
  }
  if (happyPending && blinking && open < 0.25f) {
    happy = !happy;
    happyPending = false;
    if (happy) happyEndsAt = now + HAPPY_DURATION;
    else       nextHappyAt = now + random(HAPPY_MIN_GAP, HAPPY_MAX_GAP);
  }
}

void updateGlance(uint32_t now) {
  if (!ENABLE_GLANCE) return;
  if (now >= nextGlanceAt) {
    int pick = random(4);                      // look left, right, or back to center
    glanceTarget = (pick == 0) ? -GLANCE_PIXELS : (pick == 1) ? GLANCE_PIXELS : 0;
    nextGlanceAt = now + random(GLANCE_MIN_GAP, GLANCE_MAX_GAP);
  }
  glanceCur += (glanceTarget - glanceCur) * 0.15f;   // ease toward target
}

// ---------- microphone ----------
// A timer samples the mic 10,000 times a second in the background into a ring buffer.
// Talk mode reads the loudness of the last 20 ms; music mode runs an FFT on the
// last 25.6 ms to split the sound into frequency bands.
const int MIC_RATE = 10000;
const int RING     = 1024;                 // power of 2
volatile uint16_t micRing[RING];
volatile uint32_t micHead = 0;
IntervalTimer micTimer;

void micISR() {
  micRing[micHead & (RING - 1)] = analogRead(MIC_PIN);
  micHead++;
}

void micBegin() {
  analogReadResolution(10);
  analogReadAveraging(1);                  // fast reads, needed for 10 kHz sampling
  micTimer.begin(micISR, 1000000 / MIC_RATE);
}

void micLatest(float* dst, int n) {
  uint32_t h = micHead;
  for (int i = 0; i < n; i++) dst[i] = micRing[(h - n + i) & (RING - 1)];
}

enum Screen { SCREEN_FACE, SCREEN_SPECTRUM };
Screen screen = START_ON_SPECTRUM ? SCREEN_SPECTRUM : SCREEN_FACE;

// ----- talk mode -----
// How it decides you're talking (so breathing and room noise don't make the mouth twitch):
//   1. Voice filter: only sound between ~250 Hz and ~3 kHz counts. Breath rumble, hum and
//      hiss mostly fall outside that.
//   2. Smoothing: the loudness is smoothed so single spikes don't count.
//   3. Background: the room's noise level is learned and subtracted, like before.
//   4. Start/stop rules: talking starts only after the sound stays above the threshold for
//      TALK_START_MS, and stops only after it stays below half the threshold for TALK_HOLD_MS.
//      Between words the mouth closes, but it doesn't flicker on and off at the edge.
float micNoiseFloor = 0;
float mouthOpen = 0;          // 0 = closed, 1 = fully open
float micHudLevel = 0;        // loudness above the background, 0..1, for the HUD meter
bool  micFloorReady = false;
bool  talking = false;

float voiceLevel() {
  // Band-pass the last 40 ms (first half just lets the filter settle), then measure the last 20 ms
  static float buf[400];
  micLatest(buf, 400);
  const float aHP = 0.86f;    // high-pass ~250 Hz at 10 kHz
  const float aLP = 0.65f;    // low-pass  ~3 kHz  at 10 kHz
  float hp = 0, prevX = buf[0], lp = 0, lo = 1e9f, hi = -1e9f;
  for (int i = 0; i < 400; i++) {
    float x = buf[i];
    if (TALK_VOICE_FILTER) {
      hp = aHP * (hp + x - prevX); prevX = x;
      lp += (1.0f - aLP) * (hp - lp);
    } else lp = x;
    if (i >= 200) { if (lp < lo) lo = lp; if (lp > hi) hi = lp; }
  }
  return hi - lo;             // peak-to-peak of the voice band, same units as before
}

void talkUpdate() {
  static float env = 0;
  static uint32_t aboveSince = 0, belowSince = 0;
  uint32_t now = millis();

  float level = voiceLevel();
  env += (level - env) * (level > env ? 0.5f : 0.15f);     // smooth: rise fast, fall gently

  if (!micFloorReady) { micNoiseFloor = env; micFloorReady = true; }
  // Floor drops quickly when it gets quieter, rises very slowly when louder,
  // so talking doesn't get mistaken for background noise.
  micNoiseFloor += (env - micNoiseFloor) * (env < micNoiseFloor ? 0.05f : 0.002f);

  float over = env - micNoiseFloor;                        // how far above the background
  float hudTarget = constrain(over / (liveMicThreshold + MIC_FULL), 0.0f, 1.0f);
  micHudLevel += (hudTarget - micHudLevel) * 0.4f;

  // start / stop rules
  if (!talking) {
    if (over > liveMicThreshold && env > liveTalkGate) { if (!aboveSince) aboveSince = now; } else aboveSince = 0;
    if (aboveSince && now - aboveSince >= TALK_START_MS) { talking = true; belowSince = 0; }
  } else {
    if (over < liveMicThreshold * 0.5f || env < liveTalkGate * 0.7f) { if (!belowSince) belowSince = now; } else belowSince = 0;
    if (belowSince && now - belowSince >= TALK_HOLD_MS) { talking = false; aboveSince = 0; }
  }

  float target = talking ? constrain((over - liveMicThreshold * 0.5f) / MIC_FULL, 0.0f, 1.0f) : 0.0f;

  // Open fast, close a little slower so it reads like speech
  mouthOpen += (target - mouthOpen) * (target > mouthOpen ? 0.6f : 0.25f);
  if (mouthOpen < 0.02f) mouthOpen = 0;

  if (MIC_DEBUG) {
    Serial.print("level:");   Serial.print((int)env);
    Serial.print(" floor:");  Serial.print((int)micNoiseFloor);
    Serial.print(" thresh:"); Serial.print((int)(micNoiseFloor + liveMicThreshold));
    Serial.print(" gate:");   Serial.print((int)liveTalkGate);
    Serial.print(" talking:"); Serial.println(talking ? 100 : 0);
  }
}

// ----- spectrum analysis -----
const int FFT_N = 256;                     // 39 Hz per bin at 10 kHz
float fftRe[FFT_N], fftIm[FFT_N];
// Bars are 4 LEDs wide (3 lit + 1 gap) and only use the visible part of the panels
const int VIS_W  = PW - HIDE_OUTER_COLS - HIDE_INNER_COLS;       // visible columns per side
// Full width: each panel gets the same number of whole bars, so no bar is split by the gap
// between the panels. The frequency range (50 Hz to 4.5 kHz) is always spread over all of them.
const int BARS_PER_SIDE = min(SPECTRUM_BARS, (VIS_W + 1) / 4);
const int NBANDS = SPECTRUM_MIRRORED ? BARS_PER_SIDE : BARS_PER_SIDE * 2;
float bandLevel[SPECTRUM_BARS * 2];        // 0..1, smoothed, what gets drawn
float bandPeak[SPECTRUM_BARS * 2];         // falling peak caps
int   bandLo[SPECTRUM_BARS * 2], bandHi[SPECTRUM_BARS * 2];
float agcMax = 3.0f;                       // auto gain: recent loudest band (log scale)
float bandFloor[SPECTRUM_BARS * 2];        // each band's learned background level (log scale)
bool  bandFloorReady = false;
float bassAvg = 0;
float beatPulse = 0;                       // 1 on a beat, fades out
uint32_t lastBeat = 0;

void fft(float* re, float* im, int n) {
  for (int i = 1, j = 0; i < n; i++) {     // bit-reversal reorder
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
  }
  for (int len = 2; len <= n; len <<= 1) {
    float ang = -2 * PI / len;
    float wr = cosf(ang), wi = sinf(ang);
    for (int i = 0; i < n; i += len) {
      float cr = 1, ci = 0;
      for (int k = 0; k < len / 2; k++) {
        int a = i + k, b = i + k + len / 2;
        float xr = re[b] * cr - im[b] * ci, xi = re[b] * ci + im[b] * cr;
        re[b] = re[a] - xr; im[b] = im[a] - xi;
        re[a] += xr;        im[a] += xi;
        float ncr = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = ncr;
      }
    }
  }
}

void musicSetupBands() {
  // log-spaced bands from 50 Hz to 4.5 kHz
  float binHz = (float)MIC_RATE / FFT_N;
  int prev = 1;
  for (int i = 0; i < NBANDS; i++) {
    float fHi = 50.0f * powf(4500.0f / 50.0f, (float)(i + 1) / NBANDS);
    int hiBin = max(prev + 1, (int)(fHi / binHz + 0.5f));
    bandLo[i] = prev; bandHi[i] = hiBin;   // bins [lo, hi)
    prev = hiBin;
  }
}

void musicUpdate(uint32_t now) {
  micLatest(fftRe, FFT_N);
  float mean = 0;
  for (int i = 0; i < FFT_N; i++) mean += fftRe[i];
  mean /= FFT_N;
  for (int i = 0; i < FFT_N; i++) {
    float w = 0.5f - 0.5f * cosf(2 * PI * i / (FFT_N - 1));     // Hann window
    fftRe[i] = (fftRe[i] - mean) * w;
    fftIm[i] = 0;
  }
  fft(fftRe, fftIm, FFT_N);

  float loudest = 0, bass = 0;
  float v[SPECTRUM_BARS * 2];
  for (int b = 0; b < NBANDS; b++) {
    float m = 0;
    for (int k = bandLo[b]; k < bandHi[b]; k++) {
      float mag = sqrtf(fftRe[k] * fftRe[k] + fftIm[k] * fftIm[k]);
      if (mag > m) m = mag;
      if (k <= 4) bass += mag;              // ~40-160 Hz: kick drum / bass
    }
    v[b] = log10f(1 + m);
    if (v[b] > loudest) loudest = v[b];
  }

  // Each band learns its own background (room hum, the mic's hiss, breathing at rest):
  // it follows quiet quickly and loud only very slowly, so music doesn't get learned as
  // background, but steady noise does. Bands show only what rises above it.
  if (!bandFloorReady) { for (int b = 0; b < NBANDS; b++) bandFloor[b] = v[b]; bandFloorReady = true; }
  for (int b = 0; b < NBANDS; b++) {
    bandFloor[b] += (v[b] - bandFloor[b]) * (v[b] < bandFloor[b] ? 0.05f : 0.002f);
  }

  // auto gain: follow the loudest band up fast, let it fall slowly, but never so far that
  // background noise fills the screen after a loud sound ends
  agcMax = max(loudest, agcMax * 0.995f);
  agcMax = max(agcMax, MUSIC_NOISE_LOG + MUSIC_MIN_RANGE);
  for (int b = 0; b < NBANDS; b++) {
    float gate = max(MUSIC_NOISE_LOG, bandFloor[b] + MUSIC_FLOOR_MARGIN);
    float target = constrain((v[b] - gate) / (agcMax - MUSIC_NOISE_LOG), 0.0f, 1.0f);
    bandLevel[b] += (target - bandLevel[b]) * (target > bandLevel[b] ? 0.7f : 0.2f);
    bandPeak[b] = max(bandLevel[b], bandPeak[b] - PEAK_FALL);
  }

  // beat detection on the bass
  float bassFloor = max(bandFloor[0], bandFloor[1]);
  bool beat = bass > bassAvg * BEAT_SENSITIVITY && log10f(1 + bass) > max(MUSIC_NOISE_LOG + 1.0f, bassFloor + 1.0f)
              && now - lastBeat > BEAT_MIN_GAP_MS;
  bassAvg = bassAvg * 0.94f + bass * 0.06f;
  if (beat) { beatPulse = 1.0f; lastBeat = now; }
  beatPulse *= BEAT_DECAY;

  if (MIC_DEBUG) {
    Serial.print("bass:"); Serial.print(log10f(1 + bass));
    Serial.print(" loudest:"); Serial.print(loudest);
    Serial.print(" beat:"); Serial.println(beat ? 5 : 0);
  }
}

// Ask for an expression. It swaps in during the next blink (or right away coming back from music).
void setExpression(Expr e) {
  if (e == EX_MUSIC) { screen = SCREEN_SPECTRUM; mouthOpen = 0; return; }
  if (screen == SCREEN_SPECTRUM) { screen = SCREEN_FACE; mouthOpen = 0; expr = e; happy = false; happyPending = false; }
  exprTarget = e;
}

// ----- screen button -----
void showToast(const char* msg);   // in Remote.h: a short message on the chin OLED

void toggleScreen() {
  screen = (screen == SCREEN_FACE) ? SCREEN_SPECTRUM : SCREEN_FACE;
  mouthOpen = 0;
  showToast(screen == SCREEN_SPECTRUM ? "MUSIC" : "FACE");
}

void checkScreenButton(uint32_t now) {
  if (SCREEN_BUTTON_PIN < 0) return;
  static bool wasDown = false;
  static uint32_t lastToggle = 0;
  bool down = digitalRead(SCREEN_BUTTON_PIN) == LOW;
  if (down && !wasDown && now - lastToggle > 300) {
    toggleScreen();
    lastToggle = now;
  }
  wasDown = down;
}

// ----- spectrum screen -----
// Default: one spectrum across the whole face as people see it, bass on the left, highs
// on the right. With SPECTRUM_MIRRORED, each panel shows it mirrored, bass meeting at
// the snout. Bars fade orange -> light at the top, white peak caps drift down, and the
// whole display brightens a little on each beat.

// Light one column of the face counted from the viewer's left (0..127).
void frontPx(int fx, int y, rgb24 c) {
  if (fx < PW) sidePx(SPECTRUM_LEFT_PANEL, PW - 1 - fx, y, c);     // left half: snout at its right edge
  else         sidePx(1 - SPECTRUM_LEFT_PANEL, fx - PW, y, c);     // right half: snout at its left edge
}

rgb24 barColor(int y, float flash) {
  float f = (float)y / (PH - 2);                     // 0 at bottom, 1 at top
  rgb24 c((uint8_t)255, (uint8_t)(138 + 90 * f), (uint8_t)(150 * f * f));
  if (flash > 0.01f) c = rgb24(c.red, (uint8_t)(c.green + (255 - c.green) * flash), (uint8_t)(c.blue + (255 - c.blue) * flash));
  return c;
}

void drawSpectrumScreen() {
  const int barW = 4;                                // 3 lit + 1 gap
  float flash = beatPulse * BEAT_FLASH;
  float kick  = 1.0f + beatPulse * BEAT_KICK;        // bars jump on the beat
  const int visH = PH - HIDE_TOP_ROWS - HIDE_BOTTOM_ROWS;
  const int base = PH - 1 - HIDE_BOTTOM_ROWS;        // bottom visible row

  // background glow on the beat (sidePx skips the hidden margins by itself)
  float g = beatPulse * BEAT_GLOW;
  if (g > 0.02f) {
    rgb24 bg((uint8_t)(255 * g), (uint8_t)(70 * g), 0);
    for (int p = 0; p < 2; p++)
      for (int y = 0; y < PH; y++)
        for (int x = 0; x < PW; x++) sidePx(p, x, y, bg);
  }
  if (!SPECTRUM_MIRRORED) {
    // visible face from the viewer's left: skip the hidden cheek columns, and the hidden
    // snout columns where the two panels meet
    const int pad = VIS_W - (BARS_PER_SIDE * barW - 1);    // spare columns go to the outer (cheek) edges
    for (int i = 0; i < NBANDS; i++) {
      int h = min(visH - 1, (int)roundf(bandLevel[i] * kick * (visH - 2)));
      bool leftHalf = i < BARS_PER_SIDE;
      int j = leftHalf ? i : i - BARS_PER_SIDE;
      for (int k = 0; k < barW - 1; k++) {
        // left half: bars packed toward the snout; right half: mirror of that
        int fx = leftHalf ? HIDE_OUTER_COLS + pad + j * barW + k
                          : PW + HIDE_INNER_COLS + j * barW + k;
        for (int y = 0; y < h; y++) frontPx(fx, base - y, barColor(y * (PH - 2) / max(1, visH - 2), flash));
        int py = base - (int)roundf(bandPeak[i] * (visH - 2)) - 1;
        if (bandPeak[i] > 0.02f) frontPx(fx, py, rgb24(255, 255, 255));
      }
    }
    return;
  }
  for (int p = 0; p < 2; p++) {
    for (int i = 0; i < NBANDS; i++) {
      int h = min(visH - 1, (int)roundf(bandLevel[i] * kick * (visH - 2)));
      int x0 = HIDE_INNER_COLS + i * barW;            // packed from the snout out, spare columns at the cheek
      for (int y = 0; y < h; y++)
        for (int x = x0; x < x0 + barW - 1; x++) sidePx(p, x, base - y, barColor(y * (PH - 2) / max(1, visH - 2), flash));
      int py = base - (int)roundf(bandPeak[i] * (visH - 2)) - 1;
      if (bandPeak[i] > 0.02f)
        for (int x = x0; x < x0 + barW - 1; x++) sidePx(p, x, py, rgb24(255, 255, 255));
    }
  }
}

// ---------- draw one side ----------
void drawSideExpr(int p, float open, float t, Expr e);
void drawSide(int p, float open, float t) { drawSideExpr(p, open, t, expr); }

void drawSideExpr(int p, float open, float t, Expr e) {
  // Nose
  sideLine(p, 2, 3, 5, 6, FACE_COLOR);
  sideLine(p, 5, 6, 8, 3, FACE_COLOR);

  // Eye. The two sides are mirror images, so the glance offset is flipped
  // on one side: that way both eyes move the same direction on the face.
  float g = (p == 0) ? -glanceCur : glanceCur;
  int ex = EYE_CX + (int)roundf(g);
  if (e == EX_HAPPY || (e == EX_NEUTRAL && happy)) sideEyeHappy(p, ex, EYE_BASE, EYE_R, open);
  else if (e == EX_NEUTRAL)                        sideEyeDome(p, ex, EYE_BASE, EYE_R, open);
  else                                             sideEyeShape(p, ex, EYE_BASE, open, e, t);
  if (e == EX_SAD) sideTear(p, ex + 7, t);
  if (e == EX_SURPRISED) { sideMouthO(p, mouthOpen); return; }   // "O" mouth instead of the zigzag

  // Mouth: upper jaw with a traveling wave; when talking, a lower jaw drops open.
  // The opening is widest at the center of the face and narrows toward the outer end.
  int my[MOUTH_N];
  float waveAmt = 1.0f - mouthOpen;                     // calm the wave while talking
  for (int i = 0; i < MOUTH_N; i++) {
    float w = ENABLE_MOUTH_WAVE ? sinf(t * MOUTH_WAVE_SPEED - i * 0.9f) * MOUTH_WAVE_PIXELS * waveAmt : 0;
    my[i] = mouthY[i] + (int)roundf(w) - (int)roundf(mouthOpen * 1.5f);
  }
  for (int i = 0; i < MOUTH_N - 1; i++) {
    sideThickLine(p, mouthX[i], my[i], mouthX[i + 1], my[i + 1], FACE_COLOR);
  }

  if (mouthOpen > 0.05f) {
    int ly[MOUTH_N];
    for (int i = 0; i < MOUTH_N; i++) {
      float taper = 1.0f - 0.75f * i / (MOUTH_N - 1);
      // lower jaw: the zigzag flipped upside down (teeth points meet in diamonds),
      // joining the upper jaw at the outer corner
      int base = (i <= 7) ? (47 - mouthY[i]) : mouthY[i];
      ly[i] = base + (int)roundf(mouthOpen * MOUTH_OPEN_PX * taper);
      if (ly[i] > PH - 2) ly[i] = PH - 2;
    }
    // fill the inside of the mouth, column by column between the two jaws
    if (MOUTH_FILL > 0.01f) {
      rgb24 fc((uint8_t)(FACE_COLOR.red * MOUTH_FILL), (uint8_t)(FACE_COLOR.green * MOUTH_FILL), (uint8_t)(FACE_COLOR.blue * MOUTH_FILL));
      for (int i = 0; i < MOUTH_N - 1; i++) {
        for (int x = mouthX[i]; x < mouthX[i + 1]; x++) {
          float f = (float)(x - mouthX[i]) / (mouthX[i + 1] - mouthX[i]);
          int yu = (int)roundf(my[i] + (my[i + 1] - my[i]) * f) + 2;    // below the upper jaw line
          int yl = (int)roundf(ly[i] + (ly[i + 1] - ly[i]) * f);
          for (int y = yu; y < yl; y++) sidePx(p, x, y, fc);
        }
      }
    }
    for (int i = 0; i < MOUTH_N - 1; i++) {
      sideThickLine(p, mouthX[i], ly[i], mouthX[i + 1], ly[i + 1], FACE_COLOR);
    }
  }
}

// ---------- framebuffer to panels ----------
void clearFb() {
  for (int y = 0; y < kMatrixHeight; y++)
    for (int x = 0; x < kMatrixWidth; x++)
      fb[y][x] = BG_COLOR;
}

void show() {
  for (int y = 0; y < kMatrixHeight; y++)
    for (int x = 0; x < kMatrixWidth; x++)
      backgroundLayer.drawPixel(x, y, fb[y][x]);
  backgroundLayer.swapBuffers();
}

// Margin test: hidden margins red, a white outline around the visible area, dim inside.
void drawMarginTest() {
  for (int p = 0; p < 2; p++)
    for (int y = 0; y < PH; y++)
      for (int x = 0; x < PW; x++) {
        bool hid = sideHidden(x, y);
        bool edge = !hid && (sideHidden(x - 1, y) || sideHidden(x + 1, y) || sideHidden(x, y - 1) || sideHidden(x, y + 1)
                             || x == 0 || x == PW - 1 || y == 0 || y == PH - 1);
        sidePxRaw(p, x, y, hid ? rgb24(255, 0, 0) : edge ? rgb24(255, 255, 255) : rgb24(40, 18, 0));
      }
}

#include "Boot.h"   // Fennia boot sequence (turn it off with BOOT_ENABLED in Boot.h)
#include "HUD.h"    // chin OLED (turn it off with ENABLE_HUD in HUD.h)
#include "Remote.h" // 433MHz key fob + settings menu on the OLED (ENABLE_REMOTE in Remote.h)

void setup() {
  if (MIC_DEBUG) Serial.begin(115200);
  matrix.addLayer(&backgroundLayer);
  matrix.begin();
  settingsLoad();      // brightness, talk gate, etc. as last saved from the remote menu
  matrix.setBrightness((uint8_t)liveBrightness);
  randomSeed(micros());

  hudBegin();          // shows a splash on the chin OLED while the face boots
  runBoot();

  if (SCREEN_BUTTON_PIN >= 0) pinMode(SCREEN_BUTTON_PIN, INPUT_PULLUP);
  remoteBegin();
  musicSetupBands();
  if (ENABLE_MIC) micBegin();

  uint32_t now = millis();
  nextGlanceAt = now + 4000;
  nextHappyAt  = now + random(HAPPY_MIN_GAP, HAPPY_MAX_GAP);

  // Wake up with a quick double blink
  nextBlinkAt = now + 400;
  blinksLeft = 2;
}

void loop() {
  uint32_t now = millis();
  float t = now / 1000.0f;

  checkScreenButton(now);
  remoteUpdate(now);
  hudUpdate(now);

  if (MARGIN_TEST) { clearFb(); drawMarginTest(); show(); delay(50); return; }

  if (screen == SCREEN_SPECTRUM) {
    if (ENABLE_MIC) musicUpdate(now);
    faceDY = 0;
    clearFb();
    drawSpectrumScreen();
    show();
    delay(16);
    return;
  }

  if (ENABLE_MIC) talkUpdate();

  float open = eyeOpenness(now);
  updateExpression(now, open);
  updateHappy(now, open);
  updateGlance(now);

  faceDY = ENABLE_BOB ? (int)roundf(sinf(t * 2.0f * PI / BOB_PERIOD) * BOB_PIXELS) : 0;

  clearFb();
  drawSide(0, open, t);
  drawSide(1, open, t);
  show();

  delay(16);   // ~60 fps (the mic samples itself in the background)
}
