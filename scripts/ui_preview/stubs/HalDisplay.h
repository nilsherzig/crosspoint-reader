#pragma once
#include <Arduino.h>
#include <BoardConfig.h>
#include <GrayscaleCapabilities.h>
class HalDisplay {
 public:
  using GrayscaleMode = freeink::GrayscaleMode;
  using GrayscaleCapabilities = freeink::GrayscaleCapabilities;
  using GrayscaleBase = freeink::GrayscaleBase;
  using GrayscaleEncoding = freeink::GrayscaleEncoding;
  enum RefreshMode { FULL_REFRESH, HALF_REFRESH, FAST_REFRESH };
  static constexpr uint16_t DISPLAY_WIDTH = 800, DISPLAY_HEIGHT = 480, DISPLAY_WIDTH_BYTES = 100;
  static constexpr uint32_t BUFFER_SIZE = 48000;
  mutable uint8_t fb[BUFFER_SIZE];
  GrayscaleCapabilities grayscaleCapabilities(GrayscaleMode = GrayscaleMode::Overlay) const { return {}; }
  bool displayRetainedGrayscaleOverlay(uint16_t, uint16_t, uint16_t, uint16_t, bool) { return false; }
  void clearScreen(uint8_t c = 0xFF) const { memset(fb, c, BUFFER_SIZE); }
  void drawImage(const uint8_t*, uint16_t, uint16_t, uint16_t, uint16_t, bool = false) const {}
  void displayBuffer(RefreshMode = FAST_REFRESH, bool = false) {}
  void displayBufferAsync(RefreshMode = FAST_REFRESH) {}
  void waitRefreshComplete() {}
  bool supportsAsyncRefresh() const { return false; }
  bool isInverted() const { return false; }
  uint8_t* getFrameBuffer() const { return fb; }
  uint8_t* lendFrameBufferStorage(uint32_t*) { return nullptr; }
  void returnFrameBufferStorage() {}
  void preconditionGrayscale() {}
  void displayGrayscaleBase(RefreshMode = HALF_REFRESH, bool = false) {}
  bool displayGrayscaleBase(GrayscaleMode, RefreshMode = HALF_REFRESH, bool = false) { return false; }
  void copyGrayscaleLsbBuffers(const uint8_t*) {}
  void copyGrayscaleMsbBuffers(const uint8_t*) {}
  void cleanupGrayscaleBuffers(const uint8_t*) {}
  void displayGrayBuffer(bool = false) {}
  void writeGrayscalePlaneStrip(bool, const uint8_t*, uint16_t, uint16_t) {}
  uint16_t getDisplayWidth() const { return 800; }
  uint16_t getDisplayHeight() const { return 480; }
  uint16_t getDisplayWidthBytes() const { return 100; }
  uint32_t getBufferSize() const { return BUFFER_SIZE; }
};
extern HalDisplay display;
