#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "activities/Activity.h"

// "About this book": title, author, series, language, progress and the blurb
// (<dc:description>) of an EPUB, read from its package metadata on open.
// Opened from the Library's hold menu and from the reader menu. Nothing is
// cached: the details and wrapped lines live only while the screen is open.
class Epub;

class BookInfoActivity final : public Activity {
 public:
  // `openBook`: the reader's own Epub, so the file is not opened a second time
  // while the reader holds it (the SD card allows one open handle per file).
  BookInfoActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string bookPath,
                   std::shared_ptr<Epub> openBook = nullptr);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void layout();
  void close();

  std::string bookPath;
  std::shared_ptr<Epub> openBook;
  std::string title;
  std::string author;
  std::string seriesLine;
  std::string metaLine;
  std::string description;
  std::string coverPath;
  // Description wrapped to the page width; an empty string is a paragraph gap.
  std::vector<std::string> lines;
  bool laidOut = false;
  int firstPageLines = 0;
  int otherPageLines = 0;
  int page = 0;
  int pageCount = 1;
};
