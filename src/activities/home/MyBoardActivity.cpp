#include "MyBoardActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "SavedItemsHomeActivity.h"
#include "SavedPassagesActivity.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/MyWordsActivity.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "components/icons/quietIcons.h"
#include "fontIds.h"
#include "util/MyWords.h"
#include "util/SavedPassages.h"

namespace fui = freeink::ui;

namespace {
constexpr int kIconSize = 48;
constexpr int kValueFont = BITTER_16_FONT_ID;

struct Tile {
  const freeink::Icon* icon;
  char value[12];
  const char* label;
};

// Icon, big number, label; centred in the cell. The label steps down to the
// small font when the cell is narrow (three tiles on a 480px-wide screen).
void drawTile(const GfxRenderer& renderer, const Tile& tile, const Rect& cell) {
  const int valueLine = renderer.getLineHeight(kValueFont);
  const int iconX = cell.x + (cell.width - kIconSize) / 2;
  drawLucideIcon(renderer, *tile.icon, iconX, cell.y, true);
  const int valueY = cell.y + kIconSize + 6;
  const int valueW = renderer.getTextWidth(kValueFont, tile.value, EpdFontFamily::BOLD);
  renderer.drawText(kValueFont, cell.x + (cell.width - valueW) / 2, valueY, tile.value, true, EpdFontFamily::BOLD);
  const int labelFont =
      renderer.getTextWidth(UI_10_FONT_ID, tile.label) <= cell.width - 8 ? UI_10_FONT_ID : SMALL_FONT_ID;
  const auto label = renderer.truncatedText(labelFont, tile.label, cell.width - 8);
  const int labelW = renderer.getTextWidth(labelFont, label.c_str());
  renderer.drawText(labelFont, cell.x + (cell.width - labelW) / 2, valueY + valueLine, label.c_str());
}
}  // namespace

MyBoardActivity::MyBoardActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("MyBoard", renderer, mappedInput),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void MyBoardActivity::onEnter() {
  Activity::onEnter();
  selectedIndex = 0;
  uiReady = false;
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &MyBoardActivity::onRowEvent, this);
  app.setScreen(&MyBoardActivity::boardScreen, this);
  reloadCounts();
  requestUpdate();
}

void MyBoardActivity::reloadCounts() {
  streakKnown = false;
  streak = 0;
  if (SETTINGS.shouldTrackReadingStats()) {
    ReadingStatsDateTime today;
    if (getCurrentLocalReadingStatsDateTime(today)) {
      // Loaded here, not kept: the stats object is only needed for this number.
      const GlobalReadingStats stats = GlobalReadingStats::load();
      streak = stats.currentReadingStreak(&today.date);
      streakKnown = true;
    }
  }
  passages = SavedPassages::count();
  words = MyWords::count();
  lookups = MyWords::countLookups();

  const char* labels[ROW_COUNT] = {tr(STR_SAVED_PASSAGES), tr(STR_MY_WORDS), tr(STR_LOOKUP_HISTORY),
                                   tr(STR_BOOKMARKS_AND_CLIPPINGS)};
  const size_t counts[ROW_COUNT] = {passages, words, lookups, 0};
  for (int i = 0; i < ROW_COUNT; ++i) {
    values[i][0] = '\0';
    if (i != static_cast<int>(Row::Saved))
      snprintf(values[i], sizeof(values[i]), "%u", static_cast<unsigned>(counts[i]));
    fui::ListItem item;
    item.label = labels[i];
    item.value = values[i][0] != '\0' ? values[i] : nullptr;
    item.actionValue = static_cast<int16_t>(i);
    items[i] = item;
  }
}

int MyBoardActivity::tilesBottom() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int top = TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing + 8;
  return top + kIconSize + 6 + renderer.getLineHeight(kValueFont) + renderer.getLineHeight(UI_10_FONT_ID) + 16;
}

void MyBoardActivity::boardScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<MyBoardActivity*>(user)->buildBoardScreen(screen);
}

void MyBoardActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<MyBoardActivity*>(user);
  if (event.value < 0 || event.value >= ROW_COUNT) return;
  self->selectedIndex = event.value;
  self->app.clearTapFlash();
  self->openRow(self->selectedIndex);
}

void MyBoardActivity::buildBoardScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  setUiContentMargin(
      screen, renderer,
      fui::Insets{static_cast<int16_t>(tilesBottom() + metrics.verticalSpacing), 0,
                  static_cast<int16_t>(UITheme::getButtonHintsReserve(renderer) + metrics.verticalSpacing), 0});
  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(ROW_COUNT);
  props.selectedIndex = static_cast<int16_t>(selectedIndex);
  props.topIndex = 0;
  props.action = ACTION_ROW;
  props.inputMask = static_cast<uint16_t>(fui::InputTouch);
  props.labelText = screen.theme().bodyText;
  props.labelText.maxLines = 1;
  configureUiList(props, screen.theme(), screen.body());
  screen.list(props);
}

void MyBoardActivity::openRow(const int row) {
  const auto back = [this](const ActivityResult&) {
    reloadCounts();
    requestUpdate();
  };
  switch (static_cast<Row>(row)) {
    case Row::Passages: {
      auto next = makeUniqueNoThrow<SavedPassagesActivity>(renderer, mappedInput);
      if (!next) break;
      startActivityForResult(std::move(next), back);
      return;
    }
    case Row::Words:
    case Row::Lookups: {
      // No book is open here: lookups use the global dictionary and font, and
      // the empty cache path keeps them out of every book's own history.
      const auto source =
          static_cast<Row>(row) == Row::Words ? MyWordsActivity::Source::Words : MyWordsActivity::Source::Lookups;
      auto next =
          makeUniqueNoThrow<MyWordsActivity>(renderer, mappedInput, std::string{}, SETTINGS.dictionarySdFontFamilyName,
                                             SETTINGS.dictionaryFontPointSize, source);
      if (!next) break;
      startActivityForResult(std::move(next), back);
      return;
    }
    case Row::Saved: {
      auto next = makeUniqueNoThrow<SavedItemsHomeActivity>(renderer, mappedInput);
      if (!next) break;
      startActivityForResult(std::move(next), back);
      return;
    }
    default:
      return;
  }
  LOG_ERR("BOARD", "OOM opening row %d", row);
  requestUpdate();
}

void MyBoardActivity::loop() {
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    ActivityResult result;
    result.isCancelled = true;
    setResult(std::move(result));
    finish();
    return;
  }

  if (uiReady) {
    const fui::InputSnapshot snap = touchSnapshotFrom(mappedInput);
    if (snap.touchPressed || snap.touchReleased) {
      const auto event = app.route(snap);
      if (app.invalidated()) requestUpdate();
      if (event) return;
    }
  }

  buttonNavigator.onNextRelease([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, ROW_COUNT);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, ROW_COUNT);
    requestUpdate();
  });
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) openRow(selectedIndex);
}

void MyBoardActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, uiTarget, header, tr(STR_MY_BOARD), true);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_MY_BOARD));
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int left = safe.x + metrics.contentSidePadding;
  const int width = safe.width - metrics.contentSidePadding * 2;
  const int top = TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing + 8;

  Tile tiles[3] = {{&icon_quiet_streak_48, "", tr(STR_QUIET_STREAK_LBL)},
                   {&icon_quiet_words_48, "", tr(STR_MY_WORDS)},
                   {&icon_quiet_passage_48, "", tr(STR_SAVED_PASSAGES)}};
  if (streakKnown) {
    snprintf(tiles[0].value, sizeof(tiles[0].value), "%u", static_cast<unsigned>(streak));
  } else {
    snprintf(tiles[0].value, sizeof(tiles[0].value), "-");
  }
  snprintf(tiles[1].value, sizeof(tiles[1].value), "%u", static_cast<unsigned>(words));
  snprintf(tiles[2].value, sizeof(tiles[2].value), "%u", static_cast<unsigned>(passages));
  const int cellW = width / 3;
  const int cellH = tilesBottom() - top - 16;
  for (int i = 0; i < 3; ++i) drawTile(renderer, tiles[i], Rect{left + i * cellW, top, cellW, cellH});
  renderer.drawLine(left, tilesBottom() - 4, left + width, tilesBottom() - 4);

  uiReady = false;
  renderUiApp(app, uiTarget);
  uiReady = true;
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_OPEN), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
