#pragma once
#include <Arduino.h>
#include <BoardConfig.h>

struct HalGPIO {
  bool touch = true;
  bool hasTouch() const { return touch; }
  bool hasToggleSwitch() const { return BoardConfig::ACTIVE.input.toggleSwitch >= 0; }
  bool isUsbConnected() const { return false; }
  bool hasEdgeSideButtons() const { return true; }
  bool deviceIsX3() const { return false; }
  bool deviceIsX4() const { return true; }
};
extern HalGPIO gpio;
