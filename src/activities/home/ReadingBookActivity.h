#pragma once

#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "sync/ReadingStats.h"

// Reading statistics of one book on a single page: progress, estimates, pace and reading habit.
class ReadingBookActivity final : public Activity, private UiAppHost {
 public:
  // document is the book's 32-hex id in the session log. title is shown until the log names the book.
  // progressBp replaces the progress of the last logged session; pass a negative value to keep that.
  ReadingBookActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* document, const char* title,
                      int progressBp = -1);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int MAX_FIGURES = 12;
  static constexpr int MAX_GROUPS = 3;
  struct Figure {
    const char* label;
    char value[32];
  };
  // Figures that belong together; heading may be null.
  struct Group {
    const char* heading;
    int first;
    int count;
  };

  void beginGroup(const char* heading);
  void addFigure(const char* label, const char* value);
  void collectFigures();
  void buildScreen(UiScreen& screen);
  void drawProgress(UiScreen& screen);
  void drawFigures(UiScreen& screen);

  ReadingStats::Book book{};
  const int liveProgressBp;
  Figure figures[MAX_FIGURES]{};
  int figureCount = 0;
  Group groups[MAX_GROUPS]{};
  int groupCount = 0;
  // Some estimates still need more pages.
  bool pacePending = false;
};
