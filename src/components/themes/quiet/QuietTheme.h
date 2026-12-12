#pragma once

#include "components/themes/lyra/LyraTheme.h"

class GfxRenderer;

// Quiet theme: a plain white page made for decorative frames. The current book's
// cover sits in the middle with the previous and next books beside it, then the
// title, author and progress, then the Lyra Carousel's row of icons. Left/Right
// move through the three recent books, then on into the icons.
namespace QuietMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  v.homeTopPadding = 0;
  v.homeCoverHeight = 600;
  v.homeCoverTileHeight = 792;
  v.homeRecentBooksCount = 3;  // selectable before the icons, like the Lyra Carousel
  v.homeContinueReadingInMenu = false;
  return v;
}();
}  // namespace QuietMetrics

class QuietTheme : public LyraTheme {
 public:
  // The box the centre cover is fitted into (2:3, inside any frame).
  static Rect getHomeCoverRect(const GfxRenderer& renderer);
  // The block Home caches: the cover, the books beside it and the dots under it.
  static Rect getHomeCoverCacheRect(const GfxRenderer& renderer);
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
