#include "CoverTheme.h"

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
#include "util/HomeFrame.h"
#include "util/ThemeLayouts.h"

namespace {
constexpr int kCardGap = 8;
constexpr int kCardHeight = 64;  // icon only; the selected card's name is shown below the row
constexpr int kCardRadius = 14;
constexpr int kSelectedRaise = 10;
constexpr int kSelectedGrow = 8;
constexpr int kIconSize = 32;
constexpr int kDotSize = 6;
constexpr int kDotGap = 8;
constexpr int kSidePad = 8;

constexpr int kPlateSidePad = 22;
constexpr int kPlatePad = 14;
constexpr int kPlateGap = 12;
constexpr int kPlateRadius = 8;
constexpr int kBarHeight = 6;

constexpr int kLabelGap = 10;  // between the cards and the selected card's name

struct Layout {
  bool row;         // the Carousel's icon row (else boxed cards)
  Rect safe;
  int cardsY;       // top of an unselected card
  int labelY;       // top of the selected card's name
  int dotsY;        // top of the position dots
  int plateBottom;  // label bottom edge (fixed; its top depends on the title)
};

// What to draw: the Cover or Quiet preset, or a layout file for Custom.
const CoverLayout& layoutSpec() { return ThemeLayouts::active(); }

// Quiet pages: plain white, with the cover fitted above the title instead of filling the page.
bool isQuiet() { return layoutSpec().page == CoverLayout::Page::Quiet; }

// Left/Right can switch between the recent books, shown beside the cover (Quiet and Custom pages with side books).
bool bookSwitching() { return layoutSpec().sideBooks && layoutSpec().page == CoverLayout::Page::Quiet; }

// Without a box around the title there is no padding to reserve inside one.
int platePad() { return layoutSpec().titleBox ? kPlatePad : 2; }

// Side books are drawn like the Lyra Carousel's: about 26% of the cover's width,
// tucked 14 px behind it, 90% / 82% of its height at the near / far edge.
constexpr int kBookDotSize = 8;
constexpr int kBookDotGap = 6;
constexpr int kSideWidthPct = 26;
constexpr int kSideTuck = 14;
constexpr int kSideInnerHeightPct = 90;
constexpr int kSideOuterHeightPct = 82;

int plateHeight(const GfxRenderer& renderer, const int titleLines) {
  const int titleLine = renderer.getLineHeight(renderer.filenameFontId(UI_12_FONT_ID));
  const int smallLine = renderer.getLineHeight(UI_10_FONT_ID);
  const CoverLayout& spec = layoutSpec();
  // Mirrors drawPlate: title, then the author line, then the bar and its text.
  int height = platePad() + titleLine * titleLines + platePad();
  if (spec.author) height += 2 + smallLine;
  if (spec.progress) height += (spec.author ? 8 : 10) + kBarHeight + 6 + smallLine;
  return height;
}

// Depends only on screen geometry, so cached cover artwork stays valid whatever
// book or title is showing.
Layout layoutFor(const GfxRenderer& renderer) {
  Layout l{};
  l.safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  l.row = layoutSpec().menu == CoverLayout::Menu::Row;
  if (l.row) {
    // The row keeps the Lyra Carousel's own place at the foot of the page.
    l.labelY = LyraCarouselTheme::iconRowLabelTop(renderer);
    l.dotsY = l.labelY;
    l.cardsY = l.labelY;
    l.plateBottom = l.labelY - kPlateGap;
    return l;
  }
  const int bottom = l.safe.y + l.safe.height;
  l.dotsY = bottom - kDotSize - 6;
  l.labelY = l.dotsY - 8 - renderer.getLineHeight(UI_12_FONT_ID);
  l.cardsY = l.labelY - kLabelGap - kCardHeight;
  l.plateBottom = l.cardsY - kSelectedRaise - kPlateGap;
  return l;
}

// Room for the cover: below the status row, above a two-line title block.
// Geometry only, so cached artwork stays valid whatever book is showing.
Rect quietCoverRect(const GfxRenderer& renderer) {
  const Layout layout = layoutFor(renderer);
  const int statusRow = UITheme::getTopStatusBarY(renderer) + renderer.getLineHeight(SMALL_FONT_ID);
  const int top = std::max(layout.safe.y, statusRow) + 14;
  // The dots under the cover (one per book) take a row when books can be switched.
  const int dotsRow = bookSwitching() ? kBookDotSize + 10 : 0;
  const int bottom = layout.plateBottom - plateHeight(renderer, 2) - 10 - dotsRow;
  const int availW = std::max(0, layout.safe.width - 2 * kPlateSidePad);
  const int availH = std::max(0, bottom - top);
  // A portrait box (2:3, like most covers) centred in the free space. The cover
  // thumbnail fills its box, so a near-square box would crop the cover's top and bottom.
  int w = availH * 2 / 3;
  int h = availH;
  int widest = availW;
  // Books beside the cover need room on both sides of it.
  if (layoutSpec().sideBooks) widest = (availW + 2 * kSideTuck) * 100 / (100 + 2 * kSideWidthPct);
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

bool drawCoverBitmap(const GfxRenderer& renderer, const RecentBook& book, const Rect& full, Rect* drawnRect = nullptr) {
  const std::string path = coverThumbPath(book, full);
  if (path.empty() || !Storage.exists(path.c_str())) return false;
  FsFile file;
  if (!Storage.openFileForRead("HOME", path, file)) return false;
  Bitmap bitmap(file);
  bool drawn = false;
  if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
    // Fit inside the screen and centre, as the other full-cover themes do.
    const float scale = std::min(1.0f, std::min(static_cast<float>(full.width) / bitmap.getWidth(),
                                                static_cast<float>(full.height) / bitmap.getHeight()));
    const int w = std::min(full.width, std::max(1, static_cast<int>(bitmap.getWidth() * scale + 0.5f)));
    const int h = std::min(full.height, std::max(1, static_cast<int>(bitmap.getHeight() * scale + 0.5f)));
    const int bx = full.x + (full.width - w) / 2;
    const int by = full.y + (full.height - h) / 2;
    drawn = renderer.drawBitmap(bitmap, bx, by, w, h);
    if (drawnRect != nullptr) *drawnRect = Rect{bx, by, w, h};
  }
  file.close();
  return drawn;
}

// No artwork: the title, large, on a plain page.
void drawCoverPlaceholder(const GfxRenderer& renderer, const RecentBook& book, const Layout& layout) {
  const int fontId = renderer.filenameFontId(UI_12_FONT_ID);
  const int lineHeight = renderer.getLineHeight(fontId);
  const int width = layout.safe.width - 2 * kPlateSidePad;
  const std::string& title = book.title.empty() ? book.path : book.title;
  const auto lines = renderer.wrappedText(fontId, title.c_str(), width, 4, EpdFontFamily::BOLD);
  int y = layout.safe.y + 90;
  drawLucideIcon(renderer, icon_book_open_32, layout.safe.x + (layout.safe.width - kIconSize) / 2, y - 50);
  for (const auto& line : lines) {
    const int w = renderer.getTextWidth(fontId, line.c_str(), EpdFontFamily::BOLD);
    renderer.drawText(fontId, layout.safe.x + (layout.safe.width - w) / 2, y, line.c_str(), true, EpdFontFamily::BOLD);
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
  const int top = layout.plateBottom - plateH;

  if (layoutSpec().titleBox) {
    // A few pixels of white all round keep cover detail off the label's edge.
    renderer.fillRoundedRect(x - 4, top - 4, width + 8, plateH + 8, kPlateRadius + 4, Color::White);
    renderer.drawRoundedRect(x, top, width, plateH, 1, kPlateRadius, true);
  }

  int y = top + platePad();
  for (const auto& line : titleLines) {
    const int w = renderer.getTextWidth(titleFont, line.c_str(), EpdFontFamily::BOLD);
    renderer.drawText(titleFont, x + (width - w) / 2, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += titleLine;
  }
  y += 2;
  if (layoutSpec().author) {
    if (!book.author.empty()) {
      const auto author = renderer.truncatedText(smallFont, book.author.c_str(), innerW, EpdFontFamily::REGULAR);
      const int w = renderer.getTextWidth(smallFont, author.c_str(), EpdFontFamily::REGULAR);
      renderer.drawText(smallFont, x + (width - w) / 2, y, author.c_str(), true, EpdFontFamily::REGULAR);
    }
    y += smallLine;
  }
  y += 8;

  if (!layoutSpec().progress) return;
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
      if (renderer.getTextWidth(smallFont, full, EpdFontFamily::REGULAR) <= innerW) snprintf(text, sizeof(text), "%s", full);
    }
  }
  if (text[0] != '\0') {
    const auto fitted = renderer.truncatedText(smallFont, text, innerW, EpdFontFamily::REGULAR);
    const int w = renderer.getTextWidth(smallFont, fitted.c_str(), EpdFontFamily::REGULAR);
    renderer.drawText(smallFont, x + (width - w) / 2, y, fitted.c_str(), true, EpdFontFamily::REGULAR);
  }
}
}  // namespace

bool CoverTheme::switchesBooks() { return bookSwitching(); }

Rect CoverTheme::getHomeCoverRect(const GfxRenderer& renderer) {
  if (isQuiet()) return quietCoverRect(renderer);
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  // With a frame the picture fits inside its border; otherwise it fills the screen.
  if (HomeFrame::current()[0] != '\0') {
    const auto frame = HomeFrame::insets(renderer);
    return Rect{frame.left, frame.top, std::max(0, width - frame.left - frame.right),
                std::max(0, height - frame.top - frame.bottom)};
  }
  return Rect{0, 0, width, height};
}

Rect CoverTheme::getHomeCoverCacheRect(const GfxRenderer& renderer) {
  const Rect area = getHomeCoverRect(renderer);
  if (!isQuiet() || !layoutSpec().sideBooks || area.width <= 0) return area;
  // The books beside the cover are part of the cached artwork, and so is the white ring round the cover.
  const int reach = area.width * kSideWidthPct / 100 - kSideTuck + 2;
  const int x0 = std::max(0, area.x - reach);
  const int x1 = std::min(renderer.getScreenWidth(), area.x + area.width + reach);
  const int y0 = std::max(0, area.y - 4);
  const int dotsRow = layoutSpec().dots ? kBookDotSize + 12 : 4;
  return Rect{x0, y0, x1 - x0, area.height + 4 + dotsRow};
}

void CoverTheme::drawStatus(const GfxRenderer& renderer) const {
  const Rect header = UITheme::getHeaderRect(renderer, 0);
  if (isQuiet()) {
    // Plain page: clock and battery need no pill.
    drawDisplayStatusBar(renderer, header.y);
    return;
  }
  const Rect cover = getHomeCoverRect(renderer);
  const int rowHeight = renderer.getLineHeight(SMALL_FONT_ID);
  const int row = UITheme::getTopStatusBarY(renderer);
  constexpr int kPillMargin = -2;  // reaches just under the frame so the battery icon is not clipped
  const int pillH = rowHeight + 12;
  // Centre the pill on the status text row, without riding up over the frame.
  const int y = std::max(cover.y, row + rowHeight / 2 - pillH / 2);
  const int x = cover.x + kPillMargin;
  const int w = std::max(0, cover.width - 2 * kPillMargin);
  renderer.fillRoundedRect(x, y, w, pillH, pillH / 2, Color::White);
  renderer.drawRoundedRect(x, y, w, pillH, 1, pillH / 2, true);
  drawDisplayStatusBar(renderer, header.y);
}

void CoverTheme::drawRecentBookCover(GfxRenderer& renderer, Rect /*rect*/, const std::vector<RecentBook>& recentBooks,
                                     int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                     bool& /*bufferRestored*/, const std::function<bool()>& storeCoverBuffer,
                                     const BookReadingStats* stats, float progressPercent,
                                     const GlobalReadingStats* /*globalStats*/,
                                     const char* /*currentChapterTitle*/) const {
  const Layout layout = layoutFor(renderer);
  if (recentBooks.empty()) {
    // Nothing to read yet: the cards still work, the page stays plain.
    coverRendered = false;
    coverBufferStored = false;
    return;
  }
  const int count = static_cast<int>(recentBooks.size());

  // Like the Lyra Carousel: while a book is selected Left/Right change the centred book;
  // moving on to the icons leaves the last book in the middle.
  const bool switching = bookSwitching() && count >= 2;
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
    if (switching) {
      // Stale pixels from the previous book must not survive: drawing only ever adds ink.
      const Rect cache = getHomeCoverCacheRect(renderer);
      renderer.fillRect(cache.x, cache.y, cache.width, cache.height, false);
    }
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
    Rect shown{};
    if (drawCoverBitmap(renderer, book, area, &shown)) {
      // A hairline keeps a pale cover from dissolving into the white page (switching pages draw their own outline).
      if (isQuiet() && !switching) renderer.drawRect(shown.x - 1, shown.y - 1, shown.width + 2, shown.height + 2, true);
    } else {
      drawCoverPlaceholder(renderer, book, layout);
    }
    if (switching && layoutSpec().dots) {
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
  if (switching && area.width > 0 && area.height > 0) {
    // Live, over the cached artwork: a heavier outline while a book is the selection.
    renderer.drawRoundedRect(area.x, area.y, area.width, area.height, onBook ? 3 : 1, 6, true);
  }
  drawPlate(renderer, layout, book, stats, progressPercent);
}

void CoverTheme::drawButtonMenu(GfxRenderer& renderer, Rect /*rect*/, int buttonCount, int selectedIndex,
                                const std::function<const char*(int index)>& buttonLabel,
                                const std::function<UIIcon(int index)>& rowIcon) const {
  if (buttonCount <= 0) return;
  const Layout layout = layoutFor(renderer);
  if (layout.row) {
    // The Lyra Carousel's icon row, name above it; over a full-page cover it needs a white strip behind it.
    if (!isQuiet()) {
      const int top = layout.labelY - 6;
      renderer.fillRect(layout.safe.x, top, layout.safe.width, layout.safe.y + layout.safe.height - top, false);
    }
    LyraCarouselTheme::drawIconRow(renderer, buttonCount, selectedIndex,
                                   layoutSpec().cardLabel ? buttonLabel : std::function<const char*(int)>{}, rowIcon);
    return;
  }
  const int labelFont = SMALL_FONT_ID;
  const int visible = std::min<int>(layoutSpec().cards, buttonCount);
  const int usable = layout.safe.width - 2 * kSidePad;
  const int cardW = std::min(96, (usable - (visible - 1) * kCardGap) / visible);
  const int rowW = visible * cardW + (visible - 1) * kCardGap;
  const int rowX = layout.safe.x + (layout.safe.width - rowW) / 2;
  const int centre = visible / 2;
  const int selected = std::clamp(selectedIndex, 0, buttonCount - 1);

  for (int slot = 0; slot < visible; ++slot) {
    // The selected card sits in the middle; the row wraps round both ways.
    const int index = ((selected + slot - centre) % buttonCount + buttonCount) % buttonCount;
    const bool isSelected = slot == centre;
    const int grow = isSelected ? kSelectedGrow : 0;
    const int x = rowX + slot * (cardW + kCardGap) - grow / 2;
    const int y = layout.cardsY - (isSelected ? kSelectedRaise : 0);
    const int w = cardW + grow;
    const int h = kCardHeight + (isSelected ? kSelectedRaise : 0);

    renderer.fillRoundedRect(x, y, w, h, kCardRadius, isSelected ? Color::Black : Color::White);
    renderer.drawRoundedRect(x, y, w, h, isSelected ? 2 : 1, kCardRadius, true);

    const freeink::Icon* icon = nullptr;
    bool bookmarkRibbon = false;
    if (rowIcon != nullptr) {
      const UIIcon kind = rowIcon(index);
      if (layoutSpec().icons == CoverLayout::Icons::Carousel) {
        // The Lyra Carousel's own icon set.
        if (kind == UIIcon::BookmarkIcon) {
          bookmarkRibbon = true;
        } else {
          icon = iconForName(kind, kIconSize);
        }
      } else if (kind == UIIcon::BookmarkIcon) {
        icon = &icon_bookmark_32;
      } else if (kind == UIIcon::Library) {
        icon = &icon_lyra_library_32;  // the bookshelf
      } else {
        icon = iconForName(kind, kIconSize);
      }
    }
    const int iconX = x + (w - kIconSize) / 2;
    if (bookmarkRibbon) LyraCarouselTheme::drawBookmarkMenuIcon(renderer, iconX, y + 14, isSelected);
    if (icon != nullptr) drawLucideIcon(renderer, *icon, iconX, y + 14, !isSelected);
  }

  // One full-size name for the selected card: nothing is cut short with "...".
  if (buttonLabel != nullptr && layoutSpec().cardLabel) {
    const char* name = buttonLabel(selected);
    const auto fitted = renderer.truncatedText(UI_12_FONT_ID, name, layout.safe.width - 2 * kSidePad, EpdFontFamily::BOLD);
    const int nameW = renderer.getTextWidth(UI_12_FONT_ID, fitted.c_str(), EpdFontFamily::BOLD);
    const int nameH = renderer.getLineHeight(UI_12_FONT_ID);
    const int nameX = layout.safe.x + (layout.safe.width - nameW) / 2;
    if (!isQuiet()) {
      // Over a cover: a white pill keeps the name readable.
      renderer.fillRoundedRect(nameX - 12, layout.labelY - 3, nameW + 24, nameH + 6, (nameH + 6) / 2, Color::White);
    }
    renderer.drawText(UI_12_FONT_ID, nameX, layout.labelY, fitted.c_str(), true, EpdFontFamily::BOLD);
  }

  // Position dots: one per card.
  if (!layoutSpec().dots) return;
  const int dotsW = buttonCount * kDotSize + (buttonCount - 1) * kDotGap;
  renderer.fillRoundedRect(layout.safe.x + (layout.safe.width - dotsW) / 2 - 10, layout.dotsY - 5, dotsW + 20,
                           kDotSize + 10, 8, Color::White);
  int dotX = layout.safe.x + (layout.safe.width - dotsW) / 2;
  for (int i = 0; i < buttonCount; ++i) {
    if (i == selected) {
      renderer.fillRect(dotX, layout.dotsY, kDotSize, kDotSize, true);
    } else {
      renderer.drawRect(dotX, layout.dotsY, kDotSize, kDotSize, true);
    }
    dotX += kDotSize + kDotGap;
  }
}
