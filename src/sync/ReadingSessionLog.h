#pragma once

#include <cstdint>
#include <string>

class SyncRequest;

// Append-only history of measured reading sessions on the SD card
// (/.crosspoint/reading_sessions.jsonl, one JSON object per line):
//   doc    32-hex sync document id      start  Unix time of the first counted page
//   secs   active reading seconds       tz     UTC offset in minutes at the start
//   from/to  whole-book progress in basis points (0..10000): first counted page and furthest page
//   read   progress covered by counted page turns, in basis points; a jump adds none
//   pages  counted page turns               pos    progress of the page shown last
// read, pages and pos are absent from lines written before they were recorded.
//   path   SD path of the book when read   title  book title, at most 80 bytes
// path and title make the file readable on its own; they are never uploaded.
// The file is never trimmed, so the full history can be uploaded to a new account.
namespace readingSessionLog {

inline constexpr char PATH[] = "/.crosspoint/reading_sessions.jsonl";

bool append(const std::string& document, const std::string& bookPath, const std::string& title, int64_t startTime,
            uint32_t seconds, uint16_t startProgressBp, uint16_t endProgressBp, uint32_t readProgressBp, uint16_t pages,
            uint16_t positionBp);

struct Entry {
  const char* document;
  const char* title;
  int64_t startTime;
  uint32_t seconds;
  uint16_t startProgressBp;
  uint16_t endProgressBp;
  int16_t tzMinutes;
  // False for a line without read, pages and pos; the three are 0 then.
  bool measured;
  uint32_t readProgressBp;
  uint16_t pages;
  uint16_t positionBp;
};

// Calls visit for every readable session, oldest first. The strings are valid only during the call.
// Returns false when the log exists but cannot be read; a missing log is an empty history.
bool forEach(void (*visit)(const Entry& entry, void* context), void* context);

// Uploads sessions the configured account has not acknowledged, oldest first.
// One call sends a bounded number; the rest follow on later syncs.
bool upload(SyncRequest& sync);

}  // namespace readingSessionLog
