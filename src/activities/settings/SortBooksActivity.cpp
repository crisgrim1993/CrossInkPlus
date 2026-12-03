#include "SortBooksActivity.h"

#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "MappedInputManager.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {

constexpr char READ_FOLDER_NAME[] = "Read";  // BookMoveUtils' /Read

std::string joinPath(const std::string& dir, const char* name) {
  return dir == "/" ? std::string("/") + name : dir + "/" + name;
}

}  // namespace

void SortBooksActivity::onEnter() {
  Activity::onEnter();
  state = State::Warning;
  requestUpdate();
}

void SortBooksActivity::onExit() {
  // Release the walk state; a run left mid-way simply stops.
  std::vector<std::string>().swap(dirs);
  std::vector<std::string>().swap(pending);
  std::vector<std::string>().swap(keep);
  Activity::onExit();
}

void SortBooksActivity::start() {
  dirs.assign(1, "/");
  currentDir.clear();
  pending.clear();
  keep.clear();
  checked = moved = alreadySorted = skipped = failed = 0;
  stopped = false;
  lastTitle.clear();
  state = State::Running;
  lastRedraw = millis();
  requestUpdate();
}

// Lists currentDir: queues subfolders (first scan only) and collects up to
// MAX_BATCH EPUB names not already in `keep`. Returns false if the folder
// cannot be opened.
bool SortBooksActivity::scanCurrentDir() {
  HalFile dir = Storage.open(currentDir.c_str());
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    return false;
  }
  currentDirTruncated = false;
  char name[256];
  for (HalFile entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    const size_t len = entry.getName(name, sizeof(name));
    const bool isDir = entry.isDirectory();
    entry.close();
    // Hidden entries include /.crosspoint (caches, settings), never touched.
    if (len == 0 || name[0] == '.') continue;
    if (isDir) {
      // /Read holds finished books ("Move finished books to Read"); filing
      // them by author would undo that setting.
      if (currentDir == "/" && strcasecmp(name, READ_FOLDER_NAME) == 0) continue;
      if (!currentDirScanned) dirs.push_back(joinPath(currentDir, name));
      continue;
    }
    if (!FsHelpers::hasEpubExtension(std::string_view(name, len))) continue;
    if (std::find(keep.begin(), keep.end(), name) != keep.end()) continue;
    if (pending.size() >= MAX_BATCH) {
      currentDirTruncated = true;
      continue;
    }
    pending.emplace_back(name);
  }
  dir.close();
  currentDirScanned = true;
  return true;
}

// One unit of work per call: sort a book, or move on to the next folder.
void SortBooksActivity::step() {
  if (!pending.empty()) {
    const std::string name = std::move(pending.back());
    pending.pop_back();
    const auto result = session.sortBook(joinPath(currentDir, name.c_str()));
    ++checked;
    if (!result.title.empty()) lastTitle = result.title;
    switch (result.status) {
      case BookSorter::Status::Moved:
        ++moved;
        return;  // gone from this folder, no need to remember it
      case BookSorter::Status::AlreadySorted:
        ++alreadySorted;
        break;
      case BookSorter::Status::NotSortable:
      case BookSorter::Status::NoAuthor:
        ++skipped;
        break;
      case BookSorter::Status::Failed:
        ++failed;
        break;
    }
    keep.push_back(name);
    return;
  }
  // Batch done: rescan the same folder if it had more books than one batch.
  if (!currentDir.empty() && currentDirTruncated) {
    if (!scanCurrentDir()) currentDirTruncated = false;
    return;
  }
  if (dirs.empty()) {
    finishRun();
    return;
  }
  currentDir = std::move(dirs.back());
  dirs.pop_back();
  currentDirScanned = false;
  keep.clear();
  if (!scanCurrentDir()) LOG_ERR("SORT", "Cannot open folder %s", currentDir.c_str());
}

void SortBooksActivity::finishRun() {
  // Paths changed: make Library rebuild its index on the next visit.
  if (moved > 0) library::invalidateLibraryIndex();
  LOG_INF("SORT", "Sort My Books: %d moved, %d already sorted, %d skipped, %d failed%s", moved, alreadySorted, skipped,
          failed, stopped ? " (stopped)" : "");
  std::vector<std::string>().swap(dirs);
  std::vector<std::string>().swap(pending);
  std::vector<std::string>().swap(keep);
  state = State::Done;
  requestUpdate();
}

void SortBooksActivity::loop() {
  if (state == State::Warning) {
    if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
        mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) start();
    return;
  }
  if (state == State::Running) {
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      stopped = true;
      finishRun();
      return;
    }
    step();
    if (state == State::Running && millis() - lastRedraw >= PROGRESS_REDRAW_MS) {
      lastRedraw = millis();
      requestUpdate();
    }
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasPressed(MappedInputManager::Button::Back) || mappedInput.wasScreenTapped(x, y) ||
      TouchHeaderBackButton::wasTapped(mappedInput, renderer)) {
    finish();
  }
}

void SortBooksActivity::render(RenderLock&&) {
  const auto pageHeight = renderer.getScreenHeight();
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int textW = safe.width - UITheme::getInstance().getMetrics().contentSidePadding * 2;
  renderer.clearScreen();
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, header, tr(STR_SORT_MY_BOOKS), false);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_SORT_MY_BOOKS));
  }

  char line[128];
  if (state == State::Warning) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 60, tr(STR_SORT_BOOKS_WARNING_1), true);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 30, tr(STR_SORT_BOOKS_WARNING_2), true,
                              EpdFontFamily::BOLD);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 + 10, tr(STR_SORT_BOOKS_WARNING_3), true);
    const auto labels = mappedInput.mapLabels(tr(STR_CANCEL), tr(STR_SORT_BUTTON), "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == State::Running) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 40, tr(STR_SORTING_BOOKS), true, EpdFontFamily::BOLD);
    snprintf(line, sizeof(line), tr(STR_SORT_PROGRESS_FORMAT), checked, moved);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2, line);
    if (!lastTitle.empty()) {
      const auto title = renderer.truncatedText(SMALL_FONT_ID, lastTitle.c_str(), textW);
      renderer.drawCenteredText(SMALL_FONT_ID, pageHeight / 2 + 30, title.c_str());
    }
    const auto labels = mappedInput.mapLabels(tr(STR_STOP), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 50, stopped ? tr(STR_SORT_STOPPED) : tr(STR_SORT_DONE),
                              true, EpdFontFamily::BOLD);
    snprintf(line, sizeof(line), tr(STR_SORT_MOVED_FORMAT), moved);
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight / 2 - 15, line);
    snprintf(line, sizeof(line), tr(STR_SORT_SUMMARY_FORMAT), alreadySorted, skipped, failed);
    const auto summary = renderer.truncatedText(SMALL_FONT_ID, line, textW);
    renderer.drawCenteredText(SMALL_FONT_ID, pageHeight / 2 + 15, summary.c_str());
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  renderer.displayBuffer();
}
