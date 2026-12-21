#include "FlashcardNumberEntry.h"

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include <Memory.h>
#include <NumberInput.h>

#include <cstdio>
#include <string>
#include <variant>

std::unique_ptr<KeyboardEntryActivity> makeFlashcardNumberEntry(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                                const StrId title, const uint32_t value,
                                                                const uint32_t min, const uint32_t max) {
  char heading[96];
  snprintf(heading, sizeof(heading), "%s (%lu-%lu)", I18N.get(title), static_cast<unsigned long>(min),
           static_cast<unsigned long>(max));
  const size_t maxDigits = std::to_string(max).length();
  return makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, heading, std::to_string(value), maxDigits,
                                                  InputType::Numeric);
}

bool flashcardNumberEntryValue(const ActivityResult& result, const uint32_t min, const uint32_t max, uint32_t& value) {
  if (result.isCancelled) return false;
  const auto* entry = std::get_if<KeyboardResult>(&result.data);
  return entry && flashcards::parseClampedNumber(entry->text, min, max, value);
}

#endif
