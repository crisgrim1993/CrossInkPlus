#include "QuietTheme.h"

#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Utf8.h>

#include <algorithm>
#include <cmath>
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
#include "components/themes/lyra/LyraCarouselTheme.h"
#include "fontIds.h"
#include "util/HomeFrame.h"

namespace {
constexpr int kSidePad = 18;                   // text inset from the page (or frame) edge
constexpr int kHalo = 2;                       // white edge round text and icons, so they read over the faded cover
constexpr int kIconSize = 48;                  // widget icons
constexpr int kValueFont = BITTER_16_FONT_ID;  // widget values: the large reading font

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

// ---------------------------------------------------------------------------
// Rehab: the phone-style Home screen
// ---------------------------------------------------------------------------
namespace {
constexpr int kRehabPad = 14;
constexpr int kWidgetGap = 14;
constexpr int kWidgetMaxSize = 196;
constexpr int kWidgetMinSize = 112;
constexpr int kWidgetRadius = 22;
constexpr int kIconBoxMax = 58;
constexpr int kDotSize = 7;
constexpr int kDotGap = 7;

// Solid disc, one horizontal run per row.
void fillDisc(const GfxRenderer& renderer, const int cx, const int cy, const int r, const bool black) {
  for (int dy = -r; dy <= r; ++dy) {
    const int half = static_cast<int>(std::sqrt(static_cast<float>(r * r - dy * dy)));
    renderer.fillRect(cx - half, cy + dy, 2 * half + 1, 1, black);
  }
}

// Local wall-clock time, or false when the clock was never set (or has reset to 2000).
bool rehabLocalTime(int& hour, int& minute) {
  if (!halClock.isAvailable() || !SETTINGS.clockDateHasBeenSynced) return false;
  uint16_t year = 0;
  uint8_t month = 0, day = 0, h = 0, m = 0;
  if (!halClock.getDateTime(year, month, day, h, m) || year < 2025) return false;
  char buf[12];
  if (!halClock.formatTime(buf, sizeof(buf), SETTINGS.clockUtcOffsetQ, false)) return false;
  int hh = 0, mm = 0;
  if (sscanf(buf, "%d:%d", &hh, &mm) != 2) return false;
  hour = hh;
  minute = mm;
  return true;
}

void drawWidgetBox(const GfxRenderer& renderer, const Rect& box) {
  renderer.fillRoundedRect(box.x, box.y, box.width, box.height, kWidgetRadius, Color::White);
  renderer.drawRoundedRect(box.x, box.y, box.width, box.height, 2, kWidgetRadius, true);
}

// Like the phone's Clock icon: a round face, twelve ticks, two hands.
void drawClockWidget(const GfxRenderer& renderer, const Rect& box) {
  drawWidgetBox(renderer, box);
  const int cx = box.x + box.width / 2;
  const int cy = box.y + box.height / 2;
  const int r = std::min(box.width, box.height) / 2 - 12;
  fillDisc(renderer, cx, cy, r, true);
  fillDisc(renderer, cx, cy, r - 3, false);
  for (int i = 0; i < 12; ++i) {
    const float a = static_cast<float>(i) * 3.14159265f / 6.0f;
    const int outer = r - 7;
    const int inner = (i % 3 == 0) ? r - 18 : r - 13;
    renderer.drawLine(cx + static_cast<int>(std::sin(a) * inner), cy - static_cast<int>(std::cos(a) * inner),
                      cx + static_cast<int>(std::sin(a) * outer), cy - static_cast<int>(std::cos(a) * outer),
                      (i % 3 == 0) ? 3 : 2, true);
  }
  int hour = 0, minute = 0;
  if (rehabLocalTime(hour, minute)) {
    const float minA = static_cast<float>(minute) * 3.14159265f / 30.0f;
    const float hourA = (static_cast<float>(hour % 12) + static_cast<float>(minute) / 60.0f) * 3.14159265f / 6.0f;
    const int hourLen = r * 50 / 100;
    const int minLen = r * 75 / 100;
    renderer.drawLine(cx, cy, cx + static_cast<int>(std::sin(hourA) * hourLen),
                      cy - static_cast<int>(std::cos(hourA) * hourLen), 5, true);
    renderer.drawLine(cx, cy, cx + static_cast<int>(std::sin(minA) * minLen),
                      cy - static_cast<int>(std::cos(minA) * minLen), 3, true);
  } else {
    // The clock was never set (or lost power): say how to set it instead of showing a wrong time.
    // Centred in the face, clear of the ticks; no hands, so no centre dot either.
    const int noteW = r * 13 / 10;
    const auto lines = renderer.wrappedText(SMALL_FONT_ID, tr(STR_REHAB_SET_CLOCK), noteW, 2);
    const int line = renderer.getLineHeight(SMALL_FONT_ID);
    int ly = cy - static_cast<int>(lines.size()) * line / 2;
    for (const auto& text : lines) {
      const int lw = renderer.getTextWidth(SMALL_FONT_ID, text.c_str());
      renderer.drawText(SMALL_FONT_ID, cx - lw / 2, ly, text.c_str());
      ly += line;
    }
    return;
  }
  fillDisc(renderer, cx, cy, 5, true);
}

// Reading widget: the current book, how far in, time left and the day streak.
void drawReadingWidget(const GfxRenderer& renderer, const Rect& box, const QuietTheme::RehabView& v) {
  drawWidgetBox(renderer, box);
  const int x = box.x + 14;
  const int w = box.width - 28;
  int y = box.y + 12;
  const int smallLine = renderer.getLineHeight(SMALL_FONT_ID);
  const int titleFont = renderer.filenameFontId(UI_10_FONT_ID);
  if (v.book == nullptr) {
    renderer.drawText(UI_10_FONT_ID, x, y, tr(STR_NO_OPEN_BOOK), true, EpdFontFamily::BOLD);
    return;
  }
  const std::string& title = v.book->title.empty() ? v.book->path : v.book->title;
  const auto t = renderer.truncatedText(titleFont, title.c_str(), w, EpdFontFamily::BOLD);
  renderer.drawText(titleFont, x, y, t.c_str(), true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(titleFont) + 2;

  char value[24];
  const bool hasProgress = v.progressPercent >= 0.0f;
  snprintf(value, sizeof(value), hasProgress ? "%d%%" : "-",
           static_cast<int>(std::clamp(v.progressPercent, 0.0f, 100.0f) + 0.5f));
  const int valueFont = box.width >= 160 ? kValueFont : UI_12_FONT_ID;
  renderer.drawText(valueFont, x, y, value, true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(valueFont) + 2;
  // Progress bar.
  renderer.drawRoundedRect(x, y, w, 8, 1, 4, true);
  if (hasProgress) {
    const int fill = static_cast<int>(static_cast<float>(w - 4) * std::clamp(v.progressPercent, 0.0f, 100.0f) / 100.0f);
    if (fill > 0) renderer.fillRect(x + 2, y + 2, fill, 4, true);
  }
  y += 14;
  const int bottom = box.y + box.height - 10;
  if (v.stats != nullptr && v.stats->estimatedTimeLeftSeconds > 0 && y + smallLine <= bottom) {
    char left[24];
    BookReadingStats::formatDuration(v.stats->estimatedTimeLeftSeconds, left, sizeof(left));
    char line[48];
    snprintf(line, sizeof(line), "%s %s", left, tr(STR_REHAB_LEFT));
    const auto fitted = renderer.truncatedText(SMALL_FONT_ID, line, w);
    renderer.drawText(SMALL_FONT_ID, x, y, fitted.c_str());
    y += smallLine;
  }
  if (v.globalStats != nullptr && SETTINGS.shouldTrackReadingStats() && y + smallLine <= bottom) {
    ReadingStatsDateTime today;
    const uint16_t streak =
        getCurrentLocalReadingStatsDateTime(today) ? v.globalStats->currentReadingStreak(&today.date) : 0;
    char line[48];
    snprintf(line, sizeof(line), tr(STR_REHAB_STREAK_FORMAT), static_cast<unsigned>(streak));
    const auto fitted = renderer.truncatedText(SMALL_FONT_ID, line, w);
    renderer.drawText(SMALL_FONT_ID, x, y, fitted.c_str());
  }
}

// A squircle icon with its label underneath. Selected: filled black, white glyph.
void drawAppIcon(const GfxRenderer& renderer, const QuietTheme::RehabItem& item, const freeink::Icon* glyph,
                 const int cellX, const int cellW, const int y, const int box, const bool selected) {
  const int x = cellX + (cellW - box) / 2;
  const int radius = box * 30 / 100;
  if (selected) {
    renderer.fillRoundedRect(x, y, box, box, radius, Color::Black);
  } else {
    renderer.fillRoundedRect(x, y, box, box, radius, Color::White);
    renderer.drawRoundedRect(x, y, box, box, 2, radius, true);
  }
  constexpr int kGlyph = 32;
  const int gx = x + (box - kGlyph) / 2;
  const int gy = y + (box - kGlyph) / 2;
  if (item.icon == UIIcon::BookmarkIcon) {
    LyraCarouselTheme::drawBookmarkMenuIcon(renderer, gx, gy, selected);
  } else if (glyph != nullptr) {
    drawLucideIcon(renderer, *glyph, gx, gy, !selected);
  }
  // The name under the icon: one line, or two when it is wider than the cell (wrapped
  // at a space), on a white patch so it reads over the cover.
  const int labelY = y + box + 3;
  const int line = renderer.getLineHeight(SMALL_FONT_ID);
  const auto style = selected ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  const auto lines = renderer.wrappedText(SMALL_FONT_ID, item.label ? item.label : "", cellW - 2, 2, style);
  for (size_t i = 0; i < lines.size(); ++i) {
    const int lw = renderer.getTextWidth(SMALL_FONT_ID, lines[i].c_str(), style);
    const int lx = cellX + (cellW - lw) / 2;
    const int ly = labelY + static_cast<int>(i) * line;
    renderer.fillRect(lx - 2, ly, lw + 4, line, false);
    renderer.drawText(SMALL_FONT_ID, lx, ly, lines[i].c_str(), true, style);
  }
}
}  // namespace

void QuietTheme::drawRehabWallpaper(GfxRenderer& renderer, const RecentBook& book) {
  const Rect area = getHomeCoverRect(renderer);
  if (area.width > 0 && area.height > 0 && !book.path.empty()) drawFadedCover(renderer, book, area);
}

void QuietTheme::drawRehabDock(const GfxRenderer& renderer) {
  // A rounded shelf behind the four button hints, so the buttons read as the phone's dock.
  // Sized from the hint row itself (not the frame's border), so it only wraps the buttons.
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int y = rehabDockTop(renderer);
  // Just wide enough to wrap the four hint boxes, so thin frames keep their side borders.
  const int x = width * 7 / 100;
  renderer.fillRoundedRect(x, y, width - 2 * x, height - y - 2, 18, Color::White);
  renderer.drawRoundedRect(x, y, width - 2 * x, height - y - 2, 2, 18, true);
}

int QuietTheme::rehabDockTop(const GfxRenderer& renderer) {
  const int hintRow =
      UITheme::getInstance().getMetrics().buttonHintsHeight + UITheme::getButtonHintsBottomInset(renderer);
  return renderer.getScreenHeight() - hintRow - 8;
}

void QuietTheme::drawRehabHome(GfxRenderer& renderer, const RehabView& v) {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  // Inside a narrow (thick) frame the side margins shrink so every icon's name fits.
  const int pad = safe.width < 420 ? 4 : kRehabPad;
  const int left = safe.x + pad;
  const int width = std::max(0, safe.width - 2 * pad);
  const int bottom = std::min(safe.y + safe.height, rehabDockTop(renderer) - 6);
  const int smallLine = renderer.getLineHeight(SMALL_FONT_ID);

  // Top row: the date on the left, the battery on the right. (The time is the clock widget.)
  // Inside a frame's clear area (below an ornament), else the usual status row.
  const int frameTop = HomeFrame::current()[0] != '\0' ? HomeFrame::insets(renderer).top : 0;
  const int statusY = std::max({safe.y + 4, UITheme::getTopStatusBarY(renderer), frameTop});
  const int statusLine = renderer.getLineHeight(UI_10_FONT_ID);
  char date[48];
  if (formatHeaderDateText(date, sizeof(date))) {
    haloText(renderer, UI_10_FONT_ID, left + kHalo, statusY, date, EpdFontFamily::BOLD);
  }
  {
    const auto& metrics = UITheme::getInstance().getMetrics();
    renderer.fillRect(left + width - metrics.batteryWidth - 44, statusY - 2, metrics.batteryWidth + 46, statusLine + 2,
                      false);
    GUI.drawBatteryRight(
        renderer, Rect{left + width - metrics.batteryWidth, statusY, metrics.batteryWidth, metrics.batteryHeight},
        powerManager.getBatteryPercentage());
  }

  // Five icons across, or four when a name would not fit five across (a thick frame):
  // the widest single word decides, since longer names wrap onto a second line.
  int widestWord = 0;
  for (int i = 0; i < v.gridCount; ++i) {
    const char* label = v.grid[i].label ? v.grid[i].label : "";
    std::string word;
    for (const char* c = label;; ++c) {
      if (*c == ' ' || *c == '\0') {
        if (!word.empty()) {
          widestWord = std::max(widestWord, renderer.getTextWidth(SMALL_FONT_ID, word.c_str(), EpdFontFamily::BOLD));
        }
        word.clear();
        if (*c == '\0') break;
      } else {
        word.push_back(*c);
      }
    }
  }
  const int columns = (width / kRehabGridColumns >= widestWord + 4) ? kRehabGridColumns : kRehabGridColumns - 1;
  const int pageSize = columns * kRehabGridRows;
  // Measure the grid, then give the widgets what is left above it.
  const int cellW = width / columns;
  const int iconBox = std::min(kIconBoxMax, cellW - 14);
  const int gridRowH = iconBox + 3 + 2 * smallLine + 6;  // room for a two-line name
  const int pages = std::max(1, (v.gridCount + pageSize - 1) / pageSize);
  const int dotsH = pages > 1 ? kDotSize + 10 : 4;
  const int widgetsTop = statusY + statusLine + 12;
  const int gridH = kRehabGridRows * gridRowH + dotsH;
  int widgetSize = std::min(kWidgetMaxSize, (width - kWidgetGap) / 2);
  widgetSize = std::min(widgetSize, bottom - widgetsTop - gridH - 16);
  const bool showWidgets = widgetSize >= kWidgetMinSize;

  int y = widgetsTop;
  if (showWidgets) {
    const int widgetsW = 2 * widgetSize + kWidgetGap;
    const int wx = left + (width - widgetsW) / 2;
    drawClockWidget(renderer, Rect{wx, y, widgetSize, widgetSize});
    drawReadingWidget(renderer, Rect{wx + widgetSize + kWidgetGap, y, widgetSize, widgetSize}, v);
    y += widgetSize;
  }

  // The grid sits centred in the space between the widgets and the dock.
  const int gridTop = y + std::max(10, (bottom - y - gridH) / 2);
  const int page = (v.selected >= 0 && v.selected < v.gridCount) ? v.selected / pageSize : 0;
  const int first = page * pageSize;
  for (int i = first; i < std::min(v.gridCount, first + pageSize); ++i) {
    const int slot = i - first;
    const int col = slot % columns;
    const int row = slot / columns;
    drawAppIcon(renderer, v.grid[i], iconForName(v.grid[i].icon, 32), left + col * cellW, cellW,
                gridTop + row * gridRowH, iconBox, i == v.selected);
  }
  if (pages > 1) {
    const int dotsY = gridTop + kRehabGridRows * gridRowH;
    const int dotsW = pages * kDotSize + (pages - 1) * kDotGap;
    int dx = left + (width - dotsW) / 2;
    for (int p = 0; p < pages; ++p) {
      fillDisc(renderer, dx + kDotSize / 2, dotsY + kDotSize / 2, kDotSize / 2, true);
      if (p != page) fillDisc(renderer, dx + kDotSize / 2, dotsY + kDotSize / 2, kDotSize / 2 - 1, false);
      dx += kDotSize + kDotGap;
    }
  }
}
