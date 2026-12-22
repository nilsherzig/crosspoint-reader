#pragma once
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>

#include "WString.h"
struct SdFontTestEsp {
  size_t getFreeHeap() const { return 200 * 1024; }
  size_t getMaxAllocHeap() const { return 200 * 1024; }
  size_t getMinFreeHeap() const { return 1; }
  void restart() {}
};
inline SdFontTestEsp ESP;
inline uint32_t millis() { return 0; }
struct HalFile {
  explicit operator bool() const { return false; }
  bool seekSet(size_t) { return false; }
  bool seek(size_t) { return false; }
  bool seekCur(size_t) { return false; }
  int read(void*, size_t) { return 0; }
  int read() { return -1; }
  size_t write(const void*, size_t) { return 0; }
  int available() const { return 0; }
  size_t fileSize() const { return 0; }
  size_t size() const { return 0; }
  size_t position() const { return 0; }
  void close() {}
};
struct HalStorage {
  template <class P>
  bool openFileForRead(const char*, P&&, HalFile&) {
    return false;
  }
};
inline HalStorage Storage;
