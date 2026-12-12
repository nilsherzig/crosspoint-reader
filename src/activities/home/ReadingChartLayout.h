#pragma once

#include <cstdint>

// Geometry of the reading-time bar charts, kept free of drawing so it can be tested on the host.
namespace readingchart {

struct Bars {
  int16_t originX;   // left edge of the first slot
  int16_t slot;      // width of one bar with its gap
  int16_t barWidth;  // at least 1
};

// Fits count bars into width pixels starting at x, centered, with a gap once the slots are wide enough.
constexpr Bars layoutBars(const int x, const int width, const int count) {
  if (count <= 0 || width <= 0) return Bars{static_cast<int16_t>(x), 0, 0};
  const int slot = width / count > 0 ? width / count : 1;
  const int gap = slot >= 8 ? slot / 4 : (slot >= 3 ? 1 : 0);
  const int used = slot * count;
  return Bars{static_cast<int16_t>(x + (width > used ? (width - used) / 2 : 0)), static_cast<int16_t>(slot),
              static_cast<int16_t>(slot - gap)};
}

// Height of a bar for value on a scale of scaleMax over height pixels. Any reading time stays visible.
constexpr int barHeight(const uint32_t value, const uint32_t scaleMax, const int height) {
  if (value == 0 || scaleMax == 0 || height <= 0) return 0;
  if (value >= scaleMax) return height;
  const int scaled = static_cast<int>(static_cast<uint64_t>(value) * height / scaleMax);
  return scaled < 2 ? (height < 2 ? height : 2) : scaled;
}

// Smallest round duration, in seconds, that is not below seconds: the top of a chart's scale.
constexpr uint32_t scaleFor(const uint32_t seconds) {
  constexpr uint32_t STEPS[] = {900, 1800, 3600, 5400, 7200, 10800, 14400, 21600, 28800, 43200, 86400};
  constexpr int STEP_COUNT = sizeof(STEPS) / sizeof(STEPS[0]);
  int index = 0;
  while (index < STEP_COUNT && STEPS[index] < seconds) ++index;
  return index < STEP_COUNT ? STEPS[index] : seconds;
}

// Second of the day at the left edge of a column of a day timeline width pixels wide; width gives 86400.
constexpr uint32_t timelineSecond(const int column, const int width) {
  return width <= 0 ? 0 : static_cast<uint32_t>(static_cast<uint64_t>(column) * 86400 / width);
}

}  // namespace readingchart
