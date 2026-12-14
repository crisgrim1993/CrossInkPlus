#pragma once
#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <cstring>
#include <string>
#include <vector>

#include "../Activity.h"
#include "util/ButtonNavigator.h"
#include "util/DictionaryLookupController.h"
#include "util/MyWords.h"

class MyWordsActivity final : public Activity {
 public:
  // Words: the saved word list. Lookups: every word looked up, across books
  // (My Board > Lookup History); read-only, Confirm looks the word up again.
  enum class Source : uint8_t { Words, Lookups };

  explicit MyWordsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string bookCachePath,
                           const char* dictionaryFontFamilyName = nullptr, uint8_t dictionaryFontPointSize = 0,
                           Source source = Source::Words);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  using UiApp = freeink::ui::FreeInkApp<20, 4>;
  static constexpr freeink::ui::ActionId ACTION_ROW = 1;

  static void wordsScreen(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildWordsScreen(UiApp::ScreenType& screen);
  void reloadEntries();

  Source source = Source::Words;
  std::string cachePath;
  char dictionaryFontFamilyName[64] = "";
  uint8_t dictionaryFontPointSize = 0;
  std::vector<mywords::Entry> entries;
  size_t totalWords = 0;
  char title[48] = "";
  std::vector<std::string> subtitles;
  std::vector<freeink::ui::ListItem> uiItems;
  int selectedIndex = 0;

  DictionaryLookupController controller;
  ButtonNavigator buttonNavigator;
  freeink::ui::GfxRendererTarget uiTarget;
  UiApp app;
  bool uiReady = false;
  int visibleRows = 1;
  int topIndex = 0;

  bool skipLoopDelay() override { return controller.skipLoopDelay(); }

  void showDeleteConfirmation(bool ignoreInitialConfirmRelease);
};
