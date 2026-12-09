#pragma once

#include <string>
#include <vector>

#include "components/themes/cover/CoverLayout.h"

// Home layout files for the Custom theme: small JSON files in /themes on the SD
// card (see CoverLayout.h for the format). The chosen file name is kept in a
// one-line text file so it survives restarts without touching settings.
namespace ThemeLayouts {
constexpr const char* DIR = "/themes";
constexpr const char* CHOICE_PATH = "/.crosspoint/home_layout.txt";
constexpr size_t MAX_LAYOUTS = 16;
constexpr size_t MAX_NAME = 64;

// Layout file names in DIR, sorted (so a "01 " prefix sets the order).
void list(std::vector<std::string>& out);
bool hasAny();
// "02 Soft Books.json" -> "Soft Books" (the file's own "name" is not read here).
std::string displayName(const std::string& fileName);

// Chosen layout file name, or "" for none.
const char* current();
bool set(const char* fileName);

// The layout Home should draw right now: the Cover or Quiet preset for those
// themes, the chosen file for Custom (Quiet when no file loads). Cached; reloads
// when the theme or chosen file changes.
const CoverLayout& active();
// Forget the cached file (after the SD card changed).
void invalidate();
}  // namespace ThemeLayouts
