#pragma once
#include <cstdio>
#include <ctime>
struct HalClock {
  bool isAvailable() const { return true; }
  bool formatTime(char* b, size_t n, bool) const {
    snprintf(b, n, "21:47");
    return true;
  }
};
extern HalClock halClock;
