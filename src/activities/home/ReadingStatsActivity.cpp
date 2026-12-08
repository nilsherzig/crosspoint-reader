#include "ReadingStatsActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>

#include "ReadingBooksActivity.h"
#include "ReadingChartLayout.h"
#include "ReadingDayActivity.h"
#include "ReadingStatsUi.h"
#include "components/UITheme.h"
#include "sync/ReadingSessionLog.h"

namespace fui = freeink::ui;
namespace rc = readingcalendar;

ReadingStatsActivity::ReadingStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("ReadingStats", renderer, mappedInput) {}

void ReadingStatsActivity::onEnter() {
  today = readingstatsui::today();
  if (today != rc::Month::NO_DAY) {
    const rc::Date date = rc::dateFromDay(today);
    shownYear = date.year;
    shownMonth = date.month;
  }
  load();
  // Without a clock, or after a long pause, the month of the last session is the one worth opening on.
  if (month.hasHistory() && month.monthSeconds() == 0) {
    const rc::Date latest = rc::dateFromDay(month.latestDay());
    shownYear = latest.year;
    shownMonth = latest.month;
    load();
  }
  UiListActivity::onEnter();
  app.on(
      ACTION_MONTH_STEP,
      [](const fui::ActionEvent& event, void* user) {
        static_cast<ReadingStatsActivity*>(user)->stepMonth(event.value);
      },
      this);
}

void ReadingStatsActivity::load() {
  month.begin(shownYear, shownMonth, today);
  const bool read = readingSessionLog::forEach(
      [](const readingSessionLog::Entry& entry, void* context) {
        static_cast<rc::Month*>(context)->add(entry.startTime, entry.seconds, entry.tzMinutes);
      },
      &month);
  if (!read) LOG_ERR("STATS", "Could not read the reading session log");

  snprintf(monthTitle, sizeof(monthTitle), tr(STR_STATS_MONTH_YEAR), readingstatsui::monthName(shownMonth),
           static_cast<unsigned>(shownYear));
  readingstatsui::formatDuration(monthTotal, sizeof(monthTotal), month.monthSeconds());
  snprintf(daysRead, sizeof(daysRead), tr(STR_STATS_DAYS_READ), static_cast<unsigned>(month.activeDays()),
           static_cast<unsigned>(month.dayCount()));
  readingstatsui::formatDuration(scaleLabel, sizeof(scaleLabel), readingchart::scaleFor(month.maxDaySeconds()));
  for (int day = 1; day <= 31; ++day) dayValues[day - 1] = day <= month.dayCount() ? month.daySeconds(day) : 0;

  rowCount = 0;
  if (!month.hasHistory()) return;
  rows[0] = fui::ListItem{};
  rows[0].label = tr(STR_STATS_BOOKS);
  rowDays[0] = 0;
  rowCount = 1;
  for (int day = month.dayCount(); day >= 1; --day) {
    if (month.daySeconds(day) == 0) continue;
    const int32_t localDay = month.firstDay() + day - 1;
    RowText& text = texts[rowCount];
    if (localDay == today) {
      snprintf(text.label, sizeof(text.label), "%s", tr(STR_STATS_TODAY));
    } else {
      snprintf(text.label, sizeof(text.label), tr(STR_STATS_DAY_ROW),
               readingstatsui::weekdayName(rc::weekday(localDay)), static_cast<unsigned>(day));
    }
    readingstatsui::formatDuration(text.value, sizeof(text.value), month.daySeconds(day));
    fui::ListItem item;
    item.label = text.label;
    item.value = text.value;
    item.actionValue = static_cast<int16_t>(rowCount);
    if (rowCount == 1) item.sectionHeading = tr(STR_STATS_DAYS);
    rows[rowCount] = item;
    rowDays[rowCount] = localDay;
    ++rowCount;
  }
}

bool ReadingStatsActivity::canStep(const int delta) const {
  if (!month.hasHistory()) return false;
  // Months outside the log, and after the current one, have nothing to show.
  if (delta < 0) return month.earliestDay() < month.firstDay();
  const int32_t last = today != rc::Month::NO_DAY && today > month.latestDay() ? today : month.latestDay();
  return last >= month.firstDay() + month.dayCount();
}

void ReadingStatsActivity::stepMonth(const int delta) {
  if (!canStep(delta)) return;
  app.clearTapFlash();
  {
    // The render task reads the rows and the month.
    RenderLock lock(*this);
    const int index = shownYear * 12 + (shownMonth - 1) + (delta < 0 ? -1 : 1);
    shownYear = static_cast<int16_t>(index / 12);
    shownMonth = static_cast<uint8_t>(index % 12 + 1);
    load();
    nav.reset();
  }
  requestUpdate();
}

const char* ReadingStatsActivity::headerTitle() const { return tr(STR_READING_STATS); }

void ReadingStatsActivity::activateIndex(const int index) {
  if (index < 0 || index >= rowCount) return;
  app.clearTapFlash();
  std::unique_ptr<Activity> next;
  if (index == 0) {
    next = makeUniqueNoThrow<ReadingBooksActivity>(renderer, mappedInput);
  } else {
    next = makeUniqueNoThrow<ReadingDayActivity>(renderer, mappedInput, rowDays[index]);
  }
  if (!next) {
    LOG_ERR("STATS", "OOM: statistics screen");
    return;
  }
  startActivityForResult(std::move(next), nullptr);
}

void ReadingStatsActivity::drawMonthBand(UiScreen& screen) {
  const fui::ThemeTokens& theme = screen.theme();
  fui::DrawTarget& target = screen.target();
  const int16_t side = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  readingstatsui::stepBand(screen, monthTitle, ACTION_MONTH_STEP, canStep(-1), canStep(1));

  // Month total on the left, days with reading time on the right.
  const int16_t lineHeight = target.lineHeight(theme.bodyText.font);
  const fui::Rect summary = screen.takeTop(lineHeight, theme.spaceSm).inset(fui::Insets{0, side, 0, side});
  target.text(summary, monthTotal, theme.bodyText);
  fui::TextStyle daysStyle = theme.smallText;
  daysStyle.align = fui::TextAlign::Right;
  target.text(summary, daysRead, daysStyle);

  readingstatsui::BarChart chart;
  chart.values = dayValues;
  chart.count = month.dayCount();
  chart.scaleMax = readingchart::scaleFor(month.maxDaySeconds());
  chart.scaleLabel = scaleLabel;
  chart.marked =
      today >= month.firstDay() && today < month.firstDay() + month.dayCount() ? today - month.firstDay() : -1;
  chart.firstLabel = 1;
  chart.labelStep = 7;
  readingstatsui::drawBarChart(target, theme, readingstatsui::takeChartArea(screen), chart);
}

void ReadingStatsActivity::buildScreen(UiScreen& screen) {
  readingstatsui::placeBelowHeader(screen);
  if (!month.hasHistory()) {
    screen.centeredText(tr(STR_STATS_EMPTY));
    return;
  }
  drawMonthBand(screen);

  fui::ListProps props;
  props.items = rows;
  props.count = static_cast<uint16_t>(rowCount);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}
