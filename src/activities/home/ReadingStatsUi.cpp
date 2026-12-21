#include "ReadingStatsUi.h"

#include <FreeInkUIIcon.h>
#include <I18n.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "ReadingChartLayout.h"
#include "components/UITheme.h"
#include "components/icons/opdsIcons.h"
#include "fontIds.h"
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

void bindFigureFont(fui::GfxRendererTarget& target) {
  target.setFont(fui::GfxRendererTarget::FONT_NOTOSANS_18, NOTOSANS_18_FONT_ID);
}

fui::TextStyle figureStyle() {
  fui::TextStyle style;
  style.font = fui::GfxRendererTarget::FONT_NOTOSANS_18;
  style.bold = true;
  return style;
}

bool canStepMonth(const readingcalendar::Month& month, const int32_t today, const int delta) {
  if (!month.hasHistory()) return false;
  // Months outside the log, and after the current one, have nothing to show.
  if (delta < 0) return month.earliestDay() < month.firstDay();
  const int32_t last = today != readingcalendar::Month::NO_DAY && today > month.latestDay() ? today : month.latestDay();
  return last >= month.firstDay() + month.dayCount();
}

namespace {

void drawMonthBars(fui::DrawTarget& target, const fui::ThemeTokens& theme, const fui::Rect area,
                   const readingcalendar::Month& month, const int32_t today) {
  const fui::TextStyle labelStyle = theme.smallText;
  const int16_t labelHeight = target.lineHeight(labelStyle.font);
  constexpr int16_t MARKER_BAND = 9;
  const fui::Paint ink = fui::Paint::solid(theme.bodyText.color);
  const fui::Paint grid = fui::Paint::dither(fui::Color::DarkGray);

  // Top to bottom: scale label, plot, marker band, day numbers.
  const int16_t plotTop = static_cast<int16_t>(area.y + labelHeight);
  const int16_t baseline = static_cast<int16_t>(area.bottom() - labelHeight - MARKER_BAND);
  const int plotHeight = baseline - plotTop;
  if (plotHeight <= 0) return;

  const uint32_t scaleMax = readingchart::scaleFor(month.maxDaySeconds());
  char label[20];
  formatDuration(label, sizeof(label), scaleMax);
  fui::TextStyle scaleStyle = labelStyle;
  scaleStyle.align = fui::TextAlign::Right;
  target.text(fui::Rect{area.x, area.y, area.width, labelHeight}, label, scaleStyle);
  for (const int16_t y : {plotTop, static_cast<int16_t>(plotTop + plotHeight / 2)}) {
    target.fill(fui::Rect{area.x, y, area.width, 1}, grid);
  }

  const readingchart::Bars bars = readingchart::layoutBars(area.x, area.width, month.dayCount());
  if (bars.barWidth <= 0) return;
  const int16_t barInset = static_cast<int16_t>((bars.slot - bars.barWidth) / 2);
  for (int i = 0; i < month.dayCount(); ++i) {
    const int16_t slotX = static_cast<int16_t>(bars.originX + i * bars.slot);
    const int height = readingchart::barHeight(month.daySeconds(i + 1), scaleMax, plotHeight);
    if (height > 0) {
      target.fill(fui::Rect{static_cast<int16_t>(slotX + barInset), static_cast<int16_t>(baseline - height),
                            bars.barWidth, static_cast<int16_t>(height)},
                  ink);
    }
    if (month.firstDay() + i == today) {
      const int16_t center = static_cast<int16_t>(slotX + bars.slot / 2);
      const int16_t top = static_cast<int16_t>(baseline + 4);
      target.triangle(fui::Point{center, top},
                      fui::Point{static_cast<int16_t>(center - 5), static_cast<int16_t>(top + 6)},
                      fui::Point{static_cast<int16_t>(center + 5), static_cast<int16_t>(top + 6)}, ink);
    }
    if (i % 7 == 0) {
      snprintf(label, sizeof(label), "%d", i + 1);
      const int16_t width = target.measureText(labelStyle.font, label, labelStyle).width;
      int16_t x = static_cast<int16_t>(slotX + (bars.slot - width) / 2);
      if (x + width > area.right()) x = static_cast<int16_t>(area.right() - width);
      if (x < area.x) x = area.x;
      target.text(fui::Rect{x, static_cast<int16_t>(baseline + MARKER_BAND), width, labelHeight}, label, labelStyle);
    }
  }
  target.fill(fui::Rect{area.x, baseline, area.width, 2}, ink);
}

}  // namespace

void monthOverview(UiAppHost::UiScreen& screen, const readingcalendar::Month& month, const int32_t today,
                   const fui::ActionId stepAction) {
  const fui::ThemeTokens& theme = screen.theme();
  fui::DrawTarget& target = screen.target();
  const int16_t side = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  const fui::Insets sides{0, side, 0, side};

  char text[40];
  snprintf(text, sizeof(text), tr(STR_STATS_MONTH_YEAR), monthName(month.month()), static_cast<unsigned>(month.year()));
  fui::TextStyle titleStyle = theme.bodyText;
  titleStyle.bold = true;
  stepBand(screen, text, titleStyle, stepAction, canStepMonth(month, today, -1), canStepMonth(month, today, 1));

  // The total on the left; the days it is spread over and their average on the right.
  const int16_t smallHeight = target.lineHeight(theme.smallText.font);
  const int16_t figureHeight = target.lineHeight(figureStyle().font);
  const int16_t summaryHeight = figureHeight > 2 * smallHeight ? figureHeight : static_cast<int16_t>(2 * smallHeight);
  const fui::Rect summary = screen.takeTop(summaryHeight, theme.spaceSm).inset(sides);
  formatDuration(text, sizeof(text), month.monthSeconds());
  target.text(summary, text, figureStyle());

  fui::TextStyle noteStyle = theme.smallText;
  noteStyle.align = fui::TextAlign::Right;
  const int16_t noteTop = static_cast<int16_t>(summary.y + (summaryHeight - 2 * smallHeight) / 2);
  const int activeDays = month.activeDays();
  snprintf(text, sizeof(text), tr(STR_STATS_DAYS_READ), static_cast<unsigned>(activeDays),
           static_cast<unsigned>(month.dayCount()));
  target.text(fui::Rect{summary.x, noteTop, summary.width, smallHeight}, text, noteStyle);
  if (activeDays > 0) {
    char average[20];
    formatDuration(average, sizeof(average), month.monthSeconds() / activeDays);
    snprintf(text, sizeof(text), tr(STR_STATS_AVERAGE), average);
    target.text(fui::Rect{summary.x, static_cast<int16_t>(noteTop + smallHeight), summary.width, smallHeight}, text,
                noteStyle);
  }

  // A fixed height in portrait; landscape leaves the list half of the body.
  const int16_t bodyHeight = screen.body().height;
  const int16_t chartHeight = static_cast<int16_t>(bodyHeight > 500 ? 190 : bodyHeight / 2);
  drawMonthBars(target, theme, screen.takeTop(chartHeight, theme.spaceMd).inset(sides), month, today);
}

fui::BitmapRef ProgressDisc::draw(const uint16_t progressBp) {
  // Ink is bit 1. Distances and angles are taken from the center, between the middle pixels.
  memset(bits, 0, sizeof(bits));
  constexpr float OUTER = 14.5f;
  constexpr float RING = 12.5f;
  constexpr float PIE = 10.0f;
  const float end = static_cast<float>(progressBp) / 10000.0f;
  for (int y = 0; y < SIZE; ++y) {
    for (int x = 0; x < SIZE; ++x) {
      const float dx = static_cast<float>(x) - (SIZE - 1) / 2.0f;
      const float dy = static_cast<float>(y) - (SIZE - 1) / 2.0f;
      const float distance = sqrtf(dx * dx + dy * dy);
      if (distance > OUTER) continue;
      bool ink = distance >= RING;
      if (progressBp >= 10000) {
        // A finished book is a full disc with a tick cut out.
        const bool shortLeg = x >= 9 && x <= 14 && abs(y - (x + 7)) <= 1;
        const bool longLeg = x >= 14 && x <= 22 && abs(y - (35 - x)) <= 1;
        ink = !shortLeg && !longLeg;
      } else if (distance <= PIE) {
        // 0 at the top, growing clockwise to 1.
        float turn = atan2f(dx, -dy) / (2.0f * static_cast<float>(M_PI));
        if (turn < 0) turn += 1.0f;
        ink = turn < end;
      }
      if (ink) bits[(y * SIZE + x) / 8] |= static_cast<uint8_t>(0x80 >> (x % 8));
    }
  }
  fui::BitmapRef ref;
  ref.data = bits;
  ref.width = SIZE;
  ref.height = SIZE;
  ref.format = fui::BitmapFormat::BW1;
  return ref;
}

void dayTimeline(UiAppHost::UiScreen& screen, const readingcalendar::Day& day) {
  const fui::ThemeTokens& theme = screen.theme();
  fui::DrawTarget& target = screen.target();
  const fui::TextStyle labelStyle = theme.smallText;
  const int16_t labelHeight = target.lineHeight(labelStyle.font);
  constexpr int16_t TRACK_HEIGHT = 48;
  const int16_t side = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  const fui::Rect area = screen.takeTop(static_cast<int16_t>(TRACK_HEIGHT + theme.spaceXs + labelHeight), theme.spaceMd)
                             .inset(fui::Insets{0, side, 0, side});
  if (area.width < 8) return;

  const fui::Paint ink = fui::Paint::solid(theme.bodyText.color);
  const fui::Rect track{area.x, area.y, area.width, TRACK_HEIGHT};
  // Inside the 1 px border.
  const int16_t innerX = static_cast<int16_t>(track.x + 1);
  const int16_t innerTop = static_cast<int16_t>(track.y + 1);
  const int16_t innerWidth = static_cast<int16_t>(track.width - 2);
  const int16_t innerHeight = static_cast<int16_t>(track.height - 2);

  // A dotted line every six hours.
  for (int quarter = 1; quarter < 4; ++quarter) {
    const int16_t x = static_cast<int16_t>(innerX + innerWidth * quarter / 4);
    target.fill(fui::Rect{x, innerTop, 1, innerHeight}, fui::Paint::dither(fui::Color::DarkGray));
  }

  // One rectangle per run of columns read in; a run is at least 2 px wide so a short session shows.
  int runStart = -1;
  for (int column = 0; column <= innerWidth; ++column) {
    const bool read = column < innerWidth && day.readBetween(readingchart::timelineSecond(column, innerWidth),
                                                             readingchart::timelineSecond(column + 1, innerWidth));
    if (read && runStart < 0) runStart = column;
    if (!read && runStart >= 0) {
      int width = column - runStart;
      if (width < 2) {
        width = 2;
        if (runStart + width > innerWidth) runStart = innerWidth - width;
      }
      target.fill(
          fui::Rect{static_cast<int16_t>(innerX + runStart), innerTop, static_cast<int16_t>(width), innerHeight}, ink);
      runStart = -1;
    }
  }
  target.stroke(track, ink, 1);

  const int16_t labelY = static_cast<int16_t>(track.bottom() + theme.spaceXs);
  for (int quarter = 0; quarter <= 4; ++quarter) {
    char number[4];
    snprintf(number, sizeof(number), "%d", quarter * 6);
    const int16_t width = target.measureText(labelStyle.font, number, labelStyle).width;
    int16_t x = static_cast<int16_t>(innerX + innerWidth * quarter / 4 - width / 2);
    if (x < area.x) x = area.x;
    if (x + width > area.right()) x = static_cast<int16_t>(area.right() - width);
    target.text(fui::Rect{x, labelY, width, labelHeight}, number, labelStyle);
  }
}

void placeBelowHeader(UiAppHost::UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
}

void stepBand(UiAppHost::UiScreen& screen, const char* title, fui::TextStyle titleStyle, const fui::ActionId action,
              const bool canStepBack, const bool canStepForward) {
  const fui::ThemeTokens& theme = screen.theme();
  fui::DrawTarget& target = screen.target();
  const int16_t side = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  const fui::Rect band = screen.takeTop(theme.minTouchSize, theme.spaceSm);
  const int16_t arrowWidth = static_cast<int16_t>(theme.minTouchSize + side);

  titleStyle.align = fui::TextAlign::Center;
  target.text(fui::Rect{static_cast<int16_t>(band.x + arrowWidth), band.y,
                        static_cast<int16_t>(band.width - 2 * arrowWidth), band.height},
              title, titleStyle);

  const auto arrow = [&](const bool back) {
    const int16_t x = back ? band.x : static_cast<int16_t>(band.right() - arrowWidth);
    screen.frame().hit(fui::Rect{x, band.y, arrowWidth, band.height}, action, back ? -1 : 1, fui::InputTouch);
    const fui::BitmapRef icon = fui::bitmapFromIcon(back ? icon_page_prev_32 : icon_page_next_32);
    // The chevron's ink starts a quarter into its bitmap; the offset puts it on the content edge.
    const int16_t size = static_cast<int16_t>(icon.width);
    const int16_t bearing = static_cast<int16_t>(size / 4);
    const int16_t iconX = static_cast<int16_t>(back ? band.x + side - bearing : band.right() - side - size + bearing);
    target.bitmap(fui::Rect{iconX, static_cast<int16_t>(band.y + (band.height - size) / 2), size, size}, icon,
                  fui::BitmapMode::Center);
  };
  if (canStepBack) arrow(true);
  if (canStepForward) arrow(false);
}

}  // namespace readingstatsui
