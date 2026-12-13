#include "ThemePickerActivity.h"

#include <Bitmap.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "activities/reader/ReaderGrayscale.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
using T = CrossPointSettings::UI_THEME;

// Preview file names (no extension) under PREVIEW_DIR. Kept in flash.
const char* previewKey(const uint8_t theme) {
  switch (theme) {
    case T::CLASSIC:
      return "classic";
    case T::MINIMAL:
      return "minimal";
    case T::DASHBOARD:
      return "dashboard";
    case T::LYRA:
      return "lyra";
    case T::LYRA_3_COVERS:
      return "lyra-extended";
    case T::LYRA_CAROUSEL:
      return "lyra-carousel";
    case T::ROUNDEDRAFF:
      return "roundedraff";
    case T::COVER_GRID:
      return "cover-grid";
    case T::QUIET:
      return "quiet";
    default:
      return nullptr;
  }
}

bool isFeatured(const uint8_t theme) { return theme == T::QUIET || theme == T::LYRA_CAROUSEL; }

std::string previewPath(const char* key) {
  if (!key || !*key) return {};
  std::string path = ThemePickerActivity::PREVIEW_DIR;
  path += '/';
  path += key;
  path += ".bmp";
  return path;
}

constexpr int kNameFont = UI_12_FONT_ID;
constexpr int kTagFont = SMALL_FONT_ID;
constexpr int kDotSize = 8;
constexpr int kDotGap = 6;
constexpr int kMaxDots = 14;  // more choices than this: show "3 / 20" instead of dots
constexpr int kChevronSize = 18;
constexpr int kGap = 10;
}  // namespace

ThemePickerActivity::ThemePickerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("ThemePicker", renderer, mappedInput) {}

void ThemePickerActivity::onEnter() {
  Activity::onEnter();
  // Built once on entry (a dozen themes, up to HomeFrame::MAX_FRAMES frames), freed in onExit().
  themes.clear();
  frames.clear();
  HomeThemes::Entry entries[HomeThemes::MAX_THEMES];
  const int themeCount = HomeThemes::available(entries);
  std::vector<std::string> frameFiles;
  HomeFrame::list(frameFiles);

  themes.reserve(static_cast<size_t>(themeCount));
  // Featured themes first, in table order, then the rest.
  for (const bool featuredPass : {true, false}) {
    for (int i = 0; i < themeCount; ++i) {
      const uint8_t value = entries[i].value;
      if (isFeatured(value) != featuredPass) continue;
      themes.push_back({value, featuredPass, I18N.get(entries[i].name), {}, previewPath(previewKey(value))});
    }
  }

  // The frame in use is always offered, even when the listing stopped at MAX_FRAMES before
  // reaching it; otherwise going through the picker would quietly switch the frame off.
  const std::string inUse = HomeFrame::current();
  if (!inUse.empty() && std::find(frameFiles.begin(), frameFiles.end(), inUse) == frameFiles.end()) {
    frameFiles.push_back(inUse);
    std::sort(frameFiles.begin(), frameFiles.end());
  }
  frames.reserve(frameFiles.size() + 1);
  frames.push_back({0, false, tr(STR_FRAME_NONE), {}, {}});
  for (const auto& file : frameFiles) {
    frames.push_back({0, false, HomeFrame::displayName(file), file, std::string(HomeFrame::DIR) + "/" + file});
  }

  themeIndex = 0;
  for (int i = 0; i < static_cast<int>(themes.size()); ++i) {
    if (isThemeInUse(themes[i])) themeIndex = i;
  }
  frameIndex = 0;
  for (int i = 0; i < static_cast<int>(frames.size()); ++i) {
    if (frames[i].fileName == HomeFrame::current()) frameIndex = i;
  }
  step = Step::Theme;
  requestUpdate();
}

void ThemePickerActivity::onExit() {
  themes.clear();
  themes.shrink_to_fit();
  frames.clear();
  frames.shrink_to_fit();
  Activity::onExit();
}

bool ThemePickerActivity::isThemeInUse(const Choice& choice) const { return choice.themeValue == SETTINGS.uiTheme; }

void ThemePickerActivity::move(const int delta) {
  const int total = static_cast<int>(current().size());
  if (total <= 1) return;
  index() = (index() + delta + total) % total;
  requestUpdate();
}

void ThemePickerActivity::next() {
  if (step == Step::Theme) {
    if (themes.empty()) return;
    step = Step::Frame;
    requestUpdate();
    return;
  }
  finishWizard();
}

void ThemePickerActivity::back() {
  if (step == Step::Frame) {
    step = Step::Theme;
    requestUpdate();
    return;
  }
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void ThemePickerActivity::finishWizard() {
  ActivityResult result;
  bool changed = false;
  if (themeIndex >= 0 && themeIndex < static_cast<int>(themes.size())) {
    const Choice& theme = themes[themeIndex];
    if (!isThemeInUse(theme)) {
      HomeThemes::apply(theme.themeValue);
      changed = true;
    }
  }
  if (frameIndex >= 0 && frameIndex < static_cast<int>(frames.size())) {
    const Choice& frame = frames[frameIndex];
    if (frame.fileName != HomeFrame::current()) {
      if (!HomeFrame::set(frame.fileName.c_str())) LOG_ERR("THM", "Frame choice not saved");
      changed = true;
    }
  }
  result.isCancelled = !changed;
  setResult(std::move(result));
  finish();
}

void ThemePickerActivity::loop() {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (TouchHeaderBackButton::wasTapped(mappedInput, header) ||
      mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    back();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    next();
    return;
  }
  // Touch: swipe or tap the outer thirds to move, tap the middle to go on.
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left) {
    move(+1);
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Right) {
    move(-1);
    return;
  }
  int tx = 0;
  int ty = 0;
  if (mappedInput.wasScreenTapped(tx, ty) && ty > header.y + header.height) {
    const int third = renderer.getScreenWidth() / 3;
    if (tx < third) {
      move(-1);
    } else if (tx >= 2 * third) {
      move(+1);
    } else {
      next();
    }
    return;
  }
  buttonNavigator.onNextRelease([this] { move(+1); });
  buttonNavigator.onPreviousRelease([this] { move(-1); });
}

Rect ThemePickerActivity::previewBox(const Rect& content, const int textBlockHeight) const {
  // Screen-shaped box, as large as fits between the chevrons and above the text.
  const int screenW = renderer.getScreenWidth();
  const int screenH = renderer.getScreenHeight();
  const int maxW = std::max(1, content.width - 2 * (kChevronSize + 2 * kGap));
  const int maxH = std::max(1, content.height - textBlockHeight - 2 * kGap);
  int w = maxW;
  int h = w * screenH / std::max(1, screenW);
  if (h > maxH) {
    h = maxH;
    w = h * screenW / std::max(1, screenH);
  }
  return Rect{content.x + (content.width - w) / 2, content.y + kGap, w, h};
}

bool ThemePickerActivity::drawPreview(const std::string& path, const Rect& box, bool* greys) const {
  if (path.empty()) return false;
  FsFile file;
  if (!Storage.openFileForRead("THM", path, file)) return false;
  Bitmap bitmap(file);
  bool drawn = false;
  if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
    // Previews are made at about two-thirds of the screen; centre whatever size it is in the box.
    const float scale = std::min(1.0f, std::min(static_cast<float>(box.width) / bitmap.getWidth(),
                                                static_cast<float>(box.height) / bitmap.getHeight()));
    const int w = static_cast<int>(bitmap.getWidth() * scale);
    const int h = static_cast<int>(bitmap.getHeight() * scale);
    drawn =
        renderer.drawBitmap(bitmap, box.x + (box.width - w) / 2, box.y + (box.height - h) / 2, box.width, box.height);
    if (greys != nullptr) *greys = drawn && bitmap.hasGreyscale();
  } else {
    LOG_ERR("THM", "Preview unreadable: %s", path.c_str());
  }
  file.close();
  return drawn;
}

void ThemePickerActivity::drawChevron(const int x, const int y, const int size, const bool pointsLeft) const {
  const int tipX = pointsLeft ? x : x + size / 2;
  const int baseX = pointsLeft ? x + size / 2 : x;
  renderer.drawLine(baseX, y - size / 2, tipX, y, 3, true);
  renderer.drawLine(tipX, y, baseX, y + size / 2, 3, true);
}

void ThemePickerActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  const bool themeStep = step == Step::Theme;
  const char* title = themeStep ? tr(STR_UI_THEME) : tr(STR_FRAME);
  const char* stepLabel = themeStep ? "1/2" : "2/2";
  GUI.drawHeader(renderer, header, title, stepLabel, true);

  const auto& list = current();
  const int total = static_cast<int>(list.size());
  const int selected = std::clamp(index(), 0, std::max(0, total - 1));
  const Rect content{safe.x, header.y + header.height, safe.width,
                     std::max(0, safe.y + safe.height - header.y - header.height)};

  const int nameLine = renderer.getLineHeight(kNameFont);
  const int tagLine = renderer.getLineHeight(kTagFont);
  const int textBlock = nameLine + tagLine + kGap + kDotSize + kGap;
  const Rect box = previewBox(content, textBlock);

  bool previewGreys = false;
  std::string greyPath;
  if (total > 0) {
    const Choice& choice = list[selected];
    // Step 2 with "No frame" previews the theme chosen in step 1.
    const std::string& path = (!themeStep && choice.fileName.empty() && themeIndex < static_cast<int>(themes.size()))
                                  ? themes[themeIndex].preview
                                  : choice.preview;
    greyPath = path;
    if (!drawPreview(path, box, &previewGreys)) {
      // Placeholder card: the name in the middle of a screen-shaped outline.
      renderer.drawRoundedRect(box.x, box.y, box.width, box.height, 2, 8, true);
      const int w = renderer.getTextWidth(kNameFont, choice.label.c_str(), EpdFontFamily::BOLD);
      renderer.drawText(kNameFont, box.x + (box.width - w) / 2, box.y + (box.height - nameLine) / 2,
                        choice.label.c_str(), true, EpdFontFamily::BOLD);
    } else {
      renderer.drawRect(box.x - 1, box.y - 1, box.width + 2, box.height + 2, 1, true);
    }

    if (total > 1) {
      const int midY = box.y + box.height / 2;
      drawChevron(box.x - kGap - kChevronSize, midY, kChevronSize * 2, true);
      drawChevron(box.x + box.width + kGap, midY, kChevronSize * 2, false);
    }

    int y = box.y + box.height + kGap;
    renderer.drawCenteredText(kNameFont, y, choice.label.c_str(), true, EpdFontFamily::BOLD);
    y += nameLine;
    const bool inUse = themeStep ? isThemeInUse(choice) : choice.fileName == HomeFrame::current();
    const char* tag = inUse ? tr(STR_IN_USE) : (choice.featured ? tr(STR_FEATURED) : nullptr);
    if (tag) renderer.drawCenteredText(kTagFont, y, tag);
    y += tagLine + kGap;

    if (total <= kMaxDots) {
      const int dotsW = total * kDotSize + (total - 1) * kDotGap;
      int x = content.x + (content.width - dotsW) / 2;
      for (int i = 0; i < total; ++i) {
        if (i == selected) {
          renderer.fillRect(x, y, kDotSize, kDotSize, true);
        } else {
          renderer.drawRect(x, y, kDotSize, kDotSize, true);
        }
        x += kDotSize + kDotGap;
      }
    } else {
      char counter[16];
      snprintf(counter, sizeof(counter), "%d / %d", selected + 1, total);
      renderer.drawCenteredText(kTagFont, y, counter);
    }
  }

  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), themeStep ? tr(STR_NEXT_STEP) : tr(STR_DONE),
                            tr(STR_DIR_LEFT), tr(STR_DIR_RIGHT));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer();
  if (previewGreys) {
    // A 4-tone frame: a second pass shows its true greys, as Home does.
    ReaderUtils::renderAntiAliased(renderer, [this, &greyPath, &box] { drawPreview(greyPath, box, nullptr); });
  }
}
