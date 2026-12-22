#pragma once
#include <cstdint>

#include "fontIds.h"
struct CrossPointSettings {
  enum STATUS_BAR_PROGRESS_BAR {
    BOOK_PROGRESS = 0,
    CHAPTER_PROGRESS = 1,
    HIDE_PROGRESS = 2,
    STATUS_BAR_PROGRESS_BAR_COUNT
  };
  enum STATUS_BAR_PROGRESS_BAR_THICKNESS {
    PROGRESS_BAR_THIN = 0,
    PROGRESS_BAR_NORMAL = 1,
    PROGRESS_BAR_THICK = 2,
    STATUS_BAR_PROGRESS_BAR_THICKNESS_COUNT
  };
  enum STATUS_BAR_TITLE { BOOK_TITLE = 0, CHAPTER_TITLE = 1, HIDE_TITLE = 2, STATUS_BAR_TITLE_COUNT };
  enum XTC_STATUS_BAR_MODE {
    XTC_STATUS_BAR_HIDE = 0,
    XTC_STATUS_BAR_BOTTOM = 1,
    XTC_STATUS_BAR_TOP = 2,
    XTC_STATUS_BAR_MODE_COUNT
  };
  enum STATUS_BAR_CLOCK_MODE {
    STATUS_BAR_CLOCK_HIDE = 0,
    STATUS_BAR_CLOCK_RIGHT = 1,
    STATUS_BAR_CLOCK_LEFT = 2,
    STATUS_BAR_CLOCK_MODE_COUNT
  };
  enum HIDE_BATTERY_PERCENTAGE { HIDE_NEVER = 0, HIDE_READER = 1, HIDE_ALWAYS = 2, HIDE_BATTERY_PERCENTAGE_COUNT };
  enum UI_THEME { CLASSIC = 0, LYRA = 1, LYRA_3_COVERS = 2, ROUNDEDRAFF = 3, COVER_GRID = 4 };
  enum FONT_FAMILY { NOTOSANS = 0, FONT_FAMILY_COUNT };
  static constexpr uint8_t BUILTIN_FONT_COUNT = FONT_FAMILY_COUNT;
  enum LINE_COMPRESSION { LINE_SPACING_120 = 2, LINE_COMPRESSION_COUNT = 7 };
  enum PARAGRAPH_ALIGNMENT { JUSTIFIED = 0, BOOK_STYLE = 4 };
  struct StatusBarSpec {
    bool showChapterPageCount = false;
    bool showBookProgressPercent = false;
    uint8_t titleMode = HIDE_TITLE;  // STATUS_BAR_TITLE
    bool showBattery = false;
    bool showBatteryPercent = false;
    uint8_t clockMode = STATUS_BAR_CLOCK_HIDE;  // STATUS_BAR_CLOCK_MODE
    bool clock12h = false;
    uint8_t progressBarMode = HIDE_PROGRESS;  // STATUS_BAR_PROGRESS_BAR
    uint8_t progressBarHeightPx = 0;          // (thickness+1)*2; 0 when the bar is hidden
    uint8_t xtcMode = XTC_STATUS_BAR_HIDE;    // XTC_STATUS_BAR_MODE

    bool showsProgressBar() const { return progressBarMode != HIDE_PROGRESS; }
    bool showsTitle() const { return titleMode != HIDE_TITLE; }
    bool showsClock() const { return clockMode != STATUS_BAR_CLOCK_HIDE; }
    // Visibility of the text lane. Clock hardware presence is the caller's
    // concern: pass halClock.isAvailable(), or true for layout reservation.
    bool textLaneVisible(bool clockAvailable) const {
      return showChapterPageCount || showBookProgressPercent || showsTitle() || showBattery ||
             (showsClock() && clockAvailable);
    }
  };
  enum ORIENTATION { PORTRAIT = 0, LANDSCAPE_CW = 1, INVERTED = 2, LANDSCAPE_CCW = 3, ORIENTATION_COUNT };
  enum TOUCH_READER_CONTROLS { TOUCH_READER_OFF = 0, TOUCH_READER_ON = 1, TOUCH_READER_CONTROLS_COUNT };
  enum SLIDE_SWITCH_ACTION : uint8_t {
    SLIDE_SWITCH_FRONTLIGHT = 0,
    SLIDE_SWITCH_NIGHT_MODE = 1,
    SLIDE_SWITCH_TOUCH_CONTROLS = 2,
  };
  struct {
    uint8_t enabled = 0;
  } ble;
  uint8_t orientation = PORTRAIT, screenInverted = 0, touchReaderControls = TOUCH_READER_ON;
  uint8_t frontlightBrightness = 45, frontlightWarmth = 60, frontlightOn = 1;
  uint8_t slideSwitchAction = SLIDE_SWITCH_FRONTLIGHT;
  uint8_t uiTheme = LYRA;
  uint8_t hideBatteryPercentage = HIDE_NEVER;
  uint8_t clockShowInHeader = 1, clockFormat = 0;
  // Reader text settings, with the defaults of the firmware.
  static constexpr uint8_t SCREEN_MARGIN_MIN = 5, SCREEN_MARGIN_MAX = 40, SCREEN_MARGIN_STEP = 5;
  static constexpr uint8_t WORD_SPACING_MIN = 50, WORD_SPACING_MAX = 200, WORD_SPACING_STEP = 25;
  char sdFontFamilyName[64] = "";
  uint8_t fontFamily = NOTOSANS, fontPointSize = 14, lineSpacing = LINE_SPACING_120, paragraphAlignment = JUSTIFIED;
  uint8_t extraParagraphSpacing = 1, paragraphIndentSpaces = 2, wordSpacing = 100, characterSpacing = 2;
  uint8_t screenMargin = SCREEN_MARGIN_MIN, textAntiAliasing = 1, embeddedStyle = 1, publisherFonts = 1;
  uint8_t focusReadingEnabled = 0, hyphenationEnabled = 0, optimalLineBreaks = 1;
  int8_t getCharacterSpacing() const { return static_cast<int8_t>(characterSpacing - 2); }
  float getReaderLineCompression() const { return 1.2f; }
  int getReaderFontId() const { return NOTOSANS_14_FONT_ID; }
  static void saveToFile() {}
  StatusBarSpec statusBarSpec() const { return {}; }
  static CrossPointSettings& getInstance() {
    static CrossPointSettings s;
    return s;
  }
};
#define SETTINGS CrossPointSettings::getInstance()
