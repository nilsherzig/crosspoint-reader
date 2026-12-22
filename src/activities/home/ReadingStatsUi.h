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

// Binds the large figures' font. Call before the first render of a screen that draws them.
void bindFigureFont(freeink::ui::GfxRendererTarget& target);

// Whether another month with something to show lies before (-1) or after (1) this one.
bool canStepMonth(const readingcalendar::Month& month, int32_t today, int delta);

// Month step band, total and average, and the reading time per day as bars.
// Takes its bands from the top of the screen body; the action is stepBand()'s.
void monthOverview(UiAppHost::UiScreen& screen, const readingcalendar::Month& month, int32_t today,
                   freeink::ui::ActionId stepAction);

// The day as one bar from 0 to 24 h, filled where it was read, with the hours below it.
// Takes its band from the top of the screen body, inset to the content sides.
void dayTimeline(UiAppHost::UiScreen& screen, const readingcalendar::Day& day);

// A row with a centered title between two touch targets that step back and forward.
// The action receives -1 or 1; a direction that cannot be stepped draws no arrow.
void stepBand(UiAppHost::UiScreen& screen, const char* title, freeink::ui::TextStyle titleStyle,
              freeink::ui::ActionId action, bool canStepBack, bool canStepForward);
// Bold text in the font of bindFigureFont().
freeink::ui::TextStyle figureStyle();

// Book progress as a disc that fills clockwise, for a list row's icon.
struct ProgressDisc {
  static constexpr int SIZE = 32;
  uint8_t bits[SIZE * SIZE / 8] = {};
  // Redraws bits; the reference stays valid until the next call.
  freeink::ui::BitmapRef draw(uint16_t progressBp);
};

// Content margin below the header and above the button hints, with the usual top spacing.
void placeBelowHeader(UiAppHost::UiScreen& screen);

}  // namespace readingstatsui
