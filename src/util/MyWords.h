#pragma once

#include <string>
#include <vector>

#include "MyWordsFormat.h"

// Personal record of words learned while reading, kept across all books.
//
// Words are added by hand from the dictionary definition screen ("+ My Words")
// and listed on the My Words screen. Stored on the SD card as a plain
// tab-separated text file (see MyWordsFormat.h) so it can also be read,
// downloaded over Wi-Fi, or opened in a spreadsheet on a computer.
class MyWords {
 public:
  static constexpr const char* FILE_PATH = "/.crosspoint/my_words.txt";
  // The list screen keeps at most this many of the newest words in RAM; the
  // total count still covers the whole file. ~100 short entries is a few KB,
  // which stays inside the C3's reading-session heap headroom.
  static constexpr size_t MAX_VISIBLE_ENTRIES = 100;

  // The open book's title, recorded with each word. The EPUB reader sets it
  // on enter and clears it on exit; the dictionary screens never need to
  // know which book they were opened from.
  static void setActiveBook(const std::string& title);
  static void clearActiveBook();

  // True if the word is already saved (ASCII case-insensitive).
  static bool contains(const std::string& word);

  // Append the word with the active book and today's date (empty when the
  // clock is not set). Saving a word that is already listed succeeds without
  // adding a duplicate. Returns false on an SD error.
  static bool add(const std::string& word);

  // Remove every line for this word. Returns false on an SD error.
  static bool remove(const std::string& word);

  // Newest-first list of up to MAX_VISIBLE_ENTRIES words; totalCount (if
  // given) receives the number of words in the whole file.
  static std::vector<mywords::Entry> loadRecent(size_t* totalCount = nullptr);

  // Global dictionary lookup history, across every book (My Board > Lookup
  // History). Same line format as the word list; one line per lookup, newest
  // last. Kept bounded: once it passes 2 x LOOKUPS_KEEP lines, loading it
  // trims it back to the newest LOOKUPS_KEEP.
  static constexpr const char* LOOKUPS_PATH = "/.crosspoint/lookups.txt";
  static constexpr size_t LOOKUPS_KEEP = 500;

  // Append a found lookup with the active book and today's date. A repeat of
  // the previous lookup is not added again. Returns false on an SD error.
  static bool recordLookup(const std::string& word);

  // Number of saved words / recorded lookups, without keeping any in RAM.
  static size_t count();
  static size_t countLookups();

  // Newest-first list of up to MAX_VISIBLE_ENTRIES lookups.
  static std::vector<mywords::Entry> loadRecentLookups(size_t* totalCount = nullptr);
};
