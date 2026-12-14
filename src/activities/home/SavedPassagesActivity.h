#pragma once

#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"
#include "util/SavedPassages.h"

// My Board > Saved Passages: passages saved from Shorts, newest first.
// Confirm reads one; in a passage Confirm jumps into the book there (a visit:
// Back in the reader returns to the reader's own place), Left deletes it and
// Right shows the next one.
class SavedPassagesActivity final : public Activity {
 public:
  SavedPassagesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  using UiApp = freeink::ui::FreeInkApp<20, 4>;
  static constexpr freeink::ui::ActionId ACTION_ROW = 1;

  static void listScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildListScreen(UiApp::ScreenType& screen);
  void reloadEntries();
  void openPassage(int index);
  void jumpToPassage();
  void confirmDelete();
  void close();

  std::vector<savedpassages::Entry> entries;
  std::vector<freeink::ui::ListItem> uiItems;
  size_t total = 0;
  char title[48] = "";
  int selectedIndex = 0;
  bool viewing = false;
  savedpassages::Entry current;

  ButtonNavigator buttonNavigator;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  bool uiReady = false;
  int visibleRows = 1;
  int topIndex = 0;
};
