#pragma once

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include "activities/UiListActivity.h"
#include "sync/ReadingCalendar.h"

// Flashcard study time: a bar chart of one month, then each deck with its total time,
// most recently studied first. Read from the flashcard session log in one pass.
class FlashcardStatsActivity final : public UiListActivity {
 public:
  FlashcardStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;

 protected:
  int listCount() const override { return deckCount; }
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override {}

 private:
  static constexpr freeink::ui::ActionId ACTION_MONTH_STEP = ACTION_USER;
  // Decks kept at once; a longer history keeps the most recently studied ones.
  static constexpr int MAX_DECKS = 32;
  struct Deck {
    char name[48];
    int64_t last;
    uint32_t seconds;
    uint32_t cards;
    uint32_t sessions;
  };
  struct RowText {
    char value[20];
    char detail[48];
  };

  // Reads the log for the month shown and the decks, then rebuilds the rows.
  void load();
  void addSession(const char* deck, int64_t start, uint32_t seconds, uint32_t cards);
  void stepMonth(int delta);
  bool canStep(int delta) const;
  void drawMonthBand(UiScreen& screen);

  readingcalendar::Month month;
  int32_t today = readingcalendar::Month::NO_DAY;
  int16_t shownYear = 1970;
  uint8_t shownMonth = 1;
  uint32_t dayValues[31] = {};
  Deck decks[MAX_DECKS]{};
  int deckCount = 0;
  freeink::ui::ListItem rows[MAX_DECKS]{};
  RowText texts[MAX_DECKS]{};
  char monthTitle[40] = "";
  char monthTotal[20] = "";
  char daysStudied[32] = "";
  char scaleLabel[20] = "";
};

#endif
