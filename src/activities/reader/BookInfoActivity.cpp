#include "BookInfoActivity.h"

#include <Bitmap.h>
#include <Epub.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cctype>

#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "activities/home/RecentBookProgress.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace {
constexpr int kMargin = 24;
constexpr int kCoverW = 96;
constexpr int kCoverH = 144;
constexpr int kBodyFont = UI_12_FONT_ID;
constexpr int kSmallFont = UI_10_FONT_ID;
constexpr int kMaxBodyLines = 400;  // ~4 KB of blurb never needs more

int bodyLineHeight(const GfxRenderer& renderer) { return renderer.getLineHeight(kBodyFont) + 4; }
}  // namespace

BookInfoActivity::BookInfoActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string bookPath,
                                   std::shared_ptr<Epub> openBook)
    : Activity("BookInfo", renderer, mappedInput), bookPath(std::move(bookPath)), openBook(std::move(openBook)) {}

void BookInfoActivity::onEnter() {
  Activity::onEnter();
  std::unique_ptr<Epub> owned;
  Epub* epub = openBook.get();
  if (!epub) {
    owned = makeUniqueNoThrow<Epub>(bookPath, "/.crosspoint");
    epub = owned.get();
  }
  laidOut = false;
  page = 0;
  if (!epub) {
    LOG_ERR("INFO", "OOM: Epub for %s", bookPath.c_str());
    title = bookPath.substr(bookPath.find_last_of('/') + 1);
    requestUpdate();
    return;
  }
  Epub::BookDetails details;
  if (!epub->loadDetails(details)) {
    LOG_ERR("INFO", "Could not read details: %s", bookPath.c_str());
  }
  title = details.title.empty() ? bookPath.substr(bookPath.find_last_of('/') + 1) : std::move(details.title);
  author = std::move(details.author);
  if (!details.series.empty()) {
    seriesLine = details.series;
    if (!details.seriesIndex.empty()) seriesLine += " #" + details.seriesIndex;
  }
  std::string language = details.language.substr(0, details.language.find('-'));
  for (auto& c : language) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  RecentBook book;
  book.path = bookPath;
  const float percent = RecentBookProgress::loadCachedEpubPercent(book);
  metaLine = language;
  if (RecentBookProgress::hasPercent(percent)) {
    char read[48];
    snprintf(read, sizeof(read), tr(STR_ABOUT_BOOK_READ_FORMAT), RecentBookProgress::formatPercent(percent).c_str());
    if (!metaLine.empty()) metaLine += "  \xC2\xB7  ";  // middle dot
    metaLine += read;
  }
  description = std::move(details.description);

  // A cover is shown only if one was already made for this book (Home or
  // a previous open); this screen never decodes the EPUB's cover image.
  for (const std::string& candidate : {epub->getThumbBmpPath(), epub->getCoverBmpPath()}) {
    if (!candidate.empty() && Storage.exists(candidate.c_str())) {
      coverPath = candidate;
      break;
    }
  }
  requestUpdate();
}

void BookInfoActivity::onExit() {
  openBook.reset();
  lines.clear();
  lines.shrink_to_fit();
  description.clear();
  description.shrink_to_fit();
  Activity::onExit();
}

void BookInfoActivity::close() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void BookInfoActivity::loop() {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (TouchHeaderBackButton::wasTapped(mappedInput, header) ||
      mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    close();
    return;
  }
  int tx = 0;
  int ty = 0;
  const bool tapped = mappedInput.wasScreenTapped(tx, ty);
  const bool next = mappedInput.wasReleased(MappedInputManager::Button::Down) ||
                    mappedInput.wasReleased(MappedInputManager::Button::Right) ||
                    mappedInput.wasReleased(MappedInputManager::Button::PageForward) ||
                    (tapped && tx >= safe.x + safe.width / 2);
  const bool prev = mappedInput.wasReleased(MappedInputManager::Button::Up) ||
                    mappedInput.wasReleased(MappedInputManager::Button::Left) ||
                    mappedInput.wasReleased(MappedInputManager::Button::PageBack) ||
                    (tapped && tx < safe.x + safe.width / 2);
  if (next && page + 1 < pageCount) {
    ++page;
    requestUpdate();
  } else if (prev && page > 0) {
    --page;
    requestUpdate();
  }
}

// Wraps the blurb once, paragraph by paragraph (wrappedText treats '\n' as a
// space), and works out how many lines fit on the first page (below the
// title block) and on the following ones.
void BookInfoActivity::layout() {
  laidOut = true;
  lines.clear();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int width = safe.width - 2 * kMargin;
  size_t start = 0;
  while (start <= description.size() && static_cast<int>(lines.size()) < kMaxBodyLines) {
    size_t end = description.find('\n', start);
    if (end == std::string::npos) end = description.size();
    const std::string paragraph = description.substr(start, end - start);
    if (!paragraph.empty()) {
      if (!lines.empty()) lines.emplace_back();
      for (auto& line : renderer.wrappedText(kBodyFont, paragraph.c_str(), width, kMaxBodyLines)) {
        lines.push_back(std::move(line));
      }
    }
    if (end == description.size()) break;
    start = end + 1;
  }
  description.clear();
  description.shrink_to_fit();
}

void BookInfoActivity::render(RenderLock&&) {
  if (!laidOut) layout();
  renderer.clearScreen();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (mappedInput.hasTouchHardware()) {
    auto uiTarget = makeUiTarget(renderer);
    TouchHeaderBackButton::draw(renderer, uiTarget, header, tr(STR_ABOUT_BOOK), true);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_ABOUT_BOOK), nullptr, true);
  }

  const int left = safe.x + kMargin;
  const int width = safe.width - 2 * kMargin;
  const int top = header.y + header.height + 20;
  const int smallLine = renderer.getLineHeight(kSmallFont);
  const int bodyLine = bodyLineHeight(renderer);
  const int bottom = safe.y + safe.height - smallLine - 8;  // room for the page count

  // Title block (first page only): cover on the left when there is one.
  int bodyTop = top;
  {
    const bool hasCover = !coverPath.empty();
    const int textX = hasCover ? left + kCoverW + 16 : left;
    const int textW = left + width - textX;
    int y = top;
    for (const auto& line : renderer.wrappedText(kBodyFont, title.c_str(), textW, 3, EpdFontFamily::BOLD)) {
      if (page == 0) renderer.drawText(kBodyFont, textX, y, line.c_str(), true, EpdFontFamily::BOLD);
      y += bodyLine;
    }
    for (const std::string* text : {&author, &seriesLine, &metaLine}) {
      if (text->empty()) continue;
      for (const auto& line : renderer.wrappedText(kSmallFont, text->c_str(), textW, 2)) {
        if (page == 0) renderer.drawText(kSmallFont, textX, y, line.c_str());
        y += smallLine;
      }
    }
    int blockBottom = y;
    if (hasCover) {
      if (page == 0) {
        FsFile file;
        if (Storage.openFileForRead("INFO", coverPath, file)) {
          Bitmap bitmap(file);
          if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
            // Fill the box, trimming whichever side of the cover is too long.
            const float srcRatio = static_cast<float>(bitmap.getWidth()) / static_cast<float>(bitmap.getHeight());
            const float dstRatio = static_cast<float>(kCoverW) / static_cast<float>(kCoverH);
            const float cropX = srcRatio > dstRatio ? 1.0f - dstRatio / srcRatio : 0.0f;
            const float cropY = srcRatio < dstRatio ? 1.0f - srcRatio / dstRatio : 0.0f;
            renderer.drawBitmap(bitmap, left, top, kCoverW, kCoverH, cropX, cropY);
            renderer.drawRect(left, top, kCoverW, kCoverH);
          } else {
            LOG_ERR("INFO", "Cover unreadable: %s", coverPath.c_str());
          }
          file.close();
        }
      }
      blockBottom = std::max(blockBottom, top + kCoverH);
    }
    bodyTop = blockBottom + 16;
    if (page == 0) renderer.drawLine(left, bodyTop - 8, left + width, bodyTop - 8);
  }

  firstPageLines = std::max(1, (bottom - bodyTop) / bodyLine);
  otherPageLines = std::max(1, (bottom - top) / bodyLine);
  const int total = static_cast<int>(lines.size());
  pageCount = total <= firstPageLines ? 1 : 1 + (total - firstPageLines + otherPageLines - 1) / otherPageLines;
  if (page >= pageCount) page = pageCount - 1;

  if (lines.empty()) {
    const auto empty = renderer.wrappedText(kSmallFont, tr(STR_ABOUT_BOOK_NO_DESCRIPTION), width, 3);
    int y = bodyTop + 8;
    for (const auto& line : empty) {
      renderer.drawText(kSmallFont, left, y, line.c_str());
      y += smallLine;
    }
  } else {
    const int first = page == 0 ? 0 : firstPageLines + (page - 1) * otherPageLines;
    const int count = page == 0 ? firstPageLines : otherPageLines;
    int y = page == 0 ? bodyTop : top;
    for (int i = first; i < std::min(total, first + count); ++i) {
      if (lines[i].empty()) {
        if (i == first) continue;  // no paragraph gap at the top of a page
      } else {
        renderer.drawText(kBodyFont, left, y, lines[i].c_str());
      }
      y += bodyLine;
    }
  }

  if (pageCount > 1) {
    char count[16];
    snprintf(count, sizeof(count), "%d/%d", page + 1, pageCount);
    const int w = renderer.getTextWidth(kSmallFont, count);
    renderer.drawText(kSmallFont, left + width - w, safe.y + safe.height - smallLine, count);
  }

  const bool more = page + 1 < pageCount;
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", page > 0 ? tr(STR_DIR_UP) : "",
                                            more ? tr(STR_DIR_DOWN) : "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer();
}
