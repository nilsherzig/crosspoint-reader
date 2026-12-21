#pragma once
#include <cstdint>
struct HalPowerManager {
  uint16_t getBatteryPercentage() const { return 82; }
  struct Lock {};
};
extern HalPowerManager powerManager;
