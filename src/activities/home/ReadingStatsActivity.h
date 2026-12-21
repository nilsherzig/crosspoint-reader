#pragma once

#include "activities/UiListActivity.h"
#include "sync/ReadingCalendar.h"

// Reading time per day of one month: a bar chart, then the days with reading time, newest first.
// A day opens its hours, the first row opens the books.
class ReadingStatsActivity final : public UiListActivity {
 public:
  ReadingStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;

 protected:
  int listCount() const override { return rowCount; }
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
#if !(defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO)
  // Opened straight from Home; on the X4 Pro the Stats menu opens it and Back returns there.
  void onBackButton() override { onGoHome(); }
#endif

 private:
  static constexpr freeink::ui::ActionId ACTION_MONTH_STEP = ACTION_USER;
  // The books row and one row per day.
  static constexpr int MAX_ROWS = 32;
  struct RowText {
    char label[24];
    char value[20];
  };

  // Reads the log for the month shown and rebuilds the rows.
  void load();
  void stepMonth(int delta);
  bool canStep(int delta) const;
  void drawMonthBand(UiScreen& screen);

  readingcalendar::Month month;
  int32_t today = readingcalendar::Month::NO_DAY;
  int16_t shownYear = 1970;
  uint8_t shownMonth = 1;
  uint32_t dayValues[31] = {};
  freeink::ui::ListItem rows[MAX_ROWS]{};
  RowText texts[MAX_ROWS]{};
  int32_t rowDays[MAX_ROWS] = {};
  int rowCount = 0;
  char monthTitle[40] = "";
  char monthTotal[20] = "";
  char daysRead[32] = "";
  char scaleLabel[20] = "";
};
