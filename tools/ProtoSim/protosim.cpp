// ProtoSim: runs a ProtoFace sketch on your PC and shows the two HUB75 panels in a window.
//
// The sketch is compiled unchanged: the Arduino, SmartMatrix and Wire libraries are replaced
// by small stand-ins in sim/, the panels are drawn as LED dots, the chin OLED is drawn under
// them, your PC microphone stands in for the MAX9814, and keyboard keys stand in for the buttons.
//
// Keys:
//   Space / 1    screen button (pin 16) while held
//   B            boop sensor (pin 15) while held
//   Z X C V      key fob buttons A B C D while held (on whatever pins REMOTE_PINS says)
//   Up / Down    mic gain
//   M            mic on / off
//   R / T        flip the left / right panel 180 degrees in the window (to match how they're mounted)
//   Esc          quit
//
// Build:  make            (or: make SKETCH=../../firmware/tests/MicTest/MicTest.ino)
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <atomic>
#include <string>
#include "Arduino.h"
#include "SmartMatrix.h"
#include "Wire.h"

// ------------------------------------------------------------------ time and buttons
static Uint64 g_start = 0, g_freq = 1;
static sim_isr_t g_isr = nullptr;
static uint64_t g_isr_period = 0, g_isr_next = 0;
static bool g_pin_low[64] = {false};     // "button pressed" on that pin
static int  g_pin_mode[64] = {0};
static bool g_fob[4] = {false};
static const int* g_fob_pins = nullptr;   // set from the sketch's REMOTE_PINS, if it has a remote
static bool g_rot[2] = {false, false};
static float g_gain = 2.0f;
static bool g_mic_on = true;
SimSerial Serial;
SimOled g_oled;
TwoWire Wire;

static uint64_t now_us() { return (SDL_GetPerformanceCounter() - g_start) * 1000000ULL / g_freq; }
uint32_t micros() { return (uint32_t)now_us(); }
uint32_t millis() { return (uint32_t)(now_us() / 1000); }

static void update_title();

static void pump() {
  // run the sketch's timer interrupt as many times as real time says it should have fired
  if (g_isr && g_isr_period) {
    uint64_t t = now_us();
    int budget = 4000;
    while (g_isr_next <= t && budget-- > 0) { g_isr(); g_isr_next += g_isr_period; }
    if (budget <= 0) g_isr_next = t;
  }
  // PROTOSIM_FOB="5000:C:900,7000:B:50" presses fob buttons on a timer (start ms : button : hold ms),
  // for testing without the keyboard
  static const char* script = getenv("PROTOSIM_FOB");
  if (script) {
    static bool scripted[4];
    bool want[4] = {false, false, false, false};
    uint32_t t = millis();
    for (const char* q = script; *q; ) {
      unsigned st = 0, dur = 0; char b = 0; int n = 0;
      if (sscanf(q, "%u:%c:%u%n", &st, &b, &dur, &n) != 3) break;
      int i = (b | 32) - 'a';
      if (i >= 0 && i < 4 && t >= st && t < st + dur) want[i] = true;
      q += n; if (*q == ',') q++;
    }
    for (int i = 0; i < 4; i++) { if (want[i] != scripted[i]) { g_fob[i] = want[i]; scripted[i] = want[i]; } }
  }
  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    if (e.type == SDL_QUIT) exit(0);
    if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
      bool down = e.type == SDL_KEYDOWN;
      switch (e.key.keysym.sym) {
        case SDLK_SPACE: case SDLK_1: g_pin_low[16] = down; break;
        case SDLK_b: g_pin_low[15] = down; break;
        case SDLK_z: g_fob[0] = down; break;
        case SDLK_x: g_fob[1] = down; break;
        case SDLK_c: g_fob[2] = down; break;
        case SDLK_v: g_fob[3] = down; break;
        case SDLK_ESCAPE: exit(0);
        default: break;
      }
      if (down && !e.key.repeat) {
        switch (e.key.keysym.sym) {
          case SDLK_UP: g_gain *= 1.25f; break;
          case SDLK_DOWN: g_gain /= 1.25f; break;
          case SDLK_m: g_mic_on = !g_mic_on; break;
          case SDLK_r: g_rot[0] = !g_rot[0]; break;
          case SDLK_t: g_rot[1] = !g_rot[1]; break;
          default: break;
        }
        update_title();
      }
    }
  }
}

void delay(uint32_t ms) {
  uint64_t end = now_us() + (uint64_t)ms * 1000;
  while (true) {
    pump();
    if (now_us() >= end) break;
    SDL_Delay(1);
  }
}
void delayMicroseconds(uint32_t us) { uint64_t end = now_us() + us; while (now_us() < end) {} }

long random(long howbig) { return howbig > 0 ? rand() % howbig : 0; }
long random(long lo, long hi) { return hi > lo ? lo + rand() % (hi - lo) : lo; }
void randomSeed(unsigned long s) { srand((unsigned)s); }
void pinMode(int pin, int mode) { if (pin >= 0 && pin < 64) g_pin_mode[pin] = mode; }
void digitalWrite(int, int) {}
int digitalRead(int pin) {
  if (pin < 0 || pin >= 64) return LOW;
  bool pressed = g_pin_low[pin];
  if (g_fob_pins) for (int i = 0; i < 4; i++) if (g_fob[i] && g_fob_pins[i] == pin) pressed = true;
  // a pull-down input reads HIGH when pressed (like the 433MHz receiver), a pull-up one reads LOW
  if (g_pin_mode[pin] == INPUT_PULLDOWN) return pressed ? HIGH : LOW;
  return pressed ? LOW : HIGH;
}
void analogReadResolution(int) {}
void analogReadAveraging(int) {}
float tempmonGetTemp() {        // pretend chip temperature: warms up over the first few minutes
  float warm = 1.0f - expf(-(float)millis() / 120000.0f);
  return 38.0f + 9.0f * warm + (rand() % 100) / 100.0f;
}

bool IntervalTimer::begin(sim_isr_t f, unsigned periodMicros) {
  g_isr = f; g_isr_period = periodMicros; g_isr_next = now_us(); return true;
}
void IntervalTimer::end() { g_isr = nullptr; }

// ------------------------------------------------------------------ microphone
static const int RINGSZ = 1 << 15;
static int16_t g_ring[RINGSZ];
static std::atomic<uint32_t> g_rhead{0}, g_rtail{0};
static int16_t g_last = 0;

static void SDLCALL capture_cb(void*, Uint8* stream, int len) {
  int16_t* s = (int16_t*)stream;
  for (int i = 0; i < len / 2; i++) {
    uint32_t h = g_rhead.load(std::memory_order_relaxed);
    if (h - g_rtail.load(std::memory_order_acquire) < RINGSZ) { g_ring[h & (RINGSZ - 1)] = s[i]; g_rhead.store(h + 1, std::memory_order_release); }
  }
}

int analogRead(int pin) {
  if (pin != 14) return 0;
  uint32_t t = g_rtail.load(std::memory_order_relaxed);
  if (t != g_rhead.load(std::memory_order_acquire)) { g_last = g_ring[t & (RINGSZ - 1)]; g_rtail.store(t + 1, std::memory_order_release); }
  float v = g_mic_on ? g_last / 32768.0f * 512.0f * g_gain : 0.0f;
  int out = 512 + (int)v + (rand() % 5 - 2);      // a little noise, like a real ADC
  return out < 0 ? 0 : (out > 1023 ? 1023 : out);
}

// ------------------------------------------------------------------ window
static SDL_Window* g_win = nullptr;
static SDL_Renderer* g_ren = nullptr;
static const int S = 8, GAP = 28, MARGIN = 20;
static const int OS = 3, OLED_GAP = 24;          // OLED drawn at 3 window pixels per OLED pixel

static void update_title() {
  char t[256];
  snprintf(t, sizeof t, "ProtoSim  |  Space: screen btn  B: boop  Up/Down: mic gain (%.1fx)  M: mic %s  R/T: flip L/R panel",
           g_gain, g_mic_on ? "ON" : "off");
  if (g_win) SDL_SetWindowTitle(g_win, t);
}

void sim_present(const rgb24* px, int w, int h) {
  SDL_SetRenderDrawColor(g_ren, 12, 12, 12, 255);
  SDL_RenderClear(g_ren);
  int panels = w / 64;
  for (int p = 0; p < panels; p++) {
    int ox = MARGIN + p * (64 * S + GAP), oy = MARGIN;
    for (int y = 0; y < h; y++) {
      for (int x = 0; x < 64; x++) {
        int sx = x, sy = y;
        if (p < 2 && g_rot[p]) { sx = 63 - x; sy = h - 1 - y; }
        rgb24 c = px[sy * w + p * 64 + sx];
        if (c.red | c.green | c.blue) SDL_SetRenderDrawColor(g_ren, c.red, c.green, c.blue, 255);
        else SDL_SetRenderDrawColor(g_ren, 28, 28, 28, 255);
        SDL_Rect r{ox + x * S + 1, oy + y * S + 1, S - 2, S - 2};
        SDL_RenderFillRect(g_ren, &r);
      }
    }
  }
  // chin OLED (only once the sketch has turned it on)
  if (g_oled.on) {
    int ow = 128 * OS, oh = 64 * OS;
    int ox = MARGIN + (2 * 64 * S + GAP - ow) / 2, oy = MARGIN + 32 * S + OLED_GAP;
    SDL_SetRenderDrawColor(g_ren, 40, 40, 48, 255);
    SDL_Rect bezel{ox - 10, oy - 10, ow + 20, oh + 20};
    SDL_RenderFillRect(g_ren, &bezel);
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_Rect glass{ox, oy, ow, oh};
    SDL_RenderFillRect(g_ren, &glass);
    float k = 0.35f + 0.65f * g_oled.contrast / 255.0f;
    for (int y = 0; y < 64; y++) {
      // yellow/blue module: top 16 rows yellow, the rest blue
      if (y < 16) SDL_SetRenderDrawColor(g_ren, (Uint8)(255 * k), (Uint8)(205 * k), (Uint8)(40 * k), 255);
      else        SDL_SetRenderDrawColor(g_ren, (Uint8)(70 * k), (Uint8)(200 * k), (Uint8)(255 * k), 255);
      for (int x = 0; x < 128; x++) {
        if (!g_oled.pixel(x, y)) continue;
        SDL_Rect r{ox + x * OS, oy + y * OS, OS, OS};
        SDL_RenderFillRect(g_ren, &r);
      }
    }
  }
  SDL_RenderPresent(g_ren);
  // PROTOSIM_SHOT=<ms> saves a screenshot to protosim_shot.bmp after that many ms, then exits
  static const char* shot = getenv("PROTOSIM_SHOT");
  if (shot && millis() > (uint32_t)atoi(shot)) {
    int W, H; SDL_GetRendererOutputSize(g_ren, &W, &H);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_RenderReadPixels(g_ren, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    SDL_SaveBMP(s, "protosim_shot.bmp");
    exit(0);
  }
  pump();
}

// ------------------------------------------------------------------ the sketch
#ifndef SKETCH
#define SKETCH "../../firmware/ProtoFace/ProtoFace.ino"
#endif
#include SKETCH
#ifdef PROTOFACE_REMOTE
static struct SimFobInit { SimFobInit() { g_fob_pins = REMOTE_PINS; } } g_sim_fob_init;
#endif

int main(int, char**) {
  SDL_SetMainReady();
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
  g_freq = SDL_GetPerformanceFrequency(); g_start = SDL_GetPerformanceCounter();
  int W = MARGIN * 2 + 2 * 64 * S + GAP, H = MARGIN * 2 + 32 * S + OLED_GAP + 64 * OS + 10;
  g_win = SDL_CreateWindow("ProtoSim", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, 0);
  g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!g_ren) g_ren = SDL_CreateRenderer(g_win, -1, 0);
  update_title();

  SDL_AudioSpec want{}, have{};
  want.freq = 10000; want.format = AUDIO_S16SYS; want.channels = 1; want.samples = 256; want.callback = capture_cb;
  SDL_AudioDeviceID dev = SDL_OpenAudioDevice(nullptr, 1, &want, &have, 0);
  if (dev) SDL_PauseAudioDevice(dev, 0);
  else fprintf(stderr, "No microphone found (%s); mic input will be silent.\n", SDL_GetError());

  setup();
  while (true) loop();
}
