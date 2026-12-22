#include "FrontlightPanelActivity.h"

#include <BlePageTurner.h>
#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "activities/reader/EpubReaderPercentSelectionActivity.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/icons/lightIcons.h"
#include "components/icons/listIcons.h"
#include "components/icons/readerToolbarIcons.h"
#include "util/SlideSwitch.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_TILE = 1;  // value = tile index

// iOS-style geometry. The panel is a card hanging from the top of the screen:
// a grid of equal quick-setting tiles above a grabber. These constants only size
// the bands, and computePanelBottom() mirrors them.
constexpr int16_t kPanelSideMargin = 16;
constexpr int16_t kGrabberHeight = 5;  // fui::SheetProps default, mirrored here
constexpr int kTileColumns = 4;
constexpr int16_t kTileHeight = 56;  // finger-sized
constexpr int16_t kQuickIconSize = 32;
constexpr int16_t kValueIconSize = 24;
// One percent per press of the physical Left/Right keys, which repeat while held.
constexpr int BRIGHTNESS_STEP = 1;
// The dimmest setting is 1%, not 0: 0% typed on the keypad turns the light off.
constexpr uint8_t MIN_BRIGHTNESS = 1;
}  // namespace

FrontlightPanelActivity::FrontlightPanelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("FrontlightPanel", renderer, mappedInput), UiAppHost(renderer) {}

void FrontlightPanelActivity::onEnter() {
  Activity::onEnter();

  readLight();
  lightOnChanged = false;

  // Seed the touch tile's restore mode from the live setting, so toggling off
  // and back on within this session returns to the mode the user had.
  if (SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF) {
    touchModeRestore = SETTINGS.touchReaderControls;
  }

  resetUi();
  app.on(ACTION_TILE, &FrontlightPanelActivity::onTileEvent, this);
  app.setScreen(&FrontlightPanelActivity::panelScreen, this);
  requestUpdate();
}

void FrontlightPanelActivity::readLight() {
  // A stored 0% predates the 1% floor (or came from the web settings): show it
  // as the floor rather than a level the panel can no longer set. onExit
  // persists that, which is the intent — 0 is not a brightness any more.
  brightness = std::max(MIN_BRIGHTNESS, Frontlight.brightness());
  warmth = Frontlight.warmth();
  lightOn = Frontlight.isOn();
}

void FrontlightPanelActivity::persistLightSettings() {
  if (!Frontlight.present()) return;
  // brightness/warmth are always restored unconditionally on boot (see
  // main.cpp), so they never diverge from SETTINGS at onEnter() — comparing
  // against SETTINGS here only fires on a genuine user change. lightOn has
  // no such guarantee (see lightOnChanged's declaration), so it's gated on
  // the user actually having touched it this session instead.
  const bool changed = SETTINGS.frontlightBrightness != brightness || SETTINGS.frontlightWarmth != warmth ||
                       (lightOnChanged && SETTINGS.frontlightOn != (lightOn ? 1 : 0));
  if (changed) {
    SETTINGS.frontlightBrightness = brightness;
    SETTINGS.frontlightWarmth = warmth;
    if (lightOnChanged) SETTINGS.frontlightOn = lightOn ? 1 : 0;
    SETTINGS.saveToFile();
  }
}

void FrontlightPanelActivity::onExit() {
  persistLightSettings();
  Activity::onExit();
}

void FrontlightPanelActivity::openKeypad(const StrId title, const uint8_t value,
                                         void (FrontlightPanelActivity::*apply)(int)) {
  auto keypad = makeUniqueNoThrow<EpubReaderPercentSelectionActivity>(renderer, mappedInput, value, title);
  if (!keypad) {
    LOG_ERR("LIGHT", "OOM: percent keypad");
    return;
  }
  {
    RenderLock lock;
    frameUnderKeypad = HalMemory::allocatePsram(renderer.getBufferSize());
    if (frameUnderKeypad) memcpy(frameUnderKeypad.get(), renderer.getFrameBuffer(), renderer.getBufferSize());
  }
  startActivityForResult(std::move(keypad), [this, apply](const ActivityResult& result) {
    // A second panel opened over the keypad may have changed the light.
    readLight();
    if (!result.isCancelled) (this->*apply)(std::get<PercentResult>(result.data).percent);
    if (!frameUnderKeypad) {
      // Closing makes the screen underneath redraw itself.
      close();
      return;
    }
    RenderLock lock;
    memcpy(renderer.getFrameBuffer(), frameUnderKeypad.get(), renderer.getBufferSize());
    frameUnderKeypad.reset();
  });
}

void FrontlightPanelActivity::onTileEvent(const fui::ActionEvent& event, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->runTile(event.value);
}

void FrontlightPanelActivity::runTile(const int idx) {
  switch (idx) {
    case 0:  // Night mode (inverted output polarity, applied to the whole UI)
      SETTINGS.screenInverted = SETTINGS.screenInverted ? 0 : 1;
      SETTINGS.saveToFile();
      // Inversion rewrites every pixel; take the clean waveform so the panel
      // does not keep a ghost of the old polarity.
      cleanRefreshPending = true;
      requestUpdate();
      break;
    case 1:  // Ghost-cleanup refresh of the whole frame
      // Refreshing with the panel still up would clean a frame the user is
      // about to dismiss anyway: drop the panel first and let the repaint of
      // the screen underneath carry the clean waveform instead.
      renderer.promoteNextRefresh(HalDisplay::FULL_REFRESH);
      close();
      break;
    case 2:  // Cycle the reading orientation
      SETTINGS.orientation = static_cast<uint8_t>((SETTINGS.orientation + 1) % CrossPointSettings::ORIENTATION_COUNT);
      SETTINGS.saveToFile();
      // Only the setting changes: turning the renderer cropped the portrait-only
      // screens the panel opens over. The reader reflows on its next loop().
      requestUpdate();
      break;
    case 3:  // Touch reader controls (for reading with the palm on the glass)
      // Toggles the existing Settings -> Controls option, nothing lower-level:
      // that setting only governs the reader's tap/swipe handling, so the
      // panel's own gestures (including the swipe that reopens it) keep
      // working while it is off. Off remembers the mode (Tap/Swipe/Inverted
      // Tap) so toggling back does not stomp the user's choice.
      if (SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF) {
        touchModeRestore = SETTINGS.touchReaderControls;
        SETTINGS.touchReaderControls = CrossPointSettings::TOUCH_READER_OFF;
      } else {
        SETTINGS.touchReaderControls = touchModeRestore;
      }
      SETTINGS.saveToFile();
      requestUpdate();
      break;
    case 4:  // Bluetooth page turner
      if (!bleturner::status().compiledIn) break;
      SETTINGS.ble.enabled = SETTINGS.ble.enabled ? 0 : 1;
      // The panel suspends the radio; tick() reconnects in an eligible screen.
      if (!SETTINGS.ble.enabled) bleturner::switchOff();
      SETTINGS.saveToFile();
      requestUpdate();
      break;
    case kLampTile:
      toggleLight();
      break;
    case kBrightnessTile:
      openKeypad(StrId::STR_BRIGHTNESS, brightness, &FrontlightPanelActivity::applyBrightness);
      break;
    case kWarmthTile:
      openKeypad(StrId::STR_WARMTH, warmth, &FrontlightPanelActivity::applyWarmth);
      break;
    default:
      break;
  }
}

void FrontlightPanelActivity::adjustBrightness(const int delta) {
  const int next = std::clamp<int>(brightness + delta, MIN_BRIGHTNESS, 100);
  if (next != brightness) applyBrightness(next);
}

void FrontlightPanelActivity::applyBrightness(const int percent) {
  if (percent == 0) {
    if (lightOn && !slideSwitchOwnsLight()) toggleLight();
    return;
  }
  brightness = static_cast<uint8_t>(percent);
  Frontlight.setBrightness(brightness);
  if (!lightOn && !slideSwitchOwnsLight()) toggleLight();
  requestUpdate();
}

void FrontlightPanelActivity::applyWarmth(const int percent) {
  warmth = static_cast<uint8_t>(percent);
  Frontlight.setWarmth(warmth);
  requestUpdate();
}

void FrontlightPanelActivity::toggleLight() {
  lightOn = !lightOn;
  lightOnChanged = true;
  Frontlight.setOn(lightOn);
  requestUpdate();
}

void FrontlightPanelActivity::close() { finish(); }

bool FrontlightPanelActivity::handleHomeGesture() {
  close();
  return true;
}

void FrontlightPanelActivity::loop() {
  const auto touch = routeTouch(mappedInput);
  if (touch.routed) {
    if (app.invalidated()) requestUpdate();
    if (touch) return;
    // Swipe up dismisses the sheet, the way it was pulled down from the top edge.
    if (mappedInput.wasSwipe() == MappedInputManager::SwipeDir::Up) {
      close();
      return;
    }
    // panelBottom > 0 guards the frame the sheet opens in: the release that
    // opened it (a status-bar tap) is still in the input snapshot when the panel
    // runs its first loop(), and panelBottom is only known once render() has
    // measured the layout — so at 0 that release read as "tapped below the
    // sheet" and closed it again before it was ever drawn.
    if (touch.snap.touchReleased && panelBottom > 0 && touch.snap.touchY >= panelBottom) {
      close();
      return;
    }
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  if (!Frontlight.present()) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!slideSwitchOwnsLight()) toggleLight();
    return;
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left},
                                       [this] { adjustBrightness(-BRIGHTNESS_STEP); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right},
                                       [this] { adjustBrightness(BRIGHTNESS_STEP); });
}

int FrontlightPanelActivity::listTiles(uint8_t (&ids)[kTileCount]) const {
  int count = 0;
  if (Frontlight.present()) {
    ids[count++] = kBrightnessTile;
    if (Frontlight.hasColorTemperature()) ids[count++] = kWarmthTile;
    if (mappedInput.hasTouch() && !slideSwitchOwnsLight()) ids[count++] = kLampTile;
  }
  // Tiles are touch targets, so a buttons-only board gets just the light values.
  if (mappedInput.hasTouch()) {
    for (uint8_t id = 0; id < 4; ++id) ids[count++] = id;
    if (bleturner::status().compiledIn) ids[count++] = 4;
  }
  return count;
}

int FrontlightPanelActivity::computePanelBottom() const {
  const auto tokens = uiThemeTokens(uiTarget);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int16_t lineHeight = uiTarget.lineHeight(tokens.smallText.font);
  // Slim battery band + the air around it (mirrors buildPanelScreen).
  const int y0 = std::max<int>(metrics.batteryHeight, lineHeight);
  int y = tokens.spaceMd + y0 + tokens.spaceMd;
  uint8_t ids[kTileCount];
  const int rows = (listTiles(ids) + kTileColumns - 1) / kTileColumns;
  if (rows > 0) y += rows * kTileHeight + (rows - 1) * tokens.spaceMd;
  // The sheet's grabber band: content margin + grabber + air to the edge.
  // buildPanelScreen() feeds the same theme spacings into SheetProps.
  y += 2 * (tokens.spaceLg + tokens.spaceMd) + kGrabberHeight;
  return y;
}

void FrontlightPanelActivity::panelScreen(UiScreen& screen, void* user) {
  static_cast<FrontlightPanelActivity*>(user)->buildPanelScreen(screen);
}

void FrontlightPanelActivity::drawValueTile(UiScreen& screen, const fui::Rect tile, const fui::BitmapRef& icon,
                                            const uint8_t percent, const bool on) {
  const auto& theme = screen.theme();
  auto& target = screen.target();
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
  target.stroke(tile, ink, 2, theme.controlRadius);
  char value[8];
  snprintf(value, sizeof(value), "%u%%", static_cast<unsigned>(percent));
  const char* text = on ? value : tr(STR_STATE_OFF);
  fui::TextStyle style = theme.smallText;
  style.bold = true;
  // Center the icon and the value as one group.
  const int textWidth =
      std::min<int>(target.measureText(style.font, text, style).width, tile.width - kValueIconSize - 3 * theme.spaceSm);
  const int x = tile.x + (tile.width - kValueIconSize - theme.spaceSm - textWidth) / 2;
  const int lineHeight = target.lineHeight(style.font);
  target.bitmap(fui::Rect{static_cast<int16_t>(x), static_cast<int16_t>(tile.y + (tile.height - kValueIconSize) / 2),
                          kValueIconSize, kValueIconSize},
                icon, fui::BitmapMode::Center, ink);
  target.text(fui::Rect{static_cast<int16_t>(x + kValueIconSize + theme.spaceSm),
                        static_cast<int16_t>(tile.y + (tile.height - lineHeight) / 2), static_cast<int16_t>(textWidth),
                        static_cast<int16_t>(lineHeight)},
              text, style);
}

void FrontlightPanelActivity::buildPanelScreen(UiScreen& screen) {
  const auto& theme = screen.theme();

  // Sheet chrome first: the card body, the 2px rule along its bottom edge, and
  // the grabber on the edge the sheet is dragged from. Screen::sheet() also
  // clamps the content area to the sheet, so every band below lays out inside
  // it. (No header: the panel is a floating card, and its own grabber says
  // what it is.)
  fui::SheetProps sheetProps;
  // Keep equal padding above and below the grabber.
  sheetProps.grabberMargin = static_cast<int16_t>(theme.spaceLg + theme.spaceMd);
  sheetProps.grabberInset = sheetProps.grabberMargin;
  screen.sheet(sheetProps, static_cast<int16_t>(panelBottom));
  screen.insetContent(fui::Insets{0, kPanelSideMargin, 0, kPanelSideMargin});

  // Reuse the exact battery renderer and header rectangle used by Home. Call
  // the base implementation directly because RoundedRaff suppresses its
  // untitled Home header.
  {
    const auto& metrics = UITheme::getInstance().getMetrics();
    screen.spacer(theme.spaceMd);
    const int16_t bandH = std::max<int16_t>(static_cast<int16_t>(metrics.batteryHeight),
                                            screen.target().lineHeight(theme.smallText.font));
    screen.takeTop(bandH, theme.spaceMd);
    UITheme::getInstance().getTheme().BaseTheme::drawHeader(
        renderer, Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.homeTopPadding - metrics.topPadding},
        nullptr);
  }

  uint8_t ids[kTileCount];
  const int count = listTiles(ids);
  if (count > 0) {
    const fui::BitmapRef icons[kTileCount] = {
        fui::bitmapFromIcon(icon_moon_32),
        fui::bitmapFromIcon(icon_refresh_cw_32),
        fui::bitmapFromIcon(icon_reader_text_24),
        fui::bitmapFromIcon(icon_pointer_32),
        fui::bitmapFromIcon(SETTINGS.ble.enabled ? icon_bluetooth_32 : icon_bluetooth_off_32),
        fui::bitmapFromIcon(icon_lightbulb_32),
        fui::bitmapFromIcon(icon_sun_24),
        fui::bitmapFromIcon(icon_thermometer_24)};
    const bool enabled[kTileCount] = {SETTINGS.screenInverted != 0,
                                      false,
                                      false,
                                      SETTINGS.touchReaderControls != CrossPointSettings::TOUCH_READER_OFF,
                                      SETTINGS.ble.enabled != 0,
                                      lightOn,
                                      false,
                                      false};
    static constexpr fui::Rotation rotations[] = {fui::Rotation::None, fui::Rotation::CCW90, fui::Rotation::R180,
                                                  fui::Rotation::CW90};
    // The underline rotates around the same 32px square as the toolbar's T.
    static constexpr fui::Rect underlines[] = {{4, 29, 24, 3}, {29, 4, 3, 24}, {4, 0, 24, 3}, {0, 4, 3, 24}};
    // The panel inherits the current screen rotation until the reader resumes.
    constexpr int orientationCount = CrossPointSettings::ORIENTATION_COUNT;
    const int preview = (SETTINGS.orientation + orientationCount - renderer.getOrientation()) % orientationCount;
    const fui::Rect grid = screen.body();
    const fui::Paint ink = fui::Paint::solid(fui::Color::Black);
    const int gap = theme.spaceMd;
    for (int index = 0; index < count; ++index) {
      const int id = ids[index];
      const int column = index % kTileColumns;
      const int left = (grid.width + gap) * column / kTileColumns;
      const int right = (grid.width + gap) * (column + 1) / kTileColumns - gap;
      const fui::Rect control{static_cast<int16_t>(grid.x + left),
                              static_cast<int16_t>(grid.y + index / kTileColumns * (kTileHeight + gap)),
                              static_cast<int16_t>(right - left), kTileHeight};
      if (id == kBrightnessTile || id == kWarmthTile) {
        drawValueTile(screen, control, icons[id], id == kBrightnessTile ? brightness : warmth,
                      id == kWarmthTile || lightOn);
        screen.frame().hit(control, ACTION_TILE, static_cast<int16_t>(id), fui::InputTouch);
        continue;
      }
      if (enabled[id]) {
        screen.target().fill(control, ink, theme.controlRadius);
      } else {
        screen.target().stroke(control, ink, 2, theme.controlRadius);
      }
      const fui::Rect iconRect{static_cast<int16_t>(control.x + (control.width - kQuickIconSize) / 2),
                               static_cast<int16_t>(control.y + (control.height - kQuickIconSize) / 2), kQuickIconSize,
                               kQuickIconSize};
      const fui::Paint foreground = fui::Paint::solid(enabled[id] ? fui::Color::White : fui::Color::Black);
      screen.target().bitmap(iconRect, icons[id], fui::BitmapMode::Center, foreground,
                             id == 2 ? rotations[preview] : fui::Rotation::None);
      if (id == 2) {
        const auto& line = underlines[preview];
        screen.target().fill(fui::Rect{static_cast<int16_t>(iconRect.x + line.x),
                                       static_cast<int16_t>(iconRect.y + line.y), line.width, line.height},
                             ink);
      }
      // A tile whose function the slide switch owns shows its state but takes no tap.
      const bool switchOwned = (id == 0 && slideSwitchOwns(CrossPointSettings::SLIDE_SWITCH_NIGHT_MODE)) ||
                               (id == 3 && slideSwitchOwns(CrossPointSettings::SLIDE_SWITCH_TOUCH_CONTROLS));
      if (!switchOwned) screen.frame().hit(control, ACTION_TILE, static_cast<int16_t>(id), fui::InputTouch);
    }
  }
}

void FrontlightPanelActivity::render(RenderLock&&) {
  panelBottom = computePanelBottom();

  // fui::sheet draws the card body, its bottom rule, and the grabber during
  // renderUi(); the battery band at the card's top is part of the screen build.
  renderUi();

  // A tile that rewrote the whole frame (night mode) re-drives every pixel
  // once; ordinary repaints stay on the fast path. HALF: strong enough to
  // flip the whole frame's polarity without the FULL waveform's blackout
  // flash. Any faint residue clears with the panel's dedicated refresh tile
  // or the next scheduled clean refresh.
  renderer.displayBuffer(cleanRefreshPending ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
  cleanRefreshPending = false;
}
