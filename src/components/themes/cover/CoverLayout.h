#pragma once

#include <cstddef>
#include <cstdint>

// What the Cover / Quiet / Custom Home page draws. The built-in themes are two
// presets of this; the Custom theme reads one from a small JSON file on the SD
// card (/themes/*.json), so a new look needs a file, not a firmware build.
//
// Example file:
//   {
//     "name": "My Quiet",
//     "page": "quiet",          // "quiet" = white page, "cover" = cover fills the page
//     "sideBooks": true,        // previous and next book beside the cover (quiet only)
//     "titleBox": false,        // title block inside a rounded box
//     "author": true,
//     "progress": true,
//     "menu": "row",           // "row" = the Lyra Carousel's icon row, "cards" = boxed icon cards
//     "cards": 5,               // visible icon cards: 3, 5 or 7 (cards menu only)
//     "cardLabel": true,        // the selected card's name under the row
//     "dots": true,
//     "icons": "carousel"       // cards menu only: "carousel" (Lyra Carousel set) or "classic"
//   }
// Unknown keys are ignored; wrong types or out-of-range values keep the default.
struct CoverLayout {
  enum class Page : uint8_t { Cover = 0, Quiet = 1 };
  enum class Icons : uint8_t { Classic = 0, Carousel = 1 };
  // Row: the Lyra Carousel's row of icons with the selected name above it. Cards: boxed icon cards.
  enum class Menu : uint8_t { Cards = 0, Row = 1 };

  static constexpr size_t MAX_NAME = 32;
  static constexpr size_t MAX_FILE_BYTES = 2048;

  Page page = Page::Quiet;
  bool sideBooks = false;
  bool titleBox = false;
  bool author = true;
  bool progress = true;
  uint8_t cards = 5;  // 3, 5 or 7
  bool cardLabel = true;
  bool dots = true;
  Icons icons = Icons::Carousel;  // cards menu only
  Menu menu = Menu::Row;
  char name[MAX_NAME] = "";

  // The two built-in themes.
  static CoverLayout coverPreset();
  static CoverLayout quietPreset();
};

// Parses a layout file. Starts from the Quiet preset, so a file only needs the
// keys it changes. Returns false (and leaves `out` untouched) when the text is
// not a JSON object or is too large.
bool parseCoverLayout(const char* json, size_t length, CoverLayout& out);
