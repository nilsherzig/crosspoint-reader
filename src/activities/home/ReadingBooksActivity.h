#pragma once

#include <memory>

#include "ReadingStatsUi.h"
#include "activities/UiListActivity.h"
#include "sync/ReadingStats.h"

// One row per book in the session log, last read first. A book opens its statistics.
class ReadingBooksActivity final : public UiListActivity {
 public:
  ReadingBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;

 protected:
  int listCount() const override { return static_cast<int>(stats.bookCount()); }
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;

 private:
  struct RowText {
    char value[20];
    char detail[72];
  };
  static void provideRow(void* context, uint16_t index, freeink::ui::ListItem& item);

  ReadingStats stats;
  std::unique_ptr<RowText[]> texts;
  // Icon of the row being laid out or drawn.
  readingstatsui::ProgressDisc disc;
};
