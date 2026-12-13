#pragma once

#include "components/themes/lyra/LyraTheme.h"

class GfxRenderer;

// Quiet theme: a lock screen. The current book's cover fills the page, faded, with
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
