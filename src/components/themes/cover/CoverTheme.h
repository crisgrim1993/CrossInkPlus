#pragma once

#include "components/themes/lyra/LyraTheme.h"

class GfxRenderer;

// Cover theme: the current book's cover is the background of Home, with the
// title on a label and a looping row of icon cards floating over it.
namespace CoverMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  v.homeTopPadding = 0;
  v.homeCoverHeight = 600;
  v.homeCoverTileHeight = 792;
  v.homeRecentBooksCount = 1;  // Home keeps the current book first, like Minimal
  v.homeContinueReadingInMenu = false;
  return v;
}();

// Pages that switch between the recent books (Quiet / Custom with side books) treat three of
// them as selectable, like the Lyra Carousel.
constexpr ThemeMetrics withBooks = [] {
  ThemeMetrics v = values;
  v.homeRecentBooksCount = 3;
  return v;
}();
}  // namespace CoverMetrics

class CoverTheme : public LyraTheme {
 public:
  // The cover is the page background: the whole screen, or the area inside the frame border.
  // True when Left/Right switch between the recent books shown beside the cover.
  static bool switchesBooks();
  static Rect getHomeCoverRect(const GfxRenderer& renderer);
  // The block Home caches: the cover, plus the books beside it on Quiet.
  static Rect getHomeCoverCacheRect(const GfxRenderer& renderer);
  // Clock and battery on a white pill so they read over any cover.
  void drawStatus(const GfxRenderer& renderer) const;

  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           const std::function<bool()>& storeCoverBuffer, const BookReadingStats* stats = nullptr,
                           float progressPercent = -1.0f, const GlobalReadingStats* globalStats = nullptr,
                           const char* currentChapterTitle = nullptr) const override;
  void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                      const std::function<const char*(int index)>& buttonLabel,
                      const std::function<UIIcon(int index)>& rowIcon) const override;
};
