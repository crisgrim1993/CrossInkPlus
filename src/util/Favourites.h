#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Books the reader has marked as favourites, across the whole SD card.
//
// Stored as /.crosspoint/favourites.txt, one full book path per line, so the
// list is readable and editable from a computer. In RAM only the 64-bit
// library path hash of each favourite is kept (clixPathHash, the same
// fingerprint the Library index stores per book), sorted for binary search:
// 8 bytes per favourite, and the Library filter can test a book without
// reading its path from the SD card.
class Favourites {
 public:
  static constexpr const char* FILE_PATH = "/.crosspoint/favourites.txt";

  static bool contains(const std::string& fullPath);
  static bool containsHash(uint64_t pathHash);

  // Add or remove; returns the new state (true = now a favourite). On an SD
  // error the state is left unchanged and the old state is returned.
  static bool toggle(const std::string& fullPath);

  // Keep a favourite when its book moves (e.g. sorted into an author folder).
  // No-op if oldPath is not a favourite. Returns false on an SD error.
  static bool renamePath(const std::string& oldPath, const std::string& newPath);

  // Sorted path hashes of every favourite (loads the file on first use).
  static const std::vector<uint64_t>& hashes();

  static size_t count() { return hashes().size(); }
};
