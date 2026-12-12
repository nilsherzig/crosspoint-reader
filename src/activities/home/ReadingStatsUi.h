#pragma once

#include <FreeInkUICore.h>

#include <cstddef>
#include <cstdint>

#include "components/UiAppHost.h"
#include "sync/ReadingCalendar.h"
#include "sync/ReadingSessionLog.h"
#include "sync/ReadingStats.h"

// Formatting and drawing shared by the reading statistics screens.
namespace readingstatsui {

// "35 min", "1 h 24 min".
void formatDuration(char* out, size_t size, uint32_t seconds);
// "48 s", "1 min 12 s"; for times too short for formatDuration.
void formatShortDuration(char* out, size_t size, uint32_t seconds);
// "7 December 2026".
void formatDate(char* out, size_t size, int32_t day);
const char* monthName(int month);      // 1..12
const char* weekdayName(int weekday);  // 0 = Monday

// The current local day, or readingcalendar::Month::NO_DAY when the clock is not set.
int32_t today();

ReadingStats::Session toSession(const readingSessionLog::Entry& entry);

struct BarChart {
  const uint32_t* values = nullptr;
  int count = 0;
  uint32_t scaleMax = 0;
  // Printed at the top of the scale; must outlive the call.
  const char* scaleLabel = nullptr;
  // Bar that gets a marker below the baseline; -1 for none.
  int marked = -1;
  // Every labelStep-th bar is numbered under its center, the first one with firstLabel.
  int firstLabel = 0;
  int labelStep = 1;
};

void drawBarChart(freeink::ui::DrawTarget& target, const freeink::ui::ThemeTokens& theme, freeink::ui::Rect area,
                  const BarChart& chart);

// The day as one bar from 0 to 24 h, filled where it was read, with the hours below it.
// Takes its band from the top of the screen body, inset to the content sides.
void dayTimeline(UiAppHost::UiScreen& screen, const readingcalendar::Day& day);

// A row with a centered bold title between two touch targets that step back and forward.
// The action receives -1 or 1; a direction that cannot be stepped draws no arrow.
void stepBand(UiAppHost::UiScreen& screen, const char* title, freeink::ui::ActionId action, bool canStepBack,
              bool canStepForward);
// Takes the chart's band from the top of the screen body, inset to the content sides.
freeink::ui::Rect takeChartArea(UiAppHost::UiScreen& screen);
// Content margin below the header and above the button hints, with the usual top spacing.
void placeBelowHeader(UiAppHost::UiScreen& screen);

}  // namespace readingstatsui
