// Boot.h: Fennia boot sequence for ProtoFace
//
// Sequence (about 15 seconds):
//   1. CRT power-on: dot, line, white flash, fade
//   2. Terminal POST: typed BIOS-style status lines, memory count-up
//   3. Loader: PHOENIX MIZUKI progress bar with stalls and jumps
//   4. Synthwave grid + striped sun, then the Fennia hex logo draws in
//      (frame traces itself, fox dissolves in), FENNIA types out, a shine passes over
//   5. Glitch-out: row tears, noise, blocks, invert flashes
//   6. Face materializes behind a scan line, then blinks awake
//
// During boot both panels show the SAME screen, un-mirrored, so text reads
// correctly on each. If a panel's text reads backwards once it's mounted
// in the head, flip that panel's BOOT_MIRROR entry.
//
// Included from ProtoFace.ino after the face code, so it can use fb, show(),
// clearFb(), drawSide(), PANEL_ROTATE180 and the blink state.

#pragma once

#include "Logo.h"

// ======================== BOOT SETTINGS ========================
const bool BOOT_ENABLED    = true;
const bool BOOT_MIRROR[2]  = { false, false };

// Turn single stages on or off (numbers match the list at the top).
// Right now: CRT power-on, then the scan line revealing the face.
const bool BOOT_CRT         = true;    // 1. CRT power-on
const bool BOOT_TERMINAL    = false;   // 2. terminal POST
const bool BOOT_LOADER      = false;   // 3. PHOENIX MIZUKI loader bar
const bool BOOT_LOGO        = false;   // 4. synthwave grid + Fennia logo
const bool BOOT_GLITCH      = false;   // 5. glitch-out
const bool BOOT_MATERIALIZE = true;    // 6. face appears behind a scan line moving down
// ===============================================================

const rgb24 B_ORANGE = {255, 138, 0};
const rgb24 B_DIM    = {90, 40, 0};
const rgb24 B_DARK   = {35, 15, 0};
const rgb24 B_WHITE  = {255, 255, 255};
const rgb24 B_GRAY   = {140, 140, 140};
const rgb24 B_BLACK  = {0, 0, 0};
const rgb24 B_HOT    = {255, 210, 140};   // current terminal line

// How much the CRT scanline effect darkens every other row (1.0 = off)
const float SCANLINE_DIM = 0.8f;

// One 64x32 "screen" that gets copied to both panels
rgb24 scr[32][64];

// ---------------- color helpers ----------------
rgb24 scaleC(rgb24 c, float f) {
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  return rgb24((uint8_t)(c.red * f), (uint8_t)(c.green * f), (uint8_t)(c.blue * f));
}

rgb24 lerpC(rgb24 a, rgb24 b, float f) {
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  return rgb24((uint8_t)(a.red + (b.red - a.red) * f),
               (uint8_t)(a.green + (b.green - a.green) * f),
               (uint8_t)(a.blue + (b.blue - a.blue) * f));
}

bool isBlack(rgb24 c) { return (c.red | c.green | c.blue) == 0; }

float flick() { return 0.88f + random(0, 120) / 1000.0f; }   // CRT brightness wobble

float easeOutBack(float x) {
  const float c1 = 1.70158f, c3 = c1 + 1.0f;
  float t = x - 1.0f;
  return 1.0f + c3 * t * t * t + c1 * t * t;
}

// ---------------- screen drawing ----------------
void scrClear(rgb24 c) {
  for (int y = 0; y < 32; y++)
    for (int x = 0; x < 64; x++)
      scr[y][x] = c;
}

void scrPx(int x, int y, rgb24 c) {
  if (x < 0 || y < 0 || x >= 64 || y >= 32) return;
  scr[y][x] = c;
}

rgb24 scrGet(int x, int y) {
  if (x < 0 || y < 0 || x >= 64 || y >= 32) return B_BLACK;
  return scr[y][x];
}

void scrLine(int x0, int y0, int x1, int y1, rgb24 c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    scrPx(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void scrRect(int x0, int y0, int x1, int y1, rgb24 c) {
  scrLine(x0, y0, x1, y0, c);
  scrLine(x1, y0, x1, y1, c);
  scrLine(x1, y1, x0, y1, c);
  scrLine(x0, y1, x0, y0, c);
}

void scrFillRect(int x0, int y0, int x1, int y1, rgb24 c) {
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++)
      scrPx(x, y, c);
}

void scrFillEllipse(float cx, float cy, float rx, float ry, rgb24 c) {
  if (rx <= 0 || ry <= 0) return;
  for (int y = (int)floorf(cy - ry); y <= (int)ceilf(cy + ry); y++) {
    for (int x = (int)floorf(cx - rx); x <= (int)ceilf(cx + rx); x++) {
      float nx = (x - cx) / rx, ny = (y - cy) / ry;
      if (nx * nx + ny * ny <= 1.0f) scrPx(x, y, c);
    }
  }
}

void scrShiftRow(int y, int off) {
  if (y < 0 || y >= 32) return;
  rgb24 tmp[64];
  for (int x = 0; x < 64; x++) tmp[x] = scr[y][x];
  for (int x = 0; x < 64; x++) scr[y][x] = tmp[((x - off) % 64 + 64) % 64];
}

// ---------------- 3x5 font ----------------
// Each glyph is 5 rows of 3 pixels, written as 15 characters.
const char FONT_CHARS[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.:/-%>_[]!=#+";
const char* const FONT_BITS[] = {
  "000000000000000", // space
  "111101101101111", // 0
  "010110010010111", // 1
  "111001111100111", // 2
  "111001111001111", // 3
  "101101111001001", // 4
  "111100111001111", // 5
  "111100111101111", // 6
  "111001010010010", // 7
  "111101111101111", // 8
  "111101111001111", // 9
  "010101111101101", // A
  "110101110101110", // B
  "011100100100011", // C
  "110101101101110", // D
  "111100110100111", // E
  "111100110100100", // F
  "011100101101011", // G
  "101101111101101", // H
  "111010010010111", // I
  "001001001101010", // J
  "101101110101101", // K
  "100100100100111", // L
  "101111111101101", // M
  "110101101101101", // N
  "010101101101010", // O
  "110101110100100", // P
  "010101101110011", // Q
  "110101110101101", // R
  "011100010001110", // S
  "111010010010010", // T
  "101101101101111", // U
  "101101101101010", // V
  "101101111111101", // W
  "101101010101101", // X
  "101101010010010", // Y
  "111001010100111", // Z
  "000000000000010", // .
  "000010000010000", // :
  "001001010100100", // /
  "000000111000000", // -
  "101001010100101", // %
  "100010001010100", // >
  "000000000000111", // _
  "110100100100110", // [
  "011001001001011", // ]
  "010010010000010", // !
  "000111000111000", // =
  "101111101111101", // #
  "000010111010000", // +
};

void scrChar(int x, int y, char ch, rgb24 c) {
  if (ch >= 'a' && ch <= 'z') ch -= 32;
  const char* p = strchr(FONT_CHARS, ch);
  if (!p) return;
  const char* bits = FONT_BITS[p - FONT_CHARS];
  for (int r = 0; r < 5; r++)
    for (int col = 0; col < 3; col++)
      if (bits[r * 3 + col] == '1') scrPx(x + col, y + r, c);
}

int scrText(int x, int y, const char* s, rgb24 c) {
  int n = 0;
  for (; s[n]; n++) scrChar(x + n * 4, y, s[n], c);
  return n * 4;
}

// ---------------- screen to panels ----------------
void bootBlit(float bright, bool scanlines) {
  for (int p = 0; p < 2; p++) {
    for (int y = 0; y < 32; y++) {
      float f = bright * ((scanlines && (y & 1)) ? SCANLINE_DIM : 1.0f);
      for (int x = 0; x < 64; x++) {
        int lx = BOOT_MIRROR[p] ? 63 - x : x;
        int ly = y;
        if (PANEL_ROTATE180[p]) { lx = 63 - lx; ly = 31 - ly; }
        fb[ly][p * 64 + lx] = scaleC(scr[y][x], f);
      }
    }
  }
  show();
}

// =================== STAGE 1: CRT power-on ===================
void bootCRT() {
  uint32_t s = millis(), t;
  while ((t = millis() - s) < 950) {
    scrClear(B_BLACK);
    if (t < 150) {
      float f = t / 150.0f;
      scrFillEllipse(32, 16, 0.6f + f * 1.6f, 0.6f + f * 1.6f, B_WHITE);
    } else if (t < 420) {
      float f = (t - 150) / 270.0f;
      int w = (int)(f * f * 33);
      scrLine(32 - w, 16, 31 + w, 16, B_WHITE);
      scrLine(32 - w, 15, 31 + w, 15, B_DIM);
      scrLine(32 - w, 17, 31 + w, 17, B_DIM);
    } else if (t < 620) {
      float f = (t - 420) / 200.0f;
      int h = (int)(f * f * 17);
      scrFillRect(0, 16 - h, 63, 15 + h, rgb24(255, 220, 170));
      scrLine(0, 16 - h, 63, 16 - h, B_WHITE);
      scrLine(0, 15 + h, 63, 15 + h, B_WHITE);
    } else {
      float f = 1.0f - (t - 620) / 330.0f;
      scrClear(lerpC(B_BLACK, lerpC(B_ORANGE, B_WHITE, f), f));
    }
    bootBlit(1.0f, false);
    delay(16);
  }
  scrClear(B_BLACK);
  bootBlit(1.0f, false);
  delay(350);
}

// =================== STAGE 2: terminal POST ===================
char term[5][17];
int  termCount = 0;

void termRender(bool cursorOn) {
  scrClear(B_BLACK);
  for (int i = 0; i < termCount; i++) {
    bool cur = (i == termCount - 1);
    int y = 1 + i * 6;
    int w = scrText(1, y, term[i], cur ? B_HOT : B_ORANGE);
    if (cur && cursorOn) scrFillRect(1 + w, y, 3 + w, y + 4, B_HOT);
  }
}

void termWait(uint32_t ms) {
  uint32_t s = millis();
  do {
    termRender(((millis() / 250) & 1) == 0);
    bootBlit(flick(), true);
    delay(16);
  } while (millis() - s < ms);
}

void termNewLine() {
  if (termCount == 5) {
    for (int i = 0; i < 4; i++) memcpy(term[i], term[i + 1], 17);
    termCount = 4;
  }
  term[termCount][0] = 0;
  termCount++;
}

void termSet(const char* s) {
  strncpy(term[termCount - 1], s, 16);
  term[termCount - 1][16] = 0;
}

void termType(const char* s, uint32_t charMs) {
  for (int i = 0; s[i]; i++) {
    char* line = term[termCount - 1];
    int L = strlen(line);
    if (L < 16) { line[L] = s[i]; line[L + 1] = 0; }
    termWait(charMs + random(0, charMs / 2 + 1));
  }
}

void termLine(const char* s, uint32_t charMs) {
  termNewLine();
  termType(s, charMs);
}

void bootTerminal() {
  termCount = 0;
  termNewLine();
  termWait(600);

  termType("FENNIA BIOS 2.6", 35);
  termWait(300);

  termLine("CPU IMXRT 600MHZ", 14);
  termWait(150);

  termNewLine();
  char buf[20];
  for (int m = 0; m <= 1024; m += 32) {
    snprintf(buf, sizeof(buf), "MEM %04dK", m);
    termSet(buf);
    termWait(18);
  }
  termSet("MEM 1024K OK");
  termWait(250);

  termLine("HUB75 BUS", 18);
  termType("...", 160);
  termType("OK", 20);
  termWait(150);

  termLine("PANEL 0 64X32 OK", 10);
  termWait(120);
  termLine("PANEL 1 64X32 OK", 10);
  termWait(120);

  termLine("OPTICS CAL", 18);
  termType("..", 200);
  termType("OK", 20);
  termWait(200);

  termLine("> LOAD PHOENIX", 40);
  termWait(500);
}

// =================== STAGE 3: loader ===================
void bootProgress() {
  float pct = 0;
  uint32_t stallUntil = 0;
  char buf[20];

  while (true) {
    uint32_t now = millis();
    if (pct < 100 && now >= stallUntil) {
      pct += random(1, 6) * 0.55f;
      if (random(100) < 5) stallUntil = now + random(150, 500);
      if (pct > 100) pct = 100;
    }

    scrClear(B_BLACK);
    scrText(4, 2, "PHOENIX MIZUKI", B_ORANGE);
    scrRect(3, 11, 60, 19, B_DIM);
    int fillW = (int)(54 * pct / 100.0f);
    for (int x = 0; x < fillW; x += 3) {
      bool leading = (x + 3 >= fillW) && pct < 100;
      scrFillRect(5 + x, 13, 6 + x, 17, leading ? B_WHITE : B_ORANGE);
    }
    snprintf(buf, sizeof(buf), "LOADING %03d%%", (int)pct);
    scrText(8, 24, buf, B_ORANGE);
    bootBlit(flick(), true);
    delay(16);

    if (pct >= 100) break;
  }

  // "LOAD COMPLETE" blinks a few times
  for (int i = 0; i < 6; i++) {
    scrFillRect(0, 22, 63, 31, B_BLACK);
    if (i % 2 == 0) scrText(6, 24, "LOAD COMPLETE", B_WHITE);
    for (int f = 0; f < 8; f++) { bootBlit(flick(), true); delay(16); }
  }
}

// =================== STAGE 4: grid, sun, emblem ===================
const int HORIZON = 22;

void drawGrid(float phase) {
  for (int i = -7; i <= 7; i++)
    scrLine(32 + i * 3, HORIZON, 32 + i * 14, 31, B_DIM);
  for (int k = 1; k <= 9; k++) {
    float z = k - phase;
    if (z <= 0.3f) continue;
    int y = HORIZON + (int)((31 - HORIZON) / z + 0.5f);
    if (y > 31 || y <= HORIZON) continue;
    scrLine(0, y, 63, y, B_DIM);
  }
  scrLine(0, HORIZON, 63, HORIZON, B_ORANGE);
}

// Synthwave sun: striped dome sitting on the horizon. sink moves it down.
void drawSun(int cx, int r, int sink) {
  for (int dy = 0; dy <= r; dy++) {
    if (dy == 1 || dy == 3 || dy == 6) continue;     // stripes
    int y = HORIZON - 1 - dy + sink;
    if (y >= HORIZON || y < 0) continue;
    float rf = r + 0.5f;                              // rounds off the top
    int w = (int)(sqrtf(rf * rf - dy * dy) + 0.5f);
    float f = (float)dy / r;
    scrLine(cx - w, y, cx + w, y, rgb24(255, (uint8_t)(110 + 120 * f), (uint8_t)(70 * f)));
  }
}

// Fennia hex fox logo (pixel art in Logo.h)
//   sweep  0-1: hex frame draws itself clockwise from the top
//   reveal 0-1: fox dissolves in, each pixel flashing white as it appears
//   shine:      diagonal glint position, or < -40 for none
uint32_t logoHash(int x, int y) {
  uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u;
  h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
  return h % 1000;
}

void drawLogo(int ox, int oy, float sweep, float reveal, float shine) {
  const float cx = (LOGO_W - 1) / 2.0f, cy = (LOGO_H - 1) / 2.0f;
  const rgb24 LOGO_COLORS[7] = {
    B_BLACK, B_ORANGE, B_BLACK, B_ORANGE,
    rgb24(255, 200, 110), B_WHITE, rgb24(130, 130, 130)
  };

  for (int y = 0; y < LOGO_H; y++) {
    for (int x = 0; x < LOGO_W; x++) {
      uint8_t v = LOGO[y][x];
      if (v == 0 || sweep <= 0) continue;              // transparent, or not started
      int px = ox + x, py = oy + y;

      if (v == 1) {                                    // hex frame
        float ang = atan2f(x - cx, -(y - cy));         // 0 at top, clockwise
        if (ang < 0) ang += 2 * PI;
        float lim = sweep * 2 * PI;
        if (ang <= lim) scrPx(px, py, (lim - ang < 0.35f && sweep < 1.0f) ? B_WHITE : B_ORANGE);
        continue;
      }

      scrPx(px, py, B_BLACK);                          // hex interior blocks the grid
      if (v == 2) continue;
      float h = logoHash(x, y) / 1000.0f;
      if (h < reveal) scrPx(px, py, (reveal - h < 0.12f && reveal < 1.0f) ? B_WHITE : LOGO_COLORS[v]);
    }
  }

  if (shine > -40) {
    for (int y = 0; y < LOGO_H; y++)
      for (int x = 0; x < LOGO_W; x++) {
        if (LOGO[y][x] < 1) continue;
        float band = fabsf((x - cx) + (y - cy) - shine);
        if (band < 1.6f && !isBlack(scrGet(ox + x, oy + y))) scrPx(ox + x, oy + y, B_WHITE);
      }
  }
}

// The whole emblem scene at time t (ms since the scene started)
void drawEmblemScene(uint32_t t) {
  scrClear(B_BLACK);
  float phase = fmodf(t / 450.0f, 1.0f);

  // Sun rises over the first 800 ms, sinks again from 1400 ms
  int sink;
  if (t < 800)       sink = (int)(10 * (1.0f - t / 800.0f));
  else if (t < 1400) sink = 0;
  else               sink = min(12, (int)((t - 1400) / 50));
  drawSun(32, 9, sink);
  drawGrid(phase);

  if (t < 1400) return;

  float sweep = min(1.0f, (t - 1400) / 550.0f);
  float reveal = 0;
  if (t > 1900) reveal = min(1.0f, (t - 1900) / 600.0f);
  float shine = -50;
  if (t > 3000 && t < 3500) shine = -32 + 64 * ((t - 3000) / 500.0f);
  drawLogo(0, 0, sweep, reveal, shine);

  if (t > 2400) {
    const char* word = "FENNIA";
    int n = min(6, (int)((t - 2400) / 70) + 1);
    char buf[8];
    strncpy(buf, word, n);
    buf[n] = 0;
    scrFillRect(31, 3, 57, 19, B_BLACK);             // keep text off the grid lines
    scrText(32, 5, buf, B_ORANGE);
    int ul = min(23, (int)((t - 2400) / 20));
    scrLine(32, 11, 32 + ul, 11, B_ORANGE);
    if (t > 2900 && ((t / 300) % 2 == 0 || t > 3500)) scrText(32, 14, "ONLINE", B_WHITE);
  }
}

void bootGridScene() {
  uint32_t s = millis(), t;
  while ((t = millis() - s) < 3800) {
    drawEmblemScene(t);
    bootBlit(flick(), true);
    delay(16);
  }
}

// =================== STAGE 5: glitch-out ===================
void bootGlitch() {
  uint32_t s = millis(), t;
  while ((t = millis() - s) < 750) {
    float k = t / 750.0f;
    drawEmblemScene(3800 + t);

    int rows = (int)(k * 14);
    for (int i = 0; i < rows; i++) {
      int y = random(32);
      int off = random(-12, 13);
      scrShiftRow(y, off);
      if (random(100) < 40) scrShiftRow(y + 1, off);
    }
    if (random(100) < k * 70) {
      int bx = random(64), by = random(32);
      scrFillRect(bx, by, bx + random(3, 16), by + random(0, 3), random(2) ? B_WHITE : B_ORANGE);
    }
    for (int i = 0; i < (int)(k * 90); i++)
      scrPx(random(64), random(32), random(3) == 0 ? B_WHITE : B_DIM);
    if (random(100) < k * 18) {
      for (int y = 0; y < 32; y++)
        for (int x = 0; x < 64; x++)
          scr[y][x] = isBlack(scr[y][x]) ? B_DIM : B_BLACK;
    }
    bootBlit(flick(), true);
    delay(16);
  }
  scrClear(B_BLACK);
  bootBlit(1.0f, false);
  delay(180);
}

// =================== STAGE 6: face materializes ===================
void bootMaterialize() {
  uint32_t s = millis(), t;
  const uint32_t DUR = 850;
  while ((t = millis() - s) < DUR + 150) {
    float sweepY = (t / (float)DUR) * 36.0f - 2.0f;

    clearFb();
    drawSide(0, 1.0f, millis() / 1000.0f);
    drawSide(1, 1.0f, millis() / 1000.0f);

    for (int p = 0; p < 2; p++) {
      for (int y = 0; y < 32; y++) {
        int localY = PANEL_ROTATE180[p] ? 31 - y : y;
        for (int x = 0; x < 64; x++) {
          rgb24& c = fb[y][p * 64 + x];
          float d = sweepY - localY;                // rows above the scan line are positive
          if (d < 0) {
            c = B_BLACK;                            // not revealed yet
          } else if (d < 1.0f) {
            c = isBlack(c) ? (random(100) < 20 ? B_DIM : B_DARK) : B_WHITE;   // scan line
          } else if (d < 5.0f && !isBlack(c)) {
            c = lerpC(B_WHITE, c, (d - 1.0f) / 4.0f);                         // cooling trail
          }
        }
      }
    }
    show();
    delay(16);
  }
}

// =================== run it all ===================
void runBoot() {
  if (!BOOT_ENABLED) return;
  if (BOOT_CRT)         bootCRT();
  if (BOOT_TERMINAL)    bootTerminal();
  if (BOOT_LOADER)      bootProgress();
  if (BOOT_LOGO)        bootGridScene();
  if (BOOT_GLITCH)      bootGlitch();
  if (BOOT_MATERIALIZE) bootMaterialize();
}
