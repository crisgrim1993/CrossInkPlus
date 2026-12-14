#include "SavedPassagesActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointState.h"
#include "MappedInputManager.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"

namespace fui = freeink::ui;

SavedPassagesActivity::SavedPassagesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("SavedPassages", renderer, mappedInput),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void SavedPassagesActivity::onEnter() {
  Activity::onEnter();
  selectedIndex = 0;
  topIndex = 0;
  visibleRows = 1;
  viewing = false;
  uiReady = false;
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &SavedPassagesActivity::onRowEvent, this);
  app.setScreen(&SavedPassagesActivity::listScreen, this);
  reloadEntries();
  requestUpdate();
}

void SavedPassagesActivity::onExit() {
  entries.clear();
  entries.shrink_to_fit();
  uiItems.clear();
  uiItems.shrink_to_fit();
  current = savedpassages::Entry{};
  Activity::onExit();
}

void SavedPassagesActivity::reloadEntries() {
  entries = SavedPassages::loadRecent(&total);
  snprintf(title, sizeof(title), "%s (%u)", tr(STR_SAVED_PASSAGES), static_cast<unsigned>(total));
  // The list keeps raw pointers into entries: rebuild both together.
  uiItems.clear();
  uiItems.reserve(entries.size());
  for (size_t i = 0; i < entries.size(); ++i) {
    fui::ListItem item;
    item.label = entries[i].text.c_str();
    item.subtitle = entries[i].title.empty() ? nullptr : entries[i].title.c_str();
    item.actionValue = static_cast<int16_t>(i);
    uiItems.push_back(item);
  }
  if (selectedIndex >= static_cast<int>(entries.size()))
    selectedIndex = std::max(0, static_cast<int>(entries.size()) - 1);
  topIndex = scrollListBy(topIndex, 0, visibleRows, static_cast<int>(entries.size()));
}

void SavedPassagesActivity::listScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<SavedPassagesActivity*>(user)->buildListScreen(screen);
}

void SavedPassagesActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<SavedPassagesActivity*>(user);
  if (event.value < 0 || event.value >= static_cast<int16_t>(self->entries.size())) return;
  self->selectedIndex = event.value;
  self->app.clearTapFlash();
  self->openPassage(self->selectedIndex);
}

void SavedPassagesActivity::buildListScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  setUiContentMargin(
      screen, renderer,
      fui::Insets{
          static_cast<int16_t>(TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing), 0,
          static_cast<int16_t>(UITheme::getButtonHintsReserve(renderer) + metrics.verticalSpacing), 0});
  fui::ListProps props;
  props.items = uiItems.data();
  props.count = static_cast<uint16_t>(uiItems.size());
  props.selectedIndex = static_cast<int16_t>(selectedIndex);
  props.topIndex = static_cast<uint16_t>(topIndex);
  props.action = ACTION_ROW;
  props.inputMask = static_cast<uint16_t>(fui::InputTouch);
  props.labelText = screen.theme().bodyText;
  props.labelText.maxLines = 1;
  const auto rows = configureUiList(props, screen.theme(), screen.body());
  visibleRows = rows > 0 ? rows : 1;
  topIndex = scrollListBy(topIndex, 0, visibleRows, static_cast<int>(entries.size()));
  props.topIndex = static_cast<uint16_t>(topIndex);
  screen.list(props);
}

void SavedPassagesActivity::openPassage(const int index) {
  if (!SavedPassages::get(static_cast<size_t>(index), current)) {
    LOG_ERR("PSG", "Could not read passage %d", index);
    reloadEntries();
    requestUpdate();
    return;
  }
  viewing = true;
  requestUpdate();
}

void SavedPassagesActivity::jumpToPassage() {
  APP_STATE.pendingBookmarkSpine = current.spine;
  APP_STATE.pendingBookmarkProgress = current.progress;
  APP_STATE.pendingBookmarkParagraphIndex = UINT16_MAX;
  APP_STATE.pendingClippingIndex = UINT16_MAX;
  APP_STATE.pendingJumpKeepsPlace = true;
  APP_STATE.saveToFile();
  activityManager.goToReader(current.path);
}

void SavedPassagesActivity::confirmDelete() {
  auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, std::string(tr(STR_DELETE)) + "?",
                                                              current.title, false, true);
  if (!confirmation) {
    LOG_ERR("PSG", "OOM: ConfirmationActivity");
    return;
  }
  const int index = selectedIndex;
  startActivityForResult(std::move(confirmation), [this, index](const ActivityResult& result) {
    if (!result.isCancelled) {
      SavedPassages::removeAt(static_cast<size_t>(index));
      viewing = false;
      reloadEntries();
    }
    requestUpdate();
  });
}

void SavedPassagesActivity::close() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void SavedPassagesActivity::loop() {
  const bool backTapped = TouchHeaderBackButton::wasTapped(mappedInput, renderer);
  if (viewing) {
    if (backTapped || mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      viewing = false;
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      jumpToPassage();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      confirmDelete();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Right) && total > 1) {
      // Next (older) passage, round to the newest after the last.
      selectedIndex = (selectedIndex + 1) % static_cast<int>(total);
      openPassage(selectedIndex);
    }
    return;
  }

  if (backTapped || mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  const int count = static_cast<int>(entries.size());
  if (count == 0) return;

  if (uiReady) {
    const fui::InputSnapshot snap = touchSnapshotFrom(mappedInput);
    if (snap.touchPressed || snap.touchReleased) {
      const auto event = app.route(snap);
      if (app.invalidated()) requestUpdate();
      if (event) return;
    }
  }

  const auto move = [this, count](const int next) {
    selectedIndex = next;
    topIndex = followListSelection(selectedIndex, topIndex, visibleRows, count);
    requestUpdate();
  };
  buttonNavigator.onNextRelease([this, count, &move] { move(ButtonNavigator::nextIndex(selectedIndex, count)); });
  buttonNavigator.onPreviousRelease(
      [this, count, &move] { move(ButtonNavigator::previousIndex(selectedIndex, count)); });
  buttonNavigator.onNextContinuous(
      [this, count, &move] { move(ButtonNavigator::nextPageIndex(selectedIndex, count, visibleRows)); });
  buttonNavigator.onPreviousContinuous(
      [this, count, &move] { move(ButtonNavigator::previousPageIndex(selectedIndex, count, visibleRows)); });

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) openPassage(selectedIndex);
}

void SavedPassagesActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  const char* heading = viewing ? tr(STR_SAVED_PASSAGES) : title;
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, uiTarget, header, heading, true);
  } else {
    GUI.drawHeader(renderer, header, heading);
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int margin = std::max(24, metrics.contentSidePadding);
  const int width = safe.width - 2 * margin;
  const int top = TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing;
  const int bottom = renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer);

  if (viewing) {
    // Same reading layout as Shorts: passage, a short rule, then the book.
    const int bodyLine = renderer.getLineHeight(UI_12_FONT_ID) + 4;
    const int smallLine = renderer.getLineHeight(UI_10_FONT_ID);
    const int attributionHeight = smallLine * 3 + 28;
    const int maxLines = std::max(1, (bottom - top - attributionHeight) / bodyLine);
    const auto lines = renderer.wrappedText(UI_12_FONT_ID, current.text.c_str(), width, maxLines);
    const int blockHeight = static_cast<int>(lines.size()) * bodyLine + 28 + smallLine * 3;
    int y = top + std::max(0, (bottom - top - blockHeight) / 2 - 16);
    for (const auto& line : lines) {
      renderer.drawText(UI_12_FONT_ID, safe.x + margin, y, line.c_str());
      y += bodyLine;
    }
    y += 16;
    renderer.drawLine(safe.x + margin, y, safe.x + margin + 60, y);
    y += 12;
    const auto bookTitle = renderer.truncatedText(UI_10_FONT_ID, current.title.c_str(), width, EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, safe.x + margin, y, bookTitle.c_str(), true, EpdFontFamily::BOLD);
    y += smallLine;
    if (!current.author.empty()) {
      const auto author = renderer.truncatedText(UI_10_FONT_ID, current.author.c_str(), width);
      renderer.drawText(UI_10_FONT_ID, safe.x + margin, y, author.c_str());
      y += smallLine;
    }
    if (!current.date.empty()) renderer.drawText(SMALL_FONT_ID, safe.x + margin, y, current.date.c_str());
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SHORTS_JUMP_TO),
                                              tr(STR_DELETE), total > 1 ? tr(STR_NEXT_STEP) : "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  if (entries.empty()) {
    const Rect textArea{safe.x + metrics.contentSidePadding, safe.y, safe.width - metrics.contentSidePadding * 2,
                        safe.height};
    UITheme::drawCenteredWrappedTextAtCenter(renderer, textArea, UI_10_FONT_ID, top + (bottom - top) / 2,
                                             tr(STR_SAVED_PASSAGES_EMPTY), 4);
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  uiReady = false;
  renderUiApp(app, uiTarget);
  uiReady = true;
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_OPEN), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
