// Remote.h: 433MHz key fob (QIACHIP RX480-E receiver) + a settings menu on the chin OLED
//
// Wiring (receiver -> Teensy): +V -> 3V, GND -> GND, D0 -> 0, D1 -> 1, D2 -> 4, D3 -> 5.
// VT is not needed. Set the receiver to momentary mode: an output is HIGH while its fob
// button is held. Run RemoteTest first to see which output each fob button lands on, then
// put the pins in REMOTE_PINS in A, B, C, D order.
//
// Normal use:
//   A        back to the normal (neutral) face, also from music mode
//   B        expression picker: each press shows the next one on the OLED (with a preview)
//   C (tap)  confirm: the face switches to the picked expression (it stays until changed)
//   C (hold) open the settings menu
//   D        brightness: low -> medium -> high -> low
// The picker closes by itself after a few seconds without a press, changing nothing.
// In the menu:
//   A / B    move up / down
//   C / D    raise / lower the value (hold to keep going)
//   Leave it alone for a few seconds (or pick EXIT) and it saves and closes.
//
// Settings changed with the remote are saved in the Teensy's EEPROM and come back after
// a power cycle. Changing one of the starting values in the code (BRIGHTNESS, TALK_GATE,
// MIC_THRESHOLD, HUD_CONTRAST) and uploading again uses the new code value instead.

#include <EEPROM.h>
#define PROTOFACE_REMOTE 1

// ======================== REMOTE SETTINGS ========================
const bool     ENABLE_REMOTE       = true;
const int      REMOTE_PINS[4]      = { 5, 1, 4, 0 };   // fob A, B, C, D -> Teensy pins (A=D3, B=D1, C=D2, D=D0)
const bool     REMOTE_DEBUG        = false;            // true = print button presses to Serial
const uint32_t REMOTE_DEBOUNCE_MS  = 25;               // ignore blips shorter than this
const uint32_t REMOTE_HOLD_MS      = 600;              // how long C is held to open the menu
const uint32_t REMOTE_REPEAT_DELAY = 400;              // in the menu: hold this long before repeating
const uint32_t REMOTE_REPEAT_MS    = 110;              // then repeat this often
const uint32_t MENU_TIMEOUT_MS     = 5000;             // no presses for this long: save and close
const uint32_t PICKER_TIMEOUT_MS   = 6000;             // expression picker closes (no change) after this
const uint8_t  BRIGHT_STEPS[]      = { 20, 40, 80 };   // button D cycles through these (0-255)
// =================================================================

// ---------- settings that the menu can change ----------
enum MenuKind : uint8_t { MK_VALUE, MK_PERCENT, MK_SCREEN, MK_DEFAULTS, MK_EXIT };

struct MenuItem {
  const char* name;
  MenuKind kind;
  float* v;          // the live value (nullptr for actions)
  float def, lo, hi, step;
};

MenuItem MENU[] = {
  { "SCREEN",     MK_SCREEN,   nullptr,           0, 0, 0, 0 },
  { "BRIGHT",     MK_PERCENT,  &liveBrightness,   BRIGHTNESS,    5, 255, 5 },
  { "TALK GATE",  MK_VALUE,    &liveTalkGate,     TALK_GATE,     0, 1000, 10 },
  { "MIC THRESH", MK_VALUE,    &liveMicThreshold, MIC_THRESHOLD, 4, 200, 2 },
  { "HUD BRIGHT", MK_PERCENT,  &liveHudContrast,  HUD_CONTRAST,  0, 255, 10 },
  { "DEFAULTS",   MK_DEFAULTS, nullptr,           0, 0, 0, 0 },
  { "EXIT",       MK_EXIT,     nullptr,           0, 0, 0, 0 },
};
const int MENU_N = sizeof(MENU) / sizeof(MENU[0]);

// Push a changed value out to the hardware
void settingApply(float* v) {
  if (v == &liveBrightness)  matrix.setBrightness((uint8_t)liveBrightness);
  if (v == &liveHudContrast) hudSetContrast((uint8_t)liveHudContrast);
}

// ---------- saving (EEPROM) ----------
// Each value is saved next to the code's starting value it came from. If the code's value
// has changed since (you edited it and uploaded), the code wins.
const uint32_t SETTINGS_MAGIC = 0xFE11A002;
const int      SETTINGS_ADDR  = 0;
const int      SETTINGS_MAX   = 8;
struct SavedSettings {
  uint32_t magic;
  float val[SETTINGS_MAX];
  float def[SETTINGS_MAX];
};

void settingsLoad() {
  SavedSettings s;
  EEPROM.get(SETTINGS_ADDR, s);
  if (s.magic != SETTINGS_MAGIC) return;               // nothing saved yet: use the code's values
  int k = 0;
  for (int i = 0; i < MENU_N && k < SETTINGS_MAX; i++) {
    MenuItem& m = MENU[i];
    if (!m.v) continue;
    float v = s.val[k], d = s.def[k];
    k++;
    if (d != m.def) continue;                          // starting value changed in the code: keep the code's
    if (!(v >= m.lo && v <= m.hi)) continue;           // garbage (also catches NaN)
    *m.v = v;
  }
}

void settingsSave() {
  SavedSettings s;
  memset(&s, 0, sizeof s);
  s.magic = SETTINGS_MAGIC;
  int k = 0;
  for (int i = 0; i < MENU_N && k < SETTINGS_MAX; i++) {
    if (!MENU[i].v) continue;
    s.val[k] = *MENU[i].v;
    s.def[k] = MENU[i].def;
    k++;
  }
  EEPROM.put(SETTINGS_ADDR, s);                        // only rewrites bytes that changed
  if (REMOTE_DEBUG) Serial.println("settings saved");
}

uint32_t saveAt = 0;                                   // save a few seconds after a quick change
void saveSoon(uint32_t now) { saveAt = now + 3000; if (!saveAt) saveAt = 1; }

// ---------- pop-up messages ----------
char     toastMsg[24];
uint32_t toastUntil = 0;

void showToast(const char* msg) {
  strncpy(toastMsg, msg, sizeof toastMsg - 1);
  toastMsg[sizeof toastMsg - 1] = 0;
  toastUntil = millis() + 1500;
  hudRedrawSoon();
}

const char* toastText(uint32_t now) {
  return (toastUntil && (int32_t)(toastUntil - now) > 0) ? toastMsg : nullptr;
}

// ---------- "expression set" splash ----------
// After picking an expression, the whole OLED lights up with a check mark and the name
// for a moment, so it's obvious from inside the head that the change went through.
const uint32_t CONFIRM_MS = 1300;
char     confirmMsg[16];
uint32_t confirmUntil = 0;

void showConfirm(const char* name) {
  strncpy(confirmMsg, name, sizeof confirmMsg - 1);
  confirmMsg[sizeof confirmMsg - 1] = 0;
  confirmUntil = millis() + CONFIRM_MS;
  toastUntil = 0;
  hudRedrawSoon();
}

bool confirmRender(uint32_t now) {
  if (!confirmUntil || (int32_t)(confirmUntil - now) <= 0) return false;
  hudFill(0, 0, 128, 64);                               // all lit, drawn in "dark" on top
  for (int k = 0; k < 3; k++) {                         // check mark in the top strip
    for (int i = 0; i <= 5; i++)  hudPixel(52 + i, 7 + i + k - 1, false);
    for (int i = 0; i <= 12; i++) hudPixel(57 + i, 12 - i + k - 1, false);
  }
  hudText((128 - hudTextWidth(confirmMsg, 2)) / 2, 25, confirmMsg, 2, false);
  hudText((128 - hudTextWidth("EXPRESSION SET")) / 2, 49, "EXPRESSION SET", 1, false);
  return true;
}

// ---------- the menu ----------
bool     menuOpen = false;
bool     pickerOpen = false;                            // expression picker (below)
int      menuSel = 1;
int      menuTop = 0;
uint32_t menuLastInput = 0;

bool menuIsOpen() { return menuOpen; }

void menuValueText(const MenuItem& m, char* out, int n) {
  switch (m.kind) {
    case MK_SCREEN:   snprintf(out, n, "%s", screen == SCREEN_SPECTRUM ? "MUSIC" : "FACE"); break;
    case MK_PERCENT:  snprintf(out, n, "%d%%", (int)roundf(*m.v * 100 / 255)); break;
    case MK_VALUE:    snprintf(out, n, "%d", (int)roundf(*m.v)); break;
    default:          out[0] = 0; break;
  }
}

void menuOpenNow(uint32_t now) {
  menuOpen = true;
  confirmUntil = 0;
  pickerOpen = false;
  menuLastInput = now;
  toastUntil = 0;
  hudRedrawSoon();
}

void fobIgnoreHeld();

void menuClose() {
  menuOpen = false;
  fobIgnoreHeld();                                     // a button still held from EXIT does nothing more
  settingsSave();
  saveAt = 0;
  showToast("SAVED");
}

void menuMove(int d) {
  menuSel = (menuSel + d + MENU_N) % MENU_N;
}

// dir = +1 (C) or -1 (D). first = a fresh press (not a hold repeat).
void menuAdjust(int dir, bool first) {
  MenuItem& m = MENU[menuSel];
  switch (m.kind) {
    case MK_SCREEN:
      if (first) toggleScreen();
      toastUntil = 0;
      break;
    case MK_DEFAULTS:
      if (!first) break;
      for (int i = 0; i < MENU_N; i++)
        if (MENU[i].v) { *MENU[i].v = MENU[i].def; settingApply(MENU[i].v); }
      showToast("DEFAULTS");
      break;
    case MK_EXIT:
      if (first) menuClose();
      break;
    default: {
      float v = constrain(*m.v + dir * m.step, m.lo, m.hi);
      if (v != *m.v) { *m.v = v; settingApply(m.v); }
      break;
    }
  }
}

// Drawn by HUD.h in place of the normal screen while the menu is open
void menuRender() {
  char s[16];
  hudText(0, 1, "SETTINGS", 2);
  snprintf(s, sizeof s, "%d/%d", menuSel + 1, MENU_N);
  hudText(127 - hudTextWidth(s), 4, s);

  const int ROWS = 5, ROW_H = 9, Y0 = 17;
  if (menuSel < menuTop) menuTop = menuSel;
  if (menuSel >= menuTop + ROWS) menuTop = menuSel - ROWS + 1;
  for (int r = 0; r < ROWS && menuTop + r < MENU_N; r++) {
    int i = menuTop + r;
    int y = Y0 + r * ROW_H;
    bool sel = (i == menuSel);
    if (sel) hudFill(0, y - 1, 124, ROW_H);            // highlighted row: white bar, dark text
    hudText(2, y, MENU[i].name, 1, !sel);
    menuValueText(MENU[i], s, sizeof s);
    if (s[0]) hudText(121 - hudTextWidth(s), y, s, 1, !sel);
    else if (sel) hudText(121 - hudTextWidth("C"), y, "C", 1, false);   // actions: press C
  }
  // scroll bar on the right edge
  int barH = 46 * ROWS / MENU_N;
  int barY = 17 + (46 - barH) * menuTop / (MENU_N - ROWS);
  hudFill(126, barY, 2, barH);
}

// ---------- the expression picker ----------
// The order B scrolls through. Add new expressions here once they're drawn in ProtoFace.ino.
const Expr PICK_LIST[] = { EX_NEUTRAL, EX_HAPPY, EX_ANGRY, EX_SAD, EX_SURPRISED, EX_LOVE, EX_MUSIC };
const int  PICK_N = sizeof(PICK_LIST) / sizeof(PICK_LIST[0]);
int      pickerSel = 0;
uint32_t pickerLastInput = 0;

bool pickerIsOpen() { return pickerOpen; }

void pickerStart(uint32_t now) {
  Expr cur = (screen == SCREEN_SPECTRUM) ? EX_MUSIC : exprTarget;
  int i = 0;
  for (int k = 0; k < PICK_N; k++) if (PICK_LIST[k] == cur) i = k;
  pickerSel = (i + 1) % PICK_N;                      // start on the one after what's showing
  pickerOpen = true;
  pickerLastInput = now;
  hudRedrawSoon();
}

void pickerConfirm() {
  Expr e = PICK_LIST[pickerSel];
  pickerOpen = false;
  setExpression(e);
  showConfirm(EXPR_NAMES[e]);
}

// Drawn by HUD.h while the picker is open: name on top, a preview of that side of the face
void pickerRender(uint32_t now) {
  Expr e = PICK_LIST[pickerSel];
  const char* name = EXPR_NAMES[e];
  hudText((128 - hudTextWidth(name, 2)) / 2, 1, name, 2);

  if (e == EX_MUSIC) {                               // a little still of the spectrum
    static const uint8_t h[12] = { 18, 26, 22, 30, 16, 24, 12, 20, 9, 14, 6, 10 };
    for (int i = 0; i < 12; i++) hudFill(4 + i * 5, 56 - h[i], 4, h[i]);
  } else {
    // draw the expression into the frame buffer and copy it (the face redraws it right after)
    int saveDY = faceDY; float saveG = glanceCur, saveM = mouthOpen; bool saveH = happy;
    faceDY = 0; glanceCur = 0; mouthOpen = 0; happy = false;
    clearFb();
    drawSideExpr(HUD_SIDE_PANEL, 1.0f, now / 1000.0f, e);
    hudDrawFaceCopy(0, 24);
    faceDY = saveDY; glanceCur = saveG; mouthOpen = saveM; happy = saveH;
  }

  const int cx = 70;
  hudText(cx, 20, "B NEXT");
  hudText(cx, 31, "C PICK");
  hudText(cx, 42, "A NORMAL");
  char s[24];
  snprintf(s, sizeof s, "%d/%d", pickerSel + 1, PICK_N);
  hudText(cx, 55, s);
}

// ---------- the buttons ----------
struct FobButton {
  bool     raw = false, down = false;
  uint32_t rawSince = 0, downAt = 0, nextRepeat = 0;
  bool     holdFired = false, ignore = false;
};
FobButton fob[4];
enum { FOB_A, FOB_B, FOB_C, FOB_D };

void fobIgnoreHeld() { for (int i = 0; i < 4; i++) if (fob[i].down) fob[i].ignore = true; }

void remoteBegin() {
  if (!ENABLE_REMOTE) return;
  for (int i = 0; i < 4; i++) pinMode(REMOTE_PINS[i], INPUT_PULLDOWN);   // outputs are HIGH while pressed
}

void brightnessStep(uint32_t now) {
  int n = sizeof(BRIGHT_STEPS);
  int next = 0;                                         // next step above the current value, wrapping
  for (int i = 0; i < n; i++) if (BRIGHT_STEPS[i] > liveBrightness + 0.5f) { next = i; break; }
  if (liveBrightness + 0.5f >= BRIGHT_STEPS[n - 1]) next = 0;
  liveBrightness = BRIGHT_STEPS[next];
  settingApply(&liveBrightness);
  char s[16];
  snprintf(s, sizeof s, "BRIGHT %d%%", (int)roundf(liveBrightness * 100 / 255));
  showToast(s);
  saveSoon(now);
}

void fobPress(int b, uint32_t now) {
  if (REMOTE_DEBUG) { Serial.print("fob "); Serial.print((char)('A' + b)); Serial.println(" down"); }
  if (menuOpen) {
    menuLastInput = now;
    if (b == FOB_A) menuMove(-1);
    if (b == FOB_B) menuMove(+1);
    if (b == FOB_C) menuAdjust(+1, true);
    if (b == FOB_D) menuAdjust(-1, true);
    hudRedrawSoon();
    return;
  }
  if (b == FOB_A) { pickerOpen = false; setExpression(EX_NEUTRAL); showConfirm("NEUTRAL"); }
  if (b == FOB_B) {
    if (!pickerOpen) pickerStart(now);
    else { pickerSel = (pickerSel + 1) % PICK_N; pickerLastInput = now; hudRedrawSoon(); }
  }
  if (b == FOB_C && pickerOpen) {
    pickerConfirm();
    fob[FOB_C].ignore = true;                           // this press was the confirm, not a menu hold
  }
  if (b == FOB_D) { pickerOpen = false; brightnessStep(now); }
}

void fobHold(int b, uint32_t now) {
  if (!menuOpen && !pickerOpen && b == FOB_C) {
    menuOpenNow(now);
    fob[FOB_C].ignore = true;                           // don't let this same press change a value
  }
}

void fobRepeat(int b, uint32_t now) {
  if (pickerOpen && b == FOB_B) { pickerSel = (pickerSel + 1) % PICK_N; pickerLastInput = now; hudRedrawSoon(); return; }
  if (!menuOpen) return;
  menuLastInput = now;
  if (b == FOB_A) menuMove(-1);
  if (b == FOB_B) menuMove(+1);
  if (b == FOB_C) menuAdjust(+1, false);
  if (b == FOB_D) menuAdjust(-1, false);
  hudRedrawSoon();
}

void fobRelease(int b, bool wasHeld) {
  if (REMOTE_DEBUG) { Serial.print("fob "); Serial.print((char)('A' + b)); Serial.println(" up"); }
  if (!menuOpen && !pickerOpen && b == FOB_C && !wasHeld) showToast("HOLD = MENU");
}

void remoteUpdate(uint32_t now) {
  if (saveAt && (int32_t)(now - saveAt) >= 0) { saveAt = 0; settingsSave(); }
  if (!ENABLE_REMOTE) return;

  for (int b = 0; b < 4; b++) {
    FobButton& f = fob[b];
    bool r = digitalRead(REMOTE_PINS[b]) == HIGH;
    if (r != f.raw) { f.raw = r; f.rawSince = now; }
    if (r != f.down && now - f.rawSince >= REMOTE_DEBOUNCE_MS) {
      f.down = r;
      if (r) {
        f.downAt = now; f.holdFired = false; f.ignore = false;
        f.nextRepeat = now + REMOTE_REPEAT_DELAY;
        fobPress(b, now);
      } else {
        bool held = f.holdFired, ign = f.ignore;
        f.ignore = false;
        if (!ign) fobRelease(b, held);
      }
    }
    if (f.down && !f.ignore) {
      if (!f.holdFired && now - f.downAt >= REMOTE_HOLD_MS) { f.holdFired = true; fobHold(b, now); }
      if (!f.ignore && (menuOpen || pickerOpen) && (int32_t)(now - f.nextRepeat) >= 0) {
        f.nextRepeat = now + REMOTE_REPEAT_MS;
        fobRepeat(b, now);
      }
    }
  }

  if (menuOpen && now - menuLastInput >= MENU_TIMEOUT_MS) { menuClose(); hudRedrawSoon(); }
  if (pickerOpen && now - pickerLastInput >= PICKER_TIMEOUT_MS) { pickerOpen = false; hudRedrawSoon(); }
}
