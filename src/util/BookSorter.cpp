#include "BookSorter.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstring>

#include "AuthorNames.h"
#include "BookMoveUtils.h"
#include "Favourites.h"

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

Result Session::sortBook(const std::string& path) {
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
  if (!Favourites::renamePath(path, dest)) LOG_ERR("SORT", "Cannot update favourite for %s", dest.c_str());
  result.newPath = dest;
  result.status = Status::Moved;
  LOG_INF("SORT", "Filed %s under %s", dest.c_str(), folder.c_str());
  return result;
}

}  // namespace BookSorter
