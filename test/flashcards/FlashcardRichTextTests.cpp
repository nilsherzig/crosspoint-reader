#include <FlashcardRichText.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

namespace {

using flashcards::richtext::Block;
using flashcards::richtext::BlockKind;
using flashcards::richtext::Canvas;
using flashcards::richtext::drawRichLayout;
using flashcards::richtext::layoutRichBlocks;
using flashcards::richtext::Metrics;
using flashcards::richtext::parseRichBlocks;
using flashcards::richtext::RunStyle;
using flashcards::richtext::Script;
using flashcards::richtext::selectAutoFitPointSize;

size_t utf8CodepointCount(const std::string_view text) {
  size_t count = 0;
  for (const char ch : text) {
    if ((static_cast<unsigned char>(ch) & 0xC0) != 0x80) ++count;
  }
  return count;
}

Metrics makeFixedMetrics(const int charWidth, const int lineHeight) {
  Metrics m;
  m.lineHeight = lineHeight;
  m.scriptLineHeight = std::max(1, lineHeight * 3 / 4);
  m.codePadX = 4;
  m.codeBlockPadX = 10;
  m.codeBlockPadY = 4;
  m.paragraphGap = std::max(2, lineHeight / 5);
  m.measureText = [charWidth](const std::string_view text, const RunStyle style) {
    const int perChar = style.script == Script::Normal ? charWidth : std::max(1, charWidth * 3 / 4);
    return static_cast<int>(utf8CodepointCount(text)) * perChar;
  };
  return m;
}

TEST(FlashcardRichText, PlainTextPassesThroughUnchanged) {
  const auto blocks = parseRichBlocks("Binäre Suche braucht O(log n)");
  ASSERT_EQ(blocks.size(), 1u);
  EXPECT_EQ(blocks[0].kind, BlockKind::Paragraph);
  ASSERT_EQ(blocks[0].runs.size(), 1u);
  EXPECT_EQ(blocks[0].runs[0].text, "Binäre Suche braucht O(log n)");
  EXPECT_EQ(blocks[0].runs[0].style, RunStyle{});
}

TEST(FlashcardRichText, UnrecognizedAnglesAndUnmatchedMarkersStayLiteral) {
  const auto blocks = parseRichBlocks("Für x < a[m] gilt a * b + c und <irgendwas> sowie `offen");
  ASSERT_EQ(blocks.size(), 1u);
  ASSERT_EQ(blocks[0].runs.size(), 1u);
  EXPECT_EQ(blocks[0].runs[0].text, "Für x < a[m] gilt a * b + c und <irgendwas> sowie `offen");
  EXPECT_EQ(blocks[0].runs[0].style, RunStyle{});
}

TEST(FlashcardRichText, ParsesInlineHtmlAndEntities) {
  const auto blocks = parseRichBlocks(
      "<b>fett</b> <i>kursiv</i> <code>LOAD 109</code> 2<sup>n−1</sup> d<sub>min</sub> &lt;a&amp;b&gt;");
  ASSERT_EQ(blocks.size(), 1u);
  const auto& runs = blocks[0].runs;
  ASSERT_GE(runs.size(), 6u);
  EXPECT_EQ(runs[0].text, "fett");
  EXPECT_TRUE(runs[0].style.bold);
  EXPECT_EQ(runs[2].text, "kursiv");
  EXPECT_TRUE(runs[2].style.italic);
  EXPECT_EQ(runs[4].text, "LOAD 109");
  EXPECT_TRUE(runs[4].style.code);

  const auto hasSup = std::any_of(runs.begin(), runs.end(),
                                  [](const auto& r) { return r.text == "n−1" && r.style.script == Script::Super; });
  const auto hasSub = std::any_of(runs.begin(), runs.end(),
                                  [](const auto& r) { return r.text == "min" && r.style.script == Script::Sub; });
  const auto hasEntities =
      std::any_of(runs.begin(), runs.end(), [](const auto& r) { return r.text.find("<a&b>") != std::string::npos; });
  EXPECT_TRUE(hasSup);
  EXPECT_TRUE(hasSub);
  EXPECT_TRUE(hasEntities);
}

TEST(FlashcardRichText, ParsesMarkdownBoldCodeAndNestedHtml) {
  const auto blocks = parseRichBlocks("**wichtig** und `code` und <b><i>beides</i></b>");
  ASSERT_EQ(blocks.size(), 1u);
  const auto& runs = blocks[0].runs;
  ASSERT_EQ(runs.size(), 5u);
  EXPECT_EQ(runs[0].text, "wichtig");
  EXPECT_TRUE(runs[0].style.bold);
  EXPECT_FALSE(runs[0].style.italic);
  EXPECT_EQ(runs[2].text, "code");
  EXPECT_TRUE(runs[2].style.code);
  EXPECT_EQ(runs[4].text, "beides");
  EXPECT_TRUE(runs[4].style.bold);
  EXPECT_TRUE(runs[4].style.italic);
}

TEST(FlashcardRichText, SplitsOnBrTagsAndNewlines) {
  const auto blocks = parseRichBlocks("Zeile 1<br>Zeile 2<br/>Zeile 3\r\n\r\nZeile 4");
  ASSERT_EQ(blocks.size(), 5u);
  EXPECT_EQ(blocks[0].kind, BlockKind::Paragraph);
  EXPECT_EQ(blocks[0].runs[0].text, "Zeile 1");
  EXPECT_EQ(blocks[1].runs[0].text, "Zeile 2");
  EXPECT_EQ(blocks[2].runs[0].text, "Zeile 3");
  EXPECT_EQ(blocks[3].kind, BlockKind::Blank);
  EXPECT_EQ(blocks[4].runs[0].text, "Zeile 4");
}

TEST(FlashcardRichText, ParsesListsWithHangingIndentOnWrap) {
  const auto blocks = parseRichBlocks("1. Erster langer Schritt im Ablauf\n- Zweiter Punkt");
  ASSERT_EQ(blocks.size(), 2u);
  EXPECT_EQ(blocks[0].kind, BlockKind::ListItem);
  EXPECT_EQ(blocks[0].listPrefix, "1. ");
  EXPECT_EQ(blocks[1].kind, BlockKind::ListItem);
  EXPECT_EQ(blocks[1].listPrefix, "\xE2\x80\xA2 ");

  const Metrics m = makeFixedMetrics(10, 20);
  const auto layout = layoutRichBlocks({blocks[0]}, 160, 200, m);
  EXPECT_FALSE(layout.truncated);
  ASSERT_GE(layout.spans.size(), 3u);
  EXPECT_EQ(layout.spans[0].x, 0);
  EXPECT_EQ(layout.spans[0].text, "1. ");

  // Any wrapped continuation line starts at the width of "1. " (30 px).
  const auto hasIndentedLine =
      std::any_of(layout.spans.begin(), layout.spans.end(), [](const auto& s) { return s.y > 0 && s.x == 30; });
  EXPECT_TRUE(hasIndentedLine);
}

TEST(FlashcardRichText, KeepsAtomicWordClusterAcrossStyleTransition) {
  const auto blocks = parseRichBlocks("Wert 2<sup>n−1</sup>");
  const Metrics m = makeFixedMetrics(10, 20);
  // "Wert " is 50px; "2" is 10px + "n−1" is 3*7=21px -> cluster is 31px.
  // With maxWidth = 75, "Wert" stays on line 0 and "2" + "n−1" move together to line 1.
  const auto layout = layoutRichBlocks(blocks, 75, 200, m);
  EXPECT_FALSE(layout.truncated);

  int baseY = -1;
  int supY = -1;
  for (const auto& span : layout.spans) {
    if (span.text == "2") baseY = span.y;
    if (span.text == "n−1") supY = span.y;
  }
  ASSERT_GE(baseY, 20);
  EXPECT_LT(supY, baseY);  // superscript raised above baseline of same line
}

TEST(FlashcardRichText, MultiWordInlineCodeMergesIntoSinglePill) {
  const auto blocks = parseRichBlocks("Befehl <code>LOAD 109</code> Ende");
  const Metrics m = makeFixedMetrics(10, 20);
  const auto layout = layoutRichBlocks(blocks, 400, 100, m);
  EXPECT_FALSE(layout.truncated);
  ASSERT_EQ(layout.codePills.size(), 1u);
  EXPECT_GT(layout.codePills[0].width, 80);
}

TEST(FlashcardRichText, FencedCodeBlockProducesBoxAndLines) {
  const auto blocks = parseRichBlocks("Beispiel:\n```\nLOAD 109\nADD 110\n```");
  ASSERT_EQ(blocks.size(), 2u);
  EXPECT_EQ(blocks[1].kind, BlockKind::CodeBlock);
  ASSERT_EQ(blocks[1].runs.size(), 2u);

  const Metrics m = makeFixedMetrics(10, 20);
  const auto layout = layoutRichBlocks(blocks, 300, 200, m);
  EXPECT_FALSE(layout.truncated);
  ASSERT_EQ(layout.codeBlocks.size(), 1u);
  EXPECT_EQ(layout.codeBlocks[0].width, 300);
  EXPECT_EQ(layout.codeBlocks[0].height, 2 * 20 + 2 * m.codeBlockPadY);
}

TEST(FlashcardRichText, AllowsMoreThanSixteenLinesWithoutTruncation) {
  std::string text;
  for (int i = 1; i <= 22; ++i) {
    if (i > 1) text.push_back('\n');
    text += std::to_string(i) + ". Zeile";
  }
  const auto blocks = parseRichBlocks(text);
  const Metrics m = makeFixedMetrics(10, 20);
  const auto layout = layoutRichBlocks(blocks, 300, 600, m);
  EXPECT_FALSE(layout.truncated);
  EXPECT_GT(layout.totalHeight, 16 * 20);
}

TEST(FlashcardRichText, TruncatesWithEllipsisWhenHeightExceeded) {
  const auto blocks = parseRichBlocks("Zeile eins\nZeile zwei\nZeile drei\nZeile vier");
  const Metrics m = makeFixedMetrics(10, 20);
  const auto layout = layoutRichBlocks(blocks, 200, 45, m);
  EXPECT_TRUE(layout.truncated);
  ASSERT_FALSE(layout.spans.empty());
  EXPECT_EQ(layout.spans.back().text, "\xE2\x80\xA6");
}

TEST(FlashcardRichText, AutoFitStepsDownOnlyAsNeeded) {
  const auto shortQ = parseRichBlocks("Was ist MSB?");
  const auto shortA = parseRichBlocks("Most Significant Bit.");

  std::string longText;
  for (int i = 1; i <= 10; ++i) {
    if (i > 1) longText.push_back('\n');
    longText += std::to_string(i) + ". Schritt im Algorithmus mit Erklärung";
  }
  const auto longA = parseRichBlocks(longText);

  const auto metricsForSize = [](const uint8_t pt) { return makeFixedMetrics(pt / 2 + 2, pt + 8); };

  const uint8_t fittedShort = selectAutoFitPointSize(18, 360, 420, 16, 8, shortQ, &shortA, metricsForSize);
  EXPECT_EQ(fittedShort, 18);

  const uint8_t fittedLong = selectAutoFitPointSize(18, 360, 320, 16, 8, shortQ, &longA, metricsForSize);
  EXPECT_LT(fittedLong, 18);
  EXPECT_GE(fittedLong, 12);

  // Never exceeds the configured preferred point size.
  const uint8_t capped = selectAutoFitPointSize(14, 360, 420, 16, 8, shortQ, &shortA, metricsForSize);
  EXPECT_EQ(capped, 14);
}

TEST(FlashcardRichText, DrawRichLayoutCentersVerticallyWhenNotTopAligned) {
  const auto blocks = parseRichBlocks("Frage");
  const Metrics m = makeFixedMetrics(10, 20);
  const auto layout = layoutRichBlocks(blocks, 200, 100, m);

  int drawnY = -1;
  Canvas canvas;
  canvas.drawText = [&](const int, const int y, const char*, const RunStyle) { drawnY = y; };

  drawRichLayout(layout, 10, 50, 100, false, canvas);
  EXPECT_EQ(drawnY, 50 + (100 - 20) / 2);

  drawRichLayout(layout, 10, 50, 100, true, canvas);
  EXPECT_EQ(drawnY, 50);
}

}  // namespace
