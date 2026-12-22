#pragma once

#include <HalMemory.h>

#include <cstddef>
#include <cstdint>
#include <vector>

// Knuth-Plass line breaking for justified paragraphs, and the spacing of the resulting lines.
namespace JustifiedLines {

// TeX's interword glue: a space may shrink by a third of its width.
constexpr int maxShrink(const int spaceWidth) { return spaceWidth / 3; }

// Shares a line's spare width among its gaps so the line ends exactly at the margin.
class GapJustifier {
  int gaps = 0;
  int base = 0;
  int remainder = 0;
  int carry = 0;

 public:
  GapJustifier() = default;
  // Negative spare narrows the gaps, by at most shrinkLimit in total.
  GapJustifier(int spare, size_t gapCount, int shrinkLimit);
  int total() const { return base * gaps + remainder; }
  // Extra width of the next gap; call once per gap.
  int next();
};

// Chooses the breaks that minimise the summed demerits of the whole paragraph. The caller lays the
// paragraph out as one endless line and adds every legal break in reading order: the paragraph
// start first, its end last.
class LineBreaker {
 public:
  // A point on the endless line, with the justifiable gaps to its left.
  struct Position {
    int32_t x = 0;
    uint16_t gaps = 0;
    uint16_t spaces = 0;      // gaps that are word spaces, the only ones that may shrink
    uint16_t spaceWidth = 0;  // summed width of those spaces, modulo 2^16
  };
  struct Break {
    Position lineEnd;    // where a line ending here ends
    Position lineStart;  // where a line starting here starts
    uint32_t cost;
    uint16_t word;
    uint16_t previous;
    uint8_t offset;  // byte offset inside `word`; 0 breaks before it
    bool hyphen;     // the line ends with an inserted hyphen
  };

  // Reserves room for `capacity` breaks in PSRAM. False when there is none; break greedily then.
  bool begin(size_t capacity);
  size_t freeSlots() const { return capacity - count; }
  void add(const Position& lineEnd, const Position& lineStart, size_t word, size_t offset, bool hyphen);
  const Break& at(const size_t index) const { return breaks()[index]; }

  // Indexes of the chosen line ends, in reading order.
  std::vector<size_t> solve(int lineWidth, int firstLineWidth, int spaceWidth);

 private:
  Break* breaks() const { return reinterpret_cast<Break*>(storage.get()); }

  HalMemory::PsramBuffer storage;
  size_t capacity = 0;
  size_t count = 0;
};

}  // namespace JustifiedLines
