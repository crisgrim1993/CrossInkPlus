#pragma once

// Author-name rules for filing books into /Books/<Author>/ folders.
//
// Header-only and free of HAL types so the rules can be unit-tested on the
// host. The goal: the same author always lands in the same folder, however
// a book happens to spell the name ("Wiseman, John", "John  Wiseman",
// "JOHN WISEMAN"), and folder names stay valid on the FAT SD card.

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace authornames {

constexpr size_t MAX_FOLDER_BYTES = 60;

inline std::string collapseSpaces(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  bool space = false;
  for (const char c : in) {
    const bool ws = c == ' ' || c == '\t' || c == '\n' || c == '\r';
    if (ws) {
      space = !out.empty();
      continue;
    }
    if (space) out.push_back(' ');
    space = false;
    out.push_back(c);
  }
  return out;
}

inline bool isNameSuffix(const std::string& part) {
  std::string p;
  for (const char c : part) {
    if (c != '.' && c != ' ') p.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
  }
  return p == "jr" || p == "sr" || p == "ii" || p == "iii" || p == "iv" || p == "phd" || p == "md";
}

// "Wiseman, John" -> "John Wiseman". Only a single comma with words on both
// sides is treated as "Last, First"; "John Wiseman, Jr." and names with more
// commas are kept as written.
inline std::string displayName(const std::string& raw) {
  const std::string name = collapseSpaces(raw);
  const size_t comma = name.find(',');
  if (comma == std::string::npos || name.find(',', comma + 1) != std::string::npos) return name;
  const std::string last = collapseSpaces(name.substr(0, comma));
  const std::string first = collapseSpaces(name.substr(comma + 1));
  if (last.empty() || first.empty() || isNameSuffix(first)) return name;
  return first + " " + last;
}

// A valid FAT folder name: no \ / : * ? " < > |, control characters, or
// leading/trailing dots and spaces; at most MAX_FOLDER_BYTES without
// splitting a UTF-8 character. May return "" when nothing usable remains.
inline std::string folderName(const std::string& display) {
  std::string out;
  for (const char c : display) {
    const auto u = static_cast<unsigned char>(c);
    if (u < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' ||
        c == '|') {
      out.push_back(' ');
    } else {
      out.push_back(c);
    }
  }
  out = collapseSpaces(out);
  if (out.size() > MAX_FOLDER_BYTES) {
    size_t cut = MAX_FOLDER_BYTES;
    while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
    out.resize(cut);
  }
  const size_t first = out.find_first_not_of(". ");
  if (first == std::string::npos) return {};
  const size_t last = out.find_last_not_of(". ");
  return out.substr(first, last - first + 1);
}

// Order- and punctuation-insensitive identity for matching folders:
// "Wiseman, John", "John Wiseman" and "J. R. R. Tolkien" / "J.R.R. Tolkien"
// match their counterparts. ASCII letters are lower-cased; other ASCII
// becomes a word break; non-ASCII bytes (accented letters) are kept.
inline std::string matchKey(const std::string& name) {
  std::vector<std::string> words;
  std::string word;
  const auto flush = [&] {
    if (!word.empty()) words.push_back(word);
    word.clear();
  };
  for (const char c : displayName(name)) {
    const auto u = static_cast<unsigned char>(c);
    if (u >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z')) {
      word.push_back(c);
    } else if (c >= 'A' && c <= 'Z') {
      word.push_back(static_cast<char>(c - 'A' + 'a'));
    } else {
      flush();
    }
  }
  flush();
  std::sort(words.begin(), words.end());
  std::string key;
  for (const auto& w : words) {
    if (!key.empty()) key.push_back(' ');
    key += w;
  }
  return key;
}

}  // namespace authornames
