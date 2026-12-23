#include "HomeThemes.h"

#include <HalGPIO.h>
#include <Logging.h>

#include "CrossPointSettings.h"
#include "components/UITheme.h"

namespace HomeThemes {
namespace {
using T = CrossPointSettings::UI_THEME;
// Static table in flash: Settings > UI Theme order.
// InkyDinky keeps four Home themes; Classic, Lyra, Lyra Extended and
// RoundedRaff were retired (saved values map to Lyra Carousel).
constexpr Entry ALL[] = {
    {T::QUIET, StrId::STR_THEME_QUIET},           {T::LYRA_CAROUSEL, StrId::STR_THEME_LYRA_CAROUSEL},
    {T::DASHBOARD, StrId::STR_THEME_DASHBOARD},   {T::MINIMAL, StrId::STR_THEME_MINIMAL},
    {T::COVER_GRID, StrId::STR_THEME_COVER_GRID},
};
static_assert(sizeof(ALL) / sizeof(ALL[0]) <= MAX_THEMES, "theme table exceeds capacity");

bool isAvailable(const uint8_t theme) {
  if (theme == T::COVER_GRID) return UITheme::supportsCoverGrid();
  // Matches SettingsList: button-only themes are hidden on touch devices.
  if (gpio.hasTouch() && theme == T::QUIET) {
    return false;
  }
  return true;
}
}  // namespace

int available(Entry* out) {
  int count = 0;
  for (const Entry& entry : ALL) {
    if (isAvailable(entry.value)) out[count++] = entry;
  }
  return count;
}

uint8_t next(const uint8_t current) {
  Entry themes[MAX_THEMES];
  const int count = available(themes);
  if (count == 0) return current;
  for (int i = 0; i < count; ++i) {
    if (themes[i].value == current) return themes[(i + 1) % count].value;
  }
  return themes[0].value;
}

void apply(const uint8_t theme) {
  SETTINGS.uiTheme = theme;
  if (!SETTINGS.saveToFile()) LOG_ERR("THM", "Theme change not saved");
  UITheme::getInstance().reload();
}
}  // namespace HomeThemes
