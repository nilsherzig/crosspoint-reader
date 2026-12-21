#pragma once

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include "activities/UiListActivity.h"

// Home's Stats entry: opens the reading or the flashcard statistics.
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
  freeink::ui::ListItem rows[ROW_COUNT]{};
};

#endif
