#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
namespace freeink {
struct CacheSink {
  const char* name;
  uint8_t priority;
  std::function<size_t(size_t)> evict;
};
struct MemoryManager {
  static MemoryManager& instance() {
    static MemoryManager m;
    return m;
  }
  size_t freeBytes() const { return 0; }
  int registerSink(const CacheSink&) { return 0; }
  bool ensureFree(size_t) { return true; }
};
}  // namespace freeink
