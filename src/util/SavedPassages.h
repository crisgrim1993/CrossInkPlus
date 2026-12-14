#pragma once

#include <string>
#include <vector>

#include "SavedPassagesFormat.h"

// Passages saved from Shorts, kept across books and listed on My Board.
// Stored on the SD card as a tab-separated text file (SavedPassagesFormat.h),
// newest last.
class SavedPassages {
 public:
  static constexpr const char* FILE_PATH = "/.crosspoint/saved_passages.txt";
  // The list keeps only the newest entries in RAM, each with its text cut to a
  // short preview (~150 bytes an entry); the full passage is read back from
  // the card when one is opened.
  static constexpr size_t MAX_VISIBLE_ENTRIES = 60;
  static constexpr size_t PREVIEW_BYTES = 90;

  // Append a passage, stamping today's date. Saving the same passage of the
  // same book twice succeeds without a duplicate. Returns false on an SD error.
  static bool add(savedpassages::Entry entry);

  // Newest-first previews; totalCount receives the number of passages.
  static std::vector<savedpassages::Entry> loadRecent(size_t* totalCount = nullptr);

  static size_t count();

  // Full entry by distance from newest (0 = newest).
  static bool get(size_t indexFromNewest, savedpassages::Entry& out);

  // Remove one entry by distance from newest. Returns false on an SD error.
  static bool removeAt(size_t indexFromNewest);
};
