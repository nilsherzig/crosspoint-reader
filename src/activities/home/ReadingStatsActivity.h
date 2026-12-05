#pragma once

#include <memory>
#include <vector>

#include "activities/UiListActivity.h"
#include "sync/ReadingStats.h"

// Reading time from the session log: period totals, then one row per book, last read first.
class ReadingStatsActivity final : public UiListActivity {
 public:
  ReadingStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;

 protected:
  int listCount() const override;
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override {}
  void onBackButton() override { onGoHome(); }

 private:
  static constexpr size_t PERIOD_ROWS = 4;
  struct RowText {
    char value[20];
    char detail[72];
  };

  ReadingStats stats;
  std::unique_ptr<RowText[]> texts;
  std::vector<freeink::ui::ListItem> listItems;
};
