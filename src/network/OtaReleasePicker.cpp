#include "OtaReleasePicker.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

void OtaReleasePicker::startPage() {
  parser.reset();
  assetNameSet = false;
  releaseCounted = false;
  pageReleases = 0;
}

void OtaReleasePicker::feed(const char* data, const size_t len) {
  // Byte by byte: the asset name depends on the tag, which GitHub sends before
  // the assets, and each release must be read before the next one replaces it.
  for (size_t i = 0; i < len; i++) {
    parser.feed(data + i, 1);
    if (parser.releaseComplete()) {
      if (!releaseCounted) considerRelease();
      releaseCounted = true;
      assetNameSet = false;
      continue;
    }
    releaseCounted = false;
    if (!assetNameSet && parser.foundTag()) {
      char assetName[48];
      snprintf(assetName, sizeof(assetName), "crosspoint-%s%s.bin", parser.getTagName(), assetSuffix);
      parser.setFirmwareAssetName(assetName);
      assetNameSet = true;
    }
  }
}

void OtaReleasePicker::considerRelease() {
  if (!parser.foundTag()) return;
  pageReleases++;
  if (!parser.foundFirmware() || parser.isPrerelease()) return;

  int candidate[3];
  if (sscanf(parser.getTagName(), "%d.%d.%d", &candidate[0], &candidate[1], &candidate[2]) != 3) return;
  if (found() && !std::lexicographical_compare(std::begin(version), std::end(version), std::begin(candidate),
                                               std::end(candidate))) {
    return;
  }

  std::copy(std::begin(candidate), std::end(candidate), std::begin(version));
  tag = parser.getTagName();
  url = parser.getFirmwareUrl();
  size = parser.getFirmwareSize();
}
