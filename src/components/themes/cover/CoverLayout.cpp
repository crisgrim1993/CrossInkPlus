#include "CoverLayout.h"

#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>

CoverLayout CoverLayout::coverPreset() {
  CoverLayout layout;
  layout.page = Page::Cover;
  layout.sideBooks = false;
  layout.titleBox = true;
  layout.icons = Icons::Classic;
  layout.menu = Menu::Cards;  // boxed cards read over a full-page cover
  std::snprintf(layout.name, sizeof(layout.name), "Cover");
  return layout;
}

CoverLayout CoverLayout::quietPreset() {
  CoverLayout layout;
  layout.page = Page::Quiet;
  layout.sideBooks = true;
  layout.titleBox = false;
  layout.icons = Icons::Carousel;
  std::snprintf(layout.name, sizeof(layout.name), "Quiet");
  return layout;
}

namespace {
bool readBool(JsonVariantConst value, bool& target) {
  if (!value.is<bool>()) return false;
  target = value.as<bool>();
  return true;
}
}  // namespace

bool parseCoverLayout(const char* json, const size_t length, CoverLayout& out) {
  if (json == nullptr || length == 0 || length > CoverLayout::MAX_FILE_BYTES) return false;
  JsonDocument doc;
  if (deserializeJson(doc, json, length)) return false;
  if (!doc.is<JsonObjectConst>()) return false;

  CoverLayout layout = CoverLayout::quietPreset();
  const JsonObjectConst root = doc.as<JsonObjectConst>();

  if (root["name"].is<const char*>()) {
    std::snprintf(layout.name, sizeof(layout.name), "%s", root["name"].as<const char*>());
  } else {
    layout.name[0] = '\0';
  }
  if (root["page"].is<const char*>()) {
    const char* page = root["page"].as<const char*>();
    if (!std::strcmp(page, "cover")) layout.page = CoverLayout::Page::Cover;
    if (!std::strcmp(page, "quiet")) layout.page = CoverLayout::Page::Quiet;
  }
  // The cover that fills the page has no room for books beside it.
  readBool(root["sideBooks"], layout.sideBooks);
  readBool(root["titleBox"], layout.titleBox);
  readBool(root["author"], layout.author);
  readBool(root["progress"], layout.progress);
  readBool(root["cardLabel"], layout.cardLabel);
  readBool(root["dots"], layout.dots);
  if (root["cards"].is<int>()) {
    const int cards = root["cards"].as<int>();
    if (cards == 3 || cards == 5 || cards == 7) layout.cards = static_cast<uint8_t>(cards);
  }
  if (root["menu"].is<const char*>()) {
    const char* menu = root["menu"].as<const char*>();
    if (!std::strcmp(menu, "row")) layout.menu = CoverLayout::Menu::Row;
    if (!std::strcmp(menu, "cards")) layout.menu = CoverLayout::Menu::Cards;
  }
  if (root["icons"].is<const char*>()) {
    const char* icons = root["icons"].as<const char*>();
    if (!std::strcmp(icons, "carousel")) layout.icons = CoverLayout::Icons::Carousel;
    if (!std::strcmp(icons, "classic")) layout.icons = CoverLayout::Icons::Classic;
  }
  if (layout.page == CoverLayout::Page::Cover) layout.sideBooks = false;

  out = layout;
  return true;
}
