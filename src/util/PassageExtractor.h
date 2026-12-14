#pragma once

#include <cstddef>
#include <cstdint>

// Pulls one readable paragraph out of a stream of XHTML, without building a DOM.
//
// Feed it the chapter in chunks. Tags are dropped, entities decoded to UTF-8,
// whitespace collapsed. Paragraph-level tags (p, div, br, h1-h6, li,
// blockquote) end a paragraph. The first paragraph that starts at or after
// `startOffset` raw bytes and is at least MIN_CHARS long becomes the passage;
// feed() then returns false so the caller can stop reading the chapter.
//
// Fixed buffers only (about 1.2 KB), so one instance can live on the heap for
// the duration of a lookup with no per-character allocation.
class PassageExtractor {
 public:
  static constexpr size_t MIN_CHARS = 140;
  static constexpr size_t MAX_CHARS = 460;  // passage is trimmed to a sentence end under this

  explicit PassageExtractor(size_t startOffset) : startOffset(startOffset) {}

  // Returns false once a passage has been chosen (stop feeding).
  bool feed(const uint8_t* data, size_t length);

  bool found() const { return done; }
  // NUL-terminated UTF-8; empty until found().
  const char* text() const { return passage; }
  // Raw byte position in the chapter where the passage's paragraph starts;
  // meaningful once found(). Divided by the chapter size it approximates how
  // far into the chapter the passage is, which is how Shorts opens the book there.
  size_t offset() const { return paragraphStart; }
  // Raw byte position just after <body>: everything before it (head, styles)
  // takes no pages, so the reader position is measured from here.
  size_t bodyOffset() const { return bodyStart; }

 private:
  static constexpr size_t BUFFER = 1024;
  static constexpr size_t TAG_NAME = 12;
  static constexpr size_t ENTITY = 10;

  void appendChar(char c);
  void appendCodepoint(uint32_t cp);
  void endParagraph();
  void finishTag();
  void finishEntity();

  size_t startOffset;
  size_t position = 0;
  bool done = false;

  char paragraph[BUFFER] = {};
  size_t length = 0;
  size_t bodyStart = 0;
  size_t paragraphStart = 0;  // raw byte position of the paragraph's first character
  bool overflow = false;
  bool pendingSpace = false;

  bool inTag = false;
  bool inQuote = false;
  char quoteChar = 0;
  char tagName[TAG_NAME] = {};
  size_t tagNameLength = 0;
  bool tagNameDone = false;
  bool tagIsClosing = false;
  bool skipContent = false;  // inside <head>, <style>, <script>, <title>

  bool inEntity = false;
  char entity[ENTITY] = {};
  size_t entityLength = 0;

  char passage[MAX_CHARS + 8] = {};
};
