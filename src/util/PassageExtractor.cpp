#include "PassageExtractor.h"

#include <cstdlib>
#include <cstring>

namespace {
bool equalsIgnoreCase(const char* a, const char* b) {
  for (; *a && *b; ++a, ++b) {
    const char x = (*a >= 'A' && *a <= 'Z') ? static_cast<char>(*a + 32) : *a;
    if (x != *b) return false;
  }
  return *a == *b;
}

bool endsParagraph(const char* name) {
  static const char* const names[] = {"p",  "div", "br", "h1", "h2",         "h3",     "h4",
                                      "h5", "h6",  "li", "tr", "blockquote", "section"};
  for (const char* n : names) {
    if (equalsIgnoreCase(name, n)) return true;
  }
  return false;
}

bool hidesContent(const char* name) {
  return equalsIgnoreCase(name, "head") || equalsIgnoreCase(name, "style") || equalsIgnoreCase(name, "script") ||
         equalsIgnoreCase(name, "title");
}

bool isSentenceEnd(const char* s, size_t i, size_t n) {
  const char c = s[i];
  if (c == '.' || c == '!' || c == '?') {
    // Followed by a space, or by a closing quote then a space / end.
    if (i + 1 >= n || s[i + 1] == ' ') return true;
    if (i + 3 < n && static_cast<unsigned char>(s[i + 1]) == 0xE2 && static_cast<unsigned char>(s[i + 2]) == 0x80 &&
        (static_cast<unsigned char>(s[i + 3]) == 0x9D || static_cast<unsigned char>(s[i + 3]) == 0x99)) {
      return i + 4 >= n || s[i + 4] == ' ';
    }
    if (s[i + 1] == '"' || s[i + 1] == '\'') return i + 2 >= n || s[i + 2] == ' ';
  }
  return false;
}
}  // namespace

void PassageExtractor::appendChar(const char c) {
  if (skipContent) return;
  if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
    pendingSpace = length > 0;
    return;
  }
  if (pendingSpace) {
    pendingSpace = false;
    if (length + 1 < BUFFER) paragraph[length++] = ' ';
  }
  if (length == 0) paragraphStart = position;
  if (length + 1 < BUFFER) {
    paragraph[length++] = c;
  } else {
    overflow = true;
  }
}

void PassageExtractor::appendCodepoint(const uint32_t cp) {
  if (cp == 0xA0 || cp == 0x2009 || cp == 0x200A || cp == 0x202F) return appendChar(' ');
  if (cp == 0xAD || cp == 0x200B || cp == 0xFEFF) return;  // soft hyphen / zero width
  if (cp < 0x80) return appendChar(static_cast<char>(cp));
  if (cp < 0x800) {
    appendChar(static_cast<char>(0xC0 | (cp >> 6)));
    appendChar(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    appendChar(static_cast<char>(0xE0 | (cp >> 12)));
    appendChar(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    appendChar(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    appendChar(static_cast<char>(0xF0 | (cp >> 18)));
    appendChar(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    appendChar(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    appendChar(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

void PassageExtractor::finishEntity() {
  entity[entityLength] = '\0';
  inEntity = false;
  entityLength = 0;
  if (entity[0] == '#') {
    const bool hex = entity[1] == 'x' || entity[1] == 'X';
    const long cp = strtol(entity + (hex ? 2 : 1), nullptr, hex ? 16 : 10);
    if (cp > 0 && cp < 0x110000) appendCodepoint(static_cast<uint32_t>(cp));
    return;
  }
  if (!strcmp(entity, "amp")) return appendChar('&');
  if (!strcmp(entity, "lt")) return appendChar('<');
  if (!strcmp(entity, "gt")) return appendChar('>');
  if (!strcmp(entity, "quot")) return appendChar('"');
  if (!strcmp(entity, "apos")) return appendChar('\'');
  if (!strcmp(entity, "nbsp")) return appendChar(' ');
  if (!strcmp(entity, "mdash")) return appendCodepoint(0x2014);
  if (!strcmp(entity, "ndash")) return appendCodepoint(0x2013);
  if (!strcmp(entity, "hellip")) return appendCodepoint(0x2026);
  if (!strcmp(entity, "lsquo")) return appendCodepoint(0x2018);
  if (!strcmp(entity, "rsquo")) return appendCodepoint(0x2019);
  if (!strcmp(entity, "ldquo")) return appendCodepoint(0x201C);
  if (!strcmp(entity, "rdquo")) return appendCodepoint(0x201D);
  // Unknown named entity: drop it rather than show "&foo;".
}

void PassageExtractor::finishTag() {
  inTag = false;
  tagName[tagNameLength] = '\0';
  if (!tagIsClosing && !strcmp(tagName, "body")) bodyStart = position;
  if (hidesContent(tagName)) skipContent = !tagIsClosing;
  if (endsParagraph(tagName)) endParagraph();
}

void PassageExtractor::endParagraph() {
  const size_t len = length;
  const bool wasOverflow = overflow;
  // Paragraph text is only used if it is long enough and we are past the target.
  if (len >= MIN_CHARS && paragraphStart >= startOffset) {
    size_t cut = len;
    bool trimmed = false;
    if (len > MAX_CHARS || wasOverflow) {
      cut = len < MAX_CHARS ? len : MAX_CHARS;
      trimmed = true;
      // Prefer the last sentence end after a reasonable minimum, else the last space.
      size_t best = 0;
      for (size_t i = MIN_CHARS / 2; i < cut; ++i) {
        if (isSentenceEnd(paragraph, i, cut)) {
          best = i + 1;
          // Keep a closing quote that belongs to the sentence (ASCII or curly).
          if (best < cut && (paragraph[best] == '"' || paragraph[best] == '\'')) {
            ++best;
          } else if (best + 2 < cut && static_cast<unsigned char>(paragraph[best]) == 0xE2 &&
                     static_cast<unsigned char>(paragraph[best + 1]) == 0x80 &&
                     (static_cast<unsigned char>(paragraph[best + 2]) == 0x9D ||
                      static_cast<unsigned char>(paragraph[best + 2]) == 0x99)) {
            best += 3;
          }
        }
      }
      if (best > 0) {
        cut = best;
        trimmed = false;
      } else {
        // No sentence end: back up to a space, and never split a UTF-8 sequence.
        while (cut > MIN_CHARS && paragraph[cut] != ' ') --cut;
        while (cut > 0 && (static_cast<unsigned char>(paragraph[cut]) & 0xC0) == 0x80) --cut;
      }
    }
    memcpy(passage, paragraph, cut);
    size_t end = cut;
    if (trimmed) {
      memcpy(passage + end, "\xE2\x80\xA6", 3);  // ellipsis
      end += 3;
    }
    passage[end] = '\0';
    done = true;
  }
  length = 0;
  overflow = false;
  pendingSpace = false;
}

bool PassageExtractor::feed(const uint8_t* data, const size_t count) {
  for (size_t i = 0; i < count && !done; ++i) {
    const char c = static_cast<char>(data[i]);
    ++position;
    if (inTag) {
      if (inQuote) {
        if (c == quoteChar) inQuote = false;
        continue;
      }
      if (c == '"' || c == '\'') {
        inQuote = true;
        quoteChar = c;
        tagNameDone = true;
        continue;
      }
      if (c == '>') {
        finishTag();
        continue;
      }
      if (!tagNameDone) {
        if (c == '/' && tagNameLength == 0) {
          tagIsClosing = true;
        } else if (c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == '/') {
          tagNameDone = true;
        } else if (tagNameLength + 1 < TAG_NAME) {
          tagName[tagNameLength++] = c;
        }
      }
      continue;
    }
    if (c == '<') {
      inEntity = false;
      inTag = true;
      inQuote = false;
      tagNameLength = 0;
      tagNameDone = false;
      tagIsClosing = false;
      continue;
    }
    if (inEntity) {
      if (c == ';') {
        finishEntity();
      } else if (entityLength + 1 < ENTITY && c != ' ' && c != '&') {
        entity[entityLength++] = c;
      } else {
        // Not an entity after all: abandon it silently.
        inEntity = false;
        entityLength = 0;
      }
      continue;
    }
    if (c == '&') {
      inEntity = true;
      entityLength = 0;
      continue;
    }
    appendChar(c);
  }
  return !done;
}
