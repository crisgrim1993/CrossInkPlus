#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "components/themes/cover/CoverLayout.h"

namespace {
bool parse(const std::string& json, CoverLayout& out) { return parseCoverLayout(json.data(), json.size(), out); }
}  // namespace

TEST(CoverLayout, PresetsDiffer) {
  const auto cover = CoverLayout::coverPreset();
  const auto quiet = CoverLayout::quietPreset();
  EXPECT_EQ(cover.page, CoverLayout::Page::Cover);
  EXPECT_TRUE(cover.titleBox);
  EXPECT_FALSE(cover.sideBooks);
  EXPECT_EQ(quiet.page, CoverLayout::Page::Quiet);
  EXPECT_TRUE(quiet.sideBooks);
  EXPECT_EQ(quiet.icons, CoverLayout::Icons::Carousel);
  // Every new page uses the Lyra Carousel's icon row; only the Cover preset keeps boxed cards.
  EXPECT_EQ(quiet.menu, CoverLayout::Menu::Row);
  EXPECT_EQ(cover.menu, CoverLayout::Menu::Cards);
}

TEST(CoverLayout, MenuStyleIsReadAndBadValuesKeepTheRow) {
  CoverLayout out;
  ASSERT_TRUE(parse(R"({"menu":"cards"})", out));
  EXPECT_EQ(out.menu, CoverLayout::Menu::Cards);
  ASSERT_TRUE(parse(R"({"menu":"carousel"})", out));
  EXPECT_EQ(out.menu, CoverLayout::Menu::Row);
  ASSERT_TRUE(parse(R"({"page":"cover"})", out));
  EXPECT_EQ(out.menu, CoverLayout::Menu::Row);
}

TEST(CoverLayout, EmptyObjectIsTheQuietPresetWithoutAName) {
  CoverLayout out = CoverLayout::coverPreset();
  ASSERT_TRUE(parse("{}", out));
  const auto quiet = CoverLayout::quietPreset();
  EXPECT_EQ(out.page, quiet.page);
  EXPECT_EQ(out.sideBooks, quiet.sideBooks);
  EXPECT_EQ(out.cards, quiet.cards);
  EXPECT_STREQ(out.name, "");
}

TEST(CoverLayout, ReadsEveryKey) {
  CoverLayout out;
  ASSERT_TRUE(parse(R"({"name":"Mine","page":"quiet","sideBooks":false,"titleBox":true,"author":false,
                        "progress":false,"cards":7,"cardLabel":false,"dots":false,"icons":"classic"})",
                    out));
  EXPECT_STREQ(out.name, "Mine");
  EXPECT_FALSE(out.sideBooks);
  EXPECT_TRUE(out.titleBox);
  EXPECT_FALSE(out.author);
  EXPECT_FALSE(out.progress);
  EXPECT_EQ(out.cards, 7);
  EXPECT_FALSE(out.cardLabel);
  EXPECT_FALSE(out.dots);
  EXPECT_EQ(out.icons, CoverLayout::Icons::Classic);
}

TEST(CoverLayout, BadValuesKeepDefaults) {
  CoverLayout out;
  ASSERT_TRUE(parse(R"({"page":"sideways","cards":4,"icons":"neon","dots":"yes","sideBooks":1})", out));
  const auto quiet = CoverLayout::quietPreset();
  EXPECT_EQ(out.page, quiet.page);
  EXPECT_EQ(out.cards, quiet.cards);
  EXPECT_EQ(out.icons, quiet.icons);
  EXPECT_EQ(out.dots, quiet.dots);
  EXPECT_EQ(out.sideBooks, quiet.sideBooks);
}

TEST(CoverLayout, CoverPageNeverHasSideBooks) {
  CoverLayout out;
  ASSERT_TRUE(parse(R"({"page":"cover","sideBooks":true})", out));
  EXPECT_EQ(out.page, CoverLayout::Page::Cover);
  EXPECT_FALSE(out.sideBooks);
}

TEST(CoverLayout, UnknownKeysIgnoredAndLongNameTruncated) {
  CoverLayout out;
  const std::string longName(100, 'x');
  ASSERT_TRUE(parse("{\"future\":1,\"name\":\"" + longName + "\"}", out));
  EXPECT_EQ(std::strlen(out.name), CoverLayout::MAX_NAME - 1);
}

TEST(CoverLayout, RejectsGarbageAndLeavesOutputAlone) {
  CoverLayout out = CoverLayout::coverPreset();
  EXPECT_FALSE(parse("", out));
  EXPECT_FALSE(parse("not json", out));
  EXPECT_FALSE(parse("[1,2,3]", out));
  EXPECT_FALSE(parse("{\"page\":", out));
  EXPECT_FALSE(parse(std::string(CoverLayout::MAX_FILE_BYTES + 1, ' '), out));
  EXPECT_EQ(out.page, CoverLayout::Page::Cover);
}
