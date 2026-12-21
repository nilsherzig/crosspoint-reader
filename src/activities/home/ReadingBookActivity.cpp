#include "ReadingBookActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "MappedInputManager.h"
#include "ReadingStatsUi.h"
#include "components/UITheme.h"
#include "sync/ReadingSessionLog.h"

namespace fui = freeink::ui;

namespace {
constexpr char UNKNOWN[] = "\xE2\x80\x93";  // en dash
}  // namespace

ReadingBookActivity::ReadingBookActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* document,
                                         const char* title, const int progressBp)
    : Activity("ReadingBook", renderer, mappedInput), UiAppHost(renderer), liveProgressBp(progressBp) {
  snprintf(book.document, sizeof(book.document), "%s", document);
  snprintf(book.title, sizeof(book.title), "%s", title);
}

void ReadingBookActivity::beginGroup(const char* heading) {
  if (groupCount < MAX_GROUPS) groups[groupCount++] = Group{heading, figureCount, 0};
}

void ReadingBookActivity::addFigure(const char* label, const char* value) {
  if (figureCount == MAX_FIGURES || groupCount == 0) return;
  Figure& figure = figures[figureCount++];
  figure.label = label;
  snprintf(figure.value, sizeof(figure.value), "%s", value);
  ++groups[groupCount - 1].count;
}

void ReadingBookActivity::onEnter() {
  Activity::onEnter();
  const bool read = readingSessionLog::forEach(
      [](const readingSessionLog::Entry& entry, void* context) {
        auto* target = static_cast<ReadingStats::Book*>(context);
        if (strcmp(entry.document, target->document) == 0) target->add(readingstatsui::toSession(entry));
      },
      &book);
  if (!read) LOG_ERR("STATS", "Could not read the reading session log");
  if (liveProgressBp >= 0) book.progressBp = static_cast<uint16_t>(std::min(liveProgressBp, 10000));
  if (book.sessions > 0) collectFigures();

  resetUi();
  readingstatsui::bindFigureFont(uiTarget);
  app.setScreen([](UiScreen& screen, void* user) { static_cast<ReadingBookActivity*>(user)->buildScreen(screen); },
                this);
  requestUpdate();
}

void ReadingBookActivity::collectFigures() {
  char value[32];
  // Estimates are 0 while unknown.
  const auto duration = [&value](const uint32_t seconds) -> const char* {
    if (seconds == 0) return UNKNOWN;
    readingstatsui::formatDuration(value, sizeof(value), seconds);
    return value;
  };
  const auto shortDuration = [&value](const uint32_t seconds) -> const char* {
    if (seconds == 0) return UNKNOWN;
    readingstatsui::formatShortDuration(value, sizeof(value), seconds);
    return value;
  };
  const auto about = [&value](const uint32_t count) -> const char* {
    if (count == 0) return UNKNOWN;
    snprintf(value, sizeof(value), tr(STR_STATS_ABOUT), static_cast<unsigned>(count));
    return value;
  };
  const auto number = [&value](const uint32_t count) {
    snprintf(value, sizeof(value), "%u", static_cast<unsigned>(count));
    return value;
  };
  const auto date = [&value](const int32_t day) {
    readingstatsui::formatDate(value, sizeof(value), day);
    return value;
  };

  const bool finished = book.progressBp >= 10000;
  if (!finished) {
    beginGroup(nullptr);
    addFigure(tr(STR_STATS_TIME_LEFT), duration(book.remainingSeconds()));
    addFigure(tr(STR_STATS_DAYS_LEFT), about(book.remainingDays()));
  }

  beginGroup(tr(STR_STATS_PACE));
  addFigure(tr(STR_STATS_PER_PAGE), shortDuration(book.secondsPerPage()));
  addFigure(tr(STR_STATS_PER_PERCENT), shortDuration(book.secondsPerPercent()));
  if (book.pages > 0) addFigure(tr(STR_STATS_PAGES_READ), number(book.pages));
  if (book.remainingPages() > 0) addFigure(tr(STR_STATS_PAGES_LEFT), about(book.remainingPages()));
  pacePending = (!finished && book.remainingSeconds() == 0) || (book.secondsPerPage() == 0 && book.paceBp() > 0);

  beginGroup(tr(STR_STATS_HABIT));
  addFigure(tr(STR_STATS_SESSIONS), number(book.sessions));
  addFigure(tr(STR_STATS_READING_DAYS), number(book.activeDays));
  addFigure(tr(STR_STATS_PER_SESSION), duration(book.seconds / book.sessions));
  addFigure(tr(STR_STATS_PER_READING_DAY), duration(book.seconds / std::max<uint32_t>(book.activeDays, 1)));
  addFigure(tr(STR_STATS_FIRST_READ), date(book.firstDay));
  addFigure(tr(STR_STATS_LAST_READ), date(book.lastDay));
}

void ReadingBookActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) finish();
}

void ReadingBookActivity::drawProgress(UiScreen& screen) {
  const fui::ThemeTokens& theme = screen.theme();
  fui::DrawTarget& target = screen.target();
  const int16_t side = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  const fui::Insets sides{0, side, 0, side};
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);

  // Progress on the left, time read on the right.
  fui::TextStyle label = theme.smallText;
  fui::TextStyle figure = readingstatsui::figureStyle();
  const fui::Rect labels = screen.takeTop(target.lineHeight(label.font)).inset(sides);
  const fui::Rect values = screen.takeTop(target.lineHeight(figure.font), theme.spaceSm).inset(sides);
  char text[20];
  target.text(labels, tr(STR_STATS_PROGRESS), label);
  snprintf(text, sizeof(text), "%u%%", static_cast<unsigned>(book.progressBp / 100));
  target.text(values, text, figure);
  label.align = figure.align = fui::TextAlign::Right;
  target.text(labels, tr(STR_STATS_TIME_READ), label);
  readingstatsui::formatDuration(text, sizeof(text), book.seconds);
  target.text(values, text, figure);

  constexpr int16_t BAR_HEIGHT = 14;
  constexpr int16_t INSET = 3;
  const fui::Rect bar = screen.takeTop(BAR_HEIGHT, theme.spaceMd).inset(sides);
  target.stroke(bar, ink, 1);
  const fui::Rect track = bar.inset(fui::Insets{INSET, INSET, INSET, INSET});
  const int32_t filled = static_cast<int32_t>(track.width) * book.progressBp / 10000;
  target.fill(fui::Rect{track.x, track.y, static_cast<int16_t>(filled), track.height}, ink);

  if (pacePending) {
    label.align = fui::TextAlign::Left;
    target.text(screen.takeTop(target.lineHeight(label.font), theme.spaceSm).inset(sides), tr(STR_STATS_PACE_PENDING),
                label);
  }
}

void ReadingBookActivity::drawFigures(UiScreen& screen) {
  const fui::ThemeTokens& theme = screen.theme();
  fui::DrawTarget& target = screen.target();
  const int16_t side = static_cast<int16_t>(UITheme::getInstance().getMetrics().contentSidePadding);
  const fui::Rect area = screen.body().inset(fui::Insets{0, side, 0, side});
  fui::TextStyle smallBold = theme.smallText;
  smallBold.bold = true;
  fui::TextStyle valueStyle = theme.bodyText;
  valueStyle.bold = true;
  const int labelHeight = target.lineHeight(theme.smallText.font);
  const int cellHeight = labelHeight + target.lineHeight(valueStyle.font);

  // Two columns in portrait. Landscape has four, and no room for headings.
  const bool portrait = area.height > area.width;
  const int columns = portrait ? 2 : 4;
  const int columnWidth = area.width / columns;

  // The height the text leaves free is shared by the rows.
  int rows = 0;
  int headings = 0;
  for (int i = 0; i < groupCount; ++i) {
    rows += (groups[i].count + columns - 1) / columns;
    if (portrait && groups[i].heading) ++headings;
  }
  if (rows == 0) return;
  constexpr int MAX_GAP = 28;
  const int gap =
      std::clamp((area.height - headings * labelHeight - rows * cellHeight) / (rows + headings + 1), 0, MAX_GAP);

  int y = area.y + gap / 2;
  const auto textAt = [&target, &y](const int x, const int offset, const int width, const int height, const char* text,
                                    const fui::TextStyle& style) {
    target.text(fui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(y + offset), static_cast<int16_t>(width),
                          static_cast<int16_t>(height)},
                text, style);
  };
  for (int i = 0; i < groupCount; ++i) {
    const Group& group = groups[i];
    if (portrait && group.heading) {
      textAt(area.x, 0, area.width, labelHeight, group.heading, smallBold);
      y += labelHeight;
      target.fill(fui::Rect{area.x, static_cast<int16_t>(y + 2), area.width, 1}, fui::Paint::solid(fui::Color::Black));
      y += gap / 2;
    } else if (i > 0) {
      target.fill(fui::Rect{area.x, static_cast<int16_t>(y - gap / 2), area.width, 1},
                  fui::Paint::dither(fui::Color::DarkGray));
    }
    for (int first = 0; first < group.count; first += columns) {
      const Figure* row = &figures[group.first + first];
      const int count = std::min(group.count - first, columns);
      // A row that is at most half full gives each figure two columns.
      const int width = count * 2 <= columns ? columnWidth * 2 : columnWidth;
      // Long dates only fit in the smaller font. One row uses one font.
      const bool fits = std::all_of(row, row + count, [&](const Figure& figure) {
        return target.measureText(valueStyle.font, figure.value, valueStyle).width <= width - theme.spaceSm;
      });
      for (int n = 0; n < count; ++n) {
        const int x = area.x + n * width;
        textAt(x, 0, width - theme.spaceSm, labelHeight, row[n].label, theme.smallText);
        textAt(x, labelHeight, width - theme.spaceSm, cellHeight - labelHeight, row[n].value,
               fits ? valueStyle : smallBold);
      }
      y += cellHeight + gap;
    }
  }
}

void ReadingBookActivity::buildScreen(UiScreen& screen) {
  readingstatsui::placeBelowHeader(screen);
  if (book.sessions == 0) {
    screen.centeredText(tr(STR_STATS_NO_BOOK_DATA));
    return;
  }
  drawProgress(screen);
  drawFigures(screen);
}

void ReadingBookActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight},
                 book.title[0] != '\0' ? book.title : book.document);
  renderUi();
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
