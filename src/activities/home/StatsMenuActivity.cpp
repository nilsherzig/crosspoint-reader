#include "StatsMenuActivity.h"

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include <FreeInkUIIcon.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>

#include "ReadingStatsActivity.h"
#include "ReadingStatsUi.h"
#include "activities/flashcards/FlashcardStatsActivity.h"
#include "components/icons/flashcards.h"
#include "components/icons/listIcons.h"
#include "sync/FlashcardSessionLog.h"
#include "sync/ReadingSessionLog.h"

namespace fui = freeink::ui;

void StatsMenuActivity::summarize(char (&out)[SUMMARY_SIZE], const readingcalendar::Month& times, const int32_t today,
                                  const char* emptyText) {
  char first[20];
  char second[20];
  if (!times.hasHistory()) {
    snprintf(out, sizeof(out), "%s", emptyText);
  } else if (today == readingcalendar::Month::NO_DAY) {
    readingstatsui::formatDuration(first, sizeof(first), times.totalSeconds());
    snprintf(out, sizeof(out), "%s: %s", tr(STR_STATS_TOTAL), first);
  } else {
    readingstatsui::formatDuration(first, sizeof(first), times.todaySeconds());
    readingstatsui::formatDuration(second, sizeof(second), times.weekSeconds());
    snprintf(out, sizeof(out), tr(STR_STATS_RECENT), first, second);
  }
}

void StatsMenuActivity::onEnter() {
  rows[0].label = tr(STR_STATS_READING);
  rows[0].icon = fui::bitmapFromIcon(icon_book_open_32);
  rows[1].label = tr(STR_FLASHCARDS);
  rows[1].icon = fui::bitmapFromIcon(icon_flashcards_32);
  for (int i = 0; i < ROW_COUNT; ++i) {
    rows[i].actionValue = static_cast<int16_t>(i);
    rows[i].subtitle = summaries[i];
  }

  // Today and the last seven days do not depend on the month begun.
  const int32_t today = readingstatsui::today();
  readingcalendar::Month times;
  times.begin(1970, 1, today);
  bool read = readingSessionLog::forEach(
      [](const readingSessionLog::Entry& entry, void* context) {
        static_cast<readingcalendar::Month*>(context)->add(entry.startTime, entry.seconds, entry.tzMinutes);
      },
      &times);
  if (!read) LOG_ERR("STATS", "Could not read the reading session log");
  summarize(summaries[0], times, today, tr(STR_STATS_EMPTY));

  times = {};
  times.begin(1970, 1, today);
  read = flashcardSessionLog::forEach(
      [](const flashcardSessionLog::Entry& entry, void* context) {
        static_cast<readingcalendar::Month*>(context)->add(entry.startTime, entry.seconds, entry.tzMinutes);
      },
      &times);
  if (!read) LOG_ERR("STATS", "Could not read the flashcard session log");
  summarize(summaries[1], times, today, tr(STR_FLASHCARD_STATS_EMPTY));
  UiListActivity::onEnter();
}

const char* StatsMenuActivity::headerTitle() const { return tr(STR_STATS); }

void StatsMenuActivity::activateIndex(const int index) {
  if (index < 0 || index >= ROW_COUNT) return;
  app.clearTapFlash();
  std::unique_ptr<Activity> next;
  if (index == 0) {
    next = makeUniqueNoThrow<ReadingStatsActivity>(renderer, mappedInput);
  } else {
    next = makeUniqueNoThrow<FlashcardStatsActivity>(renderer, mappedInput);
  }
  if (!next) {
    LOG_ERR("STATS", "OOM: statistics screen");
    return;
  }
  startActivityForResult(std::move(next), nullptr);
}

void StatsMenuActivity::buildScreen(UiScreen& screen) {
  readingstatsui::placeBelowHeader(screen);
  fui::ListProps props;
  props.items = rows;
  props.count = ROW_COUNT;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 1;
  syncListViewport(screen, props);
  screen.list(props);
}

#endif
