#pragma once

#include <ReleaseJsonParser.h>

#include <cstddef>
#include <string>

// Picks the highest version in GitHub's release list that carries an image for
// this board. Not every release has one, so the latest release is not enough.
// Prereleases and tags other than <major>.<minor>.<patch> are skipped.
class OtaReleasePicker {
 public:
  // assetSuffix: the part of crosspoint-<tag><suffix>.bin that names the board.
  explicit OtaReleasePicker(const char* assetSuffix) : assetSuffix(assetSuffix) {}

  void startPage();
  void feed(const char* data, size_t len);

  // Releases read in the current page, matching or not.
  size_t releasesInPage() const { return pageReleases; }
  bool found() const { return !tag.empty(); }
  const std::string& getTag() const { return tag; }
  const std::string& getUrl() const { return url; }
  size_t getSize() const { return size; }

 private:
  void considerRelease();

  ReleaseJsonParser parser;
  const char* assetSuffix;
  bool assetNameSet = false;
  bool releaseCounted = false;
  size_t pageReleases = 0;
  int version[3] = {};
  std::string tag;
  std::string url;
  size_t size = 0;
};
