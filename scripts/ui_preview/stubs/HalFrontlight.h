#pragma once
#include <cstdint>
struct HalFrontlight {
  uint8_t level = 45, warm = 60;
  bool lit = true;
  bool present() const { return true; }
  bool hasColorTemperature() const { return true; }
  void setBrightness(uint8_t percent) { level = percent; }
  void setWarmth(uint8_t percent) { warm = percent; }
  void setOn(bool on) { lit = on; }
  uint8_t brightness() const { return level; }
  uint8_t warmth() const { return warm; }
  bool isOn() const { return lit; }
};
inline HalFrontlight frontlightStub;
#define Frontlight frontlightStub
