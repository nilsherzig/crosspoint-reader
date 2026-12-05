#include <gtest/gtest.h>

#include <cstdio>
#include <string>

#include "ReadingStats.h"

namespace {
constexpr int64_t DAY = 86400;
constexpr int64_t TODAY = 1800000000;  // local midnight handed in by the owner
constexpr char BOOK_A[] = "0123456789abcdef0123456789abcdef";
constexpr char BOOK_B[] = "fedcba9876543210fedcba9876543210";
}  // namespace

TEST(ReadingStats, SumsPeriodsRelativeToToday) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin(TODAY));
  stats.add(BOOK_A, "A", TODAY + 3600, 600, 0, 100);        // today
  stats.add(BOOK_A, "A", TODAY - 6 * DAY, 300, 100, 200);   // first day of the 7-day window
  stats.add(BOOK_A, "A", TODAY - 7 * DAY, 200, 200, 300);   // 30 days only
  stats.add(BOOK_A, "A", TODAY - 30 * DAY, 100, 300, 400);  // total only
  stats.finish();

  EXPECT_TRUE(stats.hasPeriods());
  EXPECT_EQ(stats.todaySeconds(), 600u);
  EXPECT_EQ(stats.weekSeconds(), 900u);
  EXPECT_EQ(stats.monthSeconds(), 1100u);
  EXPECT_EQ(stats.totalSeconds(), 1200u);
  EXPECT_EQ(stats.sessionCount(), 4u);
}

TEST(ReadingStats, WithoutClockOnlyTotalsCount) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin(0));
  stats.add(BOOK_A, "A", TODAY, 600, 0, 100);
  EXPECT_FALSE(stats.hasPeriods());
  EXPECT_EQ(stats.todaySeconds(), 0u);
  EXPECT_EQ(stats.totalSeconds(), 600u);
}

TEST(ReadingStats, GroupsByDocumentNewestFirst) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin(TODAY));
  stats.add(BOOK_A, "Old title", TODAY - 3 * DAY, 600, 0, 1000);
  stats.add(BOOK_B, "B", TODAY - 2 * DAY, 300, 0, 500);
  stats.add(BOOK_A, "New title", TODAY - DAY, 600, 1000, 2000);
  stats.finish();

  ASSERT_EQ(stats.bookCount(), 2u);
  EXPECT_STREQ(stats.book(0).document, BOOK_A);
  EXPECT_STREQ(stats.book(0).title, "New title");
  EXPECT_EQ(stats.book(0).seconds, 1200u);
  EXPECT_EQ(stats.book(0).sessions, 2u);
  EXPECT_EQ(stats.book(0).progressBp, 2000u);
  EXPECT_STREQ(stats.book(1).document, BOOK_B);
}

TEST(ReadingStats, EstimatesRemainingTimeFromPaceAndDailyAverage) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin(TODAY));
  // 2000 s for 20% over two days: 100 s per percent, 1000 s per day.
  stats.add(BOOK_A, "A", TODAY - DAY, 1000, 0, 1000);
  stats.add(BOOK_A, "A", TODAY, 1000, 1000, 2000);
  stats.finish();

  EXPECT_EQ(stats.book(0).remainingSeconds(), 8000u);
  EXPECT_EQ(stats.book(0).remainingDays(), 8u);
}

TEST(ReadingStats, RereadingDoesNotChangeThePace) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin(TODAY));
  stats.add(BOOK_A, "A", TODAY, 1000, 0, 1000);
  stats.add(BOOK_A, "A", TODAY + 3600, 5000, 1000, 1000);  // no progress
  stats.finish();

  EXPECT_EQ(stats.book(0).remainingSeconds(), 9000u);
}

TEST(ReadingStats, NoEstimateWhenFinishedOrPaceUnknown) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin(TODAY));
  stats.add(BOOK_A, "A", TODAY, 1000, 9000, 10000);
  stats.add(BOOK_B, "B", TODAY, 1000, 500, 550);  // under 1% covered
  stats.finish();

  EXPECT_EQ(stats.book(0).remainingSeconds(), 0u);
  EXPECT_EQ(stats.book(0).remainingDays(), 0u);
  EXPECT_EQ(stats.book(1).remainingSeconds(), 0u);
}

TEST(ReadingStats, FullTableDropsTheBookReadLongestAgo) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin(TODAY));
  char document[33];
  for (size_t i = 0; i <= ReadingStats::MAX_BOOKS; ++i) {
    snprintf(document, sizeof(document), "%032zx", i);
    stats.add(document, "T", TODAY + static_cast<int64_t>(i), 60, 0, 100);
  }
  stats.finish();

  EXPECT_EQ(stats.bookCount(), ReadingStats::MAX_BOOKS);
  EXPECT_EQ(stats.totalSeconds(), 60u * (ReadingStats::MAX_BOOKS + 1));
  snprintf(document, sizeof(document), "%032zx", static_cast<size_t>(0));
  for (size_t i = 0; i < stats.bookCount(); ++i) EXPECT_STRNE(stats.book(i).document, document);
}

TEST(ReadingStats, TruncatesLongTitlesOnACharacterBoundary) {
  ReadingStats stats;
  ASSERT_TRUE(stats.begin(TODAY));
  std::string title(ReadingStats::TITLE_SIZE - 2, 'a');
  title += "\xC3\xA4\xC3\xA4";  // the first two-byte character would straddle the limit
  stats.add(BOOK_A, title.c_str(), TODAY, 60, 0, 100);

  EXPECT_EQ(std::string(stats.book(0).title), std::string(ReadingStats::TITLE_SIZE - 2, 'a'));
}
