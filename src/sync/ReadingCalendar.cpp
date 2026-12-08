#include "ReadingCalendar.h"

#include <algorithm>

namespace readingcalendar {

// Civil-date conversion after Howard Hinnant's days_from_civil / civil_from_days.
int32_t dayFromDate(int year, const int month, const int day) {
  year -= month <= 2;
  const int era = (year >= 0 ? year : year - 399) / 400;
  const int yearOfEra = year - era * 400;
  const int dayOfYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
  const int dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
  return era * 146097 + dayOfEra - 719468;
}

Date dateFromDay(const int32_t day) {
  const int32_t shifted = day + 719468;
  const int era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
  const int dayOfEra = shifted - era * 146097;
  const int yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
  const int dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
  const int shiftedMonth = (5 * dayOfYear + 2) / 153;
  const int month = shiftedMonth < 10 ? shiftedMonth + 3 : shiftedMonth - 9;
  return Date{static_cast<int16_t>(yearOfEra + era * 400 + (month <= 2)), static_cast<uint8_t>(month),
              static_cast<uint8_t>(dayOfYear - (153 * shiftedMonth + 2) / 5 + 1)};
}

int daysInMonth(const int year, const int month) {
  const int next = month == 12 ? dayFromDate(year + 1, 1, 1) : dayFromDate(year, month + 1, 1);
  return next - dayFromDate(year, month, 1);
}

int weekday(const int32_t day) {
  // 1970-01-01 was a Thursday.
  const int32_t shifted = (day + 3) % 7;
  return shifted < 0 ? shifted + 7 : shifted;
}

void Month::begin(const int year, const int month, const int32_t todayLocalDay) {
  *this = Month{};
  shownYear = static_cast<int16_t>(year);
  shownMonth = static_cast<uint8_t>(month);
  days = static_cast<uint8_t>(daysInMonth(year, month));
  first = dayFromDate(year, month, 1);
  todayDay = todayLocalDay;
}

void Month::add(const int64_t startTime, const uint32_t seconds, const int tzMinutes) {
  forEachDayPart(startTime, seconds, tzMinutes, [this](const int32_t day, uint32_t, const uint32_t part) {
    if (total == 0) earliest = latest = day;
    earliest = std::min(earliest, day);
    latest = std::max(latest, day);
    total += part;
    if (day >= first && day < first + days) {
      perDay[day - first] += part;
      monthTotal += part;
    }
    if (todayDay != NO_DAY) {
      if (day == todayDay) today += part;
      if (day <= todayDay && day > todayDay - 7) week += part;
    }
  });
}

uint32_t Month::maxDaySeconds() const { return *std::max_element(perDay, perDay + days); }

int Month::activeDays() const {
  return static_cast<int>(std::count_if(perDay, perDay + days, [](const uint32_t value) { return value > 0; }));
}

void Day::begin(const int32_t day) {
  *this = Day{};
  shownDay = day;
}

Day::Part Day::partOf(const int64_t startTime, const uint32_t seconds, const int tzMinutes) const {
  Part result{0, 0};
  forEachDayPart(startTime, seconds, tzMinutes,
                 [this, &result](const int32_t day, const uint32_t secondOfDay, const uint32_t part) {
                   if (day == shownDay) result = Part{secondOfDay, part};
                 });
  return result;
}

void Day::add(const int64_t startTime, const uint32_t seconds, const int tzMinutes) {
  Part part = partOf(startTime, seconds, tzMinutes);
  dayTotal += part.seconds;
  while (part.seconds > 0) {
    const uint32_t hour = part.secondOfDay / 3600;
    const uint32_t room = 3600 - part.secondOfDay % 3600;
    const uint32_t slice = std::min(part.seconds, room);
    // Two sessions cannot overlap in time, but a wrong clock can make their log lines do so.
    perHour[hour] = std::min<uint32_t>(3600, perHour[hour] + slice);
    part.secondOfDay += slice;
    part.seconds -= slice;
  }
}

uint32_t Day::maxHourSeconds() const { return *std::max_element(perHour, perHour + 24); }

}  // namespace readingcalendar
