#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace flashcards::richtext {

enum class Script : uint8_t { Normal = 0, Super = 1, Sub = 2 };

struct RunStyle {
  bool bold = false;
  bool italic = false;
  bool code = false;
  Script script = Script::Normal;

  bool operator==(const RunStyle& other) const = default;
};

struct Run {
  std::string text;
  RunStyle style;
};

enum class BlockKind : uint8_t { Paragraph = 0, ListItem = 1, CodeBlock = 2, Blank = 3 };

struct Block {
  BlockKind kind = BlockKind::Paragraph;
  std::string listPrefix;  // e.g. "• " or "1. " for ListItem
  std::vector<Run> runs;
};

struct Metrics {
  int lineHeight = 0;
  int scriptLineHeight = 0;
  int codePadX = 3;
  int codeBlockPadX = 8;
  int codeBlockPadY = 4;
  int paragraphGap = 0;
  std::function<int(std::string_view, RunStyle)> measureText;
};

struct PositionedSpan {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
  std::string text;
  RunStyle style;
};

struct CodeBox {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
};

struct LayoutResult {
  std::vector<PositionedSpan> spans;
  std::vector<CodeBox> codePills;
  std::vector<CodeBox> codeBlocks;
  int totalHeight = 0;
  int maxWidth = 0;
  bool truncated = false;
};

struct Canvas {
  std::function<void(int x, int y, const char* text, RunStyle style)> drawText;
  std::function<void(int x, int y, int w, int h)> drawCodePill;
  std::function<void(int x, int y, int w, int h)> drawCodeBlock;
};

// Parses plain text or lightweight inline markup (<b>, <i>, <code>, <sup>,
// <sub>, <br>, **bold**, `code`, HTML entities, lists, fenced code blocks)
// into structured blocks. Unrecognized '<' characters stay literal.
std::vector<Block> parseRichBlocks(std::string_view input);

// Lays out parsed blocks into positioned spans inside (maxWidth x maxHeight).
// No artificial 16-line limit; truncates with "…" only when maxHeight is hit.
LayoutResult layoutRichBlocks(const std::vector<Block>& blocks, int maxWidth, int maxHeight, const Metrics& metrics);

// Renders a laid-out rich block list at origin (originX, originY), optionally
// vertically centered within containerHeight when topAligned is false.
void drawRichLayout(const LayoutResult& layout, int originX, int originY, int containerHeight, bool topAligned,
                    const Canvas& canvas);

// Picks the largest point size <= preferredPointSize from {18, 16, 14, 12}
// for which both question and (when shown) answer fit without truncation.
// Falls back to 12 pt if even 12 pt overflows.
uint8_t selectAutoFitPointSize(uint8_t preferredPointSize, int bodyWidth, int bodyHeight, int preferredGap,
                               int questionExtraPad, const std::vector<Block>& questionBlocks,
                               const std::vector<Block>* answerBlocks,
                               const std::function<Metrics(uint8_t pointSize)>& metricsForSize);

}  // namespace flashcards::richtext
