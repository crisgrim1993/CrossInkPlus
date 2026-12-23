#pragma once

#include "components/themes/lyra/LyraTheme.h"

class GfxRenderer;

// Quiet theme (shown as Rehab): Home is a phone-style home screen (drawRehabHome);
// the lock screen below is kept for the sleep screen.
// Lock screen: The current book's cover fills the page, faded, with
// a large clock and the date over it, then the title, author, progress and a few
// reading stats. There are no icons on the page: Home uses Minimal's buttons (Back
// reads, Select opens the menu, Left/Right change book). Made for decorative frames:
// everything stays inside a frame's clear area.
namespace QuietMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  v.homeTopPadding = 50;  // the menu (Select) starts below the status bar, as on Minimal
  v.homeCoverHeight = 600;
  v.homeCoverTileHeight = 792;
  v.homeRecentBooksCount = 1;  // one book on the page; Left/Right bring the next one in
  v.homeContinueReadingInMenu = false;
  return v;
}();
}  // namespace QuietMetrics

class QuietTheme : public LyraTheme {
 public:
  // Rehab, the Home screen: laid out like a phone over the book's faded cover.
  // Date and battery on top, an analog clock widget and a reading widget, a 2 x 5
  // grid of labelled icons (paged, with dots), and the four button hints sitting
  // in a dock. Left/Right move through the grid; Select opens; Back reads. (The
  // class keeps its first name, Quiet.)
  struct RehabItem {
    const char* label;
    UIIcon icon;
  };
  struct RehabView {
    const RecentBook* book = nullptr;
    const BookReadingStats* stats = nullptr;
    const GlobalReadingStats* globalStats = nullptr;
    float progressPercent = -1.0f;
    const RehabItem* grid = nullptr;
    int gridCount = 0;
    const RehabItem* dock = nullptr;
    int dockCount = 0;
    int selected = 0;  // 0..gridCount-1: the grid; then the dock
  };
  static constexpr int kRehabGridColumns = 5;
  static constexpr int kRehabGridRows = 2;
  static constexpr int kRehabPageSize = kRehabGridColumns * kRehabGridRows;
  static void drawRehabHome(GfxRenderer& renderer, const RehabView& view);
  // The book's faded cover behind everything (Home caches it, as the Quiet page did).
  static void drawRehabWallpaper(GfxRenderer& renderer, const RecentBook& book);
  // The dock: a rounded shelf behind the four button hints (drawn under them).
  static void drawRehabDock(const GfxRenderer& renderer);
  static int rehabDockTop(const GfxRenderer& renderer);

  // The faded background: the whole screen, or the clear area inside a frame.
  static Rect getHomeCoverRect(const GfxRenderer& renderer);
  // The lock-screen page for one book. Home shows the clock; the sleep screen leaves it
  // out (it would stop at the time the reader went to sleep) and has no button hints.
  static void drawLockScreen(const GfxRenderer& renderer, const RecentBook& book, const BookReadingStats* stats,
                             const GlobalReadingStats* globalStats, float progressPercent, bool showClock,
                             bool withHints, bool drawBackground = true);

  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           const std::function<bool()>& storeCoverBuffer, const BookReadingStats* stats = nullptr,
                           float progressPercent = -1.0f, const GlobalReadingStats* globalStats = nullptr,
                           const char* currentChapterTitle = nullptr) const override;
};
