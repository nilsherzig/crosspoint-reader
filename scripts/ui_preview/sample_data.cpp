// Session logs with made-up books and decks, in place of the files on the SD card.
#include "sample_data.h"

#include <cstdint>
#include <cstdlib>
#include <vector>

#include "sync/FlashcardSessionLog.h"
#include "sync/ReadingCalendar.h"
#include "sync/ReadingSessionLog.h"

namespace {
struct S {
  const char* doc;
  const char* title;
  int y, m, d, h, min;
  uint32_t secs;
  int from, to;  // progress in hundredths of a percent
  int pages;
};
std::vector<S> sessions;

constexpr int64_t NOW = 1797886020;  // 2026-12-21 21:47 CET
constexpr int TZ_MINUTES = 60;

bool logsEmpty() { return getenv("PREVIEW_EMPTY") != nullptr; }
}  // namespace

int64_t readingSessionLog::clockNow(bool*) { return getenv("PREVIEW_NO_CLOCK") ? 0 : NOW; }
bool readingSessionLog::forEach(void (*visit)(const Entry&, void*), void* ctx) {
  if (logsEmpty()) return true;
  for (auto& s : sessions) {
    Entry e{};
    e.document = s.doc;
    e.title = s.title;
    e.startTime =
        (int64_t)readingcalendar::dayFromDate(s.y, s.m, s.d) * 86400 + s.h * 3600 + s.min * 60 - TZ_MINUTES * 60;
    e.tzMinutes = TZ_MINUTES;
    e.seconds = s.secs;
    e.startProgressBp = s.from;
    e.endProgressBp = s.to;
    e.measured = s.pages > 0;
    e.readProgressBp = s.to - s.from;
    e.pages = s.pages;
    e.positionBp = s.to;
    visit(e, ctx);
  }
  return true;
}
bool flashcardSessionLog::forEach(void (*visit)(const Entry&, void*), void* ctx) {
  if (logsEmpty()) return true;
  static const char* decks[] = {"Spanisch A2 Wortschatz", "Rechnernetze", "Statistik II – Verteilungen", "Hauptstädte"};
  unsigned r = 7;
  for (int day = 25; day <= 51; ++day) {
    r = r * 1103515245 + 12345;
    if ((r >> 16) % 5 == 0) continue;
    for (int k = 0; k < 1 + (int)((r >> 18) % 2); ++k) {
      Entry e{};
      e.deck = decks[((r >> 20) + k) % (day < 30 ? 4 : 3)];
      e.startTime = (int64_t)(readingcalendar::dayFromDate(2026, 11, 1) + day - 1) * 86400 + 7 * 3600 + k * 40000;
      e.seconds = 240 + (r >> 8) % 1500;
      e.tzMinutes = TZ_MINUTES;
      e.cards = e.seconds / 11;
      visit(e, ctx);
    }
  }
  return true;
}

void seedSampleData() {
  struct Bk {
    const char* id;
    const char* t;
  } b[] = {{"a0000000000000000000000000000001", "Der Zauberberg"},
           {"a0000000000000000000000000000002", "The Left Hand of Darkness"},
           {"a0000000000000000000000000000003", "Eine kurze Geschichte der Menschheit"},
           {"a0000000000000000000000000000004", "Die Vermessung der Welt"},
           {"a0000000000000000000000000000005", "Tschick"},
           {"a0000000000000000000000000000006", "Momo"}};
  sessions = {{b[4].id, b[4].t, 2026, 10, 18, 20, 5, 5400, 0, 5200, 96},
              {b[4].id, b[4].t, 2026, 10, 19, 20, 30, 5100, 5200, 10000, 90},
              {b[3].id, b[3].t, 2026, 11, 3, 21, 10, 3300, 0, 1300, 40},
              {b[3].id, b[3].t, 2026, 11, 6, 7, 40, 1500, 1300, 1900, 18},
              {b[3].id, b[3].t, 2026, 11, 9, 20, 0, 4800, 1900, 3800, 57},
              {b[3].id, b[3].t, 2026, 11, 14, 22, 0, 6100, 3800, 6200, 73},
              {b[3].id, b[3].t, 2026, 11, 21, 15, 20, 7200, 6200, 9000, 85},
              {b[3].id, b[3].t, 2026, 11, 22, 10, 0, 2700, 9000, 10000, 31},
              {b[2].id, b[2].t, 2026, 11, 28, 19, 0, 2400, 0, 500, 26},
              {b[2].id, b[2].t, 2026, 12, 1, 18, 45, 1980, 500, 900, 21},
              {b[0].id, b[0].t, 2026, 12, 1, 22, 5, 2640, 0, 250, 27},
              {b[0].id, b[0].t, 2026, 12, 2, 22, 0, 3120, 250, 560, 33},
              {b[1].id, b[1].t, 2026, 12, 4, 7, 50, 1260, 0, 420, 14},
              {b[0].id, b[0].t, 2026, 12, 4, 21, 30, 4380, 560, 980, 46},
              {b[0].id, b[0].t, 2026, 12, 5, 15, 0, 6420, 980, 1600, 68},
              {b[0].id, b[0].t, 2026, 12, 6, 10, 10, 8460, 1600, 2390, 88},
              {b[1].id, b[1].t, 2026, 12, 8, 7, 55, 1140, 420, 810, 13},
              {b[0].id, b[0].t, 2026, 12, 9, 22, 15, 2100, 2390, 2590, 22},
              {b[1].id, b[1].t, 2026, 12, 10, 7, 45, 1500, 810, 1310, 17},
              {b[0].id, b[0].t, 2026, 12, 11, 21, 40, 3540, 2590, 2930, 38},
              {b[0].id, b[0].t, 2026, 12, 12, 14, 0, 7380, 2930, 3640, 78},
              {b[0].id, b[0].t, 2026, 12, 13, 20, 20, 5160, 3640, 4130, 54},
              {b[1].id, b[1].t, 2026, 12, 15, 7, 50, 1380, 1310, 1770, 15},
              {b[0].id, b[0].t, 2026, 12, 16, 22, 0, 2940, 4130, 4410, 31},
              {b[1].id, b[1].t, 2026, 12, 18, 7, 52, 1320, 1770, 2210, 15},
              {b[0].id, b[0].t, 2026, 12, 18, 21, 15, 4020, 4410, 4790, 42},
              {b[0].id, b[0].t, 2026, 12, 19, 16, 30, 6900, 4790, 5450, 73},
              {b[0].id, b[0].t, 2026, 12, 20, 11, 0, 3000, 5450, 5740, 32},
              {b[2].id, b[2].t, 2026, 12, 20, 17, 30, 1500, 900, 1210, 16},
              {b[0].id, b[0].t, 2026, 12, 20, 21, 10, 4500, 5740, 6170, 47},
              {b[1].id, b[1].t, 2026, 12, 21, 7, 48, 1560, 2210, 2730, 18},
              {b[0].id, b[0].t, 2026, 12, 21, 20, 40, 3780, 6170, 6530, 40},
              {b[5].id, b[5].t, 2026, 12, 21, 21, 44, 120, 0, 40, 2}};
}
