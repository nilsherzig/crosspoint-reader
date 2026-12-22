#pragma once

#include <HalMemory.h>
#include <I18n.h>

#include "CrossPointSettings.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "util/ButtonNavigator.h"

// Top-anchored control center opened by a top-edge down-swipe, a status-bar tap,
// or a button bound to "Control Center" (iOS Control Center style): a grabber,
// and a grid of equal quick-setting tiles — frontlight brightness and warmth (on
// boards with a light; a tap opens the percent keypad), light on/off, night mode, ghost-cleanup refresh, reading
// orientation, reader touch controls, and Bluetooth. Enabled toggles have filled rounded squares; all other controls
// are outlined. The grabber sits along the panel's bottom edge, the edge the
// sheet is dragged from.
class FrontlightPanelActivity final : public Activity, private UiAppHost {
  ButtonNavigator buttonNavigator;

  uint8_t brightness = 60;
  uint8_t warmth = 50;
  bool lightOn = false;
  // lightOn is seeded from the live hardware state (Frontlight.isOn()), which
  // legitimately diverges from the saved SETTINGS.frontlightOn preference —
  // e.g. after a wake with frontlightRestoreOnWake off, the light stays off
  // live while the saved "was on" preference is deliberately kept (see
  // main.cpp's restoreLightOn). brightness/warmth have no such divergence
  // (always restored unconditionally on boot), so only lightOn needs a
  // touched-by-the-user flag: onExit() must not persist a mirror that never
  // reflected user intent in the first place.
  bool lightOnChanged = false;
  // The touch tile toggles SETTINGS.touchReaderControls between off and this
  // remembered mode, so a Swipe or Inverted Tap user gets their mode back
  // rather than the Tap default. Seeded from the setting in onEnter().
  uint8_t touchModeRestore = CrossPointSettings::TOUCH_READER_ON;
  int panelBottom = 0;

  // Tile ids: 0 night mode, 1 refresh, 2 orientation, 3 touch, 4 Bluetooth, then
  // the light's. listTiles() gives the order on screen.
  static constexpr int kLampTile = 5;
  static constexpr int kBrightnessTile = 6;
  static constexpr int kWarmthTile = 7;
  static constexpr int kTileCount = 8;

  // The frame under the percent keypad. The panel draws only its own sheet, so
  // it needs this to clear the part of the keypad that reaches below it.
  HalMemory::PsramBuffer frameUnderKeypad;

  static void panelScreen(UiScreen& screen, void* user);
  static void onTileEvent(const freeink::ui::ActionEvent& event, void* user);

  void buildPanelScreen(UiScreen& screen);
  // The tiles this board shows, in order. Returns their number.
  int listTiles(uint8_t (&ids)[kTileCount]) const;
  // An icon beside the percentage, or "Off".
  static void drawValueTile(UiScreen& screen, freeink::ui::Rect tile, const freeink::ui::BitmapRef& icon,
                            uint8_t percent, bool on);
  void readLight();
  void openKeypad(StrId title, uint8_t value, void (FrontlightPanelActivity::*apply)(int));
  int computePanelBottom() const;
  void adjustBrightness(int delta);
  void applyBrightness(int percent);
  void applyWarmth(int percent);
  void toggleLight();
  void runTile(int idx);
  // Copy the panel's live brightness/warmth/lightOn into SETTINGS and save if
  // anything actually changed. onExit() runs it on every way out.
  void persistLightSettings();
  void close();

  // One-shot: a tile that rewrote the whole frame (night mode) re-drives it
  // with the ghost-cleanup waveform on the next render. The "refresh" tile does
  // not use this — it closes the panel and promotes the repaint underneath
  // instead (GfxRenderer::promoteNextRefresh).
  bool cleanRefreshPending = false;

 public:
  explicit FrontlightPanelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override;
};
