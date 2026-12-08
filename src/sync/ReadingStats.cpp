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
// Fewer counted pages give no usable time per page.
constexpr uint32_t MIN_PAGES = 5;
// Rounding allowance when older ranges are checked against the current position.
constexpr uint32_t LEGACY_SLACK_BP = 100;
}  // namespace

int32_t ReadingStats::localDay(const Session& session) {
  const int64_t local = session.startTime + static_cast<int64_t>(session.tzMinutes) * 60;
  // Floors toward the earlier day for times before 1970 as well.
  return static_cast<int32_t>((local - (local < 0 ? DAY_SECONDS - 1 : 0)) / DAY_SECONDS);
}

void ReadingStats::Book::add(const Session& session) {
  seconds += session.seconds;
  // Sessions arrive oldest first, so a new day shows as a change from the day before.
  if (const int32_t day = localDay(session); sessions == 0 || day != lastDay) {
    ++activeDays;
    firstDay = sessions == 0 ? day : std::min(firstDay, day);
    lastDay = day;
  }
  if (session.measured) {
    measuredSeconds += session.seconds;
    measuredBp += session.readBp;
    pages += session.pages;
  } else if (session.endProgressBp > session.startProgressBp) {
    legacyFromBp = legacyBp == 0 ? session.startProgressBp : std::min(legacyFromBp, session.startProgressBp);
    legacySeconds += session.seconds;
    legacyBp += session.endProgressBp - session.startProgressBp;
  }
  firstStart = sessions == 0 ? session.startTime : std::min(firstStart, session.startTime);
  ++sessions;
  if (session.startTime >= lastStart) {
    lastStart = session.startTime;
    progressBp = session.measured ? session.positionBp : session.endProgressBp;
    // The newest session names the book.
    if (session.title[0] != '\0') {
      const int length = utf8SafeTruncateBuffer(session.title, std::min<int>(strlen(session.title), TITLE_SIZE - 1));
      memcpy(title, session.title, length);
      title[length] = '\0';
    }
  }
}

namespace {
// A jump inside an older session widened its range without any reading. Ranges that add up to more
// than the distance from the earliest start to the current position contain such a jump or a
// reread, so they give no pace.
bool legacyRangesUsable(const ReadingStats::Book& book) {
  if (book.legacyBp == 0 || book.progressBp < book.legacyFromBp) return false;
  return book.legacyBp <= static_cast<uint32_t>(book.progressBp - book.legacyFromBp) + LEGACY_SLACK_BP;
}
}  // namespace

uint32_t ReadingStats::Book::paceSeconds() const {
  return measuredSeconds + (legacyRangesUsable(*this) ? legacySeconds : 0);
}

uint32_t ReadingStats::Book::paceBp() const {
  const uint32_t covered = measuredBp + (legacyRangesUsable(*this) ? legacyBp : 0);
  return covered >= MIN_PACE_BP ? covered : 0;
}

uint32_t ReadingStats::Book::secondsPerPercent() const {
  const uint32_t covered = paceBp();
  return covered == 0 ? 0 : static_cast<uint32_t>(static_cast<uint64_t>(paceSeconds()) * 100 / covered);
}

uint32_t ReadingStats::Book::secondsPerPage() const { return pages < MIN_PAGES ? 0 : measuredSeconds / pages; }

uint32_t ReadingStats::Book::remainingPages() const {
  // Pages per progress as measured, applied to the progress left.
  if (pages < MIN_PAGES || measuredBp < MIN_PACE_BP || progressBp >= 10000) return 0;
  return static_cast<uint32_t>(static_cast<uint64_t>(10000 - progressBp) * pages / measuredBp);
}

uint32_t ReadingStats::Book::remainingSeconds() const {
  if (paceBp() == 0 || progressBp >= 10000) return 0;
  return static_cast<uint32_t>(static_cast<uint64_t>(10000 - progressBp) * paceSeconds() / paceBp());
}

uint32_t ReadingStats::Book::remainingDays() const {
  const uint64_t remaining = remainingSeconds();
  if (remaining == 0 || seconds == 0) return 0;
  // Days from the first to the last session, both counted.
  const uint64_t days = static_cast<uint64_t>((lastStart - firstStart) / DAY_SECONDS) + 1;
  return static_cast<uint32_t>((remaining * days + seconds - 1) / seconds);
}

bool ReadingStats::begin() {
  count = 0;
  total = sessions = 0;
  // One block for the lifetime of the screen that shows it.
  if (!books) books = makeUniqueNoThrow<Book[]>(MAX_BOOKS);
  return books != nullptr;
}

void ReadingStats::add(const Session& session) {
  total += session.seconds;
  ++sessions;
  if (!books) return;

  Book* target = nullptr;
  Book* oldest = nullptr;
  for (size_t i = 0; i < count; ++i) {
    if (strcmp(books[i].document, session.document) == 0) {
      target = &books[i];
      break;
    }
    if (!oldest || books[i].lastStart < oldest->lastStart) oldest = &books[i];
  }
  if (!target) {
    // A full table drops the book read longest ago.
    target = count < MAX_BOOKS ? &books[count++] : oldest;
    *target = Book{};
    snprintf(target->document, sizeof(target->document), "%s", session.document);
  }
  target->add(session);
}

void ReadingStats::finish() {
  if (!books) return;
  std::sort(books.get(), books.get() + count, [](const Book& a, const Book& b) { return a.lastStart > b.lastStart; });
}
