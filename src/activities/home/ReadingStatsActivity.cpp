#include "ReadingStatsActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>

#include "ReadingBooksActivity.h"
#include "ReadingDayActivity.h"
#include "ReadingStatsUi.h"
#include "components/UiAppHelpers.h"
#include "components/icons/opdsIcons.h"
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
  readingstatsui::bindFigureFont(uiTarget);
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

  rowCount = 0;
  if (!month.hasHistory()) return;
  rows[0] = fui::ListItem{};
  rows[0].label = tr(STR_STATS_BOOKS);
  rows[0].icon = listIconFor(UIIcon::Library);
  static const fui::BitmapRef CHEVRON = fui::bitmapFromIcon(icon_page_next_24);
  rows[0].valueIcon = &CHEVRON;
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

void ReadingStatsActivity::stepMonth(const int delta) {
  if (!readingstatsui::canStepMonth(month, today, delta)) return;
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

void ReadingStatsActivity::buildScreen(UiScreen& screen) {
  readingstatsui::placeBelowHeader(screen);
  if (!month.hasHistory()) {
    screen.centeredText(tr(STR_STATS_EMPTY));
    return;
  }
  readingstatsui::monthOverview(screen, month, today, ACTION_MONTH_STEP);

  fui::ListProps props;
  props.items = rows;
  props.count = static_cast<uint16_t>(rowCount);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}
