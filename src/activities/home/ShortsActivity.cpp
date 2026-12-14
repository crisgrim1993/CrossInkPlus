#include "ShortsActivity.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Logging.h>
#include <Memory.h>
#include <Print.h>

#include <algorithm>
#include <chrono>

#include "CrossPointState.h"
#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "util/PassageExtractor.h"
#include "util/SavedPassages.h"

namespace {
constexpr int MAX_BOOK_TRIES = 6;
constexpr int MAX_CHAPTER_TRIES = 8;
constexpr size_t MIN_CHAPTER_BYTES = 4000;
constexpr float PASSAGE_PROGRESS_LEAD = 0.02f;

// Feeds the extractor; returning a short write tells the EPUB reader to stop
// decompressing once a passage has been chosen.
class ExtractorSink final : public Print {
 public:
  explicit ExtractorSink(PassageExtractor& extractor) : extractor(extractor) {}
  size_t write(uint8_t b) override { return write(&b, 1); }
  size_t write(const uint8_t* data, size_t length) override { return extractor.feed(data, length) ? length : 0; }

 private:
  PassageExtractor& extractor;
};
}  // namespace

ShortsActivity::ShortsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("Shorts", renderer, mappedInput) {}

uint32_t ShortsActivity::nextRandom() {
  // xorshift32: unpredictability is not needed, only variety between visits.
  rngState ^= rngState << 13;
  rngState ^= rngState >> 17;
  rngState ^= rngState << 5;
  return rngState;
}

void ShortsActivity::onEnter() {
  Activity::onEnter();
  rngState = static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count()) | 1u;
  for (int i = 0; i < 4; ++i) nextRandom();
  state = State::Start;
  requestUpdate();
}

// Whole library first (the Library index), recent books if the index is not
// readable yet. Only EPUBs can supply passages.
bool ShortsActivity::pickBook(std::string& path) {
  library::LibraryIndexFile shelf;
  if (shelf.open(library::libraryIndexPath()) && shelf.bookCount() > 0) {
    const uint16_t count = shelf.bookCount();
    for (int attempt = 0; attempt < MAX_BOOK_TRIES * 3; ++attempt) {
      library::ClixRecord record;
      std::string candidate;
      if (!shelf.readRecord(static_cast<uint16_t>(nextRandom() % count), record)) continue;
      if (!shelf.readPath(record, candidate) || !FsHelpers::hasEpubExtension(candidate)) continue;
      path = std::move(candidate);
      return true;
    }
  }
  shelf.close();

  const auto& recent = RECENT_BOOKS.getBooks();
  if (recent.empty()) return false;
  for (int attempt = 0; attempt < MAX_BOOK_TRIES; ++attempt) {
    const auto& book = recent[nextRandom() % recent.size()];
    if (!FsHelpers::hasEpubExtension(book.path)) continue;
    path = book.path;
    return true;
  }
  return false;
}

bool ShortsActivity::loadPassage(const std::string& path) {
  Epub epub(path, "/.crosspoint");
  // A book never opened has no index yet: build it, as opening the book would
  // (a few seconds the first time; it is kept for later passages and reading).
  if (!epub.load(true, true, Epub::XLocationLoadMode::Skip)) {
    LOG_ERR("SHT", "Could not open %s", path.c_str());
    return false;
  }
  const int spineCount = epub.getSpineItemsCount();
  if (spineCount <= 0) return false;

  for (int attempt = 0; attempt < MAX_CHAPTER_TRIES; ++attempt) {
    const int spine = static_cast<int>(nextRandom() % static_cast<uint32_t>(spineCount));
    if (epub.isNavigationDocumentSpine(spine)) continue;
    const std::string href = epub.getSpineItem(spine).href;
    size_t size = 0;
    if (!epub.getItemSize(href, &size) || size < MIN_CHAPTER_BYTES) continue;

    // Heap, not stack: the extractor carries ~1.2 KB of fixed buffers.
    auto extractor = makeUniqueNoThrow<PassageExtractor>(nextRandom() % (size * 3 / 4));
    if (!extractor) {
      LOG_ERR("SHT", "OOM: passage extractor");
      return false;
    }
    ExtractorSink sink(*extractor);
    epub.readItemContentsToStream(href, sink, 512, /*allowEarlyStop=*/true);
    if (!extractor->found()) continue;

    passage = extractor->text();
    passageSpine = static_cast<uint16_t>(spine);
    // How far into the chapter's body the passage starts. Pulled back a little
    // so a passage that starts near the end of a page opens on that page.
    const size_t body = std::min(extractor->bodyOffset(), extractor->offset());
    const float span = static_cast<float>(size > body ? size - body : 1);
    passageProgress =
        std::clamp(static_cast<float>(extractor->offset() - body) / span - PASSAGE_PROGRESS_LEAD, 0.0f, 1.0f);
    saved = false;
    bookPath = path;
    bookTitle = epub.getTitle();
    bookAuthor = epub.getAuthor();
    return true;
  }
  LOG_INF("SHT", "No passage found in %s", path.c_str());
  return false;
}

void ShortsActivity::showAnother() {
  GUI.drawPopup(renderer, tr(STR_SHORTS_LOADING));
  for (int attempt = 0; attempt < MAX_BOOK_TRIES; ++attempt) {
    std::string path;
    if (!pickBook(path)) break;
    if (loadPassage(path)) {
      state = State::Showing;
      requestUpdate();
      return;
    }
  }
  // Keep the previous passage if we have one; otherwise say there is nothing to show.
  if (state != State::Showing) state = State::Empty;
  requestUpdate();
}

void ShortsActivity::savePassage() {
  if (state != State::Showing || saved) return;
  savedpassages::Entry entry;
  entry.spine = passageSpine;
  entry.progress = passageProgress;
  entry.path = bookPath;
  entry.title = bookTitle;
  entry.author = bookAuthor;
  entry.text = passage;
  if (SavedPassages::add(std::move(entry))) {
    saved = true;
  } else {
    GUI.drawPopup(renderer, tr(STR_SHORTS_SAVE_FAILED));
  }
  requestUpdate();
}

void ShortsActivity::jumpToPassage() {
  APP_STATE.pendingBookmarkSpine = passageSpine;
  APP_STATE.pendingBookmarkProgress = passageProgress;
  APP_STATE.pendingBookmarkParagraphIndex = UINT16_MAX;
  APP_STATE.pendingClippingIndex = UINT16_MAX;
  APP_STATE.pendingJumpKeepsPlace = true;
  APP_STATE.saveToFile();
  activityManager.goToReader(bookPath);
}

void ShortsActivity::loop() {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (TouchHeaderBackButton::wasTapped(mappedInput, header) ||
      mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    ActivityResult result;
    result.isCancelled = true;
    setResult(std::move(result));
    finish();
    return;
  }

  if (state == State::Start) {
    showAnother();
    return;
  }

  int tx = 0;
  int ty = 0;
  const bool tapped = mappedInput.wasScreenTapped(tx, ty);
  const bool openRequested = mappedInput.wasReleased(MappedInputManager::Button::Right) ||
                             (tapped && ty >= safe.y + safe.height - renderer.getLineHeight(UI_10_FONT_ID) * 3);
  if (openRequested && state == State::Showing) {
    jumpToPassage();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    savePassage();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) ||
      mappedInput.wasReleased(MappedInputManager::Button::Down) || tapped) {
    showAnother();
  }
}

void ShortsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (mappedInput.hasTouchHardware()) {
    auto uiTarget = makeUiTarget(renderer);
    TouchHeaderBackButton::draw(renderer, uiTarget, header, tr(STR_SHORTS), true);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_SHORTS), nullptr, true);
  }

  const int margin = 24;
  const int width = safe.width - 2 * margin;
  const int top = header.y + header.height + 28;
  const int bottom = safe.y + safe.height;

  if (state == State::Showing) {
    const int bodyLine = renderer.getLineHeight(UI_12_FONT_ID) + 4;
    const int smallLine = renderer.getLineHeight(UI_10_FONT_ID);
    const int attributionHeight = smallLine * 2 + 28;
    const int maxLines = std::max(1, (bottom - top - attributionHeight) / bodyLine);
    const auto lines = renderer.wrappedText(UI_12_FONT_ID, passage.c_str(), width, maxLines);
    // Centre the passage and its attribution in the page, a little above middle.
    const int blockHeight = static_cast<int>(lines.size()) * bodyLine + 16 + 12 + smallLine * 2;
    int y = top + std::max(0, (bottom - top - blockHeight) / 2 - 24);
    for (const auto& line : lines) {
      renderer.drawText(UI_12_FONT_ID, safe.x + margin, y, line.c_str());
      y += bodyLine;
    }
    y += 16;
    renderer.drawLine(safe.x + margin, y, safe.x + margin + 60, y);
    y += 12;
    const auto title = renderer.truncatedText(UI_10_FONT_ID, bookTitle.c_str(), width, EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, safe.x + margin, y, title.c_str(), true, EpdFontFamily::BOLD);
    y += smallLine;
    if (!bookAuthor.empty()) {
      const auto author = renderer.truncatedText(UI_10_FONT_ID, bookAuthor.c_str(), width);
      renderer.drawText(UI_10_FONT_ID, safe.x + margin, y, author.c_str());
    }
  } else if (state == State::Empty) {
    const auto lines = renderer.wrappedText(UI_10_FONT_ID, tr(STR_SHORTS_EMPTY), width, 6);
    int y = top + 40;
    for (const auto& line : lines) {
      renderer.drawCenteredText(UI_10_FONT_ID, y, line.c_str());
      y += renderer.getLineHeight(UI_10_FONT_ID);
    }
  }

  const bool showing = state == State::Showing;
  const char* saveLabel = !showing ? "" : (saved ? tr(STR_SHORTS_SAVED) : tr(STR_SHORTS_SAVE));
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SHORTS_ANOTHER), saveLabel,
                                            showing ? tr(STR_SHORTS_JUMP_TO) : "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer();
}
