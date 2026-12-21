#pragma once

#include <cstdint>
#include <string>

// Append-only history of flashcard study sessions on the SD card
// (/.crosspoint/flashcard_sessions.jsonl, one JSON object per line):
//   deck   deck name                start  Unix time the deck was opened
//   secs   seconds the deck was open  tz   UTC offset in minutes at the start
//   cards  ratings given in the session (undone ones not counted)
namespace flashcardSessionLog {

inline constexpr char PATH[] = "/.crosspoint/flashcard_sessions.jsonl";
// Shorter sessions are not recorded, as with reading sessions.
inline constexpr uint32_t MIN_SECONDS = 10;

bool append(const std::string& deck, int64_t startTime, uint32_t seconds, uint32_t cards);

struct Entry {
  const char* deck;
  int64_t startTime;
  uint32_t seconds;
  int16_t tzMinutes;
  uint32_t cards;
};

// Calls visit for every readable session, oldest first. The deck name is valid only during the call.
// Returns false when the log exists but cannot be read; a missing log is an empty history.
bool forEach(void (*visit)(const Entry& entry, void* context), void* context);

}  // namespace flashcardSessionLog
