#include <gtest/gtest.h>

#include <cstdio>
#include <string>

#include "ReadingStats.h"

namespace {
using Session = ReadingStats::Session;

constexpr int64_t DAY = 86400;
constexpr int64_t T0 = 1800000000;  // 2027-01-15 08:00:00 UTC
constexpr char BOOK_A[] = "0123456789abcdef0123456789abcdef";
constexpr char BOOK_B[] = "fedcba9876543210fedcba9876543210";

// A log line from before read progress was recorded: only the first and the furthest page.
Session legacy(const char* document, const int64_t start, const uint32_t seconds, const uint16_t from,
               const uint16_t to) {
  Session session;
  session.document = document;
  session.title = "T";
  session.startTime = start;
  session.seconds = seconds;
  session.startProgressBp = from;
  session.endProgressBp = to;
  return session;
}

Session measured(const char* document, const int64_t start, const uint32_t seconds, const uint16_t from,
                 const uint16_t to, const uint32_t readBp, const uint16_t pages, const uint16_t position) {
  Session session = legacy(document, start, seconds, from, to);
  session.measured = true;
  session.readBp = readBp;
  session.pages = pages;
  session.positionBp = position;
  return session;
}

ReadingStats::Book bookOf(std::initializer_list<Session> sessions) {
  ReadingStats::Book book{};
  for (const Session& session : sessions) book.add(session);
  return book;
}
}  // namespace

// --- The reported fault: a jump inside a session counted as reading --------------------------

TEST(ReadingStatsPace, LegacyLogWithAFootnoteJumpGivesNoEstimate) {
  // The reported case: 84 min at 13%, one session whose furthest page was a footnote at the end of the book.
  const auto book = bookOf({
      legacy(BOOK_A, T0, 2400, 0, 600),
      legacy(BOOK_A, T0 + DAY, 600, 600, 9900),
      legacy(BOOK_A, T0 + 2 * DAY, 1020, 650, 900),
      legacy(BOOK_A, T0 + 3 * DAY, 1020, 900, 1300),
  });

  EXPECT_EQ(book.seconds, 5040u);
  EXPECT_EQ(book.progressBp, 1300u);
  // The four ranges add up to 105% of a book that stands at 13%; they cannot be a pace.
  EXPECT_EQ(book.paceBp(), 0u);
  EXPECT_EQ(book.remainingSeconds(), 0u);  // was 69 min
  EXPECT_EQ(book.remainingDays(), 0u);
}

TEST(ReadingStatsPace, MeasuredSessionWithAJumpUsesTheProgressRead) {
  const auto book = bookOf({measured(BOOK_A, T0, 600, 600, 9900, 150, 6, 750)});

  EXPECT_EQ(book.paceSeconds(), 600u);
  EXPECT_EQ(book.paceBp(), 150u);
  EXPECT_EQ(book.remainingSeconds(), 37000u);  // 9250 bp at 4 s each
}

TEST(ReadingStatsPace, ProgressIsThePageShownLastNotTheFurthestPage) {
  const auto book = bookOf({measured(BOOK_A, T0, 600, 600, 9900, 150, 6, 750)});

  EXPECT_EQ(book.progressBp, 750u);
}

TEST(ReadingStatsPace, MeasuredSessionsReplaceAnInconsistentLegacyHistory) {
  const auto book = bookOf({
      legacy(BOOK_A, T0, 2400, 0, 600),
      legacy(BOOK_A, T0 + DAY, 600, 600, 9900),
      legacy(BOOK_A, T0 + 2 * DAY, 2040, 650, 1300),
      measured(BOOK_A, T0 + 3 * DAY, 1200, 1300, 1500, 200, 10, 1500),
  });

  EXPECT_EQ(book.paceSeconds(), 1200u);
  EXPECT_EQ(book.paceBp(), 200u);
  EXPECT_EQ(book.remainingSeconds(), 51000u);  // 8500 bp at 6 s each
}

TEST(ReadingStatsPace, ConsistentLegacyHistoryAndMeasuredSessionsAddUp) {
  const auto book = bookOf({
      legacy(BOOK_A, T0, 1000, 0, 1000),
      measured(BOOK_A, T0 + DAY, 250, 1000, 1500, 500, 25, 1500),
  });

  EXPECT_EQ(book.paceSeconds(), 1250u);
  EXPECT_EQ(book.paceBp(), 1500u);
  EXPECT_EQ(book.remainingSeconds(), 7083u);
}

TEST(ReadingStatsPace, InconsistentLegacyAndUnderOnePercentMeasuredGiveNoEstimate) {
  const auto book = bookOf({
      legacy(BOOK_A, T0, 600, 600, 9900),
      measured(BOOK_A, T0 + DAY, 300, 700, 750, 50, 3, 750),
  });

  EXPECT_EQ(book.paceBp(), 0u);
  EXPECT_EQ(book.remainingSeconds(), 0u);
}

TEST(ReadingStatsPace, RereadingKeepsThePaceAndCountsFromThePosition) {
  const auto book = bookOf({
      measured(BOOK_A, T0, 1000, 0, 1000, 1000, 50, 1000),
      // Started again from the front: the same speed, but the book is back at 5%.
      measured(BOOK_A, T0 + DAY, 500, 0, 500, 500, 25, 500),
  });

  EXPECT_EQ(book.paceBp(), 1500u);
  EXPECT_EQ(book.progressBp, 500u);
  EXPECT_EQ(book.remainingSeconds(), 9500u);
}

TEST(ReadingStatsPace, LegacyRereadIsNotAPace) {
  // Read to 30%, then the same 30% again: 60% of ranges in a book that stands at 30%.
  const auto book = bookOf({
      legacy(BOOK_A, T0, 3000, 0, 3000),
      legacy(BOOK_A, T0 + DAY, 3000, 0, 3000),
  });

  EXPECT_EQ(book.remainingSeconds(), 0u);
}

TEST(ReadingStatsPace, PositionLeftInsideAFootnoteIsCorrectedByTheNextSession) {
  auto book = bookOf({measured(BOOK_A, T0, 600, 600, 9910, 160, 8, 9910)});
  EXPECT_EQ(book.paceBp(), 160u);  // the pace is unaffected by where the session ended

  book.add(measured(BOOK_A, T0 + DAY, 600, 760, 920, 160, 8, 920));
  EXPECT_EQ(book.progressBp, 920u);
  EXPECT_EQ(book.remainingSeconds(), 34050u);  // 9080 bp at 3.75 s each
}

TEST(ReadingStatsPace, SessionOnlyInsideFootnotesCountsItsOwnPages) {
  const auto book = bookOf({
      measured(BOOK_A, T0, 3000, 0, 1000, 1000, 50, 1000),
      measured(BOOK_A, T0 + DAY, 60, 9900, 9920, 20, 2, 1000),
  });

  EXPECT_EQ(book.paceBp(), 1020u);
  EXPECT_EQ(book.progressBp, 1000u);
}

// --- Per-page figures --------------------------------------------------------------------

TEST(ReadingStatsPages, SecondsPerPageComeFromMeasuredSessionsOnly) {
  const auto book = bookOf({
      legacy(BOOK_A, T0, 9999, 0, 500),
      measured(BOOK_A, T0 + DAY, 2400, 500, 1500, 1000, 40, 1500),
  });

  EXPECT_EQ(book.pages, 40u);
  EXPECT_EQ(book.secondsPerPage(), 60u);
}

TEST(ReadingStatsPages, FewerThanFivePagesGiveNoPageTime) {
  const auto book = bookOf({measured(BOOK_A, T0, 400, 0, 200, 200, 4, 200)});

  EXPECT_EQ(book.secondsPerPage(), 0u);
  EXPECT_EQ(book.remainingPages(), 0u);
}

TEST(ReadingStatsPages, RemainingPagesFollowFromRemainingTimeAndPageTime) {
  // 40 pages for 10%: 360 pages for the remaining 90%.
  const auto book = bookOf({measured(BOOK_A, T0, 2400, 0, 1000, 1000, 40, 1000)});

  EXPECT_EQ(book.remainingSeconds(), 21600u);
  EXPECT_EQ(book.remainingPages(), 360u);
}

TEST(ReadingStatsPages, SecondsPerPercent) {
  const auto book = bookOf({measured(BOOK_A, T0, 2400, 0, 1000, 1000, 40, 1000)});

  EXPECT_EQ(book.secondsPerPercent(), 240u);
}

TEST(ReadingStatsPages, UnknownPaceGivesNoSecondsPerPercent) {
  const auto book = bookOf({measured(BOOK_A, T0, 60, 0, 50, 50, 2, 50)});

  EXPECT_EQ(book.secondsPerPercent(), 0u);
}

// --- Regressions: behavior the fix must keep -------------------------------------------------

TEST(ReadingStatsRegression, ConsistentLegacyHistoryStillGivesTheEstimate) {
  // 2000 s for 20% over two days: 100 s per percent, 1000 s per day.
  const auto book = bookOf({
      legacy(BOOK_A, T0 - DAY, 1000, 0, 1000),
      legacy(BOOK_A, T0, 1000, 1000, 2000),
  });

  EXPECT_EQ(book.remainingSeconds(), 8000u);
  EXPECT_EQ(book.remainingDays(), 8u);
}

TEST(ReadingStatsRegression, LegacyHistoryThatStartedMidBookIsConsistent) {
  // The log began when the book already stood at 25%.
  const auto book = bookOf({
      legacy(BOOK_A, T0, 3800, 2500, 4400),
      legacy(BOOK_A, T0 + DAY, 3800, 4400, 6300),
  });

  EXPECT_EQ(book.paceBp(), 3800u);
  EXPECT_EQ(book.remainingSeconds(), 7400u);
}

TEST(ReadingStatsRegression, LegacySessionWithoutProgressDoesNotChangeThePace) {
  const auto book = bookOf({
      legacy(BOOK_A, T0, 1000, 0, 1000),
      legacy(BOOK_A, T0 + 3600, 5000, 1000, 1000),
  });

  EXPECT_EQ(book.seconds, 6000u);
  EXPECT_EQ(book.remainingSeconds(), 9000u);
}

TEST(ReadingStatsRegression, NoEstimateWhenFinishedOrPaceUnknown) {
  const auto finished = bookOf({legacy(BOOK_A, T0, 1000, 9000, 10000)});
  const auto barelyStarted = bookOf({legacy(BOOK_B, T0, 1000, 500, 550)});  // under 1% covered

  EXPECT_EQ(finished.remainingSeconds(), 0u);
  EXPECT_EQ(finished.remainingDays(), 0u);
  EXPECT_EQ(barelyStarted.remainingSeconds(), 0u);
}

TEST(ReadingStatsRegression, MeasuredSessionWithoutPagesOrProgressIsHarmless) {
  const auto book = bookOf({
      measured(BOOK_A, T0, 1000, 0, 1000, 1000, 50, 1000),
      measured(BOOK_A, T0 + DAY, 30, 1000, 1000, 0, 0, 1000),
  });

  EXPECT_EQ(book.paceSeconds(), 1030u);
  EXPECT_EQ(book.paceBp(), 1000u);
  EXPECT_EQ(book.sessions, 2u);
}

TEST(ReadingStatsRegression, OlderSessionArrivingLateDoesNotMoveTheProgress) {
  const auto book = bookOf({
      measured(BOOK_A, T0 + DAY, 500, 1000, 1500, 500, 25, 1500),
      measured(BOOK_A, T0, 1000, 0, 1000, 1000, 50, 1000),
  });

  EXPECT_EQ(book.progressBp, 1500u);
  EXPECT_EQ(book.firstStart, T0);
  EXPECT_EQ(book.lastStart, T0 + DAY);
}

TEST(ReadingStatsRegression, LongHistoryDoesNotOverflow) {
  ReadingStats::Book book{};
  // A thousand sessions of a full day each, every one covering the whole book: far beyond any real log.
  for (int i = 0; i < 1000; ++i) book.add(measured(BOOK_A, T0 + i, 86400, 0, 10000, 10000, 65535, 5000));

  EXPECT_EQ(book.remainingSeconds(), 43200u);  // half a book at a day per book
  EXPECT_GT(book.remainingDays(), 0u);
  EXPECT_GT(book.secondsPerPage(), 0u);
}

TEST(ReadingStatsRegression, RemainingDaysUseTheAveragePerCalendarDay) {
  // 1000 s on each of two days that are four days apart: 2000 s in 5 days, 400 s per day.
  const auto book = bookOf({
      measured(BOOK_A, T0, 1000, 0, 1000, 1000, 50, 1000),
      measured(BOOK_A, T0 + 4 * DAY, 1000, 1000, 2000, 1000, 50, 2000),
  });

  EXPECT_EQ(book.remainingSeconds(), 8000u);
  EXPECT_EQ(book.remainingDays(), 20u);
}

// --- Days ----------------------------------------------------------------------------------

TEST(ReadingStatsDays, LocalDayFollowsTheRecordedUtcOffset) {
  Session session = legacy(BOOK_A, 86400 * 100 + 23 * 3600, 60, 0, 0);  // 23:00 UTC on day 100
  EXPECT_EQ(ReadingStats::localDay(session), 100);
  session.tzMinutes = 60;
  EXPECT_EQ(ReadingStats::localDay(session), 101);
  session.startTime = 86400 * 100 + 1800;  // 00:30 UTC
  session.tzMinutes = -60;
  EXPECT_EQ(ReadingStats::localDay(session), 99);
}

TEST(ReadingStatsDays, CountsEachLocalDayOnce) {
  Session evening = measured(BOOK_A, T0, 600, 0, 100, 100, 5, 100);
  Session later = measured(BOOK_A, T0 + 3600, 600, 100, 200, 100, 5, 200);
  Session nextDay = measured(BOOK_A, T0 + DAY, 600, 200, 300, 100, 5, 300);
  const auto book = bookOf({evening, later, nextDay});

  EXPECT_EQ(book.sessions, 3u);
  EXPECT_EQ(book.activeDays, 2u);
  EXPECT_EQ(book.firstDay, ReadingStats::localDay(evening));
  EXPECT_EQ(book.lastDay, ReadingStats::localDay(nextDay));
}

// --- The book table ------------------------------------------------------------------------

TEST(ReadingStatsTable, GroupsByDocumentNewestFirst) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin());
  Session first = legacy(BOOK_A, T0 - 3 * DAY, 600, 0, 1000);
  first.title = "Old title";
  Session last = legacy(BOOK_A, T0 - DAY, 600, 1000, 2000);
  last.title = "New title";
  stats.add(first);
  stats.add(legacy(BOOK_B, T0 - 2 * DAY, 300, 0, 500));
  stats.add(last);
  stats.finish();

  ASSERT_EQ(stats.bookCount(), 2u);
  EXPECT_STREQ(stats.book(0).document, BOOK_A);
  EXPECT_STREQ(stats.book(0).title, "New title");
  EXPECT_EQ(stats.book(0).seconds, 1200u);
  EXPECT_EQ(stats.book(0).sessions, 2u);
  EXPECT_EQ(stats.book(0).progressBp, 2000u);
  EXPECT_STREQ(stats.book(1).document, BOOK_B);
  EXPECT_EQ(stats.totalSeconds(), 1500u);
  EXPECT_EQ(stats.sessionCount(), 3u);
}

TEST(ReadingStatsTable, FullTableDropsTheBookReadLongestAgo) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin());
  char document[33];
  for (size_t i = 0; i <= ReadingStats::MAX_BOOKS; ++i) {
    snprintf(document, sizeof(document), "%032zx", i);
    stats.add(legacy(document, T0 + static_cast<int64_t>(i), 60, 0, 100));
  }
  stats.finish();

  EXPECT_EQ(stats.bookCount(), ReadingStats::MAX_BOOKS);
  EXPECT_EQ(stats.totalSeconds(), 60u * (ReadingStats::MAX_BOOKS + 1));
  snprintf(document, sizeof(document), "%032zx", static_cast<size_t>(0));
  for (size_t i = 0; i < stats.bookCount(); ++i) EXPECT_STRNE(stats.book(i).document, document);
}

TEST(ReadingStatsTable, TruncatesLongTitlesOnACharacterBoundary) {
  std::string title(ReadingStats::TITLE_SIZE - 2, 'a');
  title += "\xC3\xA4\xC3\xA4";  // the first two-byte character would straddle the limit
  Session session = legacy(BOOK_A, T0, 60, 0, 100);
  session.title = title.c_str();
  const auto book = bookOf({session});

  EXPECT_EQ(std::string(book.title), std::string(ReadingStats::TITLE_SIZE - 2, 'a'));
}
