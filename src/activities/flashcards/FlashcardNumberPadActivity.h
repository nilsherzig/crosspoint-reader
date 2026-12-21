#pragma once

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include <I18n.h>
#include <NumberPad.h>

#include <cstdint>

#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "util/ButtonNavigator.h"

// Digit keypad dialog for flashcard numbers, drawn like the reader's Go to %
// keypad. Returns IntervalResult with the value clamped to [min, max].
class FlashcardNumberPadActivity final : public Activity, private UiAppHost {
 public:
  // valueFormat takes the number as %u ("%u min"); the title shows the range
  // unless max is the full uint32 range.
  FlashcardNumberPadActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, StrId title, uint32_t value,
                             uint32_t min, uint32_t max, StrId valueFormat);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static void padScreen(UiScreen& screen, void* user);
  static void onKeyEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildPadScreen(UiScreen& screen);
  void handleKey(int value, bool fromTouch);
  void moveFocus(int row, int column);
  void confirm();
  void cancel();

  StrId title;
  StrId valueFormat;
  uint32_t min;
  uint32_t max;
  flashcards::NumberPad pad;
  int8_t focus = -1;  // keypad cell selected by the directional buttons
  char heading[96]{};
  char readout[32]{};
  ButtonNavigator buttonNavigator;
};

#endif
