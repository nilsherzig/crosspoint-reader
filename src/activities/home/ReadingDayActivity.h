#pragma once

#include <memory>

#include "activities/UiListActivity.h"
#include "sync/ReadingCalendar.h"
#include "sync/ReadingSessionLog.h"
#include "sync/ReadingStats.h"

// Reading time of one day: a bar per hour, then the books read that day. A book opens its statistics.
class ReadingDayActivity final : public UiListActivity {
 public:
  ReadingDayActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, int32_t day);
  void onEnter() override;

 protected:
  int listCount() const override { return rowCount; }
  const char* headerTitle() const override { return title; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;

 private:
  static constexpr freeink::ui::ActionId ACTION_DAY_STEP = ACTION_USER;
  static constexpr int MAX_ROWS = 12;
  struct Row {
    char document[33];
    char title[ReadingStats::TITLE_SIZE];
    char span[16];  // "19:07-21:40"
    char value[20];
    uint32_t seconds;
    uint32_t firstSecond;
    uint32_t lastSecond;
  };

  void load();
  void stepDay(int delta);
  static void visit(const readingSessionLog::Entry& entry, void* context);

  readingcalendar::Day day;
  int32_t shownDay;
  // Nearest days with reading time around the one shown; shownDay when there is none.
  int32_t earlierDay = 0;
  int32_t laterDay = 0;
  uint32_t hourValues[24] = {};
  std::unique_ptr<Row[]> rowData;
  freeink::ui::ListItem rows[MAX_ROWS]{};
  int rowCount = 0;
  char title[48] = "";
  char total[20] = "";
  char scaleLabel[20] = "";
};
