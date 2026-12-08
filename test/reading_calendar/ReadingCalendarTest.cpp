#include <gtest/gtest.h>

#include "ReadingCalendar.h"

namespace rc = readingcalendar;

namespace {
constexpr int64_t DAY = 86400;
constexpr int64_t HOUR = 3600;

int64_t utc(const int year, const int month, const int day, const int hour = 0, const int minute = 0) {
  return rc::dayFromDate(year, month, day) * DAY + hour * HOUR + minute * 60;
}
}  // namespace

TEST(ReadingCalendarDate, KnownDays) {
  EXPECT_EQ(rc::dayFromDate(1970, 1, 1), 0);
  EXPECT_EQ(rc::dayFromDate(2000, 3, 1), 11017);
  EXPECT_EQ(rc::dayFromDate(2026, 12, 7), 20794);
  EXPECT_EQ(rc::dayFromDate(1969, 12, 31), -1);
}

TEST(ReadingCalendarDate, RoundTripsEveryDayAcrossLeapYearsAndACenturyRule) {
  for (int32_t day = rc::dayFromDate(1899, 12, 1); day <= rc::dayFromDate(2101, 3, 1); ++day) {
    const rc::Date date = rc::dateFromDay(day);
    ASSERT_EQ(rc::dayFromDate(date.year, date.month, date.day), day);
    ASSERT_GE(date.month, 1);
    ASSERT_LE(date.month, 12);
    ASSERT_GE(date.day, 1);
    ASSERT_LE(date.day, rc::daysInMonth(date.year, date.month));
  }
}

TEST(ReadingCalendarDate, MonthLengths) {
  EXPECT_EQ(rc::daysInMonth(2026, 2), 28);
  EXPECT_EQ(rc::daysInMonth(2028, 2), 29);
  EXPECT_EQ(rc::daysInMonth(2100, 2), 28);  // a century year that is not a leap year
  EXPECT_EQ(rc::daysInMonth(2000, 2), 29);
  EXPECT_EQ(rc::daysInMonth(2026, 12), 31);
  EXPECT_EQ(rc::daysInMonth(2026, 11), 30);
}

TEST(ReadingCalendarDate, WeekdayStartsOnMonday) {
  EXPECT_EQ(rc::weekday(rc::dayFromDate(2026, 12, 7)), 0);  // a Monday
  EXPECT_EQ(rc::weekday(rc::dayFromDate(2026, 12, 13)), 6);
  EXPECT_EQ(rc::weekday(rc::dayFromDate(1970, 1, 1)), 3);
  EXPECT_EQ(rc::weekday(rc::dayFromDate(1969, 12, 28)), 6);
}

TEST(ReadingCalendarMonth, SumsEachDayOfTheMonthShown) {
  rc::Month month;
  month.begin(2026, 12, rc::dayFromDate(2026, 12, 7));
  month.add(utc(2026, 12, 1, 8), 600, 0);
  month.add(utc(2026, 12, 1, 20), 300, 0);
  month.add(utc(2026, 12, 7, 19), 2100, 0);
  month.add(utc(2026, 11, 30, 12), 999, 0);  // the month before
  month.add(utc(2027, 1, 1, 12), 111, 0);    // the month after

  EXPECT_EQ(month.dayCount(), 31);
  EXPECT_EQ(month.daySeconds(1), 900u);
  EXPECT_EQ(month.daySeconds(7), 2100u);
  EXPECT_EQ(month.daySeconds(2), 0u);
  EXPECT_EQ(month.monthSeconds(), 3000u);
  EXPECT_EQ(month.maxDaySeconds(), 2100u);
  EXPECT_EQ(month.activeDays(), 2);
  EXPECT_EQ(month.totalSeconds(), 4110u);
}

TEST(ReadingCalendarMonth, SessionAcrossMidnightIsSplitBetweenTheDays) {
  rc::Month month;
  month.begin(2026, 12, rc::Month::NO_DAY);
  month.add(utc(2026, 12, 3, 23, 50), 1800, 0);  // 10 min before midnight, 20 min after

  EXPECT_EQ(month.daySeconds(3), 600u);
  EXPECT_EQ(month.daySeconds(4), 1200u);
}

TEST(ReadingCalendarMonth, SessionAcrossTheEndOfTheMonthCountsOnlyItsPartInside) {
  rc::Month december;
  december.begin(2026, 12, rc::Month::NO_DAY);
  december.add(utc(2026, 11, 30, 23, 50), 1800, 0);
  december.add(utc(2026, 12, 31, 23, 50), 1800, 0);

  EXPECT_EQ(december.daySeconds(1), 1200u);
  EXPECT_EQ(december.daySeconds(31), 600u);
  EXPECT_EQ(december.monthSeconds(), 1800u);
  EXPECT_EQ(december.totalSeconds(), 3600u);
}

TEST(ReadingCalendarMonth, DayFollowsTheUtcOffsetRecordedWithTheSession) {
  rc::Month month;
  month.begin(2026, 12, rc::Month::NO_DAY);
  month.add(utc(2026, 12, 4, 23, 30), 600, 60);   // 00:30 on the 5th in UTC+1
  month.add(utc(2026, 12, 10, 0, 30), 600, -60);  // 23:30 on the 9th in UTC-1

  EXPECT_EQ(month.daySeconds(4), 0u);
  EXPECT_EQ(month.daySeconds(5), 600u);
  EXPECT_EQ(month.daySeconds(9), 600u);
  EXPECT_EQ(month.daySeconds(10), 0u);
}

TEST(ReadingCalendarMonth, TodayAndTheLastSevenDays) {
  rc::Month month;
  const int32_t today = rc::dayFromDate(2026, 12, 7);
  month.begin(2026, 11, today);  // the totals do not depend on the month shown
  month.add(utc(2026, 12, 7, 9), 100, 0);
  month.add(utc(2026, 12, 1, 9), 200, 0);   // first day of the seven
  month.add(utc(2026, 11, 30, 9), 400, 0);  // eight days back
  month.add(utc(2026, 12, 8, 9), 800, 0);   // dated after today by a wrong clock

  EXPECT_EQ(month.todaySeconds(), 100u);
  EXPECT_EQ(month.weekSeconds(), 300u);
  EXPECT_EQ(month.totalSeconds(), 1500u);
}

TEST(ReadingCalendarMonth, WithoutClockThereIsNoTodayButTheMonthStillSums) {
  rc::Month month;
  month.begin(2026, 12, rc::Month::NO_DAY);
  month.add(utc(2026, 12, 7, 9), 100, 0);

  EXPECT_EQ(month.todaySeconds(), 0u);
  EXPECT_EQ(month.weekSeconds(), 0u);
  EXPECT_EQ(month.daySeconds(7), 100u);
}

TEST(ReadingCalendarMonth, TracksTheSpanOfTheWholeLog) {
  rc::Month month;
  month.begin(2026, 12, rc::Month::NO_DAY);
  EXPECT_FALSE(month.hasHistory());
  month.add(utc(2026, 10, 12, 9), 100, 0);
  month.add(utc(2026, 12, 7, 9), 100, 0);
  month.add(utc(2026, 11, 2, 9), 100, 0);

  EXPECT_TRUE(month.hasHistory());
  EXPECT_EQ(month.earliestDay(), rc::dayFromDate(2026, 10, 12));
  EXPECT_EQ(month.latestDay(), rc::dayFromDate(2026, 12, 7));
}

TEST(ReadingCalendarMonth, BeginClearsThePreviousMonth) {
  rc::Month month;
  month.begin(2026, 12, rc::Month::NO_DAY);
  month.add(utc(2026, 12, 7, 9), 100, 0);
  month.begin(2026, 2, rc::Month::NO_DAY);

  EXPECT_EQ(month.dayCount(), 28);
  EXPECT_EQ(month.monthSeconds(), 0u);
  EXPECT_EQ(month.totalSeconds(), 0u);
  EXPECT_EQ(month.firstDay(), rc::dayFromDate(2026, 2, 1));
}

TEST(ReadingCalendarMonth, LeapDayBelongsToFebruary) {
  rc::Month month;
  month.begin(2028, 2, rc::Month::NO_DAY);
  month.add(utc(2028, 2, 29, 12), 500, 0);

  EXPECT_EQ(month.dayCount(), 29);
  EXPECT_EQ(month.daySeconds(29), 500u);
}

TEST(ReadingCalendarDay, SpreadsASessionOverTheHoursItCovers) {
  rc::Day day;
  day.begin(rc::dayFromDate(2026, 12, 7));
  day.add(utc(2026, 12, 7, 18, 50), 2400, 60);  // 19:50 local, 40 minutes

  EXPECT_EQ(day.hourSeconds(19), 600u);
  EXPECT_EQ(day.hourSeconds(20), 1800u);
  EXPECT_EQ(day.hourSeconds(18), 0u);
  EXPECT_EQ(day.daySeconds(), 2400u);
  EXPECT_EQ(day.maxHourSeconds(), 1800u);
}

TEST(ReadingCalendarDay, IgnoresOtherDaysAndTakesOnlyItsPartOfASessionAcrossMidnight) {
  rc::Day day;
  day.begin(rc::dayFromDate(2026, 12, 7));
  day.add(utc(2026, 12, 6, 12), 600, 0);
  day.add(utc(2026, 12, 8, 12), 600, 0);
  day.add(utc(2026, 12, 6, 23, 45), 1800, 0);  // 15 minutes before midnight, 15 after
  day.add(utc(2026, 12, 7, 23, 45), 1800, 0);

  EXPECT_EQ(day.hourSeconds(0), 900u);
  EXPECT_EQ(day.hourSeconds(23), 900u);
  EXPECT_EQ(day.daySeconds(), 1800u);
}

TEST(ReadingCalendarDay, PartOfGivesTheStartWithinTheDay) {
  rc::Day day;
  day.begin(rc::dayFromDate(2026, 12, 7));

  const auto inside = day.partOf(utc(2026, 12, 7, 19, 7), 2100, 0);
  EXPECT_EQ(inside.secondOfDay, 19u * 3600 + 7 * 60);
  EXPECT_EQ(inside.seconds, 2100u);

  const auto fromYesterday = day.partOf(utc(2026, 12, 6, 23, 45), 1800, 0);
  EXPECT_EQ(fromYesterday.secondOfDay, 0u);
  EXPECT_EQ(fromYesterday.seconds, 900u);

  EXPECT_EQ(day.partOf(utc(2026, 12, 9, 10), 600, 0).seconds, 0u);
}

TEST(ReadingCalendarDay, AnHourNeverHoldsMoreThanAnHour) {
  rc::Day day;
  day.begin(rc::dayFromDate(2026, 12, 7));
  // Overlapping log lines, as a clock set back between sessions produces.
  day.add(utc(2026, 12, 7, 10), 3000, 0);
  day.add(utc(2026, 12, 7, 10, 20), 3000, 0);

  EXPECT_EQ(day.hourSeconds(10), 3600u);
  EXPECT_EQ(day.hourSeconds(11), 600u);
}

TEST(ReadingCalendarDay, SessionLongerThanADayFillsTheWholeDay) {
  rc::Day day;
  day.begin(rc::dayFromDate(2026, 12, 7));
  day.add(utc(2026, 12, 6, 12), 3 * 86400, 0);

  for (int hour = 0; hour < 24; ++hour) EXPECT_EQ(day.hourSeconds(hour), 3600u);
  EXPECT_EQ(day.daySeconds(), 86400u);
}
