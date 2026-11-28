#pragma once

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "util/BookSorter.h"

// Settings > System > Files & Cache > Sort My Books.
//
// Moves every EPUB on the card into /Books/<Author>/ (see BookSorter), one
// book per loop() call so the screen and Back stay responsive. The card is
// walked one folder at a time and at most MAX_BATCH file names are held per
// folder, so RAM use does not grow with the size of the library.
class SortBooksActivity final : public Activity {
 public:
  explicit SortBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("SortBooks", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  bool skipLoopDelay() override { return state == State::Running; }
  bool preventAutoSleep() override { return state == State::Running; }
  void render(RenderLock&&) override;

 private:
  enum class State { Warning, Running, Done };
  static constexpr size_t MAX_BATCH = 200;
  static constexpr unsigned long PROGRESS_REDRAW_MS = 1500;

  State state = State::Warning;
  bool stopped = false;
  BookSorter::Session session;

  std::vector<std::string> dirs;     // folders still to visit
  std::string currentDir;            // folder being processed
  bool currentDirScanned = false;    // its subfolders were queued
  bool currentDirTruncated = false;  // last scan hit MAX_BATCH; rescan when done
  std::vector<std::string> pending;  // book names in currentDir still to sort
  std::vector<std::string> keep;     // names left in currentDir (not moved), skipped on rescan

  int checked = 0;
  int moved = 0;
  int alreadySorted = 0;
  int skipped = 0;
  int failed = 0;
  std::string lastTitle;
  unsigned long lastRedraw = 0;

  void start();
  void step();
  bool scanCurrentDir();
  void finishRun();
};
