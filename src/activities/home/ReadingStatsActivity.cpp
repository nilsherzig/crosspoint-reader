#include "ReadingStatsActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <TrustedTime.h>

#include <cstdio>
#include <ctime>

#include "components/UITheme.h"
#include "sync/ReadingSessionLog.h"

namespace fui = freeink::ui;

namespace {
void formatDuration(char* out, const size_t size, const uint32_t seconds) {
  const unsigned minutes = (seconds + 30) / 60;
  if (minutes >= 60) {
    snprintf(out, size, tr(STR_STATS_HOURS_MINUTES), minutes / 60, minutes % 60);
  } else {
    snprintf(out, size, tr(STR_STATS_MINUTES), minutes);
  }
}

// Local midnight that began today; 0 when the clock is not set.
int64_t localDayStart() {
  const int64_t now = trustedtime::trustedNow();
  if (now <= 0) return 0;
  const time_t current = static_cast<time_t>(now);
  struct tm local;
  localtime_r(&current, &local);
  local.tm_hour = local.tm_min = local.tm_sec = 0;
  local.tm_isdst = -1;
  return static_cast<int64_t>(mktime(&local));
}
}  // namespace

ReadingStatsActivity::ReadingStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("ReadingStats", renderer, mappedInput) {}

void ReadingStatsActivity::onEnter() {
  listItems.clear();
  if (!stats.begin(localDayStart())) LOG_ERR("STATS", "OOM: book table");
  const bool read = readingSessionLog::forEach(
      [](const readingSessionLog::Entry& entry, void* context) {
        static_cast<ReadingStats*>(context)->add(entry.document, entry.title, entry.startTime, entry.seconds,
                                                 entry.startProgressBp, entry.endProgressBp);
      },
      &stats);
  if (!read) LOG_ERR("STATS", "Could not read the reading session log");
  stats.finish();

  const size_t rows = PERIOD_ROWS + stats.bookCount();
  // Row strings must outlive every render; one block sized for this history.
  texts = stats.sessionCount() > 0 ? makeUniqueNoThrow<RowText[]>(rows) : nullptr;
  if (texts) {
    listItems.reserve(rows);
    const auto addPeriod = [this](const char* label, const uint32_t seconds) {
      RowText& text = texts[listItems.size()];
      formatDuration(text.value, sizeof(text.value), seconds);
      fui::ListItem item;
      item.label = label;
      item.value = text.value;
      listItems.push_back(item);
    };
    // Without a set clock the sessions cannot be placed relative to today.
    if (stats.hasPeriods()) {
      addPeriod(tr(STR_STATS_TODAY), stats.todaySeconds());
      addPeriod(tr(STR_STATS_LAST_7_DAYS), stats.weekSeconds());
      addPeriod(tr(STR_STATS_LAST_30_DAYS), stats.monthSeconds());
    }
    addPeriod(tr(STR_STATS_TOTAL), stats.totalSeconds());

    for (size_t i = 0; i < stats.bookCount(); ++i) {
      const ReadingStats::Book& book = stats.book(i);
      RowText& text = texts[listItems.size()];
      formatDuration(text.value, sizeof(text.value), book.seconds);
      const unsigned percent = book.progressBp / 100;
      if (const uint32_t remaining = book.remainingSeconds(); remaining > 0) {
        char left[20];
        formatDuration(left, sizeof(left), remaining);
        snprintf(text.detail, sizeof(text.detail), tr(STR_STATS_BOOK_REMAINING), percent, left,
                 static_cast<unsigned>(book.remainingDays()));
      } else {
        snprintf(text.detail, sizeof(text.detail), tr(STR_STATS_BOOK_DETAIL), percent,
                 static_cast<unsigned>(book.sessions));
      }
      fui::ListItem item;
      item.label = book.title[0] != '\0' ? book.title : book.document;
      item.subtitle = text.detail;
      item.value = text.value;
      if (i == 0) item.sectionHeading = tr(STR_STATS_BOOKS);
      listItems.push_back(item);
    }
  } else if (stats.sessionCount() > 0) {
    LOG_ERR("STATS", "OOM: row texts");
  }
  UiListActivity::onEnter();
}

int ReadingStatsActivity::listCount() const { return static_cast<int>(listItems.size()); }

const char* ReadingStatsActivity::headerTitle() const { return tr(STR_READING_STATS); }

void ReadingStatsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  if (listItems.empty()) {
    screen.centeredText(tr(STR_STATS_EMPTY));
    return;
  }

  fui::ListProps props;
  props.items = listItems.data();
  props.count = static_cast<uint16_t>(listItems.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.maxLines = 1;
  syncListViewport(screen, props);
  screen.list(props);
}
