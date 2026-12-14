#pragma once

// Line format for Saved Passages (Shorts > Save, listed on My Board).
//
// One passage per line, tab-separated, readable on a computer:
//
//   YYYY-MM-DD<TAB>spine<TAB>progress<TAB>book path<TAB>title<TAB>author<TAB>text<LF>
//
// `spine` is the chapter's spine index and `progress` how far into that
// chapter the passage starts (0.0000-1.0000), enough for the reader to open
// the book on the passage's page. The date may be empty when the clock was
// not set. Header-only and free of HAL types so it can be unit-tested on the
// host.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "MyWordsFormat.h"

namespace savedpassages {

constexpr size_t MAX_PATH_BYTES = 200;
constexpr size_t MAX_TITLE_BYTES = 80;
constexpr size_t MAX_AUTHOR_BYTES = 60;
constexpr size_t MAX_TEXT_BYTES = 480;
constexpr size_t MAX_DATE_BYTES = 10;
// Longest valid line: fields + 6 tabs + spine/progress digits + LF.
constexpr size_t MAX_LINE_BYTES =
    MAX_DATE_BYTES + MAX_PATH_BYTES + MAX_TITLE_BYTES + MAX_AUTHOR_BYTES + MAX_TEXT_BYTES + 32;

struct Entry {
  std::string date;
  uint16_t spine = 0;
  float progress = 0.0f;
  std::string path;
  std::string title;
  std::string author;
  std::string text;
};

inline std::string formatLine(const Entry& e) {
  const std::string path = mywords::sanitizeField(e.path, MAX_PATH_BYTES);
  const std::string text = mywords::sanitizeField(e.text, MAX_TEXT_BYTES);
  if (path.empty() || text.empty()) return {};
  float progress = e.progress;
  if (!(progress >= 0.0f)) progress = 0.0f;  // also catches NaN
  if (progress > 1.0f) progress = 1.0f;
  char numbers[24];
  snprintf(numbers, sizeof(numbers), "%u\t%.4f", static_cast<unsigned>(e.spine), static_cast<double>(progress));
  std::string line = mywords::sanitizeField(e.date, MAX_DATE_BYTES);
  line += '\t';
  line += numbers;
  line += '\t';
  line += path;
  line += '\t';
  line += mywords::sanitizeField(e.title, MAX_TITLE_BYTES);
  line += '\t';
  line += mywords::sanitizeField(e.author, MAX_AUTHOR_BYTES);
  line += '\t';
  line += text;
  line += '\n';
  return line;
}

// Parse one line without its line ending. Returns false for blank or broken
// lines (fewer than seven fields, no path or no text), which callers skip.
inline bool parseLine(const char* data, size_t len, Entry& out) {
  out = Entry{};
  const std::string line(data, len);
  size_t fields[7];
  size_t start = 0;
  for (int i = 0; i < 6; ++i) {
    const size_t tab = line.find('\t', start);
    if (tab == std::string::npos) return false;
    fields[i] = start;
    start = tab + 1;
  }
  fields[6] = start;
  auto field = [&](int i) {
    const size_t end = i < 6 ? fields[i + 1] - 1 : line.size();
    return line.substr(fields[i], end - fields[i]);
  };
  out.date = mywords::sanitizeField(field(0), MAX_DATE_BYTES);
  const long spine = std::strtol(field(1).c_str(), nullptr, 10);
  if (spine < 0 || spine > 0xFFFE) return false;
  out.spine = static_cast<uint16_t>(spine);
  out.progress = std::strtof(field(2).c_str(), nullptr);
  if (!(out.progress >= 0.0f)) out.progress = 0.0f;
  if (out.progress > 1.0f) out.progress = 1.0f;
  out.path = mywords::sanitizeField(field(3), MAX_PATH_BYTES);
  out.title = mywords::sanitizeField(field(4), MAX_TITLE_BYTES);
  out.author = mywords::sanitizeField(field(5), MAX_AUTHOR_BYTES);
  out.text = mywords::sanitizeField(field(6), MAX_TEXT_BYTES);
  return !out.path.empty() && !out.text.empty();
}

}  // namespace savedpassages
