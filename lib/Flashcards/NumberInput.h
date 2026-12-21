#pragma once

#include <cstdint>
#include <string>

namespace flashcards {

// Reads digits typed on the numeric keyboard and clamps them to [min, max].
// Empty or non-digit text returns false; numbers past uint32 clamp to max.
inline bool parseClampedNumber(const std::string& text, const uint32_t min, const uint32_t max, uint32_t& value) {
  if (text.empty()) return false;
  uint64_t parsed = 0;
  for (const char character : text) {
    if (character < '0' || character > '9') return false;
    if (parsed <= max) parsed = parsed * 10 + static_cast<uint64_t>(character - '0');
  }
  if (parsed < min) parsed = min;
  if (parsed > max) parsed = max;
  value = static_cast<uint32_t>(parsed);
  return true;
}

}  // namespace flashcards
