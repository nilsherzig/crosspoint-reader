#include "JustifiedLines.h"

#include <Logging.h>

#include <algorithm>
#include <cstdlib>
#include <new>

namespace JustifiedLines {
namespace {

// Demerits are divided by 128 so that a long paragraph's sum fits 32 bits.
constexpr int DEMERIT_SHIFT = 7;
constexpr uint32_t LINE_PENALTY = 10;
// Far above TeX's 50 and 10000: a hyphen is only worth it where a line would otherwise be very loose.
constexpr uint32_t HYPHEN_DEMERITS = (12000U * 12000U) >> DEMERIT_SHIFT;
constexpr uint32_t CONSECUTIVE_HYPHEN_DEMERITS = 2 * HYPHEN_DEMERITS;
constexpr uint32_t FINAL_HYPHEN_DEMERITS = 5000 >> DEMERIT_SHIFT;
constexpr uint32_t OVERFULL_DEMERITS = 1U << 24;  // above any line that fits
constexpr uint32_t UNREACHED = UINT32_MAX;

uint32_t lineDemerits(const int slack, const int shrink, const int stretch) {
  // TeX's badness, 100 * (slack / glue)^3. Past TeX's cap it keeps growing slowly, so the least
  // bad of several hopeless lines still wins.
  constexpr int64_t TEX_CAP = 10000;
  const int64_t distance = std::min(std::abs(slack), 4096);
  const int64_t glue = std::max(slack < 0 ? shrink : stretch, 1);
  int64_t badness = 100 * distance * distance * distance / (glue * glue * glue);
  if (badness > TEX_CAP) badness = std::min<int64_t>(TEX_CAP + (badness - TEX_CAP) / 32, 3 * TEX_CAP);
  const uint64_t demerits = LINE_PENALTY + static_cast<uint64_t>(badness);
  return static_cast<uint32_t>((demerits * demerits) >> DEMERIT_SHIFT);
}

}  // namespace

GapJustifier::GapJustifier(int spare, const size_t gapCount, const int shrinkLimit) {
  if (gapCount == 0) return;
  spare = std::max(spare, -shrinkLimit);
  gaps = static_cast<int>(gapCount);
  base = spare / gaps;
  remainder = spare % gaps;
  if (remainder < 0) {
    remainder += gaps;
    --base;
  }
}

int GapJustifier::next() {
  if (gaps == 0) return 0;
  carry += remainder;
  if (carry < gaps) return base;
  carry -= gaps;
  return base + 1;
}

bool LineBreaker::begin(const size_t requested) {
  count = 0;
  capacity = 0;
  if (requested > UINT16_MAX) return false;
  storage = HalMemory::allocatePsram(requested * sizeof(Break));
  if (!storage) {
    LOG_ERR("JLN", "OOM: %u B for line breaking", static_cast<unsigned>(requested * sizeof(Break)));
    return false;
  }
  capacity = requested;
  return true;
}

void LineBreaker::add(const Position& lineEnd, const Position& lineStart, const size_t word, const size_t offset,
                      const bool hyphen) {
  if (count == capacity) return;
  new (breaks() + count) Break{lineEnd, lineStart, count == 0 ? 0 : UNREACHED,    static_cast<uint16_t>(word),
                               0,       static_cast<uint8_t>(offset), hyphen};
  ++count;
}

std::vector<size_t> LineBreaker::solve(const int lineWidth, const int firstLineWidth, const int spaceWidth) {
  if (count < 2) return {};
  Break* const table = breaks();
  const int widest = std::max(lineWidth, firstLineWidth);

  for (size_t end = 1; end < count; ++end) {
    Break& to = table[end];
    const bool lastLine = end + 1 == count;
    // Every line start that still fits, from the shortest line to the longest.
    for (size_t start = end; start-- > 0;) {
      const Break& from = table[start];
      const int width = to.lineEnd.x - from.lineStart.x;
      const int gaps = static_cast<uint16_t>(to.lineEnd.gaps - from.lineStart.gaps);
      const int spaces = static_cast<uint16_t>(to.lineEnd.spaces - from.lineStart.spaces);
      const int spacesWidth = static_cast<uint16_t>(to.lineEnd.spaceWidth - from.lineStart.spaceWidth);
      const int shrink = !lastLine && spaces == gaps ? maxShrink(spacesWidth) : 0;
      const bool shortest = start + 1 == end;
      if (width - shrink > widest && !shortest) break;

      const int slack = (start == 0 ? firstLineWidth : lineWidth) - width;
      uint32_t demerits;
      if (slack < -shrink) {
        if (!shortest) continue;
        demerits = OVERFULL_DEMERITS;  // nothing shorter exists, so the word overflows
      } else if (lastLine) {
        demerits = 0;
      } else {
        // Zero-width gaps between CJK characters stretch by a quarter of a space.
        const int stretch = std::max(spacesWidth, spaceWidth) / 2 + (gaps - spaces) * spaceWidth / 4;
        demerits = lineDemerits(slack, shrink, stretch) + (to.hyphen ? HYPHEN_DEMERITS : 0);
      }
      if (from.hyphen && to.hyphen) demerits += CONSECUTIVE_HYPHEN_DEMERITS;
      if (from.hyphen && lastLine) demerits += FINAL_HYPHEN_DEMERITS;

      const uint32_t cost =
          static_cast<uint32_t>(std::min<uint64_t>(static_cast<uint64_t>(from.cost) + demerits, UNREACHED - 1));
      // Among equals the longest line wins, which keeps CJK lines full.
      if (cost <= to.cost) {
        to.cost = cost;
        to.previous = static_cast<uint16_t>(start);
      }
    }
  }

  size_t lines = 0;
  for (size_t i = count - 1; i != 0; i = table[i].previous) ++lines;
  std::vector<size_t> chosen(lines);
  for (size_t i = count - 1; i != 0; i = table[i].previous) chosen[--lines] = i;
  return chosen;
}

}  // namespace JustifiedLines
