#pragma once
class GfxRenderer;
struct SdCardFontSystem {
  void ensureLoaded(GfxRenderer&, bool = true) {}
};
inline SdCardFontSystem sdFontSystem;
