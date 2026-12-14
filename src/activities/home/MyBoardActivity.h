#pragma once

#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <array>
#include <cstdint>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

// Home > My Board: everything kept while reading, in one place. A row of
// tiles (day streak, words, passages) over a list that opens Saved Passages,
// My Words, Lookup History and Bookmarks & Clippings.
class MyBoardActivity final : public Activity {
 public:
  MyBoardActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Row : uint8_t { Passages, Words, Lookups, Saved, Count };
  using UiApp = freeink::ui::FreeInkApp<20, 4>;
  static constexpr freeink::ui::ActionId ACTION_ROW = 1;
  static constexpr int ROW_COUNT = static_cast<int>(Row::Count);

  static void boardScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildBoardScreen(UiApp::ScreenType& screen);
  void reloadCounts();
  void openRow(int row);
  int tilesBottom() const;

  uint16_t streak = 0;
  bool streakKnown = false;
  size_t passages = 0;
  size_t words = 0;
  size_t lookups = 0;
  std::array<char[12], ROW_COUNT> values{};
  std::array<freeink::ui::ListItem, ROW_COUNT> items{};
  int selectedIndex = 0;

  ButtonNavigator buttonNavigator;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  bool uiReady = false;
};
