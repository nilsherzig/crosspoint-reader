#include "FlashcardSessionLog.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Memory.h>
#include <Utf8.h>

#include <algorithm>
#include <cstring>

#include "ReadingSessionLog.h"
#include "SyncRequest.h"

namespace {
constexpr size_t MAX_LINE = 256;
constexpr int MAX_DECK_BYTES = 96;
constexpr int64_t MIN_START = 946684800;  // 2000-01-01
constexpr uint32_t MAX_SECONDS = 7 * 86400;
}  // namespace

bool flashcardSessionLog::append(const std::string& deck, const int64_t startTime, const uint32_t seconds,
                                 const uint32_t cards) {
  if (startTime < MIN_START || seconds < MIN_SECONDS || seconds > MAX_SECONDS) return false;
  JsonDocument doc;
  doc["deck"] = deck.substr(0, utf8SafeTruncateBuffer(deck.data(), std::min<int>(deck.size(), MAX_DECK_BYTES)));
  doc["start"] = startTime;
  doc["secs"] = seconds;
  doc["tz"] = readingSessionLog::utcOffsetMinutes(static_cast<time_t>(startTime));
  doc["cards"] = cards;
  // A spare byte on each side of the line for appendLine(); on the heap, the loop task's stack is small.
  const auto buffer = makeUniqueNoThrow<char[]>(MAX_LINE + 2);
  if (!buffer) return false;
  char* line = buffer.get() + 1;
  const size_t length = SyncRequest::serialize(doc, line, MAX_LINE);
  if (length == 0) return false;
  return readingSessionLog::appendLine(PATH, line, length);
}

bool flashcardSessionLog::forEach(void (*visit)(const Entry& entry, void* context), void* context) {
  if (!Storage.exists(PATH)) return true;
  HalFile file = Storage.open(PATH);
  if (!file) return false;
  // On the heap: the loop task's stack is small.
  const auto lineBuffer = makeUniqueNoThrow<char[]>(MAX_LINE + 1);
  if (!lineBuffer) {
    file.close();
    return false;
  }
  char* const line = lineBuffer.get();
  size_t offset = 0;
  JsonDocument doc;
  while (readingSessionLog::readLine(file, offset, line, MAX_LINE + 1)) {
    if (!SyncRequest::parse(doc, line, strlen(line))) continue;
    const Entry entry{doc["deck"] | "", doc["start"] | static_cast<int64_t>(0), doc["secs"] | static_cast<uint32_t>(0),
                      static_cast<int16_t>(std::clamp(doc["tz"] | 0, -720, 840)),
                      doc["cards"] | static_cast<uint32_t>(0)};
    if (entry.deck[0] == '\0' || entry.startTime < MIN_START || entry.seconds == 0 || entry.seconds > MAX_SECONDS) {
      continue;
    }
    visit(entry, context);
  }
  file.close();
  return true;
}
