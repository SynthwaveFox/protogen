#pragma once
// ProtoSim: just enough of the Arduino / Teensy API to run ProtoFace on a PC.
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <iostream>

#define PI 3.14159265358979f
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define INPUT_PULLDOWN 3
#define LOW 0
#define HIGH 1
#define A0 14
#define A1 15
#define A2 16
using std::min; using std::max;

uint32_t millis();
uint32_t micros();
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);
long random(long howbig);
long random(long howsmall, long howbig);
void randomSeed(unsigned long seed);
int  analogRead(int pin);
void analogReadResolution(int bits);
void analogReadAveraging(int n);
void pinMode(int pin, int mode);
int  digitalRead(int pin);
void digitalWrite(int pin, int value);
float tempmonGetTemp();   // Teensy 4 chip temperature (faked in the sim)

template <class T, class L, class H>
T constrain(T v, L lo, H hi) { return v < (T)lo ? (T)lo : (v > (T)hi ? (T)hi : v); }

struct SimSerial {
  void begin(long) {}
  operator bool() const { return true; }
  template <class T> void print(const T& v) { std::cout << v; }
  template <class T> void println(const T& v) { std::cout << v << '\n'; }
  void println() { std::cout << '\n'; }
};
extern SimSerial Serial;

typedef void (*sim_isr_t)();
struct IntervalTimer {
  bool begin(sim_isr_t f, unsigned periodMicros);
  void end();
};
