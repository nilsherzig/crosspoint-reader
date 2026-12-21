#include "FlashcardNumberPadActivity.h"

#if defined(FREEINK_DEVICE_X4PRO) && FREEINK_DEVICE_X4PRO

#include <GfxRenderer.h>
#include <components/controls/button.h>

#include <algorithm>
#include <cstdio>
#include <limits>

#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "components/UiSliderDialog.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_KEY = 1;
constexpr fui::ActionId ACTION_CHROME = 2;  // absorbs taps on the dialog body; no handler
constexpr int kDelete = -1;
constexpr int kOk = -2;
constexpr int8_t kNoFocus = -1;
constexpr int kColumns = 3;
constexpr int kRows = 4;
constexpr int8_t kKeys[kRows * kColumns] = {1, 2, 3, 4, 5, 6, 7, 8, 9, kDelete, 0, kOk};
}  // namespace

FlashcardNumberPadActivity::FlashcardNumberPadActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                       const StrId title, const uint32_t value, const uint32_t min,
                                                       const uint32_t max, const StrId valueFormat)
    : Activity("FlashcardNumberPad", renderer, mappedInput),
      UiAppHost(renderer),
      title(title),
      valueFormat(valueFormat),
      min(min),
      max(max),
      pad(value, min, max) {}

void FlashcardNumberPadActivity::onEnter() {
  Activity::onEnter();
  resetUi();
  app.on(ACTION_KEY, &FlashcardNumberPadActivity::onKeyEvent, this);
  app.setScreen(&FlashcardNumberPadActivity::padScreen, this);
  requestUpdate();
}

void FlashcardNumberPadActivity::onKeyEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FlashcardNumberPadActivity*>(user)->handleKey(event.value, true);
}

void FlashcardNumberPadActivity::handleKey(const int value, const bool fromTouch) {
  if (value == kOk) {
    app.clearTapFlash();
    confirm();
    return;
  }
  {
    RenderLock lock;
    // A touch key takes focus back from the directional buttons.
    const bool focusChanged = fromTouch && focus != kNoFocus;
    if (focusChanged) focus = kNoFocus;
    bool changed = true;
    if (value == kDelete) {
      pad.erase();
    } else {
      changed = pad.digit(static_cast<uint32_t>(value));
    }
    if (!changed && !focusChanged) return;
  }
  requestUpdate();
}

void FlashcardNumberPadActivity::moveFocus(const int row, const int column) {
  {
    RenderLock lock;
    if (focus == kNoFocus) {
      focus = 0;
    } else {
      const int nextRow = (focus / kColumns + row + kRows) % kRows;
      const int nextColumn = (focus % kColumns + column + kColumns) % kColumns;
      focus = static_cast<int8_t>(nextRow * kColumns + nextColumn);
    }
  }
  requestUpdate();
}

void FlashcardNumberPadActivity::confirm() {
  setResult(IntervalResult{pad.result()});
  finish();
}

void FlashcardNumberPadActivity::cancel() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void FlashcardNumberPadActivity::loop() {
  const auto route = routeTouch(mappedInput);
  if (route.routed && app.invalidated()) requestUpdate();
  if (route) return;

  // The dialog absorbs internal taps; a tap outside or Back cancels.
  using Button = MappedInputManager::Button;
  if ((route.routed && route.snap.touchReleased && route.snap.touchX >= 0) || mappedInput.wasReleased(Button::Back)) {
    cancel();
    return;
  }
  if (mappedInput.wasReleased(Button::Confirm)) {
    if (focus == kNoFocus) {
      confirm();
    } else {
      handleKey(kKeys[focus], false);
    }
    return;
  }
  buttonNavigator.onPressAndContinuous({Button::ScreenLeft}, [this] { moveFocus(0, -1); });
  buttonNavigator.onPressAndContinuous({Button::ScreenRight}, [this] { moveFocus(0, 1); });
  buttonNavigator.onPressAndContinuous({Button::ScreenUp}, [this] { moveFocus(-1, 0); });
  buttonNavigator.onPressAndContinuous({Button::ScreenDown}, [this] { moveFocus(1, 0); });
}

void FlashcardNumberPadActivity::padScreen(UiScreen& screen, void* user) {
  static_cast<FlashcardNumberPadActivity*>(user)->buildPadScreen(screen);
}

void FlashcardNumberPadActivity::buildPadScreen(UiScreen& screen) {
  const auto& theme = screen.theme();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  const fui::Rect bounds{fui::clampI16(safe.x), fui::clampI16(safe.y), fui::clampI16(safe.width),
                         fui::clampI16(safe.height)};

  if (max == std::numeric_limits<uint32_t>::max()) {
    snprintf(heading, sizeof(heading), "%s", I18N.get(title));
  } else {
    snprintf(heading, sizeof(heading), "%s (%lu-%lu)", I18N.get(title), static_cast<unsigned long>(min),
             static_cast<unsigned long>(max));
  }
  snprintf(readout, sizeof(readout), I18N.get(valueFormat), static_cast<unsigned>(pad.shown()));
  uiTarget.setFont(fui::GfxRendererTarget::FONT_TITLE, NOTOSANS_18_FONT_ID);

  auto& dialogProps = sliderDialogChrome(screen, heading, readout);
  const int16_t width =
      fui::clampI16(std::min<int>(bounds.width * 3 / 4, bounds.width - metrics.optionPopupDialogSideMargin * 2));
  const int16_t gap = theme.spaceSm;
  const int16_t maxContent =
      fui::clampI16(kRows * std::max<int>(theme.rowHeight, theme.minTouchSize) + (kRows - 1) * gap);
  const int chromeHeight = fui::optionDialogHeight(screen.target(), dialogProps, width) + dialogProps.gap;
  dialogProps.contentHeight = fui::clampI16(std::min<int>(maxContent, bounds.height - chromeHeight), 0, bounds.height);
  const auto dialog = fui::centeredRect(bounds, {width, fui::clampI16(chromeHeight + dialogProps.contentHeight)});
  screen.frame().hit(dialog, ACTION_CHROME, 0, fui::InputTouch);
  const auto area = fui::optionDialog(screen.frame(), dialog, dialogProps);

  const int16_t cellWidth = (area.width - (kColumns - 1) * gap) / kColumns;
  const int16_t cellHeight = (area.height - (kRows - 1) * gap) / kRows;
  if (cellWidth <= 0 || cellHeight <= 0) return;
  static constexpr const char* digits[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
  // One render-only button; its styles are too large for the stack.
  static fui::ButtonProps key;
  key.action = ACTION_KEY;
  key.inputMask = fui::InputTouch;
  key.text = theme.bodyText;
  key.styles = fui::defaultKeyStyles();
  key.radius = 3;
  key.minTouchSize = std::min({theme.minTouchSize, cellWidth, cellHeight});
  for (int i = 0; i < kRows * kColumns; ++i) {
    key.value = kKeys[i];
    key.label = key.value == kDelete ? nullptr : key.value == kOk ? tr(STR_OK_BUTTON) : digits[key.value];
    key.icon = key.value == kDelete ? fui::lucideDeleteIcon28() : fui::BitmapRef{};
    key.state = i == focus ? fui::StateSelected : fui::StateNormal;
    const auto x = static_cast<int16_t>(area.x + (i % kColumns) * (cellWidth + gap));
    const auto y = static_cast<int16_t>(area.y + (i / kColumns) * (cellHeight + gap));
    fui::button(screen.frame(), {x, y, cellWidth, cellHeight}, key);
  }
}

void FlashcardNumberPadActivity::render(RenderLock&&) {
  renderUi();
  const auto labels = mappedInput.mapDirectionalLabels(tr(STR_BACK), tr(STR_SELECT), "<", ">", "^", "v");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}

#endif
