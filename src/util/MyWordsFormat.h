#pragma once

// Line format for the personal "My Words" list (see MyWords.h).
//
// One word per line, tab-separated, so the file stays readable and easy to
// open in a spreadsheet on a computer:
//
//   word<TAB>book title<TAB>YYYY-MM-DD<LF>
//
// The date may be empty when the clock was not set. Header-only and free of
// HAL types so it can be unit-tested on the host.

#include <cstddef>
#include <string>

namespace mywords {

constexpr size_t MAX_WORD_BYTES = 64;
constexpr size_t MAX_BOOK_BYTES = 80;
constexpr size_t MAX_DATE_BYTES = 10;  // YYYY-MM-DD

struct Entry {
  std::string word;
  std::string book;
  std::string date;
};

// Replace tabs and line breaks with spaces, trim surrounding spaces, and cut
// to maxBytes without splitting a UTF-8 character.
inline std::string sanitizeField(const std::string& in, size_t maxBytes) {
  std::string out;
  out.reserve(in.size() < maxBytes ? in.size() : maxBytes);
  for (const char c : in) out.push_back((c == '\t' || c == '\n' || c == '\r') ? ' ' : c);
  const size_t first = out.find_first_not_of(' ');
  if (first == std::string::npos) return {};
  const size_t last = out.find_last_not_of(' ');
  out = out.substr(first, last - first + 1);
  if (out.size() > maxBytes) {
    size_t cut = maxBytes;
    // Step back over UTF-8 continuation bytes (10xxxxxx) to a character start.
    while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
    out.resize(cut);
    while (!out.empty() && out.back() == ' ') out.pop_back();
  }
  return out;
}

inline std::string formatLine(const std::string& word, const std::string& book, const std::string& date) {
  std::string line = sanitizeField(word, MAX_WORD_BYTES);
  if (line.empty()) return {};
  line += '\t';
  line += sanitizeField(book, MAX_BOOK_BYTES);
  line += '\t';
  line += sanitizeField(date, MAX_DATE_BYTES);
  line += '\n';
  return line;
}

// Parse one line without its line ending. Missing book/date fields are
// allowed (a hand-edited file may hold just words). Returns false for blank
// lines, which callers skip.
inline bool parseLine(const char* text, size_t len, Entry& out) {
  out = Entry{};
  const std::string line(text, len);
  const size_t tab1 = line.find('\t');
  out.word = sanitizeField(line.substr(0, tab1), MAX_WORD_BYTES);
  if (out.word.empty()) return false;
  if (tab1 == std::string::npos) return true;
  const size_t tab2 = line.find('\t', tab1 + 1);
  out.book = sanitizeField(line.substr(tab1 + 1, tab2 == std::string::npos ? std::string::npos : tab2 - tab1 - 1),
                           MAX_BOOK_BYTES);
  if (tab2 != std::string::npos) out.date = sanitizeField(line.substr(tab2 + 1), MAX_DATE_BYTES);
  return true;
}

// Words match ignoring ASCII case ("Ephemeral" == "ephemeral"); non-ASCII
// bytes must match exactly.
inline bool sameWord(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    char x = a[i];
    char y = b[i];
    if (x >= 'A' && x <= 'Z') x = static_cast<char>(x - 'A' + 'a');
    if (y >= 'A' && y <= 'Z') y = static_cast<char>(y - 'A' + 'a');
    if (x != y) return false;
  }
  return true;
}

}  // namespace mywords
