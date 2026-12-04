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

#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/listIcons.h"
#include "fontIds.h"

namespace {
constexpr int kCardGap = 8;
constexpr int kCardHeight = 98;
constexpr int kCardRadius = 14;
constexpr int kSelectedRaise = 10;
constexpr int kSelectedGrow = 8;
constexpr int kIconSize = 32;
constexpr int kVisibleCards = 5;
constexpr int kDotSize = 6;
constexpr int kDotGap = 8;
constexpr int kSidePad = 8;

constexpr int kPlateSidePad = 22;
constexpr int kPlatePad = 14;
constexpr int kPlateGap = 12;
constexpr int kPlateRadius = 8;
constexpr int kBarHeight = 6;
constexpr int kFadeSpanPercent = 40;  // share of the screen height the fade takes

struct Layout {
  Rect safe;
  int cardsY;       // top of an unselected card
  int dotsY;        // top of the position dots
  int plateBottom;  // label bottom edge (fixed; its top depends on the title)
  int fadeStart;
  int fadeEnd;
};

int plateHeight(const GfxRenderer& renderer, const int titleLines) {
  const int titleLine = renderer.getLineHeight(renderer.filenameFontId(UI_12_FONT_ID));
  const int smallLine = renderer.getLineHeight(UI_10_FONT_ID);
  return kPlatePad + titleLine * titleLines + 2 + smallLine + 8 + kBarHeight + 6 + smallLine + kPlatePad;
}

// Depends only on screen geometry, so cached cover artwork stays valid whatever
// book or title is showing.
Layout layoutFor(const GfxRenderer& renderer) {
  Layout l{};
  l.safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int bottom = l.safe.y + l.safe.height;
  l.dotsY = bottom - kDotSize - 6;
  l.cardsY = l.dotsY - 12 - kCardHeight;
  l.plateBottom = l.cardsY - kSelectedRaise - kPlateGap;
  l.fadeEnd = l.plateBottom - plateHeight(renderer, 2) + 10;
  l.fadeStart = std::max(0, l.fadeEnd - (renderer.getScreenHeight() * kFadeSpanPercent) / 100);
  return l;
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
    // Fit inside the screen and centre, as the other full-cover themes do.
    const float scale = std::min(1.0f, std::min(static_cast<float>(full.width) / bitmap.getWidth(),
                                                static_cast<float>(full.height) / bitmap.getHeight()));
    const int w = std::min(full.width, std::max(1, static_cast<int>(bitmap.getWidth() * scale + 0.5f)));
    const int h = std::min(full.height, std::max(1, static_cast<int>(bitmap.getHeight() * scale + 0.5f)));
    drawn = renderer.drawBitmap(bitmap, full.x + (full.width - w) / 2, full.y + (full.height - h) / 2, w, h);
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

// Dissolve whatever is on screen to white between y0 and y1 with an ordered
// pattern, so the already-dithered cover thins out evenly instead of being
// cut off. Everything below y1 is cleared.
void fadeToWhite(const GfxRenderer& renderer, const int y0, const int y1) {
  static constexpr uint8_t kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int span = std::max(1, y1 - y0);
  for (int y = std::max(0, y0); y < std::min(y1, height); ++y) {
    const float t = static_cast<float>(y - y0) / span;
    const int level = static_cast<int>(t * t * (3.0f - 2.0f * t) * 16.0f + 0.5f);
    if (level <= 0) continue;
    const uint8_t* row = kBayer[y & 3];
    for (int x = 0; x < width; ++x) {
      if (row[x & 3] < level) renderer.drawPixel(x, y, false);
    }
  }
  if (y1 < height) renderer.fillRect(0, std::max(0, y1), width, height - std::max(0, y1), false);
}

void drawPlate(const GfxRenderer& renderer, const Layout& layout, const RecentBook& book, const BookReadingStats* stats,
               const float progressPercent) {
  const int titleFont = renderer.filenameFontId(UI_12_FONT_ID);
  const int smallFont = renderer.filenameFontId(UI_10_FONT_ID);
  const int titleLine = renderer.getLineHeight(titleFont);
  const int smallLine = renderer.getLineHeight(smallFont);
  const int x = layout.safe.x + kPlateSidePad;
  const int width = layout.safe.width - 2 * kPlateSidePad;
  const int innerW = width - 2 * kPlatePad;

  const auto titleLines = renderer.wrappedText(titleFont, (book.title.empty() ? book.path : book.title).c_str(), innerW,
                                               2, EpdFontFamily::BOLD);
  const int plateH = plateHeight(renderer, std::max<int>(1, static_cast<int>(titleLines.size())));
  const int top = layout.plateBottom - plateH;

  // A few pixels of white all round keep cover detail off the label's edge.
  renderer.fillRoundedRect(x - 4, top - 4, width + 8, plateH + 8, kPlateRadius + 4, Color::White);
  renderer.drawRoundedRect(x, top, width, plateH, 1, kPlateRadius, true);

  int y = top + kPlatePad;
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
    if (stats != nullptr && stats->estimatedTimeLeftSeconds > 0) {
      char left[32];
      BookReadingStats::formatDuration(stats->estimatedTimeLeftSeconds, left, sizeof(left));
      snprintf(text, sizeof(text), tr(STR_COVER_PROGRESS_LEFT_FORMAT), static_cast<int>(pct + 0.5f), left);
    } else {
      snprintf(text, sizeof(text), tr(STR_COVER_PROGRESS_FORMAT), static_cast<int>(pct + 0.5f));
    }
  }
  if (text[0] != '\0') {
    const auto fitted = renderer.truncatedText(smallFont, text, innerW, EpdFontFamily::REGULAR);
    const int w = renderer.getTextWidth(smallFont, fitted.c_str(), EpdFontFamily::REGULAR);
    renderer.drawText(smallFont, x + (width - w) / 2, y, fitted.c_str(), true, EpdFontFamily::REGULAR);
  }
}
}  // namespace

Rect CoverTheme::getHomeCoverRect(const GfxRenderer& renderer) {
  return Rect{0, 0, renderer.getScreenWidth(), renderer.getScreenHeight()};
}

int CoverTheme::cacheHeight(const GfxRenderer& renderer) { return layoutFor(renderer).cardsY; }

void CoverTheme::drawRecentBookCover(GfxRenderer& renderer, Rect /*rect*/, const std::vector<RecentBook>& recentBooks,
                                     int /*selectorIndex*/, bool& coverRendered, bool& coverBufferStored,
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
  const RecentBook& book = recentBooks[0];

  if (!coverRendered) {
    if (!drawCoverBitmap(renderer, book, getHomeCoverRect(renderer))) drawCoverPlaceholder(renderer, book, layout);
    fadeToWhite(renderer, layout.fadeStart, layout.fadeEnd);
    coverBufferStored = storeCoverBuffer();
    coverRendered = coverBufferStored;
  }
  drawPlate(renderer, layout, book, stats, progressPercent);
}

void CoverTheme::drawButtonMenu(GfxRenderer& renderer, Rect /*rect*/, int buttonCount, int selectedIndex,
                                const std::function<const char*(int index)>& buttonLabel,
                                const std::function<UIIcon(int index)>& rowIcon) const {
  if (buttonCount <= 0) return;
  const Layout layout = layoutFor(renderer);
  const int labelFont = SMALL_FONT_ID;
  const int visible = std::min(kVisibleCards, buttonCount);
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
    if (rowIcon != nullptr) {
      const UIIcon kind = rowIcon(index);
      if (kind == UIIcon::BookmarkIcon) {
        icon = &icon_bookmark_32;
      } else if (kind == UIIcon::Library) {
        icon = &icon_lyra_library_32;  // the bookshelf
      } else {
        icon = iconForName(kind, kIconSize);
      }
    }
    if (icon != nullptr) drawLucideIcon(renderer, *icon, x + (w - kIconSize) / 2, y + 14, !isSelected);

    if (buttonLabel != nullptr) {
      // Names wrap onto two lines rather than being cut short.
      const auto style = isSelected ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
      const auto lines = renderer.wrappedText(labelFont, buttonLabel(index), w - 4, 2, style);
      const int lineH = renderer.getLineHeight(labelFont);
      int ly = y + h - static_cast<int>(lines.size()) * lineH - 8;
      for (const auto& line : lines) {
        const int lw = renderer.getTextWidth(labelFont, line.c_str(), style);
        renderer.drawText(labelFont, x + (w - lw) / 2, ly, line.c_str(), !isSelected, style);
        ly += lineH;
      }
    }
  }

  // Position dots: one per card.
  const int dotsW = buttonCount * kDotSize + (buttonCount - 1) * kDotGap;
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
