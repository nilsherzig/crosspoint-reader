#include "ReadingDayActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "ReadingBookActivity.h"
#include "ReadingStatsUi.h"
#include "sync/ReadingSessionLog.h"

namespace fui = freeink::ui;
namespace rc = readingcalendar;

ReadingDayActivity::ReadingDayActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const int32_t day)
    : UiListActivity("ReadingDay", renderer, mappedInput), shownDay(day) {}

void ReadingDayActivity::onEnter() {
  if (!rowData) rowData = makeUniqueNoThrow<Row[]>(MAX_ROWS);
  if (!rowData) LOG_ERR("STATS", "OOM: %u bytes for the day's books", static_cast<unsigned>(sizeof(Row) * MAX_ROWS));
  load();
  UiListActivity::onEnter();
  app.on(
      ACTION_DAY_STEP,
      [](const fui::ActionEvent& event, void* user) { static_cast<ReadingDayActivity*>(user)->stepDay(event.value); },
      this);
}

void ReadingDayActivity::visit(const readingSessionLog::Entry& entry, void* context) {
  auto* self = static_cast<ReadingDayActivity*>(context);
  rc::forEachDayPart(entry.startTime, entry.seconds, entry.tzMinutes, [self](const int32_t day, uint32_t, uint32_t) {
    if (day < self->shownDay && (self->earlierDay == self->shownDay || day > self->earlierDay)) self->earlierDay = day;
    if (day > self->shownDay && (self->laterDay == self->shownDay || day < self->laterDay)) self->laterDay = day;
  });
  const rc::Day::Part part = self->day.partOf(entry.startTime, entry.seconds, entry.tzMinutes);
  if (part.seconds == 0) return;
  self->day.add(entry.startTime, entry.seconds, entry.tzMinutes);
  if (!self->rowData) return;

  Row* row = nullptr;
  for (int i = 0; i < self->rowCount && !row; ++i) {
    if (strcmp(self->rowData[i].document, entry.document) == 0) row = &self->rowData[i];
  }
  if (!row) {
    // A day with more books than rows keeps the first ones; the chart and the total still count all.
    if (self->rowCount == MAX_ROWS) return;
    row = &self->rowData[self->rowCount++];
    *row = Row{};
    snprintf(row->document, sizeof(row->document), "%s", entry.document);
    row->firstSecond = part.secondOfDay;
  }
  if (entry.title[0] != '\0') {
    const int length = utf8SafeTruncateBuffer(entry.title, std::min<int>(strlen(entry.title), sizeof(row->title) - 1));
    memcpy(row->title, entry.title, length);
    row->title[length] = '\0';
  }
  row->seconds += part.seconds;
  row->firstSecond = std::min(row->firstSecond, part.secondOfDay);
  row->lastSecond = std::max(row->lastSecond, std::min<uint32_t>(part.secondOfDay + part.seconds, 86400 - 60));
}

void ReadingDayActivity::load() {
  day.begin(shownDay);
  earlierDay = laterDay = shownDay;
  rowCount = 0;
  if (!readingSessionLog::forEach(&ReadingDayActivity::visit, this)) {
    LOG_ERR("STATS", "Could not read the reading session log");
  }

  const rc::Date date = rc::dateFromDay(shownDay);
  snprintf(title, sizeof(title), tr(STR_STATS_DATE_WEEKDAY), readingstatsui::weekdayName(rc::weekday(shownDay)),
           static_cast<unsigned>(date.day), readingstatsui::monthName(date.month));
  readingstatsui::formatDuration(total, sizeof(total), day.daySeconds());
  readingstatsui::formatDuration(scaleLabel, sizeof(scaleLabel), 3600);
  for (int hour = 0; hour < 24; ++hour) hourValues[hour] = day.hourSeconds(hour);

  for (int i = 0; i < rowCount; ++i) {
    Row& row = rowData[i];
    snprintf(row.span, sizeof(row.span), "%02u:%02u\xE2\x80\x93%02u:%02u",
             static_cast<unsigned>(row.firstSecond / 3600), static_cast<unsigned>(row.firstSecond / 60 % 60),
             static_cast<unsigned>(row.lastSecond / 3600), static_cast<unsigned>(row.lastSecond / 60 % 60));
    readingstatsui::formatDuration(row.value, sizeof(row.value), row.seconds);
    fui::ListItem item;
    item.label = row.title[0] != '\0' ? row.title : row.document;
    item.subtitle = row.span;
    item.value = row.value;
    item.actionValue = static_cast<int16_t>(i);
    if (i == 0) item.sectionHeading = tr(STR_STATS_BOOKS);
    rows[i] = item;
  }
}

void ReadingDayActivity::stepDay(const int delta) {
  const int32_t target = delta < 0 ? earlierDay : laterDay;
  if (target == shownDay) return;
  app.clearTapFlash();
  {
    // The render task reads the rows and the hours.
    RenderLock lock(*this);
    shownDay = target;
    load();
    nav.reset();
  }
  requestUpdate();
}

void ReadingDayActivity::activateIndex(const int index) {
  if (index < 0 || index >= rowCount) return;
  app.clearTapFlash();
  auto next = makeUniqueNoThrow<ReadingBookActivity>(renderer, mappedInput, rowData[index].document, "");
  if (!next) {
    LOG_ERR("STATS", "OOM: book statistics screen");
    return;
  }
  startActivityForResult(std::move(next), nullptr);
}

void ReadingDayActivity::buildScreen(UiScreen& screen) {
  readingstatsui::placeBelowHeader(screen);
  const fui::ThemeTokens& theme = screen.theme();
  // The day's total between the steps to the neighboring days with reading time.
  readingstatsui::stepBand(screen, total, ACTION_DAY_STEP, earlierDay != shownDay, laterDay != shownDay);

  readingstatsui::BarChart chart;
  chart.values = hourValues;
  chart.count = 24;
  // A full bar is a full hour, so days compare by eye.
  chart.scaleMax = 3600;
  chart.scaleLabel = scaleLabel;
  chart.firstLabel = 0;
  chart.labelStep = 6;
  chart.labelAtSlotStart = true;
  readingstatsui::drawBarChart(screen.target(), theme, readingstatsui::takeChartArea(screen), chart);

  fui::ListProps props;
  props.items = rows;
  props.count = static_cast<uint16_t>(rowCount);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.subtitleText = theme.smallText;
  props.subtitleText.maxLines = 1;
  syncListViewport(screen, props);
  screen.list(props);
}
