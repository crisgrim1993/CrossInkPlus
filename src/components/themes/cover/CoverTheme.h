#pragma once

#include "components/themes/lyra/LyraTheme.h"

class GfxRenderer;

// Cover theme: the current book's cover fills Home and fades to white towards
// the bottom, with the title on a label and a looping row of icon cards.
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
}  // namespace CoverMetrics

class CoverTheme : public LyraTheme {
 public:
  // The cover is generated at the full physical screen size.
  static Rect getHomeCoverRect(const GfxRenderer& renderer);
  // Height of the cover and fade region Home may cache (everything above the card row).
  static int cacheHeight(const GfxRenderer& renderer);

  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           const std::function<bool()>& storeCoverBuffer, const BookReadingStats* stats = nullptr,
                           float progressPercent = -1.0f, const GlobalReadingStats* globalStats = nullptr,
                           const char* currentChapterTitle = nullptr) const override;
  void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                      const std::function<const char*(int index)>& buttonLabel,
                      const std::function<UIIcon(int index)>& rowIcon) const override;
};
