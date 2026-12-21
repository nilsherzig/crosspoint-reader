#include "StatsMenuActivity.h"

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include "ReadingStatsActivity.h"
#include "ReadingStatsUi.h"
#include "activities/flashcards/FlashcardStatsActivity.h"

namespace fui = freeink::ui;

void StatsMenuActivity::onEnter() {
  rows[0].label = tr(STR_STATS_READING);
  rows[1].label = tr(STR_FLASHCARDS);
  for (int i = 0; i < ROW_COUNT; ++i) rows[i].actionValue = static_cast<int16_t>(i);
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
  syncListViewport(screen, props);
  screen.list(props);
}

#endif
