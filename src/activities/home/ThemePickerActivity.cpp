#include "ThemePickerActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UIThemeTokens.h"
#include "components/UiAppHelpers.h"
#include "util/ThemeLayouts.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId ACTION_ROW = 1;
}

ThemePickerActivity::ThemePickerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("ThemePicker", renderer, mappedInput),
      uiTarget(makeUiTarget(renderer)),
      app(uiTarget, uiTarget.deviceContext()) {}

void ThemePickerActivity::onEnter() {
  Activity::onEnter();
  // Built once on entry: at most 8 themes + 33 frame rows, freed on exit.
  rows.clear();
  HomeThemes::Entry themes[HomeThemes::MAX_THEMES];
  const int themeCount = HomeThemes::available(themes);
  std::vector<std::string> frames;
  HomeFrame::list(frames);
  std::vector<std::string> layouts;
  ThemeLayouts::list(layouts);
  rows.reserve(static_cast<size_t>(themeCount) + layouts.size() + frames.size() + 1);
  for (int i = 0; i < themeCount; ++i) {
    // "Custom" is not a row of its own: each layout file under /themes is.
    if (themes[i].value == CrossPointSettings::UI_THEME::CUSTOM_LAYOUT) continue;
    rows.push_back({true, themes[i].value, I18N.get(themes[i].name), {}});
  }
  for (const auto& file : layouts) {
    rows.push_back({true, CrossPointSettings::UI_THEME::CUSTOM_LAYOUT, ThemeLayouts::displayName(file), file});
  }
  firstFrameRow = static_cast<int>(rows.size());
  rows.push_back({false, 0, tr(STR_FRAME_NONE), {}});
  for (const auto& file : frames) rows.push_back({false, 0, HomeFrame::displayName(file), file});

  selectorIndex = 0;
  for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
    if (rows[i].isTheme && isCurrent(rows[i])) selectorIndex = i;
  }
  topIndex = 0;
  initialViewportPending = true;
  uiReady = false;
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &ThemePickerActivity::onRowEvent, this);
  app.setScreen(&ThemePickerActivity::pickerScreen, this);
  requestUpdate();
}

bool ThemePickerActivity::isCurrent(const Row& row) const {
  if (row.isTheme && row.themeValue == CrossPointSettings::UI_THEME::CUSTOM_LAYOUT) {
    return SETTINGS.uiTheme == CrossPointSettings::UI_THEME::CUSTOM_LAYOUT && row.fileName == ThemeLayouts::current();
  }
  if (row.isTheme) return row.themeValue == SETTINGS.uiTheme;
  return row.fileName == HomeFrame::current();
}

void ThemePickerActivity::choose() {
  if (selectorIndex < 0 || selectorIndex >= static_cast<int>(rows.size())) return;
  const Row& row = rows[selectorIndex];
  ActivityResult result;
  if (isCurrent(row)) {
    result.isCancelled = true;
  } else if (row.isTheme) {
    if (row.themeValue == CrossPointSettings::UI_THEME::CUSTOM_LAYOUT) ThemeLayouts::set(row.fileName.c_str());
    HomeThemes::apply(row.themeValue);
  } else {
    HomeFrame::set(row.fileName.c_str());
  }
  setResult(std::move(result));
  finish();
}

void ThemePickerActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<ThemePickerActivity*>(user);
  if (event.value < 0 || event.value >= static_cast<int>(self->rows.size())) return;
  self->selectorIndex = event.value;
  self->app.clearTapFlash();
  self->choose();
}

void ThemePickerActivity::loop() {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (TouchHeaderBackButton::wasTapped(mappedInput, header) ||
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
  const int total = static_cast<int>(rows.size());
  const auto moveSelection = [this, total](const int index) {
    selectorIndex = index;
    topIndex = followListSelection(selectorIndex, topIndex, visibleRows, total);
    requestUpdate();
  };
  buttonNavigator.onNextRelease([&] { moveSelection(ButtonNavigator::nextIndex(selectorIndex, total)); });
  buttonNavigator.onPreviousRelease([&] { moveSelection(ButtonNavigator::previousIndex(selectorIndex, total)); });
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) choose();
}

void ThemePickerActivity::pickerScreen(UiApp::ScreenType& screen, void* user) {
  static_cast<ThemePickerActivity*>(user)->buildPickerScreen(screen);
}

void ThemePickerActivity::buildPickerScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  setUiContentMargin(screen, renderer,
                     fui::Insets{static_cast<int16_t>(TouchHeaderBackButton::contentTop(renderer, mappedInput, safe.y)),
                                 static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
                                 static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height),
                                 static_cast<int16_t>(safe.x)});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  fui::ListProps props;
  props.labelText = screen.theme().bodyText;
  const auto fit = configureUiList(props, screen.theme(), screen.body());
  // Section headings take extra height; keep one row spare so the last never clips.
  visibleRows = std::max(1, fit - 1);
  const int total = static_cast<int>(rows.size());
  topIndex = initialViewportPending ? followListSelection(selectorIndex, 0, visibleRows, total)
                                    : scrollListBy(topIndex, 0, visibleRows, total);
  initialViewportPending = false;
  const int drawCount = std::min({visibleRows, static_cast<int>(WINDOW_SIZE), total - topIndex});
  for (int i = 0; i < drawCount; ++i) {
    const Row& row = rows[topIndex + i];
    auto& item = itemWindow[i];
    item = fui::ListItem{};
    item.label = row.label.c_str();
    item.value = isCurrent(row) ? tr(STR_IN_USE) : nullptr;
    item.actionValue = static_cast<int16_t>(topIndex + i);
    const int index = topIndex + i;
    if (index == 0) item.sectionHeading = tr(STR_UI_THEME);
    if (index == firstFrameRow) item.sectionHeading = tr(STR_FRAME);
  }
  props.items = itemWindow.data();
  props.count = static_cast<uint16_t>(drawCount);
  props.selectedIndex = selectorIndex - topIndex;
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.topIndex = 0;
  screen.list(props);
  fui::drawListScrollIndicator(screen.target(), screen.body(), static_cast<size_t>(total), visibleRows, topIndex,
                               screen.theme().listScrollWidth, screen.theme().listScrollSide,
                               screen.theme().listScrollInset);
}

void ThemePickerActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::draw(renderer, uiTarget, header, tr(STR_HOME_THEME), true);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_HOME_THEME), nullptr, true);
  }
  uiReady = false;
  renderUiApp(app, uiTarget);
  uiReady = true;
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer();
}
