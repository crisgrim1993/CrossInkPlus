#pragma once

#include <string>
#include <vector>

// Files EPUB books into /Books/<Author>/ folders by their first author.
//
// An existing author folder is reused whenever its name matches the author
// in any spelling ("Wiseman, John" goes into "John Wiseman"); otherwise a
// folder is created. Books move with BookMoveUtils, so reading progress,
// bookmarks, recents and favourites follow them. A book with several authors
// is filed once, under the first; the Library lists it under each author.
namespace BookSorter {

constexpr const char* BOOKS_ROOT = "/Books";

enum class Status { Moved, AlreadySorted, NotSortable, NoAuthor, Failed };

struct Result {
  Status status = Status::Failed;
  std::string newPath;  // where the book is now (unchanged unless Moved)
  std::string folder;   // author folder name, e.g. "John Wiseman"
  std::string title;    // book title from its metadata
};

// Remembers the author folders under BOOKS_ROOT so a long run (the one-time
// tidy) lists the directory once instead of once per book. Each entry costs a
// short string, so even hundreds of authors stay within a few KB.
class Session {
 public:
  // dropDuplicate: if the author folder already holds an identical file of
  // the same name, delete `path` and report the existing copy (for uploads,
  // where a resend would otherwise leave "Title (2).epub"). The tidy leaves
  // files it did not create alone, so it passes false.
  Result sortBook(const std::string& path, bool dropDuplicate = false);

 private:
  bool loaded = false;
  struct Folder {
    std::string key;   // authornames::matchKey
    std::string name;  // name on the card
  };
  std::vector<Folder> folders;
  void loadFolders();
  const std::string* findFolder(const std::string& key) const;
};

// Sort one freshly uploaded book with a fresh session; a resent copy of a
// book that is already filed is dropped in favour of the filed one.
inline Result sortUploadedBook(const std::string& path) {
  Session session;
  return session.sortBook(path, /*dropDuplicate=*/true);
}

// Uploads into these folders are sorted automatically; a book sent into any
// other folder was put there on purpose and is left alone.
bool isTopLevelFolder(const std::string& folderPath);

}  // namespace BookSorter
