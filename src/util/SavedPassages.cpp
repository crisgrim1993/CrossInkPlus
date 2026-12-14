#include "SavedPassages.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <OwnedFileSwap.h>
#include <TrustedTime.h>
#include <common/FsApiConstants.h>

#include <algorithm>
#include <ctime>
#include <mutex>

namespace {

std::mutex passagesMutex;

using LineFn = bool (*)(const char* line, size_t len, void* ctx);

// Call fn for every complete line. A trailing partial line (power cut during
// an append) is skipped and reported through hasPartialTail.
bool forEachLine(LineFn fn, void* ctx, bool* hasPartialTail = nullptr) {
  if (hasPartialTail) *hasPartialTail = false;
  HalFile file;
  if (!Storage.openFileForRead("PSG", SavedPassages::FILE_PATH, file)) return !Storage.exists(SavedPassages::FILE_PATH);
  // Heap while reading only: a passage line is up to ~900 bytes, too big for
  // the caller's stack and not worth holding in DRAM between visits.
  constexpr size_t CHUNK_BYTES = 256;
  constexpr size_t LINE_BYTES = savedpassages::MAX_LINE_BYTES;
  auto buffer = makeUniqueNoThrow<uint8_t[]>(CHUNK_BYTES + LINE_BYTES);
  if (!buffer) {
    LOG_ERR("PSG", "OOM: read buffer");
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
      } else if (lineLen < LINE_BYTES) {
        line[lineLen++] = c;
      }
    }
  }
  if (hasPartialTail && keepGoing) *hasPartialTail = lineLen > 0;
  const bool closed = file.close();
  if (!ok || !closed) LOG_ERR("PSG", "Read failed: %s", SavedPassages::FILE_PATH);
  return ok && closed;
}

// Rewrite keeping valid lines, minus the one numbered `dropLine` among them
// (SIZE_MAX keeps all, which just discards a partial tail).
struct RewriteCtx {
  HalFile* out;
  size_t dropLine;
  size_t index;
  bool ok;
};

bool copyLine(const char* line, size_t len, void* p) {
  auto* ctx = static_cast<RewriteCtx*>(p);
  savedpassages::Entry e;
  if (!savedpassages::parseLine(line, len, e)) return true;
  if (ctx->index++ == ctx->dropLine) return true;
  if (ctx->out->write(line, len) != len || ctx->out->write("\n", 1) != 1) {
    ctx->ok = false;
    return false;
  }
  return true;
}

bool rewriteWithout(size_t dropLine) {
  const std::string path = SavedPassages::FILE_PATH;
  const std::string tempPath = path + ".tmp";
  HalFile out;
  if (!Storage.openFileForWrite("PSG", tempPath.c_str(), out)) return false;
  RewriteCtx ctx{&out, dropLine, 0, true};
  const bool read = forEachLine(&copyLine, &ctx);
  const bool synced = ctx.ok && out.sync();
  const bool closed = out.close();
  if (!read || !ctx.ok || !synced || !closed || !OwnedFileSwap::publish(path, tempPath)) {
    LOG_ERR("PSG", "Failed to rewrite %s", path.c_str());
    Storage.remove(tempPath.c_str());
    return false;
  }
  return true;
}

struct ScanCtx {
  // Mode 1: collect previews of the newest entries.
  std::vector<savedpassages::Entry>* previews = nullptr;
  // Mode 2: find a duplicate, or fetch one entry by line index.
  const savedpassages::Entry* match = nullptr;
  size_t wantIndex = SIZE_MAX;
  savedpassages::Entry* found = nullptr;
  bool matched = false;
  size_t total = 0;
};

bool scanLine(const char* line, size_t len, void* p) {
  auto* ctx = static_cast<ScanCtx*>(p);
  savedpassages::Entry e;
  if (!savedpassages::parseLine(line, len, e)) return true;
  const size_t index = ctx->total++;
  if (ctx->match && e.path == ctx->match->path && e.text == ctx->match->text) {
    ctx->matched = true;
    return false;
  }
  if (ctx->found && index == ctx->wantIndex) {
    *ctx->found = std::move(e);
    ctx->matched = true;
    return false;
  }
  if (ctx->previews) {
    if (e.text.size() > SavedPassages::PREVIEW_BYTES) {
      size_t cut = SavedPassages::PREVIEW_BYTES;
      while (cut > 0 && (static_cast<unsigned char>(e.text[cut]) & 0xC0) == 0x80) --cut;
      e.text.resize(cut);
      e.text += "...";
    }
    e.path.clear();  // not shown in the list; re-read with get()
    e.path.shrink_to_fit();
    if (ctx->previews->size() == SavedPassages::MAX_VISIBLE_ENTRIES) ctx->previews->erase(ctx->previews->begin());
    ctx->previews->push_back(std::move(e));
  }
  return true;
}

size_t countLocked() {
  ScanCtx ctx;
  forEachLine(&scanLine, &ctx);
  return ctx.total;
}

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

bool SavedPassages::add(savedpassages::Entry entry) {
  std::lock_guard<std::mutex> lock(passagesMutex);
  entry.date = todayIso();
  const std::string line = savedpassages::formatLine(entry);
  if (line.empty()) return false;
  if (!OwnedFileSwap::recover(FILE_PATH)) return false;

  // Compare in the stored (cleaned-up) form.
  savedpassages::Entry stored;
  if (!savedpassages::parseLine(line.c_str(), line.size() - 1, stored)) return false;
  ScanCtx dup;
  dup.match = &stored;
  bool partial = false;
  forEachLine(&scanLine, &dup, &partial);
  if (dup.matched) return true;
  if (partial && !rewriteWithout(SIZE_MAX)) return false;

  Storage.ensureDirectoryExists("/.crosspoint");
  HalFile file = Storage.open(FILE_PATH, O_WRONLY | O_CREAT | O_AT_END);
  if (!file) {
    LOG_ERR("PSG", "Failed to open for append: %s", FILE_PATH);
    return false;
  }
  const bool ok = file.write(line.data(), line.size()) == line.size();
  const bool synced = ok && file.sync();
  const bool closed = file.close();
  if (!ok || !synced || !closed) LOG_ERR("PSG", "Failed to append: %s", FILE_PATH);
  return ok && synced && closed;
}

std::vector<savedpassages::Entry> SavedPassages::loadRecent(size_t* totalCount) {
  std::vector<savedpassages::Entry> entries;
  entries.reserve(MAX_VISIBLE_ENTRIES);
  std::lock_guard<std::mutex> lock(passagesMutex);
  ScanCtx ctx;
  ctx.previews = &entries;
  if (OwnedFileSwap::recover(FILE_PATH)) forEachLine(&scanLine, &ctx);
  std::reverse(entries.begin(), entries.end());
  if (totalCount) *totalCount = ctx.total;
  return entries;
}

bool SavedPassages::get(const size_t indexFromNewest, savedpassages::Entry& out) {
  std::lock_guard<std::mutex> lock(passagesMutex);
  if (!OwnedFileSwap::recover(FILE_PATH)) return false;
  const size_t total = countLocked();
  if (indexFromNewest >= total) return false;
  ScanCtx ctx;
  ctx.found = &out;
  ctx.wantIndex = total - 1 - indexFromNewest;
  forEachLine(&scanLine, &ctx);
  return ctx.matched;
}

bool SavedPassages::removeAt(const size_t indexFromNewest) {
  std::lock_guard<std::mutex> lock(passagesMutex);
  if (!OwnedFileSwap::recover(FILE_PATH)) return false;
  const size_t total = countLocked();
  if (indexFromNewest >= total) return false;
  return rewriteWithout(total - 1 - indexFromNewest);
}

size_t SavedPassages::count() {
  std::lock_guard<std::mutex> lock(passagesMutex);
  if (!OwnedFileSwap::recover(FILE_PATH)) return 0;
  return countLocked();
}
