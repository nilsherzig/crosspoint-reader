#include "ReadingStatsUi.h"

#include <I18n.h>

#include <cstdio>
#include <ctime>

#include "ReadingChartLayout.h"
#include "components/UITheme.h"
#include "sync/ReadingCalendar.h"

namespace fui = freeink::ui;

namespace readingstatsui {

void formatDuration(char* out, const size_t size, const uint32_t seconds) {
  const unsigned minutes = (seconds + 30) / 60;
  if (minutes >= 60 && minutes % 60 == 0) {
    snprintf(out, size, tr(STR_STATS_HOURS), minutes / 60);
  } else if (minutes >= 60) {
    snprintf(out, size, tr(STR_STATS_HOURS_MINUTES), minutes / 60, minutes % 60);
  } else {
    snprintf(out, size, tr(STR_STATS_MINUTES), minutes);
  }
}

void formatShortDuration(char* out, const size_t size, const uint32_t seconds) {
  if (seconds >= 600) {
    formatDuration(out, size, seconds);
  } else if (seconds >= 60) {
    snprintf(out, size, tr(STR_STATS_MINUTES_SECONDS), static_cast<unsigned>(seconds / 60),
             static_cast<unsigned>(seconds % 60));
  } else {
    snprintf(out, size, tr(STR_STATS_SECONDS), static_cast<unsigned>(seconds));
  }
}

const char* monthName(const int month) {
  static constexpr StrId NAMES[] = {
      StrId::STR_FLASHCARD_MONTH_JAN, StrId::STR_FLASHCARD_MONTH_FEB, StrId::STR_FLASHCARD_MONTH_MAR,
      StrId::STR_FLASHCARD_MONTH_APR, StrId::STR_FLASHCARD_MONTH_MAY, StrId::STR_FLASHCARD_MONTH_JUN,
      StrId::STR_FLASHCARD_MONTH_JUL, StrId::STR_FLASHCARD_MONTH_AUG, StrId::STR_FLASHCARD_MONTH_SEP,
      StrId::STR_FLASHCARD_MONTH_OCT, StrId::STR_FLASHCARD_MONTH_NOV, StrId::STR_FLASHCARD_MONTH_DEC};
  return I18n::getInstance().get(NAMES[month >= 1 && month <= 12 ? month - 1 : 0]);
}

const char* weekdayName(const int weekday) {
  static constexpr StrId NAMES[] = {StrId::STR_STATS_WEEKDAY_MON, StrId::STR_STATS_WEEKDAY_TUE,
                                    StrId::STR_STATS_WEEKDAY_WED, StrId::STR_STATS_WEEKDAY_THU,
                                    StrId::STR_STATS_WEEKDAY_FRI, StrId::STR_STATS_WEEKDAY_SAT,
                                    StrId::STR_STATS_WEEKDAY_SUN};
  return I18n::getInstance().get(NAMES[weekday >= 0 && weekday <= 6 ? weekday : 0]);
}

void formatDate(char* out, const size_t size, const int32_t day) {
  const readingcalendar::Date date = readingcalendar::dateFromDay(day);
  snprintf(out, size, tr(STR_STATS_DATE), static_cast<unsigned>(date.day), monthName(date.month),
           static_cast<unsigned>(date.year));
}

int32_t today() {
  // The clock sessions are stamped from, so today matches their days.
  const int64_t now = readingSessionLog::clockNow();
  if (now <= 0) return readingcalendar::Month::NO_DAY;
  const time_t current = static_cast<time_t>(now);
  struct tm local;
  localtime_r(&current, &local);
  return readingcalendar::dayFromDate(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
}

ReadingStats::Session toSession(const readingSessionLog::Entry& entry) {
  ReadingStats::Session session;
  session.document = entry.document;
  session.title = entry.title;
  session.startTime = entry.startTime;
  session.seconds = entry.seconds;
  session.tzMinutes = entry.tzMinutes;
  session.startProgressBp = entry.startProgressBp;
  session.endProgressBp = entry.endProgressBp;
  session.measured = entry.measured;
  session.readBp = entry.readProgressBp;
  session.pages = entry.pages;
  session.positionBp = entry.positionBp;
  return session;
}

void drawBarChart(fui::DrawTarget& target, const fui::ThemeTokens& theme, const fui::Rect area, const BarChart& chart) {
  if (area.empty() || chart.count <= 0 || !chart.values) return;
  fui::TextStyle labelStyle = theme.smallText;
  const int16_t labelHeight = target.lineHeight(labelStyle.font);
  constexpr int16_t MARKER_BAND = 7;
  const fui::Paint ink = fui::Paint::solid(theme.bodyText.color);

  // Top to bottom: scale label, plot, marker band, bar numbers.
  const int16_t plotTop = static_cast<int16_t>(area.y + labelHeight + theme.spaceXs);
  const int16_t baseline = static_cast<int16_t>(area.bottom() - labelHeight - MARKER_BAND);
  const int plotHeight = baseline - plotTop;
  if (plotHeight <= 0) return;

  if (chart.scaleLabel) {
    fui::TextStyle scaleStyle = labelStyle;
    scaleStyle.align = fui::TextAlign::Right;
    target.text(fui::Rect{area.x, area.y, area.width, labelHeight}, chart.scaleLabel, scaleStyle);
  }
  target.line(fui::Point{area.x, plotTop}, fui::Point{static_cast<int16_t>(area.right() - 1), plotTop}, 1,
              fui::Paint::solid(fui::Color::LightGray));
  target.line(fui::Point{area.x, baseline}, fui::Point{static_cast<int16_t>(area.right() - 1), baseline}, 1, ink);

  const readingchart::Bars bars = readingchart::layoutBars(area.x, area.width, chart.count);
  if (bars.barWidth <= 0) return;
  const int16_t barInset = static_cast<int16_t>((bars.slot - bars.barWidth) / 2);
  for (int i = 0; i < chart.count; ++i) {
    const int16_t slotX = static_cast<int16_t>(bars.originX + i * bars.slot);
    const int height = readingchart::barHeight(chart.values[i], chart.scaleMax, plotHeight);
    if (height > 0) {
      target.fill(fui::Rect{static_cast<int16_t>(slotX + barInset), static_cast<int16_t>(baseline - height),
                            bars.barWidth, static_cast<int16_t>(height)},
                  ink);
    }
    if (i == chart.marked) {
      const int16_t center = static_cast<int16_t>(slotX + bars.slot / 2);
      const int16_t top = static_cast<int16_t>(baseline + 2);
      target.triangle(fui::Point{center, top},
                      fui::Point{static_cast<int16_t>(center - 4), static_cast<int16_t>(top + 5)},
                      fui::Point{static_cast<int16_t>(center + 4), static_cast<int16_t>(top + 5)}, ink);
    }
    if (chart.labelStep > 0 && i % chart.labelStep == 0) {
      char number[8];
      snprintf(number, sizeof(number), "%d", chart.firstLabel + i);
      const int16_t width = target.measureText(labelStyle.font, number, labelStyle).width;
      int16_t x = chart.labelAtSlotStart ? slotX : static_cast<int16_t>(slotX + (bars.slot - width) / 2);
      if (x + width > area.right()) x = static_cast<int16_t>(area.right() - width);
      if (x < area.x) x = area.x;
      target.text(fui::Rect{x, static_cast<int16_t>(baseline + MARKER_BAND), width, labelHeight}, number, labelStyle);
    }
  }
}

void placeBelowHeader(UiAppHost::UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
}

void stepBand(UiAppHost::UiScreen& screen, const char* title, const fui::ActionId action, const bool canStepBack,
              const bool canStepForward) {
  const fui::ThemeTokens& theme = screen.theme();
  fui::DrawTarget& target = screen.target();
  const int16_t side = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  const fui::Rect band = screen.takeTop(theme.minTouchSize, theme.spaceSm);
  const int16_t arrowWidth = static_cast<int16_t>(theme.minTouchSize + side);

  fui::TextStyle titleStyle = theme.bodyText;
  titleStyle.align = fui::TextAlign::Center;
  titleStyle.bold = true;
  const int16_t titleHeight = target.lineHeight(titleStyle.font);
  target.text(fui::Rect{static_cast<int16_t>(band.x + arrowWidth),
                        static_cast<int16_t>(band.y + (band.height - titleHeight) / 2),
                        static_cast<int16_t>(band.width - 2 * arrowWidth), titleHeight},
              title, titleStyle);

  const fui::Paint ink = fui::Paint::solid(theme.bodyText.color);
  const int16_t middle = static_cast<int16_t>(band.y + band.height / 2);
  constexpr int16_t ARROW = 10;
  if (canStepBack) {
    screen.frame().hit(fui::Rect{band.x, band.y, arrowWidth, band.height}, action, -1, fui::InputTouch);
    const int16_t tip = static_cast<int16_t>(band.x + side);
    target.triangle(fui::Point{tip, middle},
                    fui::Point{static_cast<int16_t>(tip + ARROW), static_cast<int16_t>(middle - ARROW)},
                    fui::Point{static_cast<int16_t>(tip + ARROW), static_cast<int16_t>(middle + ARROW)}, ink);
  }
  if (canStepForward) {
    screen.frame().hit(fui::Rect{static_cast<int16_t>(band.right() - arrowWidth), band.y, arrowWidth, band.height},
                       action, 1, fui::InputTouch);
    const int16_t tip = static_cast<int16_t>(band.right() - side);
    target.triangle(fui::Point{tip, middle},
                    fui::Point{static_cast<int16_t>(tip - ARROW), static_cast<int16_t>(middle - ARROW)},
                    fui::Point{static_cast<int16_t>(tip - ARROW), static_cast<int16_t>(middle + ARROW)}, ink);
  }
}

fui::Rect takeChartArea(UiAppHost::UiScreen& screen) {
  const int16_t side = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  // A fixed height in portrait; landscape leaves the list half of the body.
  const int16_t bodyHeight = screen.body().height;
  const int16_t height = static_cast<int16_t>(bodyHeight > 500 ? 170 : bodyHeight / 2);
  return screen.takeTop(height, screen.theme().spaceMd).inset(fui::Insets{0, side, 0, side});
}

}  // namespace readingstatsui
