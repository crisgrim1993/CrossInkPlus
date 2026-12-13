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
#include "fontIds.h"
#include "util/HomeFrame.h"

namespace {
constexpr int kSidePad = 22;   // text inset from the page (or frame) edge
constexpr int kPanelPad = 12;  // white panel around text, so it reads over the faded cover
constexpr int kPanelRadius = 10;
constexpr int kBarHeight = 6;
// The clock: the 16 pt reading font at two and a half times its size (smoother than a 4x UI font).
constexpr int kClockFont = LEXENDDECA_16_FONT_ID;
constexpr int kClockScale256 = 640;
constexpr int kMinClockScale256 = 384;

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
  const std::string path = coverThumbPath(book, area);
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

int utf8Width(const GfxRenderer& renderer, const char* text, const int scale256) {
  return renderer.getTextWidth(kClockFont, text, EpdFontFamily::BOLD) * scale256 / 256;
}

// The time, large, centred on centreX with its baseline at baselineY. Returns its height.
int drawClock(const GfxRenderer& renderer, const char* time, const int centreX, const int baselineY, int scale256) {
  int x = centreX - utf8Width(renderer, time, scale256) / 2;
  const auto* p = reinterpret_cast<const unsigned char*>(time);
  while (*p) {
    const uint32_t cp = utf8NextCodepoint(&p);
    x += renderer.drawScaledCodepoint(kClockFont, cp, EpdFontFamily::BOLD, x, baselineY, scale256);
  }
  return renderer.getFontAscenderSize(kClockFont) * scale256 / 256;
}

void panel(const GfxRenderer& renderer, const int x, const int y, const int w, const int h) {
  renderer.fillRoundedRect(x, y, w, h, kPanelRadius, Color::White);
}

void centred(const GfxRenderer& renderer, const int fontId, const int left, const int width, const int y,
             const char* text, const EpdFontFamily::Style style) {
  const auto fitted = renderer.truncatedText(fontId, text, width, style);
  const int w = renderer.getTextWidth(fontId, fitted.c_str(), style);
  renderer.drawText(fontId, left + (width - w) / 2, y, fitted.c_str(), true, style);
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
                                     bool& /*bufferRestored*/, const std::function<bool()>& /*storeCoverBuffer*/,
                                     const BookReadingStats* stats, float progressPercent,
                                     const GlobalReadingStats* globalStats, const char* /*currentChapterTitle*/) const {
  // Drawn whole every time (the clock changes each minute), so nothing is cached.
  coverRendered = false;
  coverBufferStored = false;

  const Rect area = getHomeCoverRect(renderer);
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int left = safe.x + kSidePad;
  const int width = std::max(0, safe.width - 2 * kSidePad);
  const int centreX = safe.x + safe.width / 2;

  const RecentBook* book = nullptr;
  if (!recentBooks.empty()) book = &recentBooks[std::clamp(selectorIndex, 0, static_cast<int>(recentBooks.size()) - 1)];
  if (book != nullptr && area.width > 0 && area.height > 0) drawFadedCover(renderer, *book, area);

  drawDisplayStatusBar(renderer, UITheme::getHeaderRect(renderer, 0).y);

  // Clock and date in the top third.
  char time[16] = "";
  char date[48] = "";
  const bool hasTime = halClock.isAvailable() &&
                       halClock.formatTime(time, sizeof(time), SETTINGS.clockUtcOffsetQ, SETTINGS.clockFormat == 1);
  const bool hasDate = formatHeaderDateText(date, sizeof(date));
  const int smallLine = renderer.getLineHeight(UI_10_FONT_ID);
  const int statusBottom = UITheme::getTopStatusBarY(renderer) + renderer.getLineHeight(SMALL_FONT_ID);
  if (hasTime) {
    int scale = kClockScale256;
    while (scale > kMinClockScale256 && utf8Width(renderer, time, scale) > width - 2 * kPanelPad) scale -= 64;
    const int clockH = renderer.getFontAscenderSize(kClockFont) * scale / 256;
    const int clockW = utf8Width(renderer, time, scale);
    const int top = std::max(statusBottom + 16, safe.y + safe.height / 6);
    const int panelH = clockH + 2 * kPanelPad + (hasDate ? smallLine + 6 : 0);
    panel(renderer, centreX - clockW / 2 - kPanelPad * 2, top - kPanelPad, clockW + kPanelPad * 4, panelH);
    drawClock(renderer, time, centreX, top + clockH, scale);
    if (hasDate) centred(renderer, UI_10_FONT_ID, left, width, top + clockH + 8, date, EpdFontFamily::REGULAR);
  } else if (hasDate) {
    const int top = std::max(statusBottom + 16, safe.y + safe.height / 6);
    panel(renderer, left, top - kPanelPad, width, smallLine + 2 * kPanelPad);
    centred(renderer, UI_10_FONT_ID, left, width, top, date, EpdFontFamily::REGULAR);
  }

  if (book == nullptr) return;

  // The book block sits at the foot of the page, above the button hints.
  const int titleFont = renderer.filenameFontId(UI_12_FONT_ID);
  const int smallFont = renderer.filenameFontId(UI_10_FONT_ID);
  const int titleLine = renderer.getLineHeight(titleFont);
  const std::string& title = book->title.empty() ? book->path : book->title;
  const auto titleLines = renderer.wrappedText(titleFont, title.c_str(), width - 2 * kPanelPad, 2, EpdFontFamily::BOLD);

  const bool hasProgress = progressPercent >= 0.0f;
  const float pct = std::clamp(progressPercent, 0.0f, 100.0f);
  char progressText[64] = "";
  if (hasProgress) {
    snprintf(progressText, sizeof(progressText), tr(STR_COVER_PROGRESS_FORMAT), static_cast<int>(pct + 0.5f));
    if (stats != nullptr && stats->estimatedTimeLeftSeconds > 0) {
      char left[32];
      BookReadingStats::formatDuration(stats->estimatedTimeLeftSeconds, left, sizeof(left));
      snprintf(progressText, sizeof(progressText), tr(STR_COVER_PROGRESS_LEFT_FORMAT), static_cast<int>(pct + 0.5f),
               left);
    }
  }
  char statsText[64] = "";
  if (globalStats != nullptr && SETTINGS.shouldTrackReadingStats()) {
    ReadingStatsDateTime today;
    const uint16_t streak =
        getCurrentLocalReadingStatsDateTime(today) ? globalStats->currentReadingStreak(&today.date) : 0;
    if (streak > 0)
      snprintf(statsText, sizeof(statsText), tr(STR_STATS_DAY_STREAK_FORMAT), static_cast<unsigned>(streak));
    if (stats != nullptr && stats->totalReadingSeconds > 0) {
      char read[32];
      BookReadingStats::formatDuration(stats->totalReadingSeconds, read, sizeof(read));
      char both[64];
      char readText[40];
      snprintf(readText, sizeof(readText), tr(STR_QUIET_TIME_READ_FORMAT), read);
      snprintf(both, sizeof(both), statsText[0] ? "%s · %s" : "%s%s", readText, statsText);
      snprintf(statsText, sizeof(statsText), "%s", both);
    }
  }

  int blockH = titleLine * static_cast<int>(titleLines.size());
  if (!book->author.empty()) blockH += smallLine + 2;
  if (hasProgress) blockH += 10 + kBarHeight + 6 + smallLine;
  if (statsText[0]) blockH += smallLine + 2;
  const int bottom = safe.y + safe.height - 14;
  int y = bottom - blockH;
  panel(renderer, left, y - kPanelPad, width, blockH + 2 * kPanelPad);
  for (const auto& line : titleLines) {
    centred(renderer, titleFont, left + kPanelPad, width - 2 * kPanelPad, y, line.c_str(), EpdFontFamily::BOLD);
    y += titleLine;
  }
  if (!book->author.empty()) {
    y += 2;
    centred(renderer, smallFont, left + kPanelPad, width - 2 * kPanelPad, y, book->author.c_str(),
            EpdFontFamily::REGULAR);
    y += smallLine;
  }
  if (hasProgress) {
    y += 10;
    const int barX = left + kPanelPad * 2;
    const int barW = width - kPanelPad * 4;
    renderer.drawRect(barX, y, barW, kBarHeight, true);
    if (pct > 0.0f) renderer.fillRect(barX, y, std::clamp(static_cast<int>(pct / 100.0f * barW), 2, barW), kBarHeight);
    y += kBarHeight + 6;
    centred(renderer, smallFont, left + kPanelPad, width - 2 * kPanelPad, y, progressText, EpdFontFamily::REGULAR);
    y += smallLine;
  }
  if (statsText[0]) {
    y += 2;
    centred(renderer, smallFont, left + kPanelPad, width - 2 * kPanelPad, y, statsText, EpdFontFamily::REGULAR);
  }
}
