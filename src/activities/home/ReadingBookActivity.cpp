#include "ReadingBookActivity.h"

#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "ReadingStatsUi.h"
#include "sync/ReadingSessionLog.h"

namespace fui = freeink::ui;

namespace {
constexpr char UNKNOWN[] = "\xE2\x80\x93";  // en dash
}  // namespace

ReadingBookActivity::ReadingBookActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* document,
                                         const char* title, const int progressBp)
    : UiListActivity("ReadingBook", renderer, mappedInput), liveProgressBp(progressBp) {
  snprintf(book.document, sizeof(book.document), "%s", document);
  snprintf(book.title, sizeof(book.title), "%s", title);
}

void ReadingBookActivity::addRow(const char* label, const char* value, const char* heading, const char* note) {
  if (rowCount == MAX_ROWS) return;
  snprintf(values[rowCount], sizeof(values[rowCount]), "%s", value);
  fui::ListItem item;
  item.label = label;
  item.value = values[rowCount];
  item.subtitle = note;
  item.sectionHeading = heading;
  item.actionValue = static_cast<int16_t>(rowCount);
  rows[rowCount++] = item;
}

void ReadingBookActivity::onEnter() {
  const bool read = readingSessionLog::forEach(
      [](const readingSessionLog::Entry& entry, void* context) {
        auto* target = static_cast<ReadingStats::Book*>(context);
        if (strcmp(entry.document, target->document) == 0) target->add(readingstatsui::toSession(entry));
      },
      &book);
  if (!read) LOG_ERR("STATS", "Could not read the reading session log");
  if (liveProgressBp >= 0) book.progressBp = static_cast<uint16_t>(std::min(liveProgressBp, 10000));

  rowCount = 0;
  if (book.sessions > 0) {
    char value[32];
    const auto duration = [&value](const uint32_t seconds) {
      readingstatsui::formatDuration(value, sizeof(value), seconds);
      return value;
    };
    const auto shortDuration = [&value](const uint32_t seconds) {
      readingstatsui::formatShortDuration(value, sizeof(value), seconds);
      return value;
    };
    const auto number = [&value](const uint32_t count) {
      snprintf(value, sizeof(value), "%u", static_cast<unsigned>(count));
      return value;
    };
    const auto about = [&value](const uint32_t count) {
      snprintf(value, sizeof(value), tr(STR_STATS_ABOUT), static_cast<unsigned>(count));
      return value;
    };

    snprintf(value, sizeof(value), "%u%%", static_cast<unsigned>(book.progressBp / 100));
    addRow(tr(STR_STATS_PROGRESS), value);
    addRow(tr(STR_STATS_TIME_READ), duration(book.seconds));
    const bool finished = book.progressBp >= 10000;
    if (!finished) {
      // An unknown figure says when it will appear, once, on the first row that lacks it.
      const uint32_t remaining = book.remainingSeconds();
      addRow(tr(STR_STATS_TIME_LEFT), remaining > 0 ? duration(remaining) : UNKNOWN, nullptr,
             remaining > 0 ? nullptr : tr(STR_STATS_PACE_PENDING));
      if (remaining > 0) addRow(tr(STR_STATS_DAYS_LEFT), about(book.remainingDays()));
    }

    const uint32_t perPage = book.secondsPerPage();
    addRow(tr(STR_STATS_PER_PAGE), perPage > 0 ? shortDuration(perPage) : UNKNOWN, tr(STR_STATS_PACE),
           perPage > 0 || book.paceBp() == 0 ? nullptr : tr(STR_STATS_PACE_PENDING));
    const uint32_t perPercent = book.secondsPerPercent();
    addRow(tr(STR_STATS_PER_PERCENT), perPercent > 0 ? shortDuration(perPercent) : UNKNOWN);
    if (const uint32_t pagesLeft = book.remainingPages(); pagesLeft > 0) {
      addRow(tr(STR_STATS_PAGES_LEFT), about(pagesLeft));
    }
    if (book.pages > 0) addRow(tr(STR_STATS_PAGES_READ), number(book.pages));

    addRow(tr(STR_STATS_SESSIONS), number(book.sessions), tr(STR_STATS_HABIT));
    addRow(tr(STR_STATS_READING_DAYS), number(book.activeDays));
    addRow(tr(STR_STATS_PER_SESSION), duration(book.seconds / book.sessions));
    addRow(tr(STR_STATS_PER_READING_DAY), duration(book.seconds / std::max<uint32_t>(book.activeDays, 1)));
    readingstatsui::formatDate(value, sizeof(value), book.firstDay);
    addRow(tr(STR_STATS_FIRST_READ), value);
    readingstatsui::formatDate(value, sizeof(value), book.lastDay);
    addRow(tr(STR_STATS_LAST_READ), value);
  }
  UiListActivity::onEnter();
}

void ReadingBookActivity::buildScreen(UiScreen& screen) {
  readingstatsui::placeBelowHeader(screen);
  if (rowCount == 0) {
    screen.centeredText(tr(STR_STATS_NO_BOOK_DATA));
    return;
  }
  fui::ListProps props;
  props.items = rows;
  props.count = static_cast<uint16_t>(rowCount);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 1;
  syncListViewport(screen, props);
  screen.list(props);
}
