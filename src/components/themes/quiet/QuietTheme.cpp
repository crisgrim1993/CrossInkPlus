#include "QuietTheme.h"

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/listIcons.h"
#include "components/themes/lyra/LyraCarouselTheme.h"
#include "fontIds.h"

namespace {
constexpr int kIconSize = 32;
constexpr int kPlateSidePad = 22;
constexpr int kPlatePad = 14;  // inner width margin of the title block
constexpr int kTitlePad = 2;   // above and below the title lines
constexpr int kPlateGap = 12;
constexpr int kBarHeight = 6;

// Side books are drawn like the Lyra Carousel's: about 26% of the cover's width,
// tucked 14 px behind it, 90% / 82% of its height at the near / far edge.
constexpr int kBookDotSize = 8;
constexpr int kBookDotGap = 6;
constexpr int kSideWidthPct = 26;
constexpr int kSideTuck = 14;
constexpr int kSideInnerHeightPct = 90;
constexpr int kSideOuterHeightPct = 82;

struct Layout {
  Rect safe;
  int plateBottom;  // title block bottom edge (fixed; its top depends on the title)
};

int plateHeight(const GfxRenderer& renderer, const int titleLines) {
  const int titleLine = renderer.getLineHeight(renderer.filenameFontId(UI_12_FONT_ID));
  const int smallLine = renderer.getLineHeight(UI_10_FONT_ID);
  // Mirrors drawPlate: title, author line, then the bar and its text.
  return kTitlePad + titleLine * titleLines + kTitlePad + 2 + smallLine + 8 + kBarHeight + 6 + smallLine;
}

// Depends only on screen geometry, so cached cover artwork stays valid whatever book is showing.
Layout layoutFor(const GfxRenderer& renderer) {
  Layout l{};
  l.safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  // The icon row keeps the Lyra Carousel's own place at the foot of the page.
  l.plateBottom = LyraCarouselTheme::iconRowLabelTop(renderer) - kPlateGap;
  return l;
}

// Room for the cover: below the status row, above a two-line title block and the dots.
Rect coverRect(const GfxRenderer& renderer) {
  const Layout layout = layoutFor(renderer);
  const int statusRow = UITheme::getTopStatusBarY(renderer) + renderer.getLineHeight(SMALL_FONT_ID);
  const int top = std::max(layout.safe.y, statusRow) + 14;
  const int dotsRow = kBookDotSize + 10;
  const int bottom = layout.plateBottom - plateHeight(renderer, 2) - 10 - dotsRow;
  const int availW = std::max(0, layout.safe.width - 2 * kPlateSidePad);
  const int availH = std::max(0, bottom - top);
  // A portrait box (2:3, like most covers), narrowed so the side books fit on both sides.
  int w = availH * 2 / 3;
  int h = availH;
  const int widest = (availW + 2 * kSideTuck) * 100 / (100 + 2 * kSideWidthPct);
  if (w > widest) {
    w = std::max(0, widest);
    h = w * 3 / 2;
  }
  return Rect{layout.safe.x + (layout.safe.width - w) / 2, top + (availH - h) / 2, w, h};
}

std::string coverThumbPath(const RecentBook& book, const Rect& full) {
  if (book.coverBmpPath.empty()) return {};
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub(book.path, "/.crosspoint").getAdaptiveThumbBmpPath(full.width, full.height);
  }
  return UITheme::getCoverThumbPath(book.coverBmpPath, full.width, full.height, false);
}

bool drawCoverBitmap(const GfxRenderer& renderer, const RecentBook& book, const Rect& full) {
  const std::string path = coverThumbPath(book, full);
  if (path.empty() || !Storage.exists(path.c_str())) return false;
  FsFile file;
  if (!Storage.openFileForRead("HOME", path, file)) return false;
  Bitmap bitmap(file);
  bool drawn = false;
  if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
    const float scale = std::min(1.0f, std::min(static_cast<float>(full.width) / bitmap.getWidth(),
                                                static_cast<float>(full.height) / bitmap.getHeight()));
    const int w = std::min(full.width, std::max(1, static_cast<int>(bitmap.getWidth() * scale + 0.5f)));
    const int h = std::min(full.height, std::max(1, static_cast<int>(bitmap.getHeight() * scale + 0.5f)));
    drawn = renderer.drawBitmap(bitmap, full.x + (full.width - w) / 2, full.y + (full.height - h) / 2, w, h);
  }
  file.close();
  return drawn;
}

// No artwork: a book icon and the title inside the cover box.
void drawCoverPlaceholder(const GfxRenderer& renderer, const RecentBook& book, const Rect& area) {
  const int fontId = renderer.filenameFontId(UI_10_FONT_ID);
  const int lineHeight = renderer.getLineHeight(fontId);
  const std::string& title = book.title.empty() ? book.path : book.title;
  const auto lines = renderer.wrappedText(fontId, title.c_str(), std::max(1, area.width - 16), 4, EpdFontFamily::BOLD);
  int y = area.y + area.height / 3;
  drawLucideIcon(renderer, icon_book_open_32, area.x + (area.width - kIconSize) / 2, y - kIconSize - 10);
  for (const auto& line : lines) {
    const int w = renderer.getTextWidth(fontId, line.c_str(), EpdFontFamily::BOLD);
    renderer.drawText(fontId, area.x + (area.width - w) / 2, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += lineHeight;
  }
}

void drawPlate(const GfxRenderer& renderer, const Layout& layout, const RecentBook& book, const BookReadingStats* stats,
               const float progressPercent) {
  int titleFont = renderer.filenameFontId(UI_12_FONT_ID);
  const int smallFont = renderer.filenameFontId(UI_10_FONT_ID);
  const int smallLine = renderer.getLineHeight(smallFont);
  const int x = layout.safe.x + kPlateSidePad;
  const int width = layout.safe.width - 2 * kPlateSidePad;
  const int innerW = width - 2 * kPlatePad;

  const char* titleText = (book.title.empty() ? book.path : book.title).c_str();
  auto titleLines = renderer.wrappedText(titleFont, titleText, innerW, 3, EpdFontFamily::BOLD);
  if (titleLines.size() > 2) {
    // Too long for two lines at this size (a narrow frame): use the smaller size, which keeps all of it.
    titleFont = smallFont;
    titleLines = renderer.wrappedText(titleFont, titleText, innerW, 2, EpdFontFamily::BOLD);
  }
  const int titleLine = renderer.getLineHeight(titleFont);
  const int plateH = plateHeight(renderer, std::max<int>(1, static_cast<int>(titleLines.size())));
  int y = layout.plateBottom - plateH + kTitlePad;
  for (const auto& line : titleLines) {
    const int w = renderer.getTextWidth(titleFont, line.c_str(), EpdFontFamily::BOLD);
    renderer.drawText(titleFont, x + (width - w) / 2, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += titleLine;
  }
  y += 2;
  if (!book.author.empty()) {
    const auto author = renderer.truncatedText(smallFont, book.author.c_str(), innerW, EpdFontFamily::REGULAR);
    const int w = renderer.getTextWidth(smallFont, author.c_str(), EpdFontFamily::REGULAR);
    renderer.drawText(smallFont, x + (width - w) / 2, y, author.c_str(), true, EpdFontFamily::REGULAR);
  }
  y += smallLine + 8;

  const bool hasProgress = progressPercent >= 0.0f;
  const float pct = std::clamp(progressPercent, 0.0f, 100.0f);
  const int barX = x + kPlatePad + 10;
  const int barW = innerW - 20;
  renderer.fillRectDither(barX, y, barW, kBarHeight, Color::LightGray);
  renderer.drawRect(barX, y, barW, kBarHeight, true);
  if (hasProgress && pct > 0.0f) {
    renderer.fillRect(barX, y, std::clamp(static_cast<int>(pct / 100.0f * barW), 2, barW), kBarHeight, true);
  }
  y += kBarHeight + 6;

  char text[64] = "";
  if (hasProgress) {
    snprintf(text, sizeof(text), tr(STR_COVER_PROGRESS_FORMAT), static_cast<int>(pct + 0.5f));
    if (stats != nullptr && stats->estimatedTimeLeftSeconds > 0) {
      char left[32];
      BookReadingStats::formatDuration(stats->estimatedTimeLeftSeconds, left, sizeof(left));
      char full[64];
      snprintf(full, sizeof(full), tr(STR_COVER_PROGRESS_LEFT_FORMAT), static_cast<int>(pct + 0.5f), left);
      // The time left is dropped, not cut off, when the window is too narrow for all of it.
      if (renderer.getTextWidth(smallFont, full, EpdFontFamily::REGULAR) <= innerW) {
        snprintf(text, sizeof(text), "%s", full);
      }
    }
  }
  if (text[0] != '\0') {
    const auto fitted = renderer.truncatedText(smallFont, text, innerW, EpdFontFamily::REGULAR);
    const int w = renderer.getTextWidth(smallFont, fitted.c_str(), EpdFontFamily::REGULAR);
    renderer.drawText(smallFont, x + (width - w) / 2, y, fitted.c_str(), true, EpdFontFamily::REGULAR);
  }
}
}  // namespace

Rect QuietTheme::getHomeCoverRect(const GfxRenderer& renderer) { return coverRect(renderer); }

Rect QuietTheme::getHomeCoverCacheRect(const GfxRenderer& renderer) {
  const Rect area = getHomeCoverRect(renderer);
  if (area.width <= 0) return area;
  // The books beside the cover, the white ring round it and the dots under it are all cached artwork.
  const int reach = area.width * kSideWidthPct / 100 - kSideTuck + 2;
  const int x0 = std::max(0, area.x - reach);
  const int x1 = std::min(renderer.getScreenWidth(), area.x + area.width + reach);
  const int y0 = std::max(0, area.y - 4);
  return Rect{x0, y0, x1 - x0, area.height + 4 + kBookDotSize + 12};
}

void QuietTheme::drawStatus(const GfxRenderer& renderer) const {
  drawDisplayStatusBar(renderer, UITheme::getHeaderRect(renderer, 0).y);
}

void QuietTheme::drawRecentBookCover(GfxRenderer& renderer, Rect /*rect*/, const std::vector<RecentBook>& recentBooks,
                                     int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                     bool& /*bufferRestored*/, const std::function<bool()>& storeCoverBuffer,
                                     const BookReadingStats* stats, float progressPercent,
                                     const GlobalReadingStats* /*globalStats*/,
                                     const char* /*currentChapterTitle*/) const {
  if (recentBooks.empty()) {
    // Nothing to read yet: the icons still work, the page stays plain.
    coverRendered = false;
    coverBufferStored = false;
    return;
  }
  const Layout layout = layoutFor(renderer);
  const int count = static_cast<int>(recentBooks.size());

  // Like the Lyra Carousel: while a book is selected Left/Right change the centred book;
  // moving on to the icons leaves the last book in the middle.
  const bool switching = count >= 2;
  static int lastCenter = -1;
  const bool onBook = switching && selectorIndex >= 0 && selectorIndex < count;
  int center = 0;
  if (switching) center = onBook ? selectorIndex : std::clamp(lastCenter, 0, count - 1);
  if (center != lastCenter) {
    coverRendered = false;
    coverBufferStored = false;
  }
  lastCenter = center;
  const RecentBook& book = recentBooks[center];
  const Rect area = getHomeCoverRect(renderer);

  if (!coverRendered) {
    // Stale pixels from the previous book must not survive: drawing only ever adds ink.
    const Rect cache = getHomeCoverCacheRect(renderer);
    renderer.fillRect(cache.x, cache.y, cache.width, cache.height, false);
    if (switching && area.width > 0 && area.height > 0) {
      // The previous book on the left, the next on the right, tucked behind the cover.
      const int sideW = area.width * kSideWidthPct / 100;
      const int innerH = area.height * kSideInnerHeightPct / 100;
      const int outerH = area.height * kSideOuterHeightPct / 100;
      const int sideY = area.y + (area.height - std::max(innerH, outerH)) / 2;
      LyraCarouselTheme::drawSideCoverPerspective(renderer, recentBooks[(center + count - 1) % count],
                                                  area.x - sideW + kSideTuck, sideY, sideW, innerH, outerH);
      if (count >= 3) {
        LyraCarouselTheme::drawSideCoverPerspective(renderer, recentBooks[(center + 1) % count],
                                                    area.x + area.width - kSideTuck, sideY, sideW, outerH, innerH);
      }
      // A white ring separates the cover from the books behind it.
      renderer.fillRect(area.x - 4, area.y - 4, area.width + 8, area.height + 8, false);
    }
    if (!drawCoverBitmap(renderer, book, area)) drawCoverPlaceholder(renderer, book, area);
    if (switching) {
      // One dot per recent book, the centred one filled.
      const int dotsW = count * kBookDotSize + (count - 1) * kBookDotGap;
      int dotX = area.x + (area.width - dotsW) / 2;
      const int dotY = area.y + area.height + 8;
      for (int i = 0; i < count; ++i) {
        if (i == center) {
          renderer.fillRect(dotX, dotY, kBookDotSize, kBookDotSize, true);
        } else {
          renderer.drawRect(dotX, dotY, kBookDotSize, kBookDotSize, true);
        }
        dotX += kBookDotSize + kBookDotGap;
      }
    }
    coverBufferStored = storeCoverBuffer();
    coverRendered = coverBufferStored;
  }
  if (area.width > 0 && area.height > 0) {
    // Live, over the cached artwork: a heavier outline while a book is the selection.
    renderer.drawRoundedRect(area.x, area.y, area.width, area.height, onBook ? 3 : 1, 6, true);
  }
  drawPlate(renderer, layout, book, stats, progressPercent);
}

void QuietTheme::drawButtonMenu(GfxRenderer& renderer, Rect /*rect*/, int buttonCount, int selectedIndex,
                                const std::function<const char*(int index)>& buttonLabel,
                                const std::function<UIIcon(int index)>& rowIcon) const {
  if (buttonCount <= 0) return;
  // The Lyra Carousel's icon row, the selected icon's name above it.
  LyraCarouselTheme::drawIconRow(renderer, buttonCount, selectedIndex, buttonLabel, rowIcon);
}
