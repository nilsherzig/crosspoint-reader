#include "FlashcardStatsActivity.h"

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "activities/home/ReadingChartLayout.h"
#include "activities/home/ReadingStatsUi.h"
#include "components/UITheme.h"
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

  snprintf(monthTitle, sizeof(monthTitle), tr(STR_STATS_MONTH_YEAR), readingstatsui::monthName(shownMonth),
           static_cast<unsigned>(shownYear));
  readingstatsui::formatDuration(monthTotal, sizeof(monthTotal), month.monthSeconds());
  snprintf(daysStudied, sizeof(daysStudied), tr(STR_STATS_DAYS_READ), static_cast<unsigned>(month.activeDays()),
           static_cast<unsigned>(month.dayCount()));
  readingstatsui::formatDuration(scaleLabel, sizeof(scaleLabel), readingchart::scaleFor(month.maxDaySeconds()));
  for (int day = 1; day <= 31; ++day) dayValues[day - 1] = day <= month.dayCount() ? month.daySeconds(day) : 0;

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

bool FlashcardStatsActivity::canStep(const int delta) const {
  if (!month.hasHistory()) return false;
  // Months outside the log, and after the current one, have nothing to show.
  if (delta < 0) return month.earliestDay() < month.firstDay();
  const int32_t last = today != rc::Month::NO_DAY && today > month.latestDay() ? today : month.latestDay();
  return last >= month.firstDay() + month.dayCount();
}

void FlashcardStatsActivity::stepMonth(const int delta) {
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

const char* FlashcardStatsActivity::headerTitle() const { return tr(STR_FLASHCARDS); }

void FlashcardStatsActivity::drawMonthBand(UiScreen& screen) {
  const fui::ThemeTokens& theme = screen.theme();
  fui::DrawTarget& target = screen.target();
  const int16_t side = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  readingstatsui::stepBand(screen, monthTitle, ACTION_MONTH_STEP, canStep(-1), canStep(1));

  // Month total on the left, days with study time on the right.
  const int16_t lineHeight = target.lineHeight(theme.bodyText.font);
  const fui::Rect summary = screen.takeTop(lineHeight, theme.spaceSm).inset(fui::Insets{0, side, 0, side});
  target.text(summary, monthTotal, theme.bodyText);
  fui::TextStyle daysStyle = theme.smallText;
  daysStyle.align = fui::TextAlign::Right;
  target.text(summary, daysStudied, daysStyle);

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

void FlashcardStatsActivity::buildScreen(UiScreen& screen) {
  readingstatsui::placeBelowHeader(screen);
  if (!month.hasHistory()) {
    screen.centeredText(tr(STR_FLASHCARD_STATS_EMPTY));
    return;
  }
  drawMonthBand(screen);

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
