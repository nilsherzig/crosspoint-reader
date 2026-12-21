#pragma once
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "HalStorage.h"
#define PROGMEM
#define IRAM_ATTR
#define DRAM_ATTR
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_dword(p) (*(const uint32_t*)(p))
#define memcpy_P memcpy
#ifndef INPUT
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define LOW 0
#define HIGH 1
#endif
inline unsigned long micros() { return 0; }
inline void delay(unsigned long) {}
inline void yield() {}
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int) { return 0; }
struct SerialStub {
  template <class... A>
  void printf(A...) {}
  template <class A>
  void println(A) {}
  void println() {}
  void flush() {}
  operator bool() const { return false; }
  void begin(int) {}
};
inline SerialStub Serial;
