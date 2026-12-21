#include "ReadingBooksActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>

#include "ReadingBookActivity.h"
#include "sync/ReadingSessionLog.h"

namespace fui = freeink::ui;

ReadingBooksActivity::ReadingBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("ReadingBooks", renderer, mappedInput) {}

void ReadingBooksActivity::onEnter() {
  if (!stats.begin()) LOG_ERR("STATS", "OOM: book table");
  const bool read = readingSessionLog::forEach(
      [](const readingSessionLog::Entry& entry, void* context) {
        static_cast<ReadingStats*>(context)->add(readingstatsui::toSession(entry));
      },
      &stats);
  if (!read) LOG_ERR("STATS", "Could not read the reading session log");
  stats.finish();

  // Row strings must outlive every render; one block sized for this history.
  const size_t count = stats.bookCount();
  texts = count > 0 ? makeUniqueNoThrow<RowText[]>(count) : nullptr;
  if (count > 0 && !texts)
    LOG_ERR("STATS", "OOM: %u bytes for row texts", static_cast<unsigned>(count * sizeof(RowText)));
  for (size_t i = 0; texts && i < count; ++i) {
    const ReadingStats::Book& book = stats.book(i);
    RowText& text = texts[i];
    readingstatsui::formatDuration(text.value, sizeof(text.value), book.seconds);
    const unsigned percent = book.progressBp / 100;
    if (const uint32_t remaining = book.remainingSeconds(); remaining > 0) {
      char left[20];
      readingstatsui::formatDuration(left, sizeof(left), remaining);
      snprintf(text.detail, sizeof(text.detail), tr(STR_STATS_BOOK_REMAINING), percent, left,
               static_cast<unsigned>(book.remainingDays()));
    } else {
      snprintf(text.detail, sizeof(text.detail), tr(STR_STATS_BOOK_DETAIL), percent,
               static_cast<unsigned>(book.sessions));
    }
  }
  UiListActivity::onEnter();
}

const char* ReadingBooksActivity::headerTitle() const { return tr(STR_STATS_BOOKS); }

void ReadingBooksActivity::provideRow(void* context, const uint16_t index, fui::ListItem& item) {
  auto* self = static_cast<ReadingBooksActivity*>(context);
  const ReadingStats::Book& book = self->stats.book(index);
  item.label = book.title[0] != '\0' ? book.title : book.document;
  item.icon = self->disc.draw(book.progressBp);
  if (self->texts) {
    item.subtitle = self->texts[index].detail;
    item.value = self->texts[index].value;
  }
  item.actionValue = static_cast<int16_t>(index);
}

void ReadingBooksActivity::activateIndex(const int index) {
  if (index < 0 || index >= listCount()) return;
  app.clearTapFlash();
  const ReadingStats::Book& book = stats.book(index);
  auto next = makeUniqueNoThrow<ReadingBookActivity>(renderer, mappedInput, book.document, book.title);
  if (!next) {
    LOG_ERR("STATS", "OOM: book statistics screen");
    return;
  }
  startActivityForResult(std::move(next), nullptr);
}

void ReadingBooksActivity::buildScreen(UiScreen& screen) {
  readingstatsui::placeBelowHeader(screen);
  if (stats.bookCount() == 0) {
    screen.centeredText(tr(STR_STATS_EMPTY));
    return;
  }
  fui::ListProps props;
  props.count = static_cast<uint16_t>(stats.bookCount());
  props.rowProvider = &ReadingBooksActivity::provideRow;
  props.rowProviderCtx = this;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 1;
  syncListViewport(screen, props);
  screen.list(props);
}
