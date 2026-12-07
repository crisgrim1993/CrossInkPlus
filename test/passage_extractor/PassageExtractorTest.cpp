#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "util/PassageExtractor.h"

namespace {
bool feedAll(PassageExtractor& e, const std::string& html, size_t chunk = 7) {
  for (size_t i = 0; i < html.size(); i += chunk) {
    if (!e.feed(reinterpret_cast<const uint8_t*>(html.data()) + i, std::min(chunk, html.size() - i))) return true;
  }
  return false;
}
const std::string kLong =
    "The lighthouse keeper climbed the iron stairs each evening, counting the steps as his father had done, and "
    "lit the great lamp before the last of the gulls had gone to roost.";
}  // namespace

TEST(PassageExtractor, SkipsHeadAndTitleAndTags) {
  PassageExtractor e(0);
  feedAll(e, "<html><head><title>Ignore me ignore me</title><style>p{x:y}</style></head><body><p>" + kLong +
                 "</p></body></html>");
  ASSERT_TRUE(e.found());
  EXPECT_STREQ(e.text(), kLong.c_str());
}

TEST(PassageExtractor, DecodesEntitiesAndCollapsesWhitespace) {
  PassageExtractor e(0);
  std::string body = "<p>Tom&nbsp;&amp;   Jerry  said &ldquo;hello&rdquo;&#8212;and &#x2019;bye&#x2019; " + kLong + "</p>";
  feedAll(e, body);
  ASSERT_TRUE(e.found());
  EXPECT_EQ(std::string(e.text()).rfind("Tom & Jerry said \xE2\x80\x9Chello\xE2\x80\x9D\xE2\x80\x94" "and", 0), 0u);
}

TEST(PassageExtractor, ShortParagraphsAreSkipped) {
  PassageExtractor e(0);
  feedAll(e, "<h1>Chapter One</h1><p>Short line.</p><p>" + kLong + "</p>");
  ASSERT_TRUE(e.found());
  EXPECT_STREQ(e.text(), kLong.c_str());
}

TEST(PassageExtractor, HonoursStartOffset) {
  const std::string first = "<p>" + kLong + "</p>";
  const std::string second = "<p>Second paragraph that is also quite long enough to qualify as a passage on its own, "
                             "with a few more words to be safely past the minimum length threshold here.</p>";
  PassageExtractor e(first.size());
  feedAll(e, first + second);
  ASSERT_TRUE(e.found());
  EXPECT_EQ(std::string(e.text()).rfind("Second paragraph", 0), 0u);
}

TEST(PassageExtractor, LongParagraphEndsOnASentence) {
  std::string para;
  for (int i = 0; i < 12; ++i) para += "This is sentence number " + std::to_string(i) + " of a very long paragraph. ";
  PassageExtractor e(0);
  feedAll(e, "<p>" + para + "</p>");
  ASSERT_TRUE(e.found());
  const std::string out = e.text();
  EXPECT_LE(out.size(), PassageExtractor::MAX_CHARS + 3);
  EXPECT_EQ(out.back(), '.');
  EXPECT_GE(out.size(), PassageExtractor::MIN_CHARS / 2);
}

TEST(PassageExtractor, NoSentenceEndTrimsAtWordWithEllipsis) {
  std::string para;
  for (int i = 0; i < 120; ++i) para += "word ";
  PassageExtractor e(0);
  feedAll(e, "<p>" + para + "</p>");
  ASSERT_TRUE(e.found());
  const std::string out = e.text();
  ASSERT_GE(out.size(), 3u);
  EXPECT_EQ(out.substr(out.size() - 3), "\xE2\x80\xA6");
}

TEST(PassageExtractor, NeverFoundWhenNothingLongEnough) {
  PassageExtractor e(0);
  EXPECT_FALSE(feedAll(e, "<p>tiny</p><p>also tiny</p>"));
  EXPECT_FALSE(e.found());
}

TEST(PassageExtractor, AttributeContainingGreaterThanDoesNotLeak) {
  PassageExtractor e(0);
  feedAll(e, "<p class=\"a>b\">" + kLong + "</p>");
  ASSERT_TRUE(e.found());
  EXPECT_STREQ(e.text(), kLong.c_str());
}
