#include "Favourites.h"

#include <HalStorage.h>
#include <LibraryFormat.h>
#include <Logging.h>
#include <Memory.h>
#include <OwnedFileSwap.h>
#include <common/FsApiConstants.h>

#include <algorithm>
#include <mutex>

namespace {

std::mutex favouritesMutex;
std::vector<uint64_t> cachedHashes;
bool loaded = false;

uint64_t hashOf(const std::string& path) { return library::clixPathHash(path.data(), path.size()); }

// Longest path accepted from the file; SdFat paths are far shorter.
constexpr size_t MAX_PATH_BYTES = 512;

using LineFn = void (*)(const char* line, size_t len, void* ctx);

// Calls fn for each non-empty line, including a final line with no newline
// (the file may have been edited on a computer). Returns false on read error.
bool forEachLine(LineFn fn, void* ctx) {
  HalFile file;
  if (!Storage.openFileForRead("FAV", Favourites::FILE_PATH, file)) return !Storage.exists(Favourites::FILE_PATH);
  // Heap while reading, not static: a static buffer would hold DRAM for good, and
  // TLS downloads (Plugin Hub) need every free byte. The stack is too small for it.
  constexpr size_t CHUNK_BYTES = 128;
  auto buffer = makeUniqueNoThrow<uint8_t[]>(CHUNK_BYTES + MAX_PATH_BYTES);
  if (!buffer) {
    LOG_ERR("FAV", "OOM: read buffer");
    file.close();
    return false;
  }
  uint8_t* chunk = buffer.get();
  char* line = reinterpret_cast<char*>(buffer.get() + CHUNK_BYTES);
  size_t len = 0;
  bool ok = true;
  for (;;) {
    const int n = file.read(chunk, CHUNK_BYTES);
    if (n < 0) {
      ok = false;
      break;
    }
    if (n == 0) break;
    for (int i = 0; i < n; ++i) {
      const char c = static_cast<char>(chunk[i]);
      if (c == '\n') {
        if (len > 0 && line[len - 1] == '\r') --len;
        if (len > 0) fn(line, len, ctx);
        len = 0;
      } else if (len < MAX_PATH_BYTES) {
        line[len++] = c;
      }
    }
  }
  if (ok && len > 0) fn(line, len, ctx);
  const bool closed = file.close();
  if (!ok || !closed) LOG_ERR("FAV", "Read failed: %s", Favourites::FILE_PATH);
  return ok && closed;
}

void loadLocked() {
  if (loaded) return;
  loaded = true;
  cachedHashes.clear();
  if (!OwnedFileSwap::recover(Favourites::FILE_PATH)) return;
  forEachLine([](const char* line, size_t len, void*) { cachedHashes.push_back(library::clixPathHash(line, len)); },
              nullptr);
  std::sort(cachedHashes.begin(), cachedHashes.end());
  cachedHashes.erase(std::unique(cachedHashes.begin(), cachedHashes.end()), cachedHashes.end());
}

// True when the file exists, is non-empty and does not end in '\n' (it was
// edited on a computer). Opened and closed before any writer: SdFat allows
// only one open handle per file on hardware.
bool lacksFinalNewline() {
  HalFile probe;
  if (!Storage.openFileForRead("FAV", Favourites::FILE_PATH, probe)) return false;
  const size_t size = probe.fileSize();
  bool lacks = false;
  if (size > 0 && probe.seek(size - 1)) lacks = probe.read() != '\n';
  probe.close();
  return lacks;
}

bool appendLocked(const std::string& path) {
  Storage.ensureDirectoryExists("/.crosspoint");
  const bool needNewline = lacksFinalNewline();
  HalFile file = Storage.open(Favourites::FILE_PATH, O_WRONLY | O_CREAT | O_AT_END);
  if (!file) {
    LOG_ERR("FAV", "Cannot open for append: %s", Favourites::FILE_PATH);
    return false;
  }
  bool ok = !needNewline || file.write("\n", 1) == 1;
  ok = ok && file.write(path.data(), path.size()) == path.size() && file.write("\n", 1) == 1;
  const bool synced = ok && file.sync();
  const bool closed = file.close();
  if (!ok || !synced || !closed) LOG_ERR("FAV", "Cannot append: %s", Favourites::FILE_PATH);
  return ok && synced && closed;
}

struct RewriteCtx {
  HalFile* out;
  uint64_t dropHash;
  const std::string* replacement;  // written in place of the dropped line, if set
  bool ok;
};

bool rewriteLocked(const uint64_t dropHash, const std::string* replacement) {
  const std::string path = Favourites::FILE_PATH;
  const std::string tempPath = path + ".tmp";
  HalFile out;
  if (!Storage.openFileForWrite("FAV", tempPath.c_str(), out)) return false;
  RewriteCtx ctx{&out, dropHash, replacement, true};
  const bool read = forEachLine(
      [](const char* line, size_t len, void* p) {
        auto* c = static_cast<RewriteCtx*>(p);
        if (!c->ok) return;
        if (library::clixPathHash(line, len) == c->dropHash) {
          if (!c->replacement) return;
          line = c->replacement->data();
          len = c->replacement->size();
        }
        if (c->out->write(line, len) != len || c->out->write("\n", 1) != 1) c->ok = false;
      },
      &ctx);
  const bool synced = ctx.ok && out.sync();
  const bool closed = out.close();
  if (!read || !ctx.ok || !synced || !closed || !OwnedFileSwap::publish(path, tempPath)) {
    LOG_ERR("FAV", "Cannot rewrite %s", path.c_str());
    Storage.remove(tempPath.c_str());
    return false;
  }
  return true;
}

}  // namespace

bool Favourites::containsHash(const uint64_t pathHash) {
  std::lock_guard<std::mutex> lock(favouritesMutex);
  loadLocked();
  return std::binary_search(cachedHashes.begin(), cachedHashes.end(), pathHash);
}

bool Favourites::contains(const std::string& fullPath) { return containsHash(hashOf(fullPath)); }

bool Favourites::renamePath(const std::string& oldPath, const std::string& newPath) {
  const uint64_t oldHash = hashOf(oldPath);
  const uint64_t newHash = hashOf(newPath);
  std::lock_guard<std::mutex> lock(favouritesMutex);
  loadLocked();
  const auto it = std::lower_bound(cachedHashes.begin(), cachedHashes.end(), oldHash);
  if (it == cachedHashes.end() || *it != oldHash) return true;
  if (!rewriteLocked(oldHash, &newPath)) return false;
  cachedHashes.erase(it);
  cachedHashes.insert(std::lower_bound(cachedHashes.begin(), cachedHashes.end(), newHash), newHash);
  return true;
}

bool Favourites::toggle(const std::string& fullPath) {
  if (fullPath.empty()) return false;
  const uint64_t hash = hashOf(fullPath);
  std::lock_guard<std::mutex> lock(favouritesMutex);
  loadLocked();
  const auto it = std::lower_bound(cachedHashes.begin(), cachedHashes.end(), hash);
  const bool isFavourite = it != cachedHashes.end() && *it == hash;
  if (isFavourite) {
    if (!rewriteLocked(hash, nullptr)) return true;
    cachedHashes.erase(it);
    return false;
  }
  if (!appendLocked(fullPath)) return false;
  cachedHashes.insert(it, hash);
  return true;
}
