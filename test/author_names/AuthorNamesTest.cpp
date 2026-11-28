#include <gtest/gtest.h>

#include "src/util/AuthorNames.h"

using namespace authornames;

TEST(AuthorNames, FlipsLastCommaFirst) {
  EXPECT_EQ(displayName("Wiseman, John"), "John Wiseman");
  EXPECT_EQ(displayName("  Le Guin ,  Ursula K.  "), "Ursula K. Le Guin");
  EXPECT_EQ(displayName("John Wiseman"), "John Wiseman");
}

TEST(AuthorNames, KeepsSuffixesAndAmbiguousCommas) {
  EXPECT_EQ(displayName("Martin Luther King, Jr."), "Martin Luther King, Jr.");
  EXPECT_EQ(displayName("Smith, John, Sr"), "Smith, John, Sr");
  EXPECT_EQ(displayName(", John"), ", John");
}

TEST(AuthorNames, SameAuthorGetsTheSameKeyHoweverItIsWritten) {
  const std::string key = matchKey("John Wiseman");
  EXPECT_EQ(matchKey("Wiseman, John"), key);
  EXPECT_EQ(matchKey("JOHN  WISEMAN"), key);
  EXPECT_EQ(matchKey("john wiseman"), key);
  EXPECT_EQ(matchKey("J.R.R. Tolkien"), matchKey("J. R. R. Tolkien"));
  EXPECT_NE(matchKey("John Wiseman"), matchKey("Jane Wiseman"));
}

TEST(AuthorNames, AccentedLettersStayDistinct) {
  EXPECT_EQ(matchKey("\xC3\x89mile Zola"), matchKey("Zola, \xC3\x89mile"));
  EXPECT_NE(matchKey("\xC3\x89mile Zola"), matchKey("Emile Zola"));
}

TEST(AuthorNames, FolderNamesAreSafeForTheSdCard) {
  EXPECT_EQ(folderName("John Wiseman"), "John Wiseman");
  EXPECT_EQ(folderName("AC/DC: Live?"), "AC DC Live");
  EXPECT_EQ(folderName("...Dots..."), "Dots");
  EXPECT_EQ(folderName("  "), "");
  EXPECT_EQ(folderName("***"), "");
  const std::string longName = std::string(59, 'a') + "\xC3\xA9" + "bc";
  EXPECT_EQ(folderName(longName), std::string(59, 'a'));
}

TEST(AuthorNames, SplitsJoinedAuthorsIntoPeople) {
  using V = std::vector<std::string>;
  EXPECT_EQ(splitAuthors("John Wiseman"), V{"John Wiseman"});
  EXPECT_EQ(splitAuthors("Wiseman, John"), V{"John Wiseman"});
  EXPECT_EQ(splitAuthors("Ursula K. Le Guin, Octavia E. Butler"), (V{"Ursula K. Le Guin", "Octavia E. Butler"}));
  EXPECT_EQ(splitAuthors("Wiseman, John, Doe, Jane"), (V{"John Wiseman", "Jane Doe"}));
  EXPECT_EQ(splitAuthors("Terry Pratchett & Neil Gaiman"), (V{"Terry Pratchett", "Neil Gaiman"}));
  EXPECT_EQ(splitAuthors("Douglas Preston and Lincoln Child"), (V{"Douglas Preston", "Lincoln Child"}));
  EXPECT_EQ(splitAuthors("Martin Luther King, Jr."), V{"Martin Luther King, Jr."});
  EXPECT_EQ(splitAuthors(" , ; "), V{});
}
