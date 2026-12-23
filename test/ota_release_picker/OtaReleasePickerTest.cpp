#include <gtest/gtest.h>

#include <initializer_list>
#include <string>

#include "OtaReleasePicker.h"

namespace {

// Fields in the order GitHub sends them.
std::string release(const std::string& tag, std::initializer_list<const char*> boards, const bool prerelease = false) {
  std::string json = R"({"url":"https://api/r","id":1,"author":{"login":"bot","site_admin":false},"tag_name":")" + tag +
                     R"(","name":")" + tag + R"(","draft":false,"prerelease":)" + (prerelease ? "true" : "false") +
                     R"(,"assets":[)";
  for (const char* board : boards) {
    const std::string file = "crosspoint-" + tag + "-" + board + ".bin";
    json += R"({"name":")" + file + R"(","uploader":{"login":"bot"},"size":100,"browser_download_url":"https://dl/)" +
            file + R"("},)";
  }
  return json + R"({"name":"LICENSE","size":5,"browser_download_url":"https://dl/LICENSE"}],"body":"[x] {y}"})";
}

std::string page(std::initializer_list<std::string> releases) {
  std::string json = "[";
  for (const auto& r : releases) {
    if (json.size() > 1) json += ",";
    json += r;
  }
  return json + "]";
}

void feedPage(OtaReleasePicker& picker, const std::string& json) {
  picker.startPage();
  picker.feed(json.data(), json.size());
}

}  // namespace

TEST(OtaReleasePicker, EachBoardFindsItsOwnLastRelease) {
  const std::string json = page({release("2.0.16", {"x4pro"}), release("2.0.15", {"x4pro"}),
                                 release("2.0.14", {"x4c-simple", "x4pro"}), release("2.0.4", {"x4c-simple"})});

  OtaReleasePicker pro("-x4pro");
  feedPage(pro, json);
  EXPECT_EQ(pro.getTag(), "2.0.16");

  OtaReleasePicker classic("-x4c-simple");
  feedPage(classic, json);
  EXPECT_EQ(classic.getTag(), "2.0.14");
  EXPECT_EQ(classic.getUrl(), "https://dl/crosspoint-2.0.14-x4c-simple.bin");
  EXPECT_EQ(classic.getSize(), 100u);
  EXPECT_EQ(classic.releasesInPage(), 4u);
}

TEST(OtaReleasePicker, ProSkipsAReleaseWithoutItsImage) {
  OtaReleasePicker picker("-x4pro");
  feedPage(picker, page({release("2.0.15", {"x4c-simple"}), release("2.0.14", {"x4pro"})}));
  EXPECT_EQ(picker.getTag(), "2.0.14");
}

TEST(OtaReleasePicker, HighestVersionWinsInAnyOrder) {
  OtaReleasePicker picker("-x4pro");
  feedPage(picker, page({release("2.0.9", {"x4pro"}), release("2.0.10", {"x4pro"}), release("1.9.99", {"x4pro"})}));
  EXPECT_EQ(picker.getTag(), "2.0.10");
}

TEST(OtaReleasePicker, SkipsPrereleasesAndOtherTags) {
  OtaReleasePicker picker("-x4pro");
  feedPage(picker,
           page({release("3.0.0", {"x4pro"}, true), release("fonts-1", {"x4pro"}), release("2.0.1", {"x4pro"})}));
  EXPECT_EQ(picker.getTag(), "2.0.1");
  EXPECT_EQ(picker.releasesInPage(), 3u);
}

TEST(OtaReleasePicker, SearchContinuesOnTheNextPage) {
  OtaReleasePicker picker("-x4c-simple");
  feedPage(picker, page({release("2.0.30", {"x4pro"}), release("2.0.29", {"x4pro"})}));
  EXPECT_FALSE(picker.found());
  EXPECT_EQ(picker.releasesInPage(), 2u);

  feedPage(picker, page({release("2.0.14", {"x4c-simple"})}));
  EXPECT_EQ(picker.getTag(), "2.0.14");
  EXPECT_EQ(picker.releasesInPage(), 1u);

  feedPage(picker, page({}));
  EXPECT_EQ(picker.releasesInPage(), 0u);
  EXPECT_TRUE(picker.found());
}

TEST(OtaReleasePicker, ResultDoesNotDependOnChunkBorders) {
  const std::string json = page({release("2.0.15", {"x4pro"}), release("2.0.14", {"x4c-simple", "x4pro"})});
  for (size_t split = 0; split <= json.size(); split++) {
    OtaReleasePicker picker("-x4c-simple");
    picker.startPage();
    picker.feed(json.data(), split);
    picker.feed(json.data() + split, json.size() - split);
    EXPECT_EQ(picker.getTag(), "2.0.14") << "split=" << split;
    EXPECT_EQ(picker.releasesInPage(), 2u) << "split=" << split;
  }
}

TEST(OtaReleasePicker, ErrorObjectAndTruncatedReleaseDoNotMatch) {
  OtaReleasePicker picker("-x4pro");
  feedPage(picker, R"({"message":"API rate limit exceeded"})");
  EXPECT_EQ(picker.releasesInPage(), 0u);

  const std::string json = page({release("2.0.15", {"x4pro"})});
  feedPage(picker, json.substr(0, json.size() - 5));
  EXPECT_FALSE(picker.found());
}
