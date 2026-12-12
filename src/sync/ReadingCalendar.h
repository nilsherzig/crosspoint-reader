#pragma once

#include <cstddef>
#include <cstdint>

// Reading time by local day and by minute, summed from the session log. No I/O and no allocation.
// A local day is counted from 1970-01-01 in the UTC offset recorded with each session, so a
// session keeps its day when the time zone or daylight saving changes later.
namespace readingcalendar {

struct Date {
  int16_t year;
  uint8_t month;  // 1..12
  uint8_t day;    // 1..31
};

int32_t dayFromDate(int year, int month, int day);
Date dateFromDay(int32_t day);
int daysInMonth(int year, int month);
// 0 = Monday .. 6 = Sunday.
int weekday(int32_t day);

// Calls visit(day, secondOfDay, seconds) for each local day a session covers, splitting at midnight.
// A session is laid out from its start as one unbroken stretch of its active seconds.
template <typename Visit>
void forEachDayPart(const int64_t startTime, const uint32_t seconds, const int tzMinutes, Visit&& visit) {
  constexpr int64_t DAY_SECONDS = 86400;
  const int64_t local = startTime + static_cast<int64_t>(tzMinutes) * 60;
  int64_t day = (local - (local < 0 ? DAY_SECONDS - 1 : 0)) / DAY_SECONDS;
  uint32_t secondOfDay = static_cast<uint32_t>(local - day * DAY_SECONDS);
  uint32_t left = seconds;
  while (left > 0) {
    const uint32_t part = left < DAY_SECONDS - secondOfDay ? left : static_cast<uint32_t>(DAY_SECONDS - secondOfDay);
    visit(static_cast<int32_t>(day), secondOfDay, part);
    left -= part;
    secondOfDay = 0;
    ++day;
  }
}

// Reading time per day of one month, with totals that do not depend on the month shown.
class Month {
 public:
  // today is the current local day; pass NO_DAY when the clock is not set.
  static constexpr int32_t NO_DAY = INT32_MIN;
  void begin(int year, int month, int32_t today);
  void add(int64_t startTime, uint32_t seconds, int tzMinutes);

  int year() const { return shownYear; }
  int month() const { return shownMonth; }
  int dayCount() const { return days; }
  int32_t firstDay() const { return first; }
  // day is 1..dayCount().
  uint32_t daySeconds(const int day) const { return perDay[day - 1]; }
  uint32_t monthSeconds() const { return monthTotal; }
  uint32_t maxDaySeconds() const;
  int activeDays() const;

  uint32_t todaySeconds() const { return today; }
  uint32_t weekSeconds() const { return week; }  // today and the six days before
  uint32_t totalSeconds() const { return total; }
  // Earliest and latest local day with reading time in the whole log; hasHistory() is false for an empty log.
  bool hasHistory() const { return total > 0; }
  int32_t earliestDay() const { return earliest; }
  int32_t latestDay() const { return latest; }

 private:
  uint32_t perDay[31] = {};
  int32_t first = 0;
  int32_t todayDay = NO_DAY;
  int32_t earliest = 0;
  int32_t latest = 0;
  uint32_t monthTotal = 0;
  uint32_t today = 0;
  uint32_t week = 0;
  uint32_t total = 0;
  int16_t shownYear = 1970;
  uint8_t shownMonth = 1;
  uint8_t days = 31;
};

// Reading time of one local day, with the minutes it was read in.
class Day {
 public:
  void begin(int32_t day);
  void add(int64_t startTime, uint32_t seconds, int tzMinutes);

  int32_t day() const { return shownDay; }
  uint32_t daySeconds() const { return dayTotal; }
  // Whether any minute that overlaps [fromSecond, toSecond) of the day was read in.
  bool readBetween(uint32_t fromSecond, uint32_t toSecond) const;
  // Seconds of this session that fall on the day shown, and the second of the day they start at.
  // Returns 0 seconds when the session does not touch the day.
  struct Part {
    uint32_t secondOfDay;
    uint32_t seconds;
  };
  Part partOf(int64_t startTime, uint32_t seconds, int tzMinutes) const;

 private:
  static constexpr int MINUTES = 1440;
  uint8_t readMinutes[MINUTES / 8] = {};
  uint32_t dayTotal = 0;
  int32_t shownDay = 0;
};

}  // namespace readingcalendar
