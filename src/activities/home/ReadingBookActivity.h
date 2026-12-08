#pragma once

#include "activities/UiListActivity.h"
#include "sync/ReadingStats.h"

// Reading statistics of one book: progress, estimates, pace and reading habit.
class ReadingBookActivity final : public UiListActivity {
 public:
  // document is the book's 32-hex id in the session log. title is shown until the log names the book.
  // progressBp replaces the progress of the last logged session; pass a negative value to keep that.
  ReadingBookActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* document, const char* title,
                      int progressBp = -1);
  void onEnter() override;

 protected:
  int listCount() const override { return rowCount; }
  const char* headerTitle() const override { return book.title[0] != '\0' ? book.title : book.document; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int) override {}

 private:
  static constexpr int MAX_ROWS = 14;
  // Appends a row; value is copied.
  void addRow(const char* label, const char* value, const char* heading = nullptr, const char* note = nullptr);

  ReadingStats::Book book{};
  const int liveProgressBp;
  freeink::ui::ListItem rows[MAX_ROWS]{};
  char values[MAX_ROWS][32]{};
  int rowCount = 0;
};
