#include "ThemeLayouts.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#include "CrossPointSettings.h"

namespace ThemeLayouts {
namespace {
char chosen[MAX_NAME] = "";
bool chosenLoaded = false;

CoverLayout cached = CoverLayout::quietPreset();
uint8_t cachedTheme = 0xFF;
char cachedFile[MAX_NAME] = "";
bool haveCached = false;

bool isLayoutFileName(const char* name, const size_t len) {
  if (len < 6 || len >= MAX_NAME || name[0] == '.') return false;
  if (std::strchr(name, '/') || std::strchr(name, '\\')) return false;
  const char* ext = name + len - 5;
  return ext[0] == '.' && std::tolower(static_cast<unsigned char>(ext[1])) == 'j' &&
         std::tolower(static_cast<unsigned char>(ext[2])) == 's' &&
         std::tolower(static_cast<unsigned char>(ext[3])) == 'o' &&
         std::tolower(static_cast<unsigned char>(ext[4])) == 'n';
}

void loadChoice() {
  if (chosenLoaded) return;
  chosenLoaded = true;
  chosen[0] = '\0';
  if (!Storage.exists(CHOICE_PATH)) return;
  char buffer[MAX_NAME] = {};
  const size_t n = Storage.readFileToBuffer(CHOICE_PATH, buffer, sizeof(buffer), sizeof(buffer) - 1);
  size_t len = std::min(n, sizeof(buffer) - 1);
  while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r' || buffer[len - 1] == ' ')) --len;
  buffer[len] = '\0';
  if (isLayoutFileName(buffer, len)) {
    std::memcpy(chosen, buffer, len + 1);
  } else if (len > 0) {
    LOG_ERR("THL", "Ignoring invalid layout choice");
  }
}

// Reads and parses one layout file. Heap, not stack: up to 2 KB, freed on return.
bool loadFile(const char* fileName, CoverLayout& out) {
  char path[sizeof("/themes/") + MAX_NAME];
  std::snprintf(path, sizeof(path), "%s/%s", DIR, fileName);
  auto buffer = makeUniqueNoThrow<char[]>(CoverLayout::MAX_FILE_BYTES + 1);
  if (!buffer) {
    LOG_ERR("THL", "OOM reading layout %s", fileName);
    return false;
  }
  if (!Storage.exists(path)) {
    LOG_ERR("THL", "Layout not found: %s", path);
    return false;
  }
  const size_t n = Storage.readFileToBuffer(path, buffer.get(), CoverLayout::MAX_FILE_BYTES + 1,
                                            CoverLayout::MAX_FILE_BYTES + 1);
  if (!parseCoverLayout(buffer.get(), n, out)) {
    LOG_ERR("THL", "Layout is not valid or too large: %s", path);
    return false;
  }
  return true;
}
}  // namespace

void list(std::vector<std::string>& out) {
  out.clear();
  HalFile dir = Storage.open(DIR);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    return;
  }
  char name[MAX_NAME];
  for (HalFile entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    const size_t len = entry.getName(name, sizeof(name));
    const bool isDir = entry.isDirectory();
    entry.close();
    if (!isDir && isLayoutFileName(name, len)) {
      out.emplace_back(name, len);
      if (out.size() >= MAX_LAYOUTS) break;
    }
  }
  dir.close();
  std::sort(out.begin(), out.end());
}

bool hasAny() {
  std::vector<std::string> files;
  list(files);
  return !files.empty();
}

std::string displayName(const std::string& fileName) {
  size_t start = 0;
  while (start < fileName.size() && std::isdigit(static_cast<unsigned char>(fileName[start]))) ++start;
  if (start > 0 && start < fileName.size() && (fileName[start] == ' ' || fileName[start] == '-')) {
    ++start;
  } else {
    start = 0;
  }
  const size_t dot = fileName.rfind('.');
  std::string name = fileName.substr(start, (dot == std::string::npos ? fileName.size() : dot) - start);
  std::replace(name.begin(), name.end(), '_', ' ');
  return name.empty() ? fileName : name;
}

const char* current() {
  loadChoice();
  return chosen;
}

bool set(const char* fileName) {
  loadChoice();
  const size_t len = fileName ? std::strlen(fileName) : 0;
  haveCached = false;
  if (len == 0) {
    chosen[0] = '\0';
    if (Storage.exists(CHOICE_PATH) && !Storage.remove(CHOICE_PATH)) {
      LOG_ERR("THL", "Cannot clear layout choice");
      return false;
    }
    return true;
  }
  if (!isLayoutFileName(fileName, len)) {
    LOG_ERR("THL", "Invalid layout name");
    return false;
  }
  if (!Storage.writeFile(CHOICE_PATH, String(fileName))) {
    LOG_ERR("THL", "Cannot save layout choice");
    return false;
  }
  std::memcpy(chosen, fileName, len + 1);
  return true;
}

void invalidate() { haveCached = false; }

const CoverLayout& active() {
  const uint8_t theme = SETTINGS.uiTheme;
  const char* file = theme == CrossPointSettings::UI_THEME::CUSTOM_LAYOUT ? current() : "";
  if (haveCached && cachedTheme == theme && std::strcmp(cachedFile, file) == 0) return cached;

  CoverLayout layout = CoverLayout::quietPreset();
  if (theme == CrossPointSettings::UI_THEME::FULL_COVER) {
    layout = CoverLayout::coverPreset();
  } else if (theme == CrossPointSettings::UI_THEME::CUSTOM_LAYOUT) {
    if (file[0] == '\0' || !loadFile(file, layout)) layout = CoverLayout::quietPreset();
  }
  cached = layout;
  cachedTheme = theme;
  std::snprintf(cachedFile, sizeof(cachedFile), "%s", file);
  haveCached = true;
  return cached;
}
}  // namespace ThemeLayouts
