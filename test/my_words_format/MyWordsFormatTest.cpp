#include <gtest/gtest.h>

#include <cstring>

#include "src/util/MyWordsFormat.h"

using namespace mywords;

namespace {
Entry parse(const char* text) {
  Entry e;
  parseLine(text, std::strlen(text), e);
  return e;
}
}  // namespace

TEST(MyWordsFormat, RoundTripsAFullEntry) {
  const std::string line = formatLine("ephemeral", "Pride and Prejudice", "2026-11-27");
  EXPECT_EQ(line, "ephemeral\tPride and Prejudice\t2026-11-27\n");
  const Entry e = parse(line.substr(0, line.size() - 1).c_str());
  EXPECT_EQ(e.word, "ephemeral");
  EXPECT_EQ(e.book, "Pride and Prejudice");
  EXPECT_EQ(e.date, "2026-11-27");
}

TEST(MyWordsFormat, EmptyDateIsAllowed) {
  EXPECT_EQ(formatLine("squire", "Emma", ""), "squire\tEmma\t\n");
  const Entry e = parse("squire\tEmma\t");
  EXPECT_EQ(e.word, "squire");
  EXPECT_EQ(e.book, "Emma");
  EXPECT_EQ(e.date, "");
}

TEST(MyWordsFormat, HandEditedWordOnlyLinesParse) {
  const Entry e = parse("lugubrious");
  EXPECT_EQ(e.word, "lugubrious");
  EXPECT_EQ(e.book, "");
}

TEST(MyWordsFormat, BlankLinesAreSkipped) {
  Entry e;
  EXPECT_FALSE(parseLine("", 0, e));
  EXPECT_FALSE(parseLine("   \t book", 9, e));
}

TEST(MyWordsFormat, TabsAndNewlinesInFieldsCannotBreakTheFile) {
  EXPECT_EQ(formatLine("odd\tword", "Two\nLines", "x"), "odd word\tTwo Lines\tx\n");
  EXPECT_EQ(formatLine("  \t ", "Book", "d"), "");  // no word, nothing to save
}

TEST(MyWordsFormat, LongFieldsAreCutOnCharacterBoundaries) {
  // 79 ASCII bytes then a 2-byte "é": the cut at 80 must not split it.
  const std::string book = std::string(79, 'a') + "\xC3\xA9" + "zzz";
  const std::string cut = sanitizeField(book, MAX_BOOK_BYTES);
  EXPECT_EQ(cut, std::string(79, 'a'));
  EXPECT_LE(sanitizeField(std::string(200, 'w'), MAX_WORD_BYTES).size(), MAX_WORD_BYTES);
}

TEST(MyWordsFormat, SameWordIgnoresAsciiCase) {
  EXPECT_TRUE(sameWord("Ephemeral", "ephemeral"));
  EXPECT_FALSE(sameWord("ephemera", "ephemeral"));
  EXPECT_TRUE(sameWord("caf\xC3\xA9", "Caf\xC3\xA9"));
  EXPECT_FALSE(sameWord("caf\xC3\xA9", "cafe"));
}
