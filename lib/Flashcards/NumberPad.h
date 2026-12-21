#pragma once

#include <cstdint>

namespace flashcards {

// Digit entry state behind the flashcard keypad. The first digit replaces the
// starting value; a digit that would exceed max is ignored. Confirm clamps up
// to min, so a value below it can still be typed digit by digit.
class NumberPad {
 public:
  NumberPad(const uint32_t value, const uint32_t min, const uint32_t max)
      : value_(value > max ? max : value), min_(min), max_(max) {}

  // Returns false when the digit was ignored.
  bool digit(const uint32_t d) {
    const uint64_t next = typed_ ? static_cast<uint64_t>(value_) * 10 + d : d;
    if (next > max_) return false;
    value_ = static_cast<uint32_t>(next);
    typed_ = true;
    return true;
  }

  void erase() {
    value_ /= 10;
    typed_ = true;
  }

  uint32_t shown() const { return value_; }
  uint32_t result() const { return value_ < min_ ? min_ : value_; }

 private:
  uint32_t value_;
  uint32_t min_;
  uint32_t max_;
  bool typed_ = false;
};

}  // namespace flashcards
