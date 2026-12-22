// Draws firmware screens on the host and saves each as a PGM file. Run it through preview.py.
#include <BuiltinFontsShared.generated.h>
#include <FontCacheManager.h>
#include <FontDecompressor.h>
#include <GfxRenderer.h>
#include <HalFrontlight.h>
#include <HalGPIO.h>
#include <I18n.h>

#include <cstdlib>
#include <ctime>
#include <functional>
#include <memory>
#include <string>

#include "CrossPointSettings.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "sample_data.h"
#include "sync/ReadingCalendar.h"

// Shots of a scrolled list or another month set private state directly.
#define private public
#define protected public
#include "activities/flashcards/FlashcardStatsActivity.h"
#include "activities/home/ReadingBookActivity.h"
#include "activities/home/ReadingBooksActivity.h"
#include "activities/home/ReadingDayActivity.h"
#include "activities/home/ReadingStatsActivity.h"
#include "activities/home/StatsMenuActivity.h"
#include "activities/reader/EpubReaderPercentSelectionActivity.h"
#include "activities/settings/TextSettingsActivity.h"
#include "activities/util/FrontlightPanelActivity.h"
#undef private
#undef protected

namespace {
#define FONT(name) EpdFont font_##name(&name)
FONT(ubuntu_8_regular);
FONT(ubuntu_10_regular);
FONT(ubuntu_10_bold);
FONT(ubuntu_12_regular);
FONT(ubuntu_12_bold);
FONT(notosans_12_regular);
FONT(notosans_12_bold);
FONT(notosans_14_regular);
FONT(notosans_14_bold);
FONT(notosans_16_regular);
FONT(notosans_16_bold);
FONT(notosans_18_regular);
FONT(notosans_18_bold);
#undef FONT

GfxRenderer renderer(display);
MappedInputManager input;
std::string outputDir;
std::string filter;

void setUpRenderer() {
  static FontDecompressor decompressor;
  decompressor.init();
  static FontCacheManager fontCache(renderer.getFontMap(), renderer.getSdCardFonts(), renderer.getTtfFonts());
  fontCache.setFontDecompressor(&decompressor);
  renderer.begin();
  renderer.setFontCacheManager(&fontCache);
  renderer.insertFont(NOTOSANS_12_FONT_ID, EpdFontFamily(12, &font_notosans_12_regular, &font_notosans_12_bold));
  renderer.insertFont(NOTOSANS_14_FONT_ID, EpdFontFamily(14, &font_notosans_14_regular, &font_notosans_14_bold));
  renderer.insertFont(NOTOSANS_16_FONT_ID, EpdFontFamily(16, &font_notosans_16_regular, &font_notosans_16_bold));
  renderer.insertFont(NOTOSANS_18_FONT_ID, EpdFontFamily(18, &font_notosans_18_regular, &font_notosans_18_bold));
  renderer.insertFont(UI_10_FONT_ID, EpdFontFamily(10, &font_ubuntu_10_regular, &font_ubuntu_10_bold));
  renderer.insertFont(UI_12_FONT_ID, EpdFontFamily(12, &font_ubuntu_12_regular, &font_ubuntu_12_bold));
  renderer.insertFont(SMALL_FONT_ID, EpdFontFamily(8, &font_ubuntu_8_regular));
}

// Writes the frame buffer as the reader holds the device.
void saveFrame(const std::string& path) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  FILE* file = fopen(path.c_str(), "wb");
  if (!file) {
    fprintf(stderr, "Cannot write %s\n", path.c_str());
    exit(1);
  }
  fprintf(file, "P5\n%d %d\n255\n", width, height);
  const bool portrait = renderer.getOrientation() == GfxRenderer::Portrait;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const int panelX = portrait ? y : x;
      const int panelY = portrait ? HalDisplay::DISPLAY_HEIGHT - 1 - x : y;
      const uint8_t byte = display.fb[panelY * HalDisplay::DISPLAY_WIDTH_BYTES + panelX / 8];
      fputc((byte >> (7 - panelX % 8)) & 1 ? 255 : 0, file);
    }
  }
  fclose(file);
}

// Made-up text for screens that cover only part of the page.
void drawBookPage() {
  static const char* const text =
      "Am Abend saß sie wieder am Fenster und las. Draußen wurde es langsam dunkel, und die Lampen der kleinen "
      "Straße gingen eine nach der anderen an. Sie hörte die Schritte der Nachbarn, das Klappern eines Fahrrads und "
      "weit entfernt einen Zug. Das Buch lag schwer in ihrer Hand, und doch wollte sie es nicht weglegen, denn das "
      "Kapitel war beinahe zu Ende. Nur noch ein paar Seiten, dachte sie, dann mache ich das Licht aus. Aber sie "
      "wusste, dass es so nicht kommen würde. Es kam nie so. Auf das eine Kapitel folgte immer das nächste, und "
      "irgendwann war es still im Haus, so still, dass sie nur noch das leise Umblättern hörte. Am Morgen lag das "
      "Buch dann aufgeschlagen neben ihr.";
  renderer.clearScreen();
  const int width = renderer.getScreenWidth() - 48;
  const int lineHeight = renderer.getLineHeight(NOTOSANS_14_FONT_ID) + 4;
  const auto lines = renderer.wrappedText(NOTOSANS_14_FONT_ID, text, width, 40);
  for (int pass = 0, y = 24; pass < 3; ++pass) {
    for (const auto& line : lines) {
      if (y + lineHeight > renderer.getScreenHeight() - 24) return;
      renderer.drawText(NOTOSANS_14_FONT_ID, 24, y, line.c_str());
      y += lineHeight;
    }
  }
}

// Opens the screen, lets prepare change its state and saves one frame.
template <typename Screen, typename... Args>
void shot(const char* name, const std::function<void(Screen&)>& prepare, Args&&... args) {
  if (std::string(name).find(filter) == std::string::npos) return;
  const auto screen = std::make_unique<Screen>(renderer, input, std::forward<Args>(args)...);
  screen->onEnter();
  screen->render(RenderLock());
  if (prepare) {
    prepare(*screen);
    screen->render(RenderLock());
  }
  saveFrame(outputDir + "/" + name + ".pgm");
}
}  // namespace

int main(int argc, char** argv) {
  outputDir = argc > 1 ? argv[1] : ".";
  filter = argc > 2 ? argv[2] : "";
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  gpio.touch = getenv("PREVIEW_BUTTONS") == nullptr;
  BoardConfig::ACTIVE = gpio.touch ? BoardConfig::XTEINK_X4_PRO : BoardConfig::XTEINK_X4_CLASSIC;
  setUpRenderer();
  if (const char* theme = getenv("PREVIEW_THEME")) SETTINGS.uiTheme = static_cast<uint8_t>(atoi(theme));
  UITheme::getInstance().reload();
  I18n::getInstance().setLanguage(getenv("PREVIEW_ENGLISH") ? Language::EN : Language::DE);
  if (getenv("PREVIEW_LANDSCAPE")) renderer.setOrientation(GfxRenderer::LandscapeCounterClockwise);
  seedSampleData();

  // Add the screens under work here.
  shot<StatsMenuActivity>("stats-menu", nullptr);
  shot<ReadingStatsActivity>("reading", nullptr);
  shot<ReadingStatsActivity>("reading-scrolled", [](auto& a) { a.nav.requestScroll(a.nav.inputPageRows()); });
  shot<ReadingStatsActivity>("reading-previous-month", [](auto& a) { a.stepMonth(-1); });
  shot<ReadingStatsActivity>("reading-selected", [](auto& a) { a.nav.requestSelection(3); });
  shot<ReadingDayActivity>("reading-day", nullptr, readingcalendar::dayFromDate(2026, 12, 20));
  shot<ReadingBooksActivity>("reading-books", nullptr);
  shot<ReadingBookActivity>("reading-book", nullptr, "a0000000000000000000000000000001", "Der Zauberberg");
  shot<ReadingBookActivity>("reading-book-finished", nullptr, "a0000000000000000000000000000004",
                            "Die Vermessung der Welt");
  shot<ReadingBookActivity>("reading-book-new", nullptr, "a0000000000000000000000000000006", "Momo");
  shot<FlashcardStatsActivity>("flashcards", nullptr);
  shot<TextSettingsActivity>("text-settings", nullptr, nullptr, TextSettingsActivity::Tab::Style);
  if (gpio.touch) {
    drawBookPage();
    Frontlight.setOn(false);
    shot<FrontlightPanelActivity>("light-panel-off", nullptr);
    Frontlight.setOn(true);
    // The keypad opens over the panel.
    shot<FrontlightPanelActivity>("light-panel", nullptr);
    shot<EpubReaderPercentSelectionActivity>("light-panel-keypad", nullptr, 45, StrId::STR_BRIGHTNESS);
  }
}
