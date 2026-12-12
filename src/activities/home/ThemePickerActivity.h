#pragma once
#include <FreeInkUIGfxRenderer.h>

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/themes/BaseTheme.h"
#include "util/ButtonNavigator.h"
#include "util/HomeFrame.h"
#include "util/HomeThemes.h"

// Home > Theme: a two-step wizard. Step 1 picks a UI theme, step 2 a decorative frame. Each step shows a large preview
// of the highlighted choice in the middle of the screen; Left/Right move, Select goes on, Back goes back. The result is
// cancelled when nothing changed; otherwise Home rebuilds itself.
//
// Previews are small 1-bit BMPs on the SD card (PREVIEW_DIR/<key>.bmp), so new
// looks need no firmware. A frame's preview is the frame file itself. A missing
// preview shows a plain placeholder card with the name.
class ThemePickerActivity final : public Activity {
 public:
  static constexpr const char* PREVIEW_DIR = "/themes/previews";

 private:
  struct Choice {
    uint8_t themeValue;    // theme rows only
    bool featured;         // shown with a "Featured" tag and listed first
    std::string label;     // display name
    std::string fileName;  // frame file for frames ("" = no frame)
    std::string preview;   // full SD path of the preview image ("" = none)
  };

  enum class Step : uint8_t { Theme, Frame };

  ButtonNavigator buttonNavigator;
  std::vector<Choice> themes;
  std::vector<Choice> frames;
  Step step = Step::Theme;
  int themeIndex = 0;
  int frameIndex = 0;

  std::vector<Choice>& current() { return step == Step::Theme ? themes : frames; }
  int& index() { return step == Step::Theme ? themeIndex : frameIndex; }
  bool isThemeInUse(const Choice& choice) const;
  void move(int delta);
  void next();
  void back();
  void finishWizard();
  Rect previewBox(const Rect& content, int textBlockHeight) const;
  // greys (optional) is set when the drawn image has grey levels and needs a grey pass.
  bool drawPreview(const std::string& path, const Rect& box, bool* greys) const;
  void drawChevron(int x, int y, int size, bool pointsLeft) const;

 public:
  ThemePickerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
};
