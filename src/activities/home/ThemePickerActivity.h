#pragma once
#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <array>
#include <atomic>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"
#include "util/HomeFrame.h"
#include "util/HomeThemes.h"

// Home > Theme: pick a UI theme (or a layout file from /themes) and an optional decorative frame. The result
// is cancelled when nothing changed; otherwise Home rebuilds itself.
class ThemePickerActivity final : public Activity {
  using UiApp = freeink::ui::FreeInkApp<20, 4>;

  struct Row {
    bool isTheme;
    uint8_t themeValue;    // when isTheme
    std::string label;     // display name
    std::string fileName;  // frame file ("" = no frame), or layout file for Custom rows
  };

  ButtonNavigator buttonNavigator;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  std::atomic<bool> uiReady{false};
  std::vector<Row> rows;
  int firstFrameRow = 0;
  int selectorIndex = 0;
  int visibleRows = 1;
  int topIndex = 0;
  bool initialViewportPending = true;
  static constexpr size_t WINDOW_SIZE = 20;
  std::array<freeink::ui::ListItem, WINDOW_SIZE> itemWindow{};

  static void pickerScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildPickerScreen(UiApp::ScreenType& screen);
  bool isCurrent(const Row& row) const;
  void choose();

 public:
  ThemePickerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
};
