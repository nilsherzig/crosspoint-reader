#pragma once

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include "activities/UiListActivity.h"
#include "sync/ReadingCalendar.h"

// Home's Stats entry: recent reading and flashcard time. A row opens its statistics.
class StatsMenuActivity final : public UiListActivity {
 public:
  StatsMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : UiListActivity("StatsMenu", renderer, mappedInput) {}
  void onEnter() override;

 protected:
  int listCount() const override { return ROW_COUNT; }
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onBackButton() override { onGoHome(); }

 private:
  static constexpr int ROW_COUNT = 2;
  static constexpr size_t SUMMARY_SIZE = 72;
  static void summarize(char (&out)[SUMMARY_SIZE], const readingcalendar::Month& times, int32_t today,
                        const char* emptyText);

  freeink::ui::ListItem rows[ROW_COUNT]{};
  char summaries[ROW_COUNT][SUMMARY_SIZE] = {};
};

#endif
