#pragma once

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include <I18n.h>

#include <cstdint>
#include <memory>

#include "activities/ActivityResult.h"
#include "activities/util/KeyboardEntryActivity.h"

// Digit-pad entry for flashcard numbers. The title shows the allowed range;
// the result is clamped to it.
std::unique_ptr<KeyboardEntryActivity> makeFlashcardNumberEntry(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                                StrId title, uint32_t value, uint32_t min,
                                                                uint32_t max);

// False when the entry was cancelled or left empty.
bool flashcardNumberEntryValue(const ActivityResult& result, uint32_t min, uint32_t max, uint32_t& value);

#endif
