#include "FlashcardRichText.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>

#include "FlashcardTextLayout.h"

namespace flashcards::richtext {
namespace {

constexpr char ELLIPSIS[] = "\xE2\x80\xA6";
constexpr char BULLET[] = "\xE2\x80\xA2 ";

bool iequals(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
  }
  return true;
}

size_t utf8CharLen(std::string_view s, const size_t pos) {
  if (pos >= s.size()) return 0;
  size_t len = 1;
  while (pos + len < s.size() && (static_cast<unsigned char>(s[pos + len]) & 0xC0) == 0x80) ++len;
  return len;
}

std::string_view trimRightCr(std::string_view line) {
  if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
  return line;
}

bool isFenceLine(std::string_view line) {
  const size_t first = line.find_first_not_of(' ');
  return first != std::string_view::npos && line.size() - first >= 3 && line.substr(first, 3) == "```";
}

void appendRun(std::vector<Run>& runs, std::string_view text, const RunStyle& style) {
  if (text.empty()) return;
  if (!runs.empty() && runs.back().style == style) {
    runs.back().text.append(text.data(), text.size());
  } else {
    runs.push_back(Run{std::string(text), style});
  }
}

void appendChar(std::vector<Run>& runs, const char ch, const RunStyle& style) {
  if (!runs.empty() && runs.back().style == style) {
    runs.back().text.push_back(ch);
  } else {
    runs.push_back(Run{std::string(1, ch), style});
  }
}

bool tryDecodeEntity(std::string_view s, const size_t pos, std::string_view& decoded, size_t& consumed) {
  struct Entity {
    std::string_view token;
    std::string_view value;
  };
  static constexpr std::array<Entity, 6> ENTITIES = {{
      {"&lt;", "<"},
      {"&gt;", ">"},
      {"&amp;", "&"},
      {"&nbsp;", " "},
      {"&quot;", "\""},
      {"&apos;", "'"},
  }};
  const std::string_view rest = s.substr(pos);
  const auto it = std::find_if(ENTITIES.begin(), ENTITIES.end(), [&](const Entity& e) {
    return rest.size() >= e.token.size() && iequals(rest.substr(0, e.token.size()), e.token);
  });
  if (it != ENTITIES.end()) {
    decoded = it->value;
    consumed = it->token.size();
    return true;
  }
  return false;
}

enum class TagKind : uint8_t { None, Bold, Italic, Code, Super, Sub, Break };

struct ParsedTag {
  TagKind kind = TagKind::None;
  bool closing = false;
  size_t consumed = 0;
};

ParsedTag tryParseTag(std::string_view s, const size_t pos) {
  if (pos >= s.size() || s[pos] != '<') return {};
  const size_t close = s.find('>', pos + 1);
  if (close == std::string_view::npos || close - pos > 12) return {};

  std::string_view inner = s.substr(pos + 1, close - pos - 1);
  while (!inner.empty() && inner.front() == ' ') inner.remove_prefix(1);
  while (!inner.empty() && inner.back() == ' ') inner.remove_suffix(1);
  if (inner.empty()) return {};

  bool closing = false;
  if (inner.front() == '/') {
    closing = true;
    inner.remove_prefix(1);
  }
  bool selfClosing = false;
  if (!inner.empty() && inner.back() == '/') {
    selfClosing = true;
    inner.remove_suffix(1);
    while (!inner.empty() && inner.back() == ' ') inner.remove_suffix(1);
  }

  TagKind kind = TagKind::None;
  if (iequals(inner, "b") || iequals(inner, "strong")) {
    kind = TagKind::Bold;
  } else if (iequals(inner, "i") || iequals(inner, "em")) {
    kind = TagKind::Italic;
  } else if (iequals(inner, "code")) {
    kind = TagKind::Code;
  } else if (iequals(inner, "sup")) {
    kind = TagKind::Super;
  } else if (iequals(inner, "sub")) {
    kind = TagKind::Sub;
  } else if (iequals(inner, "br") && !closing) {
    kind = TagKind::Break;
  } else {
    return {};
  }

  if (selfClosing && kind != TagKind::Break) return {};
  return ParsedTag{kind, closing, close - pos + 1};
}

// Detects leading "- ", "• ", or "<1-2 digits>. " when followed by text.
bool extractListPrefix(std::string_view line, std::string& prefixOut, std::string_view& restOut) {
  size_t i = 0;
  while (i < line.size() && line[i] == ' ') ++i;
  const std::string_view trimmed = line.substr(i);

  if (trimmed.size() > 2 && trimmed[0] == '-' && trimmed[1] == ' ') {
    prefixOut = BULLET;
    restOut = trimmed.substr(2);
    return true;
  }
  if (trimmed.size() > 4 && trimmed.substr(0, 4) == BULLET) {
    prefixOut = BULLET;
    restOut = trimmed.substr(4);
    return true;
  }
  size_t d = 0;
  while (d < trimmed.size() && d < 2 && std::isdigit(static_cast<unsigned char>(trimmed[d]))) ++d;
  if (d > 0 && d + 2 < trimmed.size() && trimmed[d] == '.' && trimmed[d + 1] == ' ') {
    prefixOut.assign(trimmed.data(), d + 2);
    restOut = trimmed.substr(d + 2);
    return true;
  }
  return false;
}

void pushStyledLine(std::vector<Block>& blocks, std::string_view rawLine, int& boldDepth, int& italicDepth,
                    int& codeDepth, int& supDepth, int& subDepth) {
  // Split a raw line further on <br> tags while carrying open inline styles.
  size_t segStart = 0;
  auto emitSegment = [&](std::string_view seg) {
    // Strip leading/trailing spaces only to detect truly blank lines.
    size_t nonSpace = 0;
    while (nonSpace < seg.size() && seg[nonSpace] == ' ') ++nonSpace;
    if (nonSpace == seg.size()) {
      blocks.push_back(Block{BlockKind::Blank, {}, {}});
      return;
    }

    Block block;
    std::string_view content = seg;
    if (extractListPrefix(seg, block.listPrefix, content)) {
      block.kind = BlockKind::ListItem;
    } else {
      block.kind = BlockKind::Paragraph;
    }

    bool mdBold = false;
    bool mdCode = false;
    auto currentStyle = [&]() {
      RunStyle st;
      st.bold = boldDepth > 0 || mdBold;
      st.italic = italicDepth > 0;
      st.code = codeDepth > 0 || mdCode;
      if (supDepth > 0) {
        st.script = Script::Super;
      } else if (subDepth > 0) {
        st.script = Script::Sub;
      }
      return st;
    };

    size_t pos = 0;
    while (pos < content.size()) {
      const char ch = content[pos];

      // Inline Markdown backticks: `code` (matched on same line).
      if (ch == '`') {
        if (mdCode) {
          mdCode = false;
          ++pos;
          continue;
        }
        const size_t closeTick = content.find('`', pos + 1);
        if (closeTick != std::string_view::npos && closeTick > pos + 1) {
          mdCode = true;
          ++pos;
          continue;
        }
      }

      if (!mdCode) {
        // Inline Markdown bold: **text** (matched on same line, non-empty).
        if (ch == '*' && pos + 1 < content.size() && content[pos + 1] == '*') {
          if (mdBold) {
            mdBold = false;
            pos += 2;
            continue;
          }
          const size_t closeStar = content.find("**", pos + 2);
          if (closeStar != std::string_view::npos && closeStar > pos + 2) {
            mdBold = true;
            pos += 2;
            continue;
          }
        }

        // Allowlisted HTML tags.
        if (ch == '<') {
          const ParsedTag tag = tryParseTag(content, pos);
          if (tag.kind != TagKind::None && tag.kind != TagKind::Break) {
            auto adjust = [&](int& depth) {
              if (tag.closing) {
                if (depth > 0) --depth;
              } else {
                ++depth;
              }
            };
            switch (tag.kind) {
              case TagKind::Bold:
                adjust(boldDepth);
                break;
              case TagKind::Italic:
                adjust(italicDepth);
                break;
              case TagKind::Code:
                adjust(codeDepth);
                break;
              case TagKind::Super:
                adjust(supDepth);
                break;
              case TagKind::Sub:
                adjust(subDepth);
                break;
              default:
                break;
            }
            pos += tag.consumed;
            continue;
          }
        }

        // HTML entities (&lt;, &gt;, &amp;, &nbsp;, &quot;, &apos;).
        if (ch == '&') {
          std::string_view decoded;
          size_t consumed = 0;
          if (tryDecodeEntity(content, pos, decoded, consumed)) {
            appendRun(block.runs, decoded, currentStyle());
            pos += consumed;
            continue;
          }
        }
      }

      appendChar(block.runs, ch, currentStyle());
      ++pos;
    }

    if (block.runs.empty() && block.listPrefix.empty()) {
      blocks.push_back(Block{BlockKind::Blank, {}, {}});
    } else {
      blocks.push_back(std::move(block));
    }
  };

  size_t scan = 0;
  bool inBackticks = false;
  while (scan < rawLine.size()) {
    if (rawLine[scan] == '`') {
      inBackticks = !inBackticks;
      ++scan;
      continue;
    }
    if (!inBackticks && rawLine[scan] == '<') {
      const ParsedTag tag = tryParseTag(rawLine, scan);
      if (tag.kind == TagKind::Break) {
        emitSegment(rawLine.substr(segStart, scan - segStart));
        scan += tag.consumed;
        segStart = scan;
        continue;
      }
    }
    ++scan;
  }
  emitSegment(rawLine.substr(segStart));
}

struct Piece {
  std::string text;
  RunStyle style;
  int width = 0;
};

// A cluster is a sequence of non-space pieces (e.g. "2" + super("n−1") + ".")
// that must stay together on a line unless wider than maxWidth on its own.
struct Cluster {
  std::vector<Piece> pieces;
  int width = 0;
};

int measurePieceWidth(const std::string_view text, const RunStyle& style, const Metrics& metrics) {
  if (text.empty() || !metrics.measureText) return 0;
  return metrics.measureText(text, style);
}

int computeClusterWidth(const std::vector<Piece>& pieces, const Metrics& metrics) {
  int total = 0;
  bool inCode = false;
  for (const auto& p : pieces) {
    if (p.style.code && !inCode) {
      total += metrics.codePadX;
      inCode = true;
    } else if (!p.style.code && inCode) {
      total += metrics.codePadX;
      inCode = false;
    }
    total += p.width;
  }
  if (inCode) total += metrics.codePadX;
  return total;
}

std::vector<Cluster> tokenizeBlock(const Block& block, const Metrics& metrics) {
  std::vector<Cluster> clusters;
  Cluster current;

  auto flushCluster = [&]() {
    if (current.pieces.empty()) return;
    current.width = computeClusterWidth(current.pieces, metrics);
    clusters.push_back(std::move(current));
    current = Cluster{};
  };

  for (const auto& run : block.runs) {
    size_t pos = 0;
    while (pos < run.text.size()) {
      if (run.text[pos] == ' ') {
        flushCluster();
        while (pos < run.text.size() && run.text[pos] == ' ') ++pos;
        continue;
      }
      const size_t start = pos;
      while (pos < run.text.size() && run.text[pos] != ' ') ++pos;
      const std::string_view slice(run.text.data() + start, pos - start);
      Piece piece;
      piece.text.assign(slice.data(), slice.size());
      piece.style = run.style;
      piece.width = measurePieceWidth(slice, run.style, metrics);
      current.pieces.push_back(std::move(piece));
    }
  }
  flushCluster();
  return clusters;
}

struct LineDraft {
  int xStart = 0;
  int y = 0;
  int height = 0;
  int width = 0;
  std::vector<Piece> pieces;
  bool isCodeBlockLine = false;
};

int pieceVerticalOffset(const RunStyle& style, const Metrics& metrics) {
  const int lh = metrics.lineHeight;
  const int sh = metrics.scriptLineHeight > 0 ? metrics.scriptLineHeight : lh;
  if (style.script == Script::Super) {
    return -std::max(1, lh / 5);
  }
  if (style.script == Script::Sub) {
    return std::max(1, lh - sh + lh / 6);
  }
  return 0;
}

int measurePiecesWidth(const std::vector<Piece>& pieces, const Metrics& metrics) {
  return computeClusterWidth(pieces, metrics);
}

void emitLineToLayout(const LineDraft& line, const Metrics& metrics, LayoutResult& out) {
  int cursorX = line.xStart;
  bool inCode = false;
  int pillStartX = 0;

  auto closePill = [&]() {
    if (!inCode) return;
    cursorX += metrics.codePadX;
    out.codePills.push_back(CodeBox{pillStartX, line.y + 1, cursorX - pillStartX, std::max(1, line.height - 2)});
    inCode = false;
  };

  for (const auto& p : line.pieces) {
    const bool wantPill = p.style.code && !line.isCodeBlockLine;
    if (wantPill && !inCode) {
      pillStartX = cursorX;
      cursorX += metrics.codePadX;
      inCode = true;
    } else if (!wantPill && inCode) {
      closePill();
    }

    PositionedSpan span;
    span.x = cursorX;
    span.y = line.y + pieceVerticalOffset(p.style, metrics);
    span.width = p.width;
    span.height = p.style.script == Script::Normal
                      ? line.height
                      : (metrics.scriptLineHeight > 0 ? metrics.scriptLineHeight : line.height);
    span.text = p.text;
    span.style = p.style;
    out.spans.push_back(std::move(span));
    cursorX += p.width;
  }
  closePill();
  out.maxWidth = std::max(out.maxWidth, cursorX);
}

void ellipsizeLine(LineDraft& line, const int maxWidth, const Metrics& metrics) {
  const RunStyle plainStyle{};
  const int ellipsisW = measurePieceWidth(ELLIPSIS, plainStyle, metrics);
  const int available = std::max(0, maxWidth - line.xStart);

  while (!line.pieces.empty() && measurePiecesWidth(line.pieces, metrics) + ellipsisW > available) {
    Piece& back = line.pieces.back();
    if (back.text.empty()) {
      line.pieces.pop_back();
      continue;
    }
    // Trim one UTF-8 codepoint from the end of the last piece.
    size_t cut = back.text.size() - 1;
    while (cut > 0 && (static_cast<unsigned char>(back.text[cut]) & 0xC0) == 0x80) --cut;
    back.text.resize(cut);
    while (!back.text.empty() && back.text.back() == ' ') back.text.pop_back();
    if (back.text.empty()) {
      line.pieces.pop_back();
    } else {
      back.width = measurePieceWidth(back.text, back.style, metrics);
    }
  }
  // Remove trailing spaces before ellipsis.
  while (!line.pieces.empty() && line.pieces.back().text == " ") line.pieces.pop_back();
  line.pieces.push_back(Piece{ELLIPSIS, plainStyle, ellipsisW});
  line.width = measurePiecesWidth(line.pieces, metrics);
}

}  // namespace

std::vector<Block> parseRichBlocks(const std::string_view input) {
  std::vector<Block> blocks;
  if (input.empty()) return blocks;

  int boldDepth = 0;
  int italicDepth = 0;
  int codeDepth = 0;
  int supDepth = 0;
  int subDepth = 0;
  bool inFence = false;
  Block fenceBlock;

  size_t lineStart = 0;
  while (lineStart <= input.size()) {
    const size_t nl = input.find('\n', lineStart);
    const std::string_view rawLine =
        trimRightCr(nl == std::string_view::npos ? input.substr(lineStart) : input.substr(lineStart, nl - lineStart));

    if (isFenceLine(rawLine)) {
      if (inFence) {
        blocks.push_back(std::move(fenceBlock));
        fenceBlock = Block{};
        inFence = false;
      } else {
        inFence = true;
        fenceBlock = Block{BlockKind::CodeBlock, {}, {}};
      }
    } else if (inFence) {
      RunStyle codeStyle;
      codeStyle.code = true;
      fenceBlock.runs.push_back(Run{std::string(rawLine), codeStyle});
    } else {
      pushStyledLine(blocks, rawLine, boldDepth, italicDepth, codeDepth, supDepth, subDepth);
    }

    if (nl == std::string_view::npos) break;
    lineStart = nl + 1;
  }

  if (inFence && !fenceBlock.runs.empty()) {
    blocks.push_back(std::move(fenceBlock));
  }

  // Drop trailing blank lines so layout heights stay tight.
  while (!blocks.empty() && blocks.back().kind == BlockKind::Blank) blocks.pop_back();
  return blocks;
}

LayoutResult layoutRichBlocks(const std::vector<Block>& blocks, const int maxWidth, const int maxHeight,
                              const Metrics& metrics) {
  LayoutResult result;
  if (blocks.empty() || maxWidth <= 0 || maxHeight <= 0 || metrics.lineHeight <= 0) return result;

  const int lh = metrics.lineHeight;
  const RunStyle plainStyle{};
  const int spaceW = measurePieceWidth(" ", plainStyle, metrics);

  std::vector<LineDraft> lines;
  int cursorY = 0;

  auto canFitNextLine = [&](const int neededHeight) { return cursorY + neededHeight <= maxHeight; };

  for (size_t bi = 0; bi < blocks.size(); ++bi) {
    const Block& block = blocks[bi];

    if (bi > 0 && block.kind != BlockKind::Blank && blocks[bi - 1].kind != BlockKind::Blank) {
      cursorY += metrics.paragraphGap;
    }

    if (block.kind == BlockKind::Blank) {
      const int blankH = std::max(1, lh / 2);
      if (cursorY + blankH > maxHeight) {
        result.truncated = true;
        break;
      }
      cursorY += blankH;
      continue;
    }

    if (block.kind == BlockKind::CodeBlock) {
      if (block.runs.empty()) continue;
      const int boxTop = cursorY;
      cursorY += metrics.codeBlockPadY;
      const int innerX = metrics.codeBlockPadX;
      const int innerW = std::max(1, maxWidth - 2 * metrics.codeBlockPadX);
      bool drewAnyLine = false;

      for (const auto& codeLine : block.runs) {
        std::string_view remaining(codeLine.text);
        if (remaining.empty()) {
          if (!canFitNextLine(lh + metrics.codeBlockPadY)) {
            result.truncated = true;
            break;
          }
          cursorY += lh;
          drewAnyLine = true;
          continue;
        }
        while (!remaining.empty()) {
          if (!canFitNextLine(lh + metrics.codeBlockPadY)) {
            result.truncated = true;
            break;
          }
          size_t fit = 0;
          while (fit < remaining.size()) {
            const size_t step = utf8CharLen(remaining, fit);
            if (fit > 0 && measurePieceWidth(remaining.substr(0, fit + step), codeLine.style, metrics) > innerW) break;
            fit += step;
          }
          if (fit == 0) fit = utf8CharLen(remaining, 0);
          LineDraft draft;
          draft.xStart = innerX;
          draft.y = cursorY;
          draft.height = lh;
          draft.isCodeBlockLine = true;
          const std::string_view part = remaining.substr(0, fit);
          draft.pieces.push_back(
              Piece{std::string(part), codeLine.style, measurePieceWidth(part, codeLine.style, metrics)});
          draft.width = draft.pieces.back().width;
          lines.push_back(std::move(draft));
          cursorY += lh;
          drewAnyLine = true;
          remaining.remove_prefix(fit);
        }
        if (result.truncated) break;
      }

      if (drewAnyLine) {
        cursorY += metrics.codeBlockPadY;
        result.codeBlocks.push_back(CodeBox{0, boxTop, maxWidth, cursorY - boxTop});
      }
      if (result.truncated) break;
      continue;
    }

    // Paragraph or ListItem.
    const int indentX =
        block.kind == BlockKind::ListItem ? measurePieceWidth(block.listPrefix, plainStyle, metrics) : 0;
    const std::vector<Cluster> clusters = tokenizeBlock(block, metrics);

    LineDraft currentLine;
    currentLine.xStart = 0;
    currentLine.height = lh;
    bool isFirstLineOfBlock = true;

    auto startLine = [&]() {
      currentLine = LineDraft{};
      currentLine.xStart = isFirstLineOfBlock ? 0 : indentX;
      currentLine.y = cursorY;
      currentLine.height = lh;
      if (isFirstLineOfBlock && block.kind == BlockKind::ListItem) {
        currentLine.pieces.push_back(Piece{block.listPrefix, plainStyle, indentX});
        currentLine.width = indentX;
      }
    };

    auto commitLine = [&]() -> bool {
      if (!canFitNextLine(lh)) {
        result.truncated = true;
        return false;
      }
      currentLine.y = cursorY;
      lines.push_back(std::move(currentLine));
      cursorY += lh;
      isFirstLineOfBlock = false;
      return true;
    };

    startLine();

    for (size_t ci = 0; ci < clusters.size(); ++ci) {
      const Cluster& cluster = clusters[ci];
      const bool lineHasContent = isFirstLineOfBlock && block.kind == BlockKind::ListItem
                                      ? currentLine.pieces.size() > 1
                                      : !currentLine.pieces.empty();
      const int sepWidth = lineHasContent ? spaceW : 0;
      const int avail = std::max(1, maxWidth - currentLine.xStart);

      if (currentLine.width + sepWidth + cluster.width <= avail) {
        if (lineHasContent) {
          RunStyle sepStyle = plainStyle;
          if (!currentLine.pieces.empty() && currentLine.pieces.back().style.code && !cluster.pieces.empty() &&
              cluster.pieces.front().style.code) {
            sepStyle.code = true;
          }
          currentLine.pieces.push_back(Piece{" ", sepStyle, spaceW});
        }
        for (const auto& p : cluster.pieces) currentLine.pieces.push_back(p);
        currentLine.width = measurePiecesWidth(currentLine.pieces, metrics);
        continue;
      }

      if (lineHasContent) {
        if (!commitLine()) break;
        startLine();
      }

      const int freshAvail = std::max(1, maxWidth - currentLine.xStart);
      if (cluster.width <= freshAvail) {
        for (const auto& p : cluster.pieces) currentLine.pieces.push_back(p);
        currentLine.width = measurePiecesWidth(currentLine.pieces, metrics);
        continue;
      }

      // Single word cluster wider than the line: split by UTF-8 codepoints.
      for (const auto& p : cluster.pieces) {
        size_t offset = 0;
        while (offset < p.text.size()) {
          const int curAvail = std::max(1, maxWidth - currentLine.xStart);
          size_t fit = 0;
          while (offset + fit < p.text.size()) {
            const size_t step = utf8CharLen(p.text, offset + fit);
            const std::string_view cand(p.text.data() + offset, fit + step);
            const int candW = measurePieceWidth(cand, p.style, metrics) + (p.style.code ? 2 * metrics.codePadX : 0);
            if (currentLine.width + candW > curAvail) break;
            fit += step;
          }
          if (fit == 0) {
            const bool hasAny = isFirstLineOfBlock && block.kind == BlockKind::ListItem ? currentLine.pieces.size() > 1
                                                                                        : !currentLine.pieces.empty();
            if (hasAny) {
              if (!commitLine()) break;
              startLine();
              continue;
            }
            fit = utf8CharLen(p.text, offset);
          }
          const std::string_view chunk(p.text.data() + offset, fit);
          currentLine.pieces.push_back(Piece{std::string(chunk), p.style, measurePieceWidth(chunk, p.style, metrics)});
          currentLine.width = measurePiecesWidth(currentLine.pieces, metrics);
          offset += fit;
          if (offset < p.text.size()) {
            if (!commitLine()) break;
            startLine();
          }
        }
        if (result.truncated) break;
      }
      if (result.truncated) break;
    }

    if (!result.truncated && !currentLine.pieces.empty()) {
      commitLine();
    }
    if (result.truncated) break;
  }

  if (result.truncated && !lines.empty()) {
    ellipsizeLine(lines.back(), maxWidth, metrics);
  }

  for (const auto& line : lines) {
    emitLineToLayout(line, metrics, result);
  }
  result.totalHeight = cursorY;
  return result;
}

void drawRichLayout(const LayoutResult& layout, const int originX, const int originY, const int containerHeight,
                    const bool topAligned, const Canvas& canvas) {
  if (layout.spans.empty() && layout.codeBlocks.empty()) return;
  const int offsetY =
      (!topAligned && containerHeight > layout.totalHeight) ? (containerHeight - layout.totalHeight) / 2 : 0;

  if (canvas.drawCodeBlock) {
    for (const auto& box : layout.codeBlocks) {
      canvas.drawCodeBlock(originX + box.x, originY + offsetY + box.y, box.width, box.height);
    }
  }
  if (canvas.drawCodePill) {
    for (const auto& pill : layout.codePills) {
      canvas.drawCodePill(originX + pill.x, originY + offsetY + pill.y, pill.width, pill.height);
    }
  }
  if (canvas.drawText) {
    for (const auto& span : layout.spans) {
      canvas.drawText(originX + span.x, originY + offsetY + span.y, span.text.c_str(), span.style);
    }
  }
}

uint8_t selectAutoFitPointSize(const uint8_t preferredPointSize, const int bodyWidth, const int bodyHeight,
                               const int preferredGap, const int questionExtraPad,
                               const std::vector<Block>& questionBlocks, const std::vector<Block>* answerBlocks,
                               const std::function<Metrics(uint8_t pointSize)>& metricsForSize) {
  static constexpr std::array<uint8_t, 4> SIZES = {18, 16, 14, 12};
  uint8_t chosen = 12;

  for (const uint8_t sz : SIZES) {
    if (sz > preferredPointSize) continue;
    const Metrics metrics = metricsForSize(sz);
    if (metrics.lineHeight <= 0) continue;

    const int gap = std::min(preferredGap, std::max(0, bodyHeight - 2 * metrics.lineHeight));
    const int maxQHeight = std::max(0, bodyHeight - gap) / 2;
    const LayoutResult qLayout = layoutRichBlocks(questionBlocks, bodyWidth, maxQHeight, metrics);
    if (qLayout.truncated) continue;

    if (answerBlocks != nullptr && !answerBlocks->empty()) {
      const auto split =
          detail::cardTextLayout(bodyHeight, preferredGap, metrics.lineHeight, qLayout.totalHeight + questionExtraPad);
      const LayoutResult aLayout = layoutRichBlocks(*answerBlocks, bodyWidth, split.answerHeight, metrics);
      if (aLayout.truncated) continue;
    }

    chosen = sz;
    break;
  }
  return chosen;
}

}  // namespace flashcards::richtext
