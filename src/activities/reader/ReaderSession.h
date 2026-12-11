#pragma once

#include <cstdint>

// Fixed-scalar active-reading summary. The owner reports turn outcomes before
// render and completed pages after render; no allocation or I/O occurs here.
class ReaderSession {
 public:
  void noteTurn(bool forward, bool succeeded);
  // epochFromChip: sessionEpoch came from the clock chip rather than the trusted clock.
  void onRenderComplete(uint32_t monotonicMs, int64_t sessionEpoch, bool epochFromChip, int progressBp);
  void reset();

  bool isEmitWorthy() const { return startEpoch > 0 && duration >= 10 && endTime() > startEpoch; }
  int64_t startTime() const { return startEpoch; }
  bool startFromChip() const { return startChip; }
  int64_t endTime() const { return startEpoch > 0 ? startEpoch + duration : 0; }
  uint32_t durationSeconds() const { return duration; }
  uint16_t startProgressBp() const { return startProgress; }
  uint16_t endProgressBp() const { return endProgress; }
  // Progress covered by counted forward turns; jumps contribute nothing.
  uint32_t readProgressBp() const { return readProgress > 0 ? static_cast<uint32_t>(readProgress) : 0; }
  uint16_t pagesRead() const { return pages; }
  // Progress of the page shown last.
  uint16_t positionBp() const { return duration > 0 ? anchorProgress : 0; }

 private:
  static uint16_t clampProgress(int progressBp);

  uint32_t anchorMs = 0;
  int64_t anchorEpoch = 0;
  int64_t startEpoch = 0;
  uint32_t duration = 0;
  // Signed: a page count estimate that grows mid-chapter can move a forward turn backward.
  int32_t readProgress = 0;
  uint16_t pages = 0;
  uint16_t anchorProgress = 0;
  uint16_t startProgress = 0;
  uint16_t endProgress = 0;
  bool anchorChip = false;
  bool startChip = false;
  bool hasAnchor = false;
  bool pendingForward = false;
};
