#include "FlashcardStatsActivity.h"

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "activities/home/ReadingStatsUi.h"
#include "sync/FlashcardSessionLog.h"

namespace fui = freeink::ui;
namespace rc = readingcalendar;

FlashcardStatsActivity::FlashcardStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("FlashcardStats", renderer, mappedInput) {}

void FlashcardStatsActivity::onEnter() {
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
        static_cast<FlashcardStatsActivity*>(user)->stepMonth(event.value);
      },
      this);
}

void FlashcardStatsActivity::addSession(const char* deck, const int64_t start, const uint32_t seconds,
                                        const uint32_t cards) {
  Deck* entry = nullptr;
  for (int i = 0; i < deckCount && !entry; ++i) {
    if (strncmp(decks[i].name, deck, sizeof(decks[i].name) - 1) == 0) entry = &decks[i];
  }
  if (!entry) {
    if (deckCount < MAX_DECKS) {
      entry = &decks[deckCount++];
    } else {
      // The log is oldest first, so the deck studied longest ago gives way.
      entry = std::min_element(decks, decks + deckCount, [](const Deck& a, const Deck& b) { return a.last < b.last; });
    }
    *entry = Deck{};
    snprintf(entry->name, sizeof(entry->name), "%s", deck);
  }
  entry->last = std::max(entry->last, start);
  entry->seconds += seconds;
  entry->cards += cards;
  ++entry->sessions;
}

void FlashcardStatsActivity::load() {
  month.begin(shownYear, shownMonth, today);
  deckCount = 0;
  const bool read = flashcardSessionLog::forEach(
      [](const flashcardSessionLog::Entry& entry, void* context) {
        auto* self = static_cast<FlashcardStatsActivity*>(context);
        self->month.add(entry.startTime, entry.seconds, entry.tzMinutes);
        self->addSession(entry.deck, entry.startTime, entry.seconds, entry.cards);
      },
      this);
  if (!read) LOG_ERR("STATS", "Could not read the flashcard session log");
  std::sort(decks, decks + deckCount, [](const Deck& a, const Deck& b) { return a.last > b.last; });

  for (int i = 0; i < deckCount; ++i) {
    readingstatsui::formatDuration(texts[i].value, sizeof(texts[i].value), decks[i].seconds);
    snprintf(texts[i].detail, sizeof(texts[i].detail), tr(STR_FLASHCARD_STATS_DECK_DETAIL),
             static_cast<unsigned>(decks[i].cards), static_cast<unsigned>(decks[i].sessions));
    fui::ListItem item;
    item.label = decks[i].name;
    item.subtitle = texts[i].detail;
    item.value = texts[i].value;
    item.actionValue = static_cast<int16_t>(i);
    if (i == 0) item.sectionHeading = tr(STR_FLASHCARD_STATS_DECKS);
    rows[i] = item;
  }
}

void FlashcardStatsActivity::stepMonth(const int delta) {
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

const char* FlashcardStatsActivity::headerTitle() const { return tr(STR_FLASHCARDS); }

void FlashcardStatsActivity::buildScreen(UiScreen& screen) {
  readingstatsui::placeBelowHeader(screen);
  if (!month.hasHistory()) {
    screen.centeredText(tr(STR_FLASHCARD_STATS_EMPTY));
    return;
  }
  readingstatsui::monthOverview(screen, month, today, ACTION_MONTH_STEP);

  fui::ListProps props;
  props.items = rows;
  props.count = static_cast<uint16_t>(deckCount);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 1;
  syncListViewport(screen, props);
  screen.list(props);
}

#endif
