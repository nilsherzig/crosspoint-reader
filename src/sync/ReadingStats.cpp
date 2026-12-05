#include "ReadingStats.h"

#include <Memory.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {
constexpr int64_t DAY_SECONDS = 86400;
// Less covered progress than 1% gives no usable pace.
constexpr uint32_t MIN_PACE_BP = 100;
}  // namespace

uint32_t ReadingStats::Book::remainingSeconds() const {
  if (paceBp < MIN_PACE_BP || progressBp >= 10000) return 0;
  return static_cast<uint32_t>(static_cast<uint64_t>(10000 - progressBp) * paceSeconds / paceBp);
}

uint32_t ReadingStats::Book::remainingDays() const {
  const uint64_t remaining = remainingSeconds();
  if (remaining == 0 || seconds == 0) return 0;
  // Days from the first to the last session, both counted.
  const uint64_t days = static_cast<uint64_t>((lastStart - firstStart) / DAY_SECONDS) + 1;
  return static_cast<uint32_t>((remaining * days + seconds - 1) / seconds);
}

bool ReadingStats::begin(const int64_t dayStartTime) {
  dayStart = dayStartTime;
  count = 0;
  today = week = month = total = sessions = 0;
  // One block of about 9 KB for the lifetime of the statistics screen.
  if (!books) books = makeUniqueNoThrow<Book[]>(MAX_BOOKS);
  return books != nullptr;
}

void ReadingStats::add(const char* document, const char* title, const int64_t startTime, const uint32_t seconds,
                       const uint16_t startProgressBp, const uint16_t endProgressBp) {
  total += seconds;
  ++sessions;
  if (dayStart > 0) {
    if (startTime >= dayStart) today += seconds;
    if (startTime >= dayStart - 6 * DAY_SECONDS) week += seconds;
    if (startTime >= dayStart - 29 * DAY_SECONDS) month += seconds;
  }
  if (!books) return;

  Book* target = nullptr;
  Book* oldest = nullptr;
  for (size_t i = 0; i < count; ++i) {
    if (strcmp(books[i].document, document) == 0) {
      target = &books[i];
      break;
    }
    if (!oldest || books[i].lastStart < oldest->lastStart) oldest = &books[i];
  }
  if (!target) {
    // A full table drops the book read longest ago.
    target = count < MAX_BOOKS ? &books[count++] : oldest;
    *target = Book{};
    snprintf(target->document, sizeof(target->document), "%s", document);
    target->firstStart = startTime;
  }
  target->seconds += seconds;
  ++target->sessions;
  if (endProgressBp > startProgressBp) {
    target->paceSeconds += seconds;
    target->paceBp += endProgressBp - startProgressBp;
  }
  target->firstStart = std::min(target->firstStart, startTime);
  if (startTime >= target->lastStart) {
    target->lastStart = startTime;
    target->progressBp = endProgressBp;
    // The newest session names the book.
    if (title[0] != '\0') {
      const int length = utf8SafeTruncateBuffer(title, std::min<int>(strlen(title), TITLE_SIZE - 1));
      memcpy(target->title, title, length);
      target->title[length] = '\0';
    }
  }
}

void ReadingStats::finish() {
  if (!books) return;
  std::sort(books.get(), books.get() + count, [](const Book& a, const Book& b) { return a.lastStart > b.lastStart; });
}
