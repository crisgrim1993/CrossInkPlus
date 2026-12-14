#include "MyWords.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <OwnedFileSwap.h>
#include <TrustedTime.h>
#include <common/FsApiConstants.h>

#include <algorithm>
#include <cstring>
#include <ctime>
#include <mutex>

namespace {

std::mutex wordsMutex;
// Fixed buffer, not std::string: set once per book open and read on each
// save, so it never churns the heap. Truncated like the stored field.
char activeBook[mywords::MAX_BOOK_BYTES + 1] = "";

constexpr size_t LINE_BUF_BYTES = 256;  // longest valid line is ~160 bytes

using LineFn = bool (*)(const char* line, size_t len, void* ctx);

// Call fn for every complete line (one ending in '\n'). A trailing partial
// line, left by a power cut mid-append, is not reported. Returns false on a
// read error; fn returning false stops early (not an error). Lines longer than
// the buffer are truncated, which parseLine tolerates.
bool forEachLine(const char* path, LineFn fn, void* ctx, bool* hasPartialTail = nullptr) {
  if (hasPartialTail) *hasPartialTail = false;
  HalFile file;
  if (!Storage.openFileForRead("WORDS", path, file)) return !Storage.exists(path);
  // Heap while reading, not static: a static buffer would hold DRAM for good, and
  // TLS downloads (Plugin Hub) need every free byte. The stack is too small for it.
  constexpr size_t CHUNK_BYTES = 128;
  auto buffer = makeUniqueNoThrow<uint8_t[]>(CHUNK_BYTES + LINE_BUF_BYTES);
  if (!buffer) {
    LOG_ERR("WORDS", "OOM: read buffer");
    file.close();
    return false;
  }
  uint8_t* chunk = buffer.get();
  char* line = reinterpret_cast<char*>(buffer.get() + CHUNK_BYTES);
  size_t lineLen = 0;
  bool keepGoing = true;
  bool ok = true;
  while (keepGoing) {
    const int n = file.read(chunk, CHUNK_BYTES);
    if (n < 0) {
      ok = false;
      break;
    }
    if (n == 0) break;
    for (int i = 0; i < n && keepGoing; ++i) {
      const char c = static_cast<char>(chunk[i]);
      if (c == '\n') {
        if (lineLen > 0 && line[lineLen - 1] == '\r') --lineLen;
        keepGoing = fn(line, lineLen, ctx);
        lineLen = 0;
      } else if (lineLen < LINE_BUF_BYTES) {
        line[lineLen++] = c;
      }
    }
  }
  if (hasPartialTail && keepGoing) *hasPartialTail = lineLen > 0;
  const bool closed = file.close();
  if (!ok || !closed) LOG_ERR("WORDS", "Read failed: %s", path);
  return ok && closed;
}

// Rewrite the file keeping only complete lines whose word differs from
// `dropWord` (empty = keep all, which just discards a partial tail). Writes a
// temp file and swaps it in, so a power cut never loses the list.
struct RewriteCtx {
  HalFile* out;
  const std::string* dropWord;
  bool ok;
};

bool copyLine(const char* line, size_t len, void* p) {
  auto* ctx = static_cast<RewriteCtx*>(p);
  mywords::Entry e;
  if (!mywords::parseLine(line, len, e)) return true;  // drop blank lines
  if (!ctx->dropWord->empty() && mywords::sameWord(e.word, *ctx->dropWord)) return true;
  if (ctx->out->write(line, len) != len || ctx->out->write("\n", 1) != 1) {
    ctx->ok = false;
    return false;
  }
  return true;
}

bool rewriteWithout(const std::string& dropWord) {
  const std::string path = MyWords::FILE_PATH;
  const std::string tempPath = path + ".tmp";
  HalFile out;
  if (!Storage.openFileForWrite("WORDS", tempPath.c_str(), out)) return false;
  RewriteCtx ctx{&out, &dropWord, true};
  const bool read = forEachLine(path.c_str(), &copyLine, &ctx);
  const bool synced = ctx.ok && out.sync();
  const bool closed = out.close();
  if (!read || !ctx.ok || !synced || !closed || !OwnedFileSwap::publish(path, tempPath)) {
    LOG_ERR("WORDS", "Failed to rewrite %s", path.c_str());
    Storage.remove(tempPath.c_str());
    return false;
  }
  return true;
}

struct ContainsCtx {
  const std::string* word;
  bool found;
};

bool matchLine(const char* line, size_t len, void* p) {
  auto* ctx = static_cast<ContainsCtx*>(p);
  mywords::Entry e;
  if (mywords::parseLine(line, len, e) && mywords::sameWord(e.word, *ctx->word)) {
    ctx->found = true;
    return false;  // stop scanning
  }
  return true;
}

bool containsLocked(const std::string& word) {
  // Saved words are stored cleaned up (trimmed, length-capped), so compare against the same form.
  const std::string key = mywords::sanitizeField(word, mywords::MAX_WORD_BYTES);
  if (key.empty()) return false;
  ContainsCtx ctx{&key, false};
  forEachLine(MyWords::FILE_PATH, &matchLine, &ctx);
  return ctx.found;
}

struct RecentCtx {
  std::vector<mywords::Entry>* entries;
  size_t total;
};

bool keepRecent(const char* line, size_t len, void* p) {
  auto* ctx = static_cast<RecentCtx*>(p);
  mywords::Entry e;
  if (!mywords::parseLine(line, len, e)) return true;
  ++ctx->total;
  // Oldest-first ring of the newest entries; reversed by the caller. erase at
  // the front of a 100-element vector is cheap next to the SD read.
  if (ctx->entries->size() == MyWords::MAX_VISIBLE_ENTRIES) ctx->entries->erase(ctx->entries->begin());
  ctx->entries->push_back(std::move(e));
  return true;
}

// Copy complete lines after the first `skip`, dropping the oldest lookups.
struct TrimCtx {
  HalFile* out;
  size_t skip;
  bool ok;
};

bool copyAfterSkip(const char* line, size_t len, void* p) {
  auto* ctx = static_cast<TrimCtx*>(p);
  if (ctx->skip > 0) {
    --ctx->skip;
    return true;
  }
  if (ctx->out->write(line, len) != len || ctx->out->write("\n", 1) != 1) {
    ctx->ok = false;
    return false;
  }
  return true;
}

bool trimOldest(const char* path, size_t skip) {
  const std::string tempPath = std::string(path) + ".tmp";
  HalFile out;
  if (!Storage.openFileForWrite("WORDS", tempPath.c_str(), out)) return false;
  TrimCtx ctx{&out, skip, true};
  const bool read = forEachLine(path, &copyAfterSkip, &ctx);
  const bool synced = ctx.ok && out.sync();
  const bool closed = out.close();
  if (!read || !ctx.ok || !synced || !closed || !OwnedFileSwap::publish(path, tempPath)) {
    LOG_ERR("WORDS", "Failed to trim %s", path);
    Storage.remove(tempPath.c_str());
    return false;
  }
  return true;
}

bool countLine(const char* line, size_t len, void* p) {
  mywords::Entry e;
  if (mywords::parseLine(line, len, e)) ++*static_cast<size_t*>(p);
  return true;
}

size_t countLinesLocked(const char* path) {
  size_t total = 0;
  if (OwnedFileSwap::recover(path)) forEachLine(path, &countLine, &total);
  return total;
}

// Last word recorded this boot, so looking the same word up twice in a row
// (or stepping back to it) does not fill the history with repeats.
char lastLookup[mywords::MAX_WORD_BYTES + 1] = "";

// Today's local date, or "" when the clock is not trustworthy (cold boot with
// no RTC/Wi-Fi time) — better no date than a 1970 one.
std::string todayIso() {
  const int64_t now = trustedtime::trustedNow();
  if (now <= 0) return {};
  const time_t t = static_cast<time_t>(now);
  struct tm local{};
  if (localtime_r(&t, &local) == nullptr) return {};
  char buf[11];
  if (strftime(buf, sizeof(buf), "%Y-%m-%d", &local) == 0) return {};
  return buf;
}

}  // namespace

void MyWords::setActiveBook(const std::string& title) {
  const std::string clean = mywords::sanitizeField(title, mywords::MAX_BOOK_BYTES);
  std::lock_guard<std::mutex> lock(wordsMutex);
  std::strncpy(activeBook, clean.c_str(), sizeof(activeBook) - 1);
  activeBook[sizeof(activeBook) - 1] = '\0';
}

void MyWords::clearActiveBook() {
  std::lock_guard<std::mutex> lock(wordsMutex);
  activeBook[0] = '\0';
}

bool MyWords::contains(const std::string& word) {
  std::lock_guard<std::mutex> lock(wordsMutex);
  if (!OwnedFileSwap::recover(FILE_PATH)) return false;
  return containsLocked(word);
}

bool MyWords::add(const std::string& word) {
  std::lock_guard<std::mutex> lock(wordsMutex);
  const std::string line = mywords::formatLine(word, activeBook, todayIso());
  if (line.empty()) return false;
  if (!OwnedFileSwap::recover(FILE_PATH)) return false;
  if (containsLocked(word)) return true;  // already saved: nothing to do

  // Drop a partial last line from an interrupted earlier append, so the new
  // word starts on its own line instead of being glued onto a fragment.
  bool partial = false;
  forEachLine(FILE_PATH, [](const char*, size_t, void*) { return true; }, nullptr, &partial);
  if (partial && !rewriteWithout("")) return false;

  Storage.ensureDirectoryExists("/.crosspoint");
  HalFile file = Storage.open(FILE_PATH, O_WRONLY | O_CREAT | O_AT_END);
  if (!file) {
    LOG_ERR("WORDS", "Failed to open for append: %s", FILE_PATH);
    return false;
  }
  const bool ok = file.write(line.data(), line.size()) == line.size();
  const bool synced = ok && file.sync();
  const bool closed = file.close();
  if (!ok || !synced || !closed) LOG_ERR("WORDS", "Failed to append: %s", FILE_PATH);
  return ok && synced && closed;
}

bool MyWords::remove(const std::string& word) {
  if (word.empty()) return false;
  std::lock_guard<std::mutex> lock(wordsMutex);
  if (!OwnedFileSwap::recover(FILE_PATH)) return false;
  return rewriteWithout(word);
}

std::vector<mywords::Entry> MyWords::loadRecent(size_t* totalCount) {
  std::vector<mywords::Entry> entries;
  entries.reserve(MAX_VISIBLE_ENTRIES);
  std::lock_guard<std::mutex> lock(wordsMutex);
  RecentCtx ctx{&entries, 0};
  if (OwnedFileSwap::recover(FILE_PATH)) forEachLine(FILE_PATH, &keepRecent, &ctx);
  std::reverse(entries.begin(), entries.end());
  if (totalCount) *totalCount = ctx.total;
  return entries;
}

bool MyWords::recordLookup(const std::string& word) {
  std::lock_guard<std::mutex> lock(wordsMutex);
  const std::string clean = mywords::sanitizeField(word, mywords::MAX_WORD_BYTES);
  if (clean.empty()) return false;
  if (mywords::sameWord(clean, lastLookup)) return true;
  const std::string line = mywords::formatLine(clean, activeBook, todayIso());
  if (line.empty()) return false;
  if (!OwnedFileSwap::recover(LOOKUPS_PATH)) return false;

  Storage.ensureDirectoryExists("/.crosspoint");
  HalFile file = Storage.open(LOOKUPS_PATH, O_WRONLY | O_CREAT | O_AT_END);
  if (!file) {
    LOG_ERR("WORDS", "Failed to open for append: %s", LOOKUPS_PATH);
    return false;
  }
  const bool ok = file.write(line.data(), line.size()) == line.size();
  const bool synced = ok && file.sync();
  const bool closed = file.close();
  if (!ok || !synced || !closed) {
    LOG_ERR("WORDS", "Failed to append: %s", LOOKUPS_PATH);
    return false;
  }
  std::strncpy(lastLookup, clean.c_str(), sizeof(lastLookup) - 1);
  lastLookup[sizeof(lastLookup) - 1] = '\0';
  return true;
}

std::vector<mywords::Entry> MyWords::loadRecentLookups(size_t* totalCount) {
  std::vector<mywords::Entry> entries;
  entries.reserve(MAX_VISIBLE_ENTRIES);
  std::lock_guard<std::mutex> lock(wordsMutex);
  RecentCtx ctx{&entries, 0};
  if (OwnedFileSwap::recover(LOOKUPS_PATH)) forEachLine(LOOKUPS_PATH, &keepRecent, &ctx);
  std::reverse(entries.begin(), entries.end());
  if (ctx.total > LOOKUPS_KEEP * 2 && trimOldest(LOOKUPS_PATH, ctx.total - LOOKUPS_KEEP)) ctx.total = LOOKUPS_KEEP;
  if (totalCount) *totalCount = ctx.total;
  return entries;
}

size_t MyWords::count() {
  std::lock_guard<std::mutex> lock(wordsMutex);
  return countLinesLocked(FILE_PATH);
}

size_t MyWords::countLookups() {
  std::lock_guard<std::mutex> lock(wordsMutex);
  return countLinesLocked(LOOKUPS_PATH);
}
