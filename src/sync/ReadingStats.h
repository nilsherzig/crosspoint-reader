#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

// Reading time summed from the session log: fixed periods and one total per book.
// No I/O: the owner feeds sessions oldest first, then calls finish().
class ReadingStats {
 public:
  // Books kept at once. A longer history keeps the most recently read ones; the period totals stay complete.
  static constexpr size_t MAX_BOOKS = 64;
  static constexpr size_t TITLE_SIZE = 64;

  struct Book {
    char document[33];
    char title[TITLE_SIZE];
    int64_t firstStart;
    int64_t lastStart;
    uint32_t seconds;
    uint32_t sessions;
    // Sessions that moved forward in the book: their time and the progress they covered.
    uint32_t paceSeconds;
    uint32_t paceBp;
    uint16_t progressBp;

    // Reading time to the end of the book at the pace so far; 0 when finished or the pace is unknown.
    uint32_t remainingSeconds() const;
    // Days to the end at the average reading time per day since the first session; 0 like remainingSeconds().
    uint32_t remainingDays() const;
  };

  // dayStart is the local midnight that began today, as Unix time; 0 when the clock is not set.
  // Returns false when the book table cannot be allocated.
  bool begin(int64_t dayStart);
  void add(const char* document, const char* title, int64_t startTime, uint32_t seconds, uint16_t startProgressBp,
           uint16_t endProgressBp);
  // Orders the books by last session, newest first.
  void finish();

  bool hasPeriods() const { return dayStart > 0; }
  uint32_t todaySeconds() const { return today; }
  uint32_t weekSeconds() const { return week; }
  uint32_t monthSeconds() const { return month; }
  uint32_t totalSeconds() const { return total; }
  uint32_t sessionCount() const { return sessions; }
  size_t bookCount() const { return count; }
  const Book& book(const size_t index) const { return books[index]; }

 private:
  std::unique_ptr<Book[]> books;
  size_t count = 0;
  int64_t dayStart = 0;
  uint32_t today = 0;
  uint32_t week = 0;
  uint32_t month = 0;
  uint32_t total = 0;
  uint32_t sessions = 0;
};
