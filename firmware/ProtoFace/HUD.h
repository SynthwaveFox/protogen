// HUD.h: chin OLED for ProtoFace (0.96" SSD1306, 128x64, I2C)
//
// Wiring: VCC -> 3.3V, GND -> GND, SDA -> pin 18, SCL -> pin 19.
//
// The screen is drawn into a small buffer here, then sent to the OLED one strip
// (1/8 of the screen) per loop, so the I2C traffic never stalls the face animation.
// If no OLED is plugged in, the HUD switches itself off and the face runs as normal.
//
// Layout (the yellow/blue module has a yellow strip on top):
//   yellow strip: current expression (NEUTRAL / HAPPY / SAD / TALKING / MUSIC...) and uptime
//   left:         a live copy of one side of the face, pixel for pixel (the other side is its mirror)
//   right:        mic meter, panel brightness, Teensy chip temperature

#include <Wire.h>

// ======================== HUD SETTINGS ========================
const bool    ENABLE_HUD      = true;
const uint8_t HUD_ADDR        = 0x3C;   // most of these modules use 0x3C (some 0x3D)
const uint8_t HUD_CONTRAST    = 60;     // 0-255. Keep it low so it doesn't glare off the visor.
                                        // Starting value: "HUD BRIGHT" in the remote menu changes it live.
const bool    HUD_ROTATE180   = false;  // flip if it's mounted upside down
const uint32_t HUD_FRAME_MS   = 120;    // how often the HUD redraws (about 8 times a second)
// Which panel the HUD copies (0 = end of chain, 1 = Teensy panel). It's drawn the way
// someone facing you sees that side, with the center of the face at its right edge.
// Pick the one on YOUR right, so the HUD matches what people in front of you see on their left.
// The face is symmetric, so this only matters for glances.
const int     HUD_SIDE_PANEL  = 1;
// ==============================================================

static const uint8_t HUD_FONT[] = {   // 5x7, ASCII 32-126 (lowercase shows as uppercase)
  0x00, 0x00, 0x00, 0x00, 0x00,  // ' '
  0x00, 0x00, 0x5F, 0x00, 0x00,  // '!'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '"'
  0x14, 0x7F, 0x14, 0x7F, 0x14,  // '#'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '$'
  0x23, 0x13, 0x08, 0x64, 0x62,  // '%'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '&'
  0x00, 0x04, 0x03, 0x00, 0x00,  // "'"
  0x00, 0x1C, 0x22, 0x41, 0x00,  // '('
  0x00, 0x41, 0x22, 0x1C, 0x00,  // ')'
  0x14, 0x08, 0x3E, 0x08, 0x14,  // '*'
  0x08, 0x08, 0x3E, 0x08, 0x08,  // '+'
  0x02, 0x01, 0x51, 0x09, 0x06,  // ','
  0x08, 0x08, 0x08, 0x08, 0x08,  // '-'
  0x00, 0x60, 0x60, 0x00, 0x00,  // '.'
  0x20, 0x10, 0x08, 0x04, 0x02,  // '/'
  0x3E, 0x51, 0x49, 0x45, 0x3E,  // '0'
  0x00, 0x42, 0x7F, 0x40, 0x00,  // '1'
  0x42, 0x61, 0x51, 0x49, 0x46,  // '2'
  0x21, 0x41, 0x45, 0x4B, 0x31,  // '3'
  0x18, 0x14, 0x12, 0x7F, 0x10,  // '4'
  0x27, 0x45, 0x45, 0x45, 0x39,  // '5'
  0x3C, 0x4A, 0x49, 0x49, 0x30,  // '6'
  0x01, 0x71, 0x09, 0x05, 0x03,  // '7'
  0x36, 0x49, 0x49, 0x49, 0x36,  // '8'
  0x06, 0x49, 0x49, 0x29, 0x1E,  // '9'
  0x00, 0x00, 0x36, 0x00, 0x00,  // ':'
  0x02, 0x01, 0x51, 0x09, 0x06,  // ';'
  0x08, 0x14, 0x22, 0x41, 0x00,  // '<'
  0x14, 0x14, 0x14, 0x14, 0x14,  // '='
  0x00, 0x41, 0x22, 0x14, 0x08,  // '>'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '?'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '@'
  0x7E, 0x09, 0x09, 0x09, 0x7E,  // 'A'
  0x7F, 0x49, 0x49, 0x49, 0x36,  // 'B'
  0x3E, 0x41, 0x41, 0x41, 0x22,  // 'C'
  0x7F, 0x41, 0x41, 0x41, 0x3E,  // 'D'
  0x7F, 0x49, 0x49, 0x49, 0x41,  // 'E'
  0x7F, 0x09, 0x09, 0x09, 0x01,  // 'F'
  0x3E, 0x41, 0x49, 0x49, 0x7A,  // 'G'
  0x7F, 0x08, 0x08, 0x08, 0x7F,  // 'H'
  0x00, 0x41, 0x7F, 0x41, 0x00,  // 'I'
  0x20, 0x40, 0x41, 0x3F, 0x01,  // 'J'
  0x7F, 0x08, 0x14, 0x22, 0x41,  // 'K'
  0x7F, 0x40, 0x40, 0x40, 0x40,  // 'L'
  0x7F, 0x02, 0x0C, 0x02, 0x7F,  // 'M'
  0x7F, 0x02, 0x04, 0x08, 0x7F,  // 'N'
  0x3E, 0x41, 0x41, 0x41, 0x3E,  // 'O'
  0x7F, 0x09, 0x09, 0x09, 0x06,  // 'P'
  0x3E, 0x41, 0x51, 0x21, 0x5E,  // 'Q'
  0x7F, 0x09, 0x19, 0x29, 0x46,  // 'R'
  0x46, 0x49, 0x49, 0x49, 0x31,  // 'S'
  0x01, 0x01, 0x7F, 0x01, 0x01,  // 'T'
  0x3F, 0x40, 0x40, 0x40, 0x3F,  // 'U'
  0x1F, 0x20, 0x40, 0x20, 0x1F,  // 'V'
  0x3F, 0x40, 0x38, 0x40, 0x3F,  // 'W'
  0x63, 0x14, 0x08, 0x14, 0x63,  // 'X'
  0x03, 0x04, 0x78, 0x04, 0x03,  // 'Y'
  0x61, 0x51, 0x49, 0x45, 0x43,  // 'Z'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '['
  0x02, 0x01, 0x51, 0x09, 0x06,  // '\\'
  0x02, 0x01, 0x51, 0x09, 0x06,  // ']'
  0x04, 0x02, 0x01, 0x02, 0x04,  // '^'
  0x40, 0x40, 0x40, 0x40, 0x40,  // '_'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '`'
  0x7E, 0x09, 0x09, 0x09, 0x7E,  // 'a'
  0x7F, 0x49, 0x49, 0x49, 0x36,  // 'b'
  0x3E, 0x41, 0x41, 0x41, 0x22,  // 'c'
  0x7F, 0x41, 0x41, 0x41, 0x3E,  // 'd'
  0x7F, 0x49, 0x49, 0x49, 0x41,  // 'e'
  0x7F, 0x09, 0x09, 0x09, 0x01,  // 'f'
  0x3E, 0x41, 0x49, 0x49, 0x7A,  // 'g'
  0x7F, 0x08, 0x08, 0x08, 0x7F,  // 'h'
  0x00, 0x41, 0x7F, 0x41, 0x00,  // 'i'
  0x20, 0x40, 0x41, 0x3F, 0x01,  // 'j'
  0x7F, 0x08, 0x14, 0x22, 0x41,  // 'k'
  0x7F, 0x40, 0x40, 0x40, 0x40,  // 'l'
  0x7F, 0x02, 0x0C, 0x02, 0x7F,  // 'm'
  0x7F, 0x02, 0x04, 0x08, 0x7F,  // 'n'
  0x3E, 0x41, 0x41, 0x41, 0x3E,  // 'o'
  0x7F, 0x09, 0x09, 0x09, 0x06,  // 'p'
  0x3E, 0x41, 0x51, 0x21, 0x5E,  // 'q'
  0x7F, 0x09, 0x19, 0x29, 0x46,  // 'r'
  0x46, 0x49, 0x49, 0x49, 0x31,  // 's'
  0x01, 0x01, 0x7F, 0x01, 0x01,  // 't'
  0x3F, 0x40, 0x40, 0x40, 0x3F,  // 'u'
  0x1F, 0x20, 0x40, 0x20, 0x1F,  // 'v'
  0x3F, 0x40, 0x38, 0x40, 0x3F,  // 'w'
  0x63, 0x14, 0x08, 0x14, 0x63,  // 'x'
  0x03, 0x04, 0x78, 0x04, 0x03,  // 'y'
  0x61, 0x51, 0x49, 0x45, 0x43,  // 'z'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '{'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '|'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '}'
  0x02, 0x01, 0x51, 0x09, 0x06,  // '~'
};

uint8_t  hudBuf[8][128];      // SSD1306 layout: 8 strips ("pages") of 8 rows, 1 byte = 8 pixels tall
bool     hudOn = false;
int      hudPage = 8;         // next strip to send; 8 = frame finished
uint32_t hudLastFrame = 0;
float    liveHudContrast = HUD_CONTRAST;

// From Remote.h: the settings menu and short pop-up messages take over parts of the HUD
bool menuIsOpen();
void menuRender();
const char* toastText(uint32_t now);
bool pickerIsOpen();
void pickerRender(uint32_t now);
bool confirmRender(uint32_t now);

// ---------- drawing ----------
void hudClear() { memset(hudBuf, 0, sizeof hudBuf); }

void hudPixel(int x, int y, bool on = true) {
  if (x < 0 || y < 0 || x >= 128 || y >= 64) return;
  if (on) hudBuf[y >> 3][x] |=  (1 << (y & 7));
  else    hudBuf[y >> 3][x] &= ~(1 << (y & 7));
}

void hudFill(int x, int y, int w, int h, bool on = true) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) hudPixel(i, j, on);
}

void hudFrame(int x, int y, int w, int h) {
  hudFill(x, y, w, 1); hudFill(x, y + h - 1, w, 1);
  hudFill(x, y, 1, h); hudFill(x + w - 1, y, 1, h);
}

// Text at (x, y) = top-left. scale 1 = 5x7 letters, 2 = 10x14. Returns the x after the text.
int hudText(int x, int y, const char* s, int scale = 1, bool on = true) {
  for (; *s; s++) {
    int c = (uint8_t)*s;
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c < 32 || c > 126) c = '?';
    const uint8_t* g = &HUD_FONT[(c - 32) * 5];
    for (int col = 0; col < 5; col++)
      for (int row = 0; row < 7; row++)
        if (g[col] >> row & 1) hudFill(x + col * scale, y + row * scale, scale, scale, on);
    x += 6 * scale;
  }
  return x;
}

int hudTextWidth(const char* s, int scale = 1) { return (int)strlen(s) * 6 * scale - scale; }

// ---------- sending to the OLED ----------
void hudCmd(uint8_t c) {
  Wire.beginTransmission(HUD_ADDR);
  Wire.write(0x00);           // "commands follow"
  Wire.write(c);
  Wire.endTransmission();
}

// Send one 128-byte strip, in small chunks that fit any I2C buffer.
void hudSendPage(int page) {
  hudCmd(0x21); hudCmd(0); hudCmd(127);      // columns 0-127
  hudCmd(0x22); hudCmd(page); hudCmd(page);  // this strip only
  for (int i = 0; i < 128; i += 16) {
    Wire.beginTransmission(HUD_ADDR);
    Wire.write(0x40);         // "pixel data follows"
    Wire.write(&hudBuf[page][i], 16);
    Wire.endTransmission();
  }
}

void hudSendAll() { for (int p = 0; p < 8; p++) hudSendPage(p); }

bool hudPresent();
void hudInit();

void hudBegin() {
  if (!ENABLE_HUD) return;
  Wire.begin();                               // pins 18 (SDA) / 19 (SCL)
  Wire.setClock(400000);
  // The OLED needs a moment after power-up. Look for it a few times before giving up.
  bool found = false;
  for (int tries = 0; tries < 10 && !found; tries++) {
    delay(20);
    found = hudPresent();
  }
  if (!found) return;                         // no OLED yet: hudUpdate keeps checking for it
  hudInit();

  // Boot splash (the face boot animation blocks for a few seconds, so this shows meanwhile)
  hudClear();
  hudText((128 - hudTextWidth("FENNIA", 2)) / 2, 1, "FENNIA", 2);
  hudText((128 - hudTextWidth("PHOENIX MIZUKI")) / 2, 26, "PHOENIX MIZUKI");
  hudText((128 - hudTextWidth("BOOTING...")) / 2, 44, "BOOTING...");
  hudSendAll();
}

bool hudPresent() {
  Wire.beginTransmission(HUD_ADDR);
  return Wire.endTransmission() == 0;
}

// Set up the OLED (run when it's found, including if it's plugged in later)
void hudInit() {
  hudOn = true;
  hudPage = 8;
  const uint8_t init[] = {
    0xAE,                     // display off while setting up
    0xD5, 0x80,               // clock
    0xA8, 0x3F,               // 64 rows
    0xD3, 0x00,               // no offset
    0x40,                     // start line 0
    0x8D, 0x14,               // charge pump on (3.3V module)
    0x20, 0x00,               // horizontal addressing
    (uint8_t)(HUD_ROTATE180 ? 0xA0 : 0xA1),   // left/right
    (uint8_t)(HUD_ROTATE180 ? 0xC0 : 0xC8),   // up/down
    0xDA, 0x12,
    0x81, (uint8_t)liveHudContrast,
    0xD9, 0xF1,
    0xDB, 0x40,
    0xA4, 0xA6,               // show RAM, not inverted
    0x2E,                     // no scrolling
    0xAF                      // display on
  };
  for (uint8_t c : init) hudCmd(c);
}

void hudSetContrast(uint8_t v) {
  liveHudContrast = v;
  if (hudOn) { hudCmd(0x81); hudCmd(v); }
}

// Redraw on the next loop instead of waiting for the next frame (after a button press)
void hudRedrawSoon() { hudLastFrame = millis() - HUD_FRAME_MS; }

// ---------- what the HUD shows ----------
void hudDrawBar(int x, int y, int w, int h, float v) {   // outlined bar, filled to v (0..1)
  hudFrame(x, y, w, h);
  int fw = (int)roundf(constrain(v, 0.0f, 1.0f) * (w - 4));
  hudFill(x + 2, y + 2, fw, h - 4);
}

// The name shown in the yellow strip. Add new expressions here as they get added to the face.
const char* hudExpression() {
  if (screen == SCREEN_SPECTRUM) return "MUSIC";
  if (mouthOpen > 0.05f)         return "TALKING";
  if (expr != EX_NEUTRAL)        return EXPR_NAMES[expr];
  if (happy)                     return "HAPPY";
  return "NEUTRAL";
}

// Copy one panel into the HUD, 1 LED = 1 OLED pixel (64x32), as seen from the front:
// the center of the face (nose) at the right edge, the outer cheek at the left.
void hudDrawFaceCopy(int ox, int oy) {
  const int p = HUD_SIDE_PANEL;
  for (int ly = 0; ly < 32; ly++) {
    for (int lx = 0; lx < 64; lx++) {
      rgb24 c = fb[ly][p * 64 + lx];
      if (c.red + c.green + c.blue < 60) continue;         // dark LEDs stay off
      int x = lx, y = ly;
      if (PANEL_ROTATE180[p]) { x = 63 - x; y = 31 - y; }
      int sx = PANEL_MIRROR[p] ? 63 - x : x;               // 0 = center of the face
      hudPixel(ox + 63 - sx, oy + y);
    }
  }
}

void hudRender(uint32_t now) {
  hudClear();
  if (menuIsOpen())   { menuRender(); return; }
  if (pickerIsOpen()) { pickerRender(now); return; }
  if (confirmRender(now)) return;
  char s[24];

  // yellow strip: expression + uptime (or a remote message for a moment, like "BRIGHT 16%")
  const char* toast = toastText(now);
  if (toast) {
    int sc = hudTextWidth(toast, 2) <= 128 ? 2 : 1;
    hudText((128 - hudTextWidth(toast, sc)) / 2, sc == 2 ? 1 : 4, toast, sc);
  } else {
    hudText(0, 1, hudExpression(), 2);
  }
  uint32_t secs = now / 1000;
  if (secs < 3600) snprintf(s, sizeof s, "%lu:%02lu", (unsigned long)(secs / 60), (unsigned long)(secs % 60));
  else             snprintf(s, sizeof s, "%luH%02lu", (unsigned long)(secs / 3600), (unsigned long)(secs / 60 % 60));
  if (!toast) hudText(127 - hudTextWidth(s), 4, s);

  // left: one side of the face, live
  hudDrawFaceCopy(0, 24);

  // right column: big readouts
  const int cx = 70;
  // mic meter; the tick is where the mouth starts opening
  hudText(cx, 20, "MIC");
  if (ENABLE_MIC) {
    float lvl = (screen == SCREEN_SPECTRUM) ? bandLevel[0] : micHudLevel;
    hudFrame(cx, 30, 58, 8);
    hudFill(cx + 2, 32, (int)roundf(constrain(lvl, 0.0f, 1.0f) * 54), 4);
    int tick = cx + 2 + (int)roundf(liveMicThreshold / (liveMicThreshold + MIC_FULL) * 54);
    hudFill(tick, 28, 1, 2);
  } else {
    hudText(cx + 24, 20, "OFF");
  }
  snprintf(s, sizeof s, "BRT %d%%", (int)roundf(liveBrightness * 100 / 255));
  hudText(cx, 44, s);
  // Teensy chip temperature: a rough "how hot is it in here" gauge
  snprintf(s, sizeof s, "CPU %dC", (int)roundf(tempmonGetTemp()));
  hudText(cx, 55, s);
}

// Call once per loop. Sends one strip at a time; starts a new frame every HUD_FRAME_MS.
void hudUpdate(uint32_t now) {
  if (!ENABLE_HUD) return;
  // Not connected (or it got unplugged)? Look for it every 2 seconds, so plugging the
  // OLED in or reseating a wire brings it back without a reset.
  static uint32_t lastLook = 0;
  if (!hudOn) {
    if (now - lastLook < 2000) return;
    lastLook = now;
    if (hudPresent()) hudInit();
    return;
  }
  if (hudPage >= 8 && now - hudLastFrame >= HUD_FRAME_MS && !hudPresent()) {
    hudOn = false;                            // lost it: go back to looking
    lastLook = now;
    return;
  }
  if (hudPage >= 8) {
    if (now - hudLastFrame < HUD_FRAME_MS) return;
    hudLastFrame = now;
    hudRender(now);
    hudPage = 0;
  }
  hudSendPage(hudPage++);
}
