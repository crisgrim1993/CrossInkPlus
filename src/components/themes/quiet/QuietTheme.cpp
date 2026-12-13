#include "QuietTheme.h"

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/HeaderDate.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/quietIcons.h"
#include "fontIds.h"
#include "util/HomeFrame.h"

namespace {
constexpr int kSidePad = 18;                       // text inset from the page (or frame) edge
constexpr int kHalo = 2;                           // white edge round text and icons, so they read over the faded cover
constexpr int kIconSize = 48;                      // widget icons
constexpr int kValueFont = LEXENDDECA_16_FONT_ID;  // widget values: the large reading font

// The faded cover keeps one pixel in four of its ink (every other pixel of every other row).
bool keepsInk(const int x, const int y) { return (x & 1) == 0 && (y & 1) == 0; }

std::string coverThumbPath(const RecentBook& book, const Rect& full) {
  if (book.coverBmpPath.empty()) return {};
  if (FsHelpers::hasEpubExtension(book.path)) {
    return Epub(book.path, "/.crosspoint").getAdaptiveThumbBmpPath(full.width, full.height);
  }
  return UITheme::getCoverThumbPath(book.coverBmpPath, full.width, full.height, false);
}

// The cover fills the area (cropped to its shape), then most of its ink is lifted off.
void drawFadedCover(const GfxRenderer& renderer, const RecentBook& book, const Rect& area) {
  std::string path = coverThumbPath(book, area);
  // No page-sized thumbnail yet (e.g. on the sleep screen while another theme is in use):
  // the book's own cover image, scaled, does the job.
  if ((path.empty() || !Storage.exists(path.c_str())) && !book.coverBmpPath.empty()) path = book.coverBmpPath;
  if (path.empty() || !Storage.exists(path.c_str())) return;
  FsFile file;
  if (!Storage.openFileForRead("HOME", path, file)) return;
  Bitmap bitmap(file);
  if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
    const float srcRatio = static_cast<float>(bitmap.getWidth()) / static_cast<float>(bitmap.getHeight());
    const float dstRatio = static_cast<float>(area.width) / static_cast<float>(std::max(1, area.height));
    float cropX = 0.0f;
    float cropY = 0.0f;
    if (srcRatio > dstRatio) cropX = std::max(0.0f, 1.0f - dstRatio / srcRatio);
    if (srcRatio < dstRatio) cropY = std::max(0.0f, 1.0f - srcRatio / dstRatio);
    renderer.drawBitmap(bitmap, area.x, area.y, area.width, area.height, cropX, cropY);
    for (int y = area.y; y < area.y + area.height; ++y) {
      for (int x = area.x; x < area.x + area.width; ++x) {
        if (!keepsInk(x, y)) renderer.drawPixel(x, y, false);
      }
    }
  } else {
    LOG_ERR("QUIET", "Cover unreadable: %s", path.c_str());
  }
  file.close();
}

// Text with a white edge: readable over the faded cover without a box behind it.
void haloText(const GfxRenderer& renderer, const int fontId, const int x, const int y, const char* text,
              const EpdFontFamily::Style style) {
  for (int dy = -kHalo; dy <= kHalo; dy += kHalo) {
    for (int dx = -kHalo; dx <= kHalo; dx += kHalo) {
      if (dx != 0 || dy != 0) renderer.drawText(fontId, x + dx, y + dy, text, false, style);
    }
  }
  renderer.drawText(fontId, x, y, text, true, style);
}

// Centred in [left, left + width), shortened with "..." only if it cannot fit at all.
void centredHalo(const GfxRenderer& renderer, const int fontId, const int left, const int width, const int y,
                 const char* text, const EpdFontFamily::Style style) {
  const auto fitted = renderer.truncatedText(fontId, text, width, style);
  const int w = renderer.getTextWidth(fontId, fitted.c_str(), style);
  haloText(renderer, fontId, left + (width - w) / 2, y, fitted.c_str(), style);
}

void haloIcon(const GfxRenderer& renderer, const freeink::Icon& icon, const int x, const int y) {
  for (int dy = -kHalo; dy <= kHalo; dy += kHalo) {
    for (int dx = -kHalo; dx <= kHalo; dx += kHalo) {
      if (dx != 0 || dy != 0) drawLucideIcon(renderer, icon, x + dx, y + dy, false);
    }
  }
  drawLucideIcon(renderer, icon, x, y, true);
}

struct Widget {
  const freeink::Icon* icon;
  char value[40];
  const char* label;
};

// One widget: big icon, the value in the large font (UI size when the cell is narrow), label under it.
void drawWidget(const GfxRenderer& renderer, const Widget& w, const Rect& cell) {
  const int valueFont =
      renderer.getTextWidth(kValueFont, w.value, EpdFontFamily::BOLD) <= cell.width - 8 ? kValueFont : UI_12_FONT_ID;
  const int valueLine = renderer.getLineHeight(valueFont);
  const int labelLine = renderer.getLineHeight(UI_10_FONT_ID);
  const int blockH = kIconSize + 6 + valueLine + labelLine;
  const int top = cell.y + std::max(0, (cell.height - blockH) / 2);
  haloIcon(renderer, *w.icon, cell.x + (cell.width - kIconSize) / 2, top);
  centredHalo(renderer, valueFont, cell.x + 4, cell.width - 8, top + kIconSize + 6, w.value, EpdFontFamily::BOLD);
  centredHalo(renderer, UI_10_FONT_ID, cell.x + 4, cell.width - 8, top + kIconSize + 6 + valueLine, w.label,
              EpdFontFamily::REGULAR);
}
}  // namespace

Rect QuietTheme::getHomeCoverRect(const GfxRenderer& renderer) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  if (HomeFrame::current()[0] != '\0') {
    const auto frame = HomeFrame::insets(renderer);
    return Rect{frame.left, frame.top, std::max(0, width - frame.left - frame.right),
                std::max(0, height - frame.top - frame.bottom)};
  }
  return Rect{0, 0, width, height};
}

void QuietTheme::drawRecentBookCover(GfxRenderer& renderer, Rect /*rect*/, const std::vector<RecentBook>& recentBooks,
                                     int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                     bool& bufferRestored, const std::function<bool()>& storeCoverBuffer,
                                     const BookReadingStats* stats, float progressPercent,
                                     const GlobalReadingStats* globalStats, const char* /*currentChapterTitle*/) const {
  if (recentBooks.empty()) {
    static const RecentBook none{};
    drawLockScreen(renderer, none, nullptr, nullptr, -1.0f, true, true, false);
    return;
  }
  const RecentBook& book = recentBooks[std::clamp(selectorIndex, 0, static_cast<int>(recentBooks.size()) - 1)];
  // The faded cover is the slow part (a full-page image read and thinned pixel by pixel): draw it
  // once and keep it; Home restores it for later redraws until the book changes.
  if (!bufferRestored) {
    const Rect area = getHomeCoverRect(renderer);
    if (area.width > 0 && area.height > 0) drawFadedCover(renderer, book, area);
    coverBufferStored = storeCoverBuffer();
    coverRendered = coverBufferStored;
  }
  drawLockScreen(renderer, book, stats, globalStats, progressPercent, true, true, false);
}

void QuietTheme::drawLockScreen(const GfxRenderer& renderer, const RecentBook& bookRef, const BookReadingStats* stats,
                                const GlobalReadingStats* globalStats, const float progressPercent,
                                const bool showClock, const bool withHints, const bool drawBackground) {
  const Rect area = getHomeCoverRect(renderer);
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, withHints, false);
  const int left = safe.x + kSidePad;
  const int width = std::max(0, safe.width - 2 * kSidePad);
  const RecentBook* book = bookRef.path.empty() ? nullptr : &bookRef;
  if (drawBackground && book != nullptr && area.width > 0 && area.height > 0) drawFadedCover(renderer, *book, area);

  // Top bar: the time on the left (Home only: asleep it would stop), the battery on the right.
  const int statusY = UITheme::getTopStatusBarY(renderer);
  const int statusLine = renderer.getLineHeight(SMALL_FONT_ID);
  if (showClock) {
    GUI.drawDisplayStatusBar(renderer, UITheme::getHeaderRect(renderer, 0).y);
    // The status bar shows the time; the date goes on the left.
    char date[48];
    if (formatHeaderDateText(date, sizeof(date))) {
      haloText(renderer, UI_10_FONT_ID, left, statusY, date, EpdFontFamily::BOLD);
    }
  }
  if (book == nullptr) return;

  // Title and author at the top.
  const int titleFont = renderer.filenameFontId(UI_12_FONT_ID);
  const int smallFont = renderer.filenameFontId(UI_10_FONT_ID);
  const int titleLine = renderer.getLineHeight(titleFont);
  const int smallLine = renderer.getLineHeight(smallFont);
  int y = statusY + statusLine + 18;
  const std::string& title = book->title.empty() ? book->path : book->title;
  for (const auto& line : renderer.wrappedText(titleFont, title.c_str(), width, 2, EpdFontFamily::BOLD)) {
    centredHalo(renderer, titleFont, left, width, y, line.c_str(), EpdFontFamily::BOLD);
    y += titleLine;
  }
  if (!book->author.empty()) {
    centredHalo(renderer, smallFont, left, width, y + 2, book->author.c_str(), EpdFontFamily::REGULAR);
    y += smallLine + 2;
  }

  // Widgets: a 2 x 2 grid filling the rest of the page.
  Widget widgets[4] = {};
  int count = 0;
  const bool hasProgress = progressPercent >= 0.0f;
  if (hasProgress) {
    Widget& w = widgets[count++];
    w.icon = &icon_quiet_progress_48;
    snprintf(w.value, sizeof(w.value), "%d%%", static_cast<int>(std::clamp(progressPercent, 0.0f, 100.0f) + 0.5f));
    w.label = tr(STR_STATS_PROGRESS_LBL);
  }
  if (stats != nullptr && stats->estimatedTimeLeftSeconds > 0) {
    Widget& w = widgets[count++];
    w.icon = &icon_quiet_left_48;
    BookReadingStats::formatDuration(stats->estimatedTimeLeftSeconds, w.value, sizeof(w.value));
    w.label = tr(STR_TIME_LEFT);
  }
  if (stats != nullptr && stats->totalReadingSeconds > 0) {
    Widget& w = widgets[count++];
    w.icon = &icon_quiet_read_48;
    BookReadingStats::formatDuration(stats->totalReadingSeconds, w.value, sizeof(w.value));
    w.label = tr(STR_QUIET_READ_LBL);
  }
  if (globalStats != nullptr && SETTINGS.shouldTrackReadingStats()) {
    ReadingStatsDateTime today;
    const uint16_t streak =
        getCurrentLocalReadingStatsDateTime(today) ? globalStats->currentReadingStreak(&today.date) : 0;
    Widget& w = widgets[count++];
    w.icon = &icon_quiet_streak_48;
    snprintf(w.value, sizeof(w.value), "%u", static_cast<unsigned>(streak));
    w.label = tr(STR_QUIET_STREAK_LBL);
  }
  if (count == 0) return;
  const int top = y + 16;
  const int bottom = safe.y + safe.height - 8;
  const int rows = (count + 1) / 2;
  const int rowH = std::max(0, (bottom - top) / rows);
  for (int i = 0; i < count; ++i) {
    const int row = i / 2;
    const bool alone = (i == count - 1) && (count % 2 == 1);  // an odd last widget takes the whole row
    const int colW = alone ? width : width / 2;
    const int x = alone ? left : left + (i % 2) * (width / 2);
    drawWidget(renderer, widgets[i], Rect{x, top + row * rowH, colW, rowH});
  }
}
