// Globals and C hooks the firmware gets from the board, the SDK or ROM.
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalGPIO.h>
#include <HalMemory.h>
#include <HalPowerManager.h>
#include <SdCardFontRegistry.h>

#include <cstdlib>

HalDisplay display;
HalGPIO gpio;
HalClock halClock;
HalPowerManager powerManager;

void gpio_hold_dis(int) {}
int gpio_set_level(int, unsigned) { return 0; }

void HalMemory::PsramDeleter::operator()(uint8_t* buffer) const { free(buffer); }
HalMemory::PsramBuffer HalMemory::allocatePsram(size_t size) {
  return PsramBuffer(static_cast<uint8_t*>(malloc(size)));
}
HalMemory::HeapStats HalMemory::getDefaultHeap() { return {1 << 23, 1 << 23, 1 << 23, 1 << 23}; }
HalMemory::HeapStats HalMemory::getInternalHeap() { return getDefaultHeap(); }
HalMemory::HeapStats HalMemory::getPsramHeap() { return getDefaultHeap(); }
// No SD card fonts are installed.
const SdCardFontFamilyInfo* SdCardFontRegistry::findFamily(std::string_view) const { return nullptr; }
std::vector<uint8_t> SdCardFontFamilyInfo::availableSizes() const { return {}; }

extern "C" {
void* fiFontMalloc(size_t size) { return malloc(size); }
void fiFontFree(void* pointer) { free(pointer); }
void* fiFontRealloc(void* pointer, size_t size) { return realloc(pointer, size); }
// Only used to check compressed files, which the preview does not read.
uint32_t uzlib_crc32(const void*, unsigned, uint32_t) { return 0; }
uint32_t uzlib_adler32(const void*, unsigned, uint32_t) { return 0; }
}
