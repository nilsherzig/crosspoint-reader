#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

// Reading time per book, summed from the session log, and the estimates derived from it.
// No I/O: the owner feeds sessions oldest first, then calls finish().
class ReadingStats {
 public:
  // Books kept at once. A longer history keeps the most recently read ones.
  static constexpr size_t MAX_BOOKS = 64;
  static constexpr size_t TITLE_SIZE = 64;

  // One line of the session log.
  struct Session {
    const char* document = "";
    const char* title = "";
    int64_t startTime = 0;
    uint32_t seconds = 0;
    int16_t tzMinutes = 0;  // UTC offset at the start
    // First counted page and furthest page of the session. A jump widens this range without any reading.
    uint16_t startProgressBp = 0;
    uint16_t endProgressBp = 0;
    // Set when the line carries the three values below; lines written before they existed do not.
    bool measured = false;
    uint32_t readBp = 0;      // progress covered by counted page turns
    uint16_t pages = 0;       // counted page turns
    uint16_t positionBp = 0;  // progress of the page shown last
  };

  struct Book {
    char document[33];
    char title[TITLE_SIZE];
    int64_t firstStart;
    int64_t lastStart;
    uint32_t seconds;
    uint32_t sessions;
    uint32_t activeDays;  // local days with at least one session
    // Measured sessions: their time, the progress read in it and the pages turned.
    uint32_t measuredSeconds;
    uint32_t measuredBp;
    uint32_t pages;
    // Older sessions that moved forward: their time and the distance from first to furthest page.
    uint32_t legacySeconds;
    uint32_t legacyBp;
    uint16_t legacyFromBp;
    uint16_t progressBp;
    // Local days of the first and the last session.
    int32_t firstDay;
    int32_t lastDay;

    void add(const Session& session);

    // Time and progress the pace is taken from; paceBp() is 0 when the pace is unknown.
    uint32_t paceSeconds() const;
    uint32_t paceBp() const;
    // Reading time for one percent of the book and for one page; 0 when unknown.
    uint32_t secondsPerPercent() const;
    uint32_t secondsPerPage() const;
    // Reading time to the end of the book at the pace so far; 0 when finished or the pace is unknown.
    uint32_t remainingSeconds() const;
    // Days to the end at the average reading time per day since the first session; 0 like remainingSeconds().
    uint32_t remainingDays() const;
    // Pages to the end at the page size read so far; 0 when unknown.
    uint32_t remainingPages() const;
  };

  // Local day of a session, counted from 1970-01-01.
  static int32_t localDay(const Session& session);

  // Returns false when the book table cannot be allocated.
  bool begin();
  void add(const Session& session);
  // Orders the books by last session, newest first.
  void finish();

  uint32_t totalSeconds() const { return total; }
  uint32_t sessionCount() const { return sessions; }
  size_t bookCount() const { return count; }
  const Book& book(const size_t index) const { return books[index]; }

 private:
  std::unique_ptr<Book[]> books;
  size_t count = 0;
  uint32_t total = 0;
  uint32_t sessions = 0;
};
