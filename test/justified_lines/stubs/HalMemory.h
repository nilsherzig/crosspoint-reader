#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

class HalMemory {
 public:
  using PsramBuffer = std::unique_ptr<uint8_t[]>;
  inline static bool psramAvailable = true;
  static PsramBuffer allocatePsram(size_t bytes) {
    return psramAvailable ? PsramBuffer(new uint8_t[bytes]) : PsramBuffer();
  }
};
