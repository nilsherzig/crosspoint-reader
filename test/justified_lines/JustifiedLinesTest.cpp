#include <Epub/JustifiedLines.h>
#include <Epub/ParsedText.h>
#include <Epub/blocks/TextBlock.h>
#include <Epub/hyphenation/Hyphenator.h>
#include <GfxRenderer.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using JustifiedLines::GapJustifier;

namespace {

constexpr int GLYPH = 8;
constexpr int SPACE = 4;

const std::string KAFKA =
    "Als Gregor Samsa eines Morgens aus unruhigen Träumen erwachte, fand er sich in seinem Bett zu einem "
    "ungeheueren Ungeziefer verwandelt. Er lag auf seinem panzerartig harten Rücken und sah, wenn er den Kopf ein "
    "wenig hob, seinen gewölbten, braunen, von bogenförmigen Versteifungen geteilten Bauch, auf dessen Höhe sich "
    "die Bettdecke, zum gänzlichen Niedergleiten bereit, kaum noch erhalten konnte.";

struct Line {
  std::vector<std::string> words;
  std::vector<int> x;

  int glyphs(const size_t i) const {
    return static_cast<int>(std::count_if(words[i].begin(), words[i].end(), [](char c) { return (c & 0xC0) != 0x80; }));
  }
  int rightEdge() const { return x.back() + GLYPH * glyphs(words.size() - 1); }
  std::vector<int> gaps() const {
    std::vector<int> result;
    for (size_t i = 1; i < words.size(); ++i) result.push_back(x[i] - x[i - 1] - GLYPH * glyphs(i - 1));
    return result;
  }
};

struct Options {
  bool optimal = true;
  bool hyphenation = false;
  CssTextAlign alignment = CssTextAlign::Justify;
  bool includeLastLine = true;
};

std::unique_ptr<ParsedText> paragraph(const std::string& content, const Options& options) {
  BlockStyle style;
  style.alignment = options.alignment;
  style.textAlignDefined = true;
  style.textIndentDefined = true;
  auto text = std::make_unique<ParsedText>(options.hyphenation, false, style, 0);
  text->setOptimalLineBreaks(options.optimal);
  std::istringstream words(content);
  for (std::string word; words >> word;) text->addWord(word, EpdFontFamily::REGULAR);
  return text;
}

void layoutInto(std::vector<Line>& lines, ParsedText& text, const int width, const bool includeLastLine) {
  const GfxRenderer renderer;
  text.layoutAndExtractLines(
      renderer, 0, static_cast<uint16_t>(width),
      [&lines](std::unique_ptr<TextBlock> block, uint32_t) {
        Line& line = lines.emplace_back();
        for (uint16_t i = 0; i < block->wordCount(); ++i) {
          line.words.emplace_back(block->wordText(i));
          line.x.push_back(block->wordXpos(i));
        }
      },
      includeLastLine);
}

std::vector<Line> layout(const std::string& content, const int width, const Options& options = {}) {
  const auto text = paragraph(content, options);
  std::vector<Line> lines;
  layoutInto(lines, *text, width, options.includeLastLine);
  return lines;
}

std::vector<std::vector<std::string>> wordsOf(const std::vector<Line>& lines) {
  std::vector<std::vector<std::string>> result;
  for (const auto& line : lines) result.push_back(line.words);
  return result;
}

// Joins the lines again, undoing hyphens that end a line.
std::string joined(const std::vector<Line>& lines) {
  std::string result;
  for (const auto& line : lines) {
    for (const auto& word : line.words) result += word + ' ';
    if (result.size() > 1 && result[result.size() - 2] == '-') result.resize(result.size() - 2);
  }
  if (!result.empty() && result.back() == ' ') result.pop_back();
  return result;
}

int widestGap(const std::vector<Line>& lines) {
  int widest = 0;
  for (size_t i = 0; i + 1 < lines.size(); ++i) {
    for (const int gap : lines[i].gaps()) widest = std::max(widest, gap);
  }
  return widest;
}

class JustifiedLinesTest : public ::testing::Test {
 protected:
  void SetUp() override {
    HalMemory::psramAvailable = true;
    Hyphenator::setPreferredLanguage("de");
  }
  void TearDown() override {
    HalMemory::psramAvailable = true;
    Hyphenator::setPreferredLanguage("");
  }
};

}  // namespace

TEST_F(JustifiedLinesTest, GapJustifierSharesEveryPixel) {
  for (const int spare : {0, 1, 7, 10, -1, -5, -9}) {
    GapJustifier justifier(spare, 4, 9);
    int sum = 0;
    int smallest = 1000;
    int largest = -1000;
    for (int i = 0; i < 4; ++i) {
      const int extra = justifier.next();
      sum += extra;
      smallest = std::min(smallest, extra);
      largest = std::max(largest, extra);
    }
    EXPECT_EQ(sum, spare);
    EXPECT_EQ(justifier.total(), spare);
    EXPECT_LE(largest - smallest, 1);
  }
}

TEST_F(JustifiedLinesTest, GapJustifierStopsAtTheShrinkLimit) {
  EXPECT_EQ(GapJustifier(-20, 3, 4).total(), -4);
  EXPECT_EQ(GapJustifier(-20, 3, 0).total(), 0);
  EXPECT_EQ(GapJustifier(20, 0, 0).total(), 0);
  EXPECT_EQ(GapJustifier(20, 0, 0).next(), 0);
}

TEST_F(JustifiedLinesTest, LinesEndExactlyAtTheMargin) {
  for (const bool optimal : {false, true}) {
    for (const bool hyphenation : {false, true}) {
      for (const int width : {203, 301, 457}) {
        const auto lines = layout(KAFKA, width, {.optimal = optimal, .hyphenation = hyphenation});
        for (size_t i = 0; i + 1 < lines.size(); ++i) {
          if (lines[i].words.size() < 2) continue;
          EXPECT_EQ(lines[i].rightEdge(), width) << "line " << i << " at " << width;
        }
      }
    }
  }
}

TEST_F(JustifiedLinesTest, KeepsTheWholeText) {
  for (const bool hyphenation : {false, true}) {
    for (int width = 60; width <= 500; width += 11) {
      const auto lines = layout(KAFKA, width, {.hyphenation = hyphenation});
      EXPECT_EQ(joined(lines), KAFKA) << width;
    }
  }
}

TEST_F(JustifiedLinesTest, SpacesShrinkByAtMostAThird) {
  bool shrank = false;
  for (int width = 200; width <= 500; ++width) {
    for (const auto& line : layout(KAFKA, width)) {
      const auto gaps = line.gaps();
      const int natural = SPACE * static_cast<int>(gaps.size());
      int sum = 0;
      for (const int gap : gaps) sum += gap;
      EXPECT_GE(sum, natural - natural / 3) << width;
      shrank |= sum < natural;
    }
  }
  EXPECT_TRUE(shrank);
}

TEST_F(JustifiedLinesTest, SpacesWordsMoreEvenlyWithoutHyphenation) {
  int better = 0;
  int worse = 0;
  for (int width = 200; width <= 500; width += 3) {
    const int before = widestGap(layout(KAFKA, width, {.optimal = false}));
    const int after = widestGap(layout(KAFKA, width));
    better += after < before;
    worse += after > before;
  }
  EXPECT_GT(better, 2 * worse);
}

TEST_F(JustifiedLinesTest, HyphenatesFarLessThanTheOldBreaker) {
  const auto hyphens = [](const std::vector<Line>& lines) {
    return std::count_if(lines.begin(), lines.end(), [](const Line& line) { return line.words.back().back() == '-'; });
  };
  int before = 0;
  int after = 0;
  for (int width = 300; width <= 500; width += 3) {
    before += hyphens(layout(KAFKA, width, {.optimal = false, .hyphenation = true}));
    after += hyphens(layout(KAFKA, width, {.hyphenation = true}));
  }
  EXPECT_GT(after, 0);
  EXPECT_LT(after, before / 2);
}

TEST_F(JustifiedLinesTest, SplitsOneWordAcrossSeveralLines) {
  const std::string text = "Die Donaudampfschifffahrtsgesellschaftskapitänswitwe kam";
  const auto lines = layout(text, 120, {.hyphenation = true});
  EXPECT_GE(lines.size(), 4u);
  EXPECT_EQ(joined(lines), text);
  for (const auto& line : lines) EXPECT_LE(line.rightEdge(), 120);
}

TEST_F(JustifiedLinesTest, WithoutPsramTheLinesAreThoseOfTheOldBreaker) {
  for (const bool hyphenation : {false, true}) {
    const auto expected = layout(KAFKA, 301, {.optimal = false, .hyphenation = hyphenation});
    HalMemory::psramAvailable = false;
    const auto fallback = layout(KAFKA, 301, {.optimal = true, .hyphenation = hyphenation});
    HalMemory::psramAvailable = true;
    EXPECT_EQ(wordsOf(fallback), wordsOf(expected));
  }
}

TEST_F(JustifiedLinesTest, OtherAlignmentsKeepTheirBreaks) {
  for (const auto alignment : {CssTextAlign::Left, CssTextAlign::Center, CssTextAlign::Right}) {
    EXPECT_EQ(wordsOf(layout(KAFKA, 301, {.optimal = true, .hyphenation = true, .alignment = alignment})),
              wordsOf(layout(KAFKA, 301, {.optimal = false, .hyphenation = true, .alignment = alignment})));
  }
}

TEST_F(JustifiedLinesTest, FlushingALongParagraphKeepsItsRemainder) {
  std::string content;
  for (int i = 0; i < 12; ++i) content += KAFKA + ' ';
  content.pop_back();
  const auto text = paragraph(content, {.hyphenation = true});
  std::vector<Line> lines;
  layoutInto(lines, *text, 301, /*includeLastLine=*/false);
  EXPECT_FALSE(text->isEmpty());
  for (const auto& line : lines) EXPECT_EQ(line.rightEdge(), 301);
  layoutInto(lines, *text, 301, /*includeLastLine=*/true);
  EXPECT_TRUE(text->isEmpty());
  EXPECT_EQ(joined(lines), content);
}
