#pragma once

#include <I18n.h>

#include <cstdint>

// Themes this device can show, in the same order as Settings > UI Theme, so
// the Home shortcut and picker never offer one the device would refuse.
namespace HomeThemes {
struct Entry {
  uint8_t value;
  StrId name;
};
constexpr int MAX_THEMES = 10;

// Fills out (capacity MAX_THEMES) and returns how many themes are available.
int available(Entry* out);
// The theme after `current` in that order, wrapping round.
uint8_t next(uint8_t current);
// Saves and applies a theme. Callers rebuild Home afterwards.
void apply(uint8_t theme);
}  // namespace HomeThemes
