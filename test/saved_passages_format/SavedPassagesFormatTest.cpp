#include <gtest/gtest.h>

#include <cstring>

#include "src/util/SavedPassagesFormat.h"

using namespace savedpassages;

namespace {
bool parse(const std::string& text, Entry& e) { return parseLine(text.c_str(), text.size(), e); }

Entry sample() {
  Entry e;
  e.date = "2026-12-13";
  e.spine = 7;
  e.progress = 0.4321f;
  e.path = "/Books/Jane Austen/Emma.epub";
  e.title = "Emma";
  e.author = "Jane Austen";
  e.text = "Emma Woodhouse, handsome, clever, and rich.";
  return e;
}
}  // namespace

TEST(SavedPassagesFormat, RoundTripsAFullEntry) {
  const std::string line = formatLine(sample());
  ASSERT_FALSE(line.empty());
  EXPECT_EQ(line.back(), '\n');
  Entry e;
  ASSERT_TRUE(parse(line.substr(0, line.size() - 1), e));
  EXPECT_EQ(e.date, "2026-12-13");
  EXPECT_EQ(e.spine, 7);
  EXPECT_NEAR(e.progress, 0.4321f, 0.0001f);
  EXPECT_EQ(e.path, "/Books/Jane Austen/Emma.epub");
  EXPECT_EQ(e.title, "Emma");
  EXPECT_EQ(e.author, "Jane Austen");
  EXPECT_EQ(e.text, "Emma Woodhouse, handsome, clever, and rich.");
}

TEST(SavedPassagesFormat, TabsAndLineBreaksInTheTextCannotBreakTheLine) {
  Entry in = sample();
  in.text = "one\ttwo\nthree";
  in.author = "";
  in.date = "";
  const std::string line = formatLine(in);
  EXPECT_EQ(line.find('\n'), line.size() - 1);
  Entry e;
  ASSERT_TRUE(parse(line.substr(0, line.size() - 1), e));
  EXPECT_EQ(e.text, "one two three");
  EXPECT_EQ(e.author, "");
  EXPECT_EQ(e.date, "");
}

TEST(SavedPassagesFormat, ProgressIsClampedAndLongTextIsCut) {
  Entry in = sample();
  in.progress = 3.0f;
  in.text = std::string(2000, 'a');
  const std::string line = formatLine(in);
  ASSERT_LE(line.size(), MAX_LINE_BYTES);
  Entry e;
  ASSERT_TRUE(parse(line.substr(0, line.size() - 1), e));
  EXPECT_FLOAT_EQ(e.progress, 1.0f);
  EXPECT_EQ(e.text.size(), MAX_TEXT_BYTES);
}

TEST(SavedPassagesFormat, BrokenLinesAreSkipped) {
  Entry e;
  EXPECT_FALSE(parse("", e));
  EXPECT_FALSE(parse("2026-12-13\t1\t0.5\t/a.epub", e));
  EXPECT_FALSE(parse("2026-12-13\t1\t0.5\t\tT\tA\ttext", e));     // no path
  EXPECT_FALSE(parse("2026-12-13\t1\t0.5\t/a.epub\tT\tA\t", e));  // no text
  EXPECT_FALSE(parse("2026-12-13\t-4\t0.5\t/a.epub\tT\tA\ttext", e));
  EXPECT_TRUE(parse("\t1\t0.5\t/a.epub\t\t\ttext", e));
  EXPECT_FALSE(formatLine(Entry{}).size());
}
