## Platform and Hardware Constraints

### Hardware Specs

The fork's main device is the Xteink X4 Pro (`pio run -e x4pro`,
`-DFREEINK_DEVICE_X4PRO=1`):

* MCU: ESP32-S3, dual-core Xtensa LX7
* Flash: 16 MB. PSRAM: 8 MB. Internal RAM is still the scarce heap.
* Display: 800x480 E-Ink, monochrome, slow refresh; one framebuffer of
  48,000 bytes (800 × 480 ÷ 8)
* Input: GT911 capacitive touch, buttons, capacitive Home key
* Frontlight: warm and cold channels
* Storage: SD card on native SDMMC, used for books and caches

Check `platformio.ini`, the SDK `BoardConfig`, `lib/hal/`, and the
[SDK notes for the device](../../freeink-sdk/docs/xteink-x4pro-support.md) for
details.

The X4 Classic simple build (`pio run -e x4c-simple`,
`-DFREEINK_DEVICE_X4CLASSIC=1 -DCROSSPOINT_SIMPLE_UI=1`) runs on the same
ESP32-S3 module, flash, and PSRAM, with eight buttons instead of touch and no
frontlight; see the [SDK notes](../../freeink-sdk/docs/xteink-x4c-support.md).
X4 Pro-only features stay behind `FREEINK_DEVICE_X4PRO`, as flashcards do.

Code for other boards comes from upstream. Do not design, measure, or
test for those boards; keep their code as it is so upstream merges stay simple.

Budget internal RAM and PSRAM separately with `HalMemory::getInternalHeap()`
and `getPsramHeap()`, including `largestBlockBytes`; a combined free-heap
reading can hide internal-heap pressure. `HalMemory::allocatePsram()` returns
null rather than falling back to internal RAM. Preserve that failure contract.

### The Resource Protocol

1. Stack Safety: Limit local function variables to < 256 bytes. Task stacks are small; use std::unique_ptr or static pools for larger buffers.
2. Heap Fragmentation: Avoid repeated new/delete in loops. Allocate buffers once during onEnter() and reuse them.
3. Flash Persistence: Give large immutable tables static storage and const qualification so the linker can place them in flash. Check the build map for material memory claims; data needed while the flash cache is disabled must be in accessible internal RAM.
4. String Policy: std::string and Arduino String are acceptable in cold file-I/O/setup paths. Hot/render paths use std::string_view for read-only access and snprintf with fixed char[] buffers; an unavoidable std::string must reserve storage first.
5. User-facing strings follow the [translation workflow](generated-files-cache.md#translation-workflow).
6. `constexpr` First: Use `constexpr` for compile-time constants and lookup tables, and `static constexpr` for class-level constants. This enables constant evaluation; it does not guarantee flash placement or remove runtime storage in every use.
7. `std::vector` Pre-allocation: Always call `.reserve(N)` before any `push_back()` loop. Each growth event allocates a new block (2×), copies all elements, then frees the old one — three heap operations that fragment DRAM. When the final size is unknown, estimate conservatively.
8. SD Persistence Throttling: Settings, state, credentials, and other `PersistableStore` JSON files live on SD under `/.crosspoint/` through `HalStorage`; SPIFFS is not mounted. Guard redundant writes and debounce progress saves to avoid serialization, SD I/O, and `storageMutex` cost.
9. Fallible storage follows the [checked-allocation contract](coding-standards.md#heap-buffer-allocation); budget peak coexistence during container growth, not just final size.

### Flash size: unused features must cost nothing

The X4 Pro has room in flash, so size alone does not decide a design. These
habits still keep the binary and the upstream diff small:

* **Templates** (FreeInkUI's `list()` and `Frame<N>`, and anything else
  instantiated per caller): code added inside a template is compiled into every
  instantiation. Put anything that does not depend on the template parameter in
  a non-template function and call it. A 10-line branch added to `list()` cost
  about 250 bytes per instantiation and grew every target by 3.2-3.6 KB.
* **Per-item and per-call structs** (`ListItem`, `ListProps`, `SettingInfo` and
  similar): every field is initialized at every construction site and enlarges
  every array, vector and stack frame that holds one. Do not add a by-value
  sub-struct for an optional feature. Use a pointer that defaults to `nullptr`,
  or reuse an existing field.
* **Header-only `inline` functions** with more than a few lines that many
  callers use: mark them `__attribute__((noinline))` or move the body to a
  `.cpp` file so there is one copy.
* **Device-specific code**: `BoardConfig::ACTIVE` is selected at runtime, so a
  `BoardConfig::isX4Pro()`-style check does not remove code. Use the device's
  or capability's build flag (`FREEINK_DEVICE_*`, `FREEINK_CAP_*`) where
  upstream code already does; fork features need no guard for other boards.

To measure a change, compile one translation unit that uses the component with
the target compiler at `-Os`, before and after, and compare with `size` and
`nm -S --size-sort`.

---
