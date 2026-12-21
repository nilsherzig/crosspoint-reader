#pragma once
#include <Arduino.h>
struct HalGPIO {
  bool touch = true;
  bool hasTouch() const { return touch; }
  bool isUsbConnected() const { return false; }
  bool hasEdgeSideButtons() const { return true; }
  bool deviceIsX3() const { return false; }
  bool deviceIsX4() const { return true; }
};
extern HalGPIO gpio;
