#include "BookSorter.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstring>

#include "AuthorNames.h"
#include "BookMoveUtils.h"

namespace BookSorter {

namespace {

std::string parentOf(const std::string& path) {
  const size_t slash = path.find_last_of('/');
  return slash == std::string::npos || slash == 0 ? std::string("/") : path.substr(0, slash);
}

std::string fileNameOf(const std::string& path) {
  const size_t slash = path.find_last_of('/');
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

// True when two files hold the same book: equal size, and equal first and last
// 4 KB. An EPUB is a ZIP whose last bytes are its central directory, which
// lists every entry's CRC, so matching tails mean matching contents in
// practice without reading megabytes from the SD card.
bool sameBookFile(const std::string& a, const std::string& b) {
  HalFile fa;
  HalFile fb;
  if (!Storage.openFileForRead("SORT", a.c_str(), fa)) return false;
  if (!Storage.openFileForRead("SORT", b.c_str(), fb)) {
    fa.close();
    return false;
  }
  const size_t size = fa.fileSize();
  bool same = size > 0 && size == fb.fileSize();
  // Heap while comparing, not static (that would hold 1 KB of DRAM for good) and
  // not stack (2 x 512 bytes is over the stack guideline).
  constexpr size_t BUF_BYTES = 512;
  auto buffer = makeUniqueNoThrow<uint8_t[]>(2 * BUF_BYTES);
  if (!buffer) {
    LOG_ERR("SORT", "OOM: compare buffer");
    fa.close();
    fb.close();
    return false;
  }
  uint8_t* bufA = buffer.get();
  uint8_t* bufB = buffer.get() + BUF_BYTES;
  constexpr size_t EDGE = 4096;
  const auto compareFrom = [&](const size_t start, size_t len) {
    if (!fa.seek(start) || !fb.seek(start)) return false;
    while (len > 0) {
      const size_t n = len < BUF_BYTES ? len : BUF_BYTES;
      if (fa.read(bufA, n) != static_cast<int>(n) || fb.read(bufB, n) != static_cast<int>(n)) return false;
      if (memcmp(bufA, bufB, n) != 0) return false;
      len -= n;
    }
    return true;
  };
  if (same) same = compareFrom(0, size < EDGE ? size : EDGE);
  if (same && size > EDGE)
    same = compareFrom(size > 2 * EDGE ? size - EDGE : EDGE, size > 2 * EDGE ? EDGE : size - EDGE);
  fa.close();
  fb.close();
  return same;
}

// "book.epub" -> "book (2).epub" ... until a free name is found.
bool freeDestination(const std::string& dir, const std::string& fileName, std::string& out) {
  out = dir + "/" + fileName;
  if (!Storage.exists(out.c_str())) return true;
  const size_t dot = fileName.rfind('.');
  const std::string stem = dot == std::string::npos ? fileName : fileName.substr(0, dot);
  const std::string ext = dot == std::string::npos ? std::string() : fileName.substr(dot);
  for (int n = 2; n <= 20; ++n) {
    out = dir + "/" + stem + " (" + std::to_string(n) + ")" + ext;
    if (!Storage.exists(out.c_str())) return true;
  }
  return false;
}

}  // namespace

bool isTopLevelFolder(const std::string& folderPath) {
  std::string p = folderPath;
  while (p.size() > 1 && p.back() == '/') p.pop_back();
  return p.empty() || p == "/" || p == BOOKS_ROOT;
}

void Session::loadFolders() {
  loaded = true;
  folders.clear();
  HalFile dir = Storage.open(BOOKS_ROOT);
  if (!dir || !dir.isDirectory()) return;
  char name[128];
  for (HalFile entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    if (entry.isDirectory() && entry.getName(name, sizeof(name)) > 0 && name[0] != '.') {
      folders.push_back({authornames::matchKey(name), name});
    }
    entry.close();
  }
  dir.close();
}

const std::string* Session::findFolder(const std::string& key) const {
  for (const auto& f : folders) {
    if (f.key == key) return &f.name;
  }
  return nullptr;
}

Result Session::sortBook(const std::string& path, const bool dropDuplicate) {
  Result result;
  result.newPath = path;
  // Only EPUBs carry reliable author metadata; other formats stay put.
  if (!FsHelpers::hasEpubExtension(path)) {
    result.status = Status::NotSortable;
    return result;
  }

  std::string title;
  std::string author;
  std::vector<std::string> authors;
  {
    Epub epub(path, "/.crosspoint");
    if (!epub.loadMetadata(title, author, /*allowCachedMetadata=*/false, nullptr, nullptr, nullptr, &authors)) {
      LOG_ERR("SORT", "Cannot read metadata: %s", path.c_str());
      result.status = Status::NoAuthor;
      return result;
    }
  }
  result.title = title;
  const std::string primary = authors.empty() ? author : authors.front();
  const std::string display = authornames::displayName(primary);
  const std::string key = authornames::matchKey(display);
  std::string folder = authornames::folderName(display);
  if (key.empty() || folder.empty()) {
    result.status = Status::NoAuthor;
    return result;
  }

  if (!loaded) loadFolders();
  if (const std::string* existing = findFolder(key)) folder = *existing;
  result.folder = folder;

  const std::string destDir = std::string(BOOKS_ROOT) + "/" + folder;
  if (parentOf(path) == destDir) {
    result.status = Status::AlreadySorted;
    return result;
  }
  if (!Storage.exists(destDir.c_str())) {
    if (!Storage.mkdir(destDir.c_str(), true)) {
      LOG_ERR("SORT", "Cannot create %s", destDir.c_str());
      result.status = Status::Failed;
      return result;
    }
    folders.push_back({key, folder});
  }

  // The same book sent again (a retried phone upload): keep the filed copy,
  // which holds the reading progress, instead of adding "Title (2).epub".
  const std::string existing = destDir + "/" + fileNameOf(path);
  if (dropDuplicate && Storage.exists(existing.c_str()) && sameBookFile(path, existing)) {
    if (!Storage.remove(path.c_str())) {
      LOG_ERR("SORT", "Cannot remove duplicate upload %s", path.c_str());
    } else {
      LOG_INF("SORT", "Already have %s; removed the new copy", existing.c_str());
      result.newPath = existing;
      result.status = Status::AlreadySorted;
      return result;
    }
  }

  std::string dest;
  if (!freeDestination(destDir, fileNameOf(path), dest)) {
    LOG_ERR("SORT", "No free name in %s for %s", destDir.c_str(), path.c_str());
    result.status = Status::Failed;
    return result;
  }
  const auto moved = BookMoveUtils::renameFilePreservingBookState(path, dest);
  if (moved != BookMoveUtils::RenameMigrationResult::Success &&
      moved != BookMoveUtils::RenameMigrationResult::KeepRenamed) {
    LOG_ERR("SORT", "Cannot move %s -> %s", path.c_str(), dest.c_str());
    result.status = Status::Failed;
    return result;
  }
  result.newPath = dest;
  result.status = Status::Moved;
  LOG_INF("SORT", "Filed %s under %s", dest.c_str(), folder.c_str());
  return result;
}

}  // namespace BookSorter
