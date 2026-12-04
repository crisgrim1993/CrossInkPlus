#include "HomeFrame.h"

#include <Bitmap.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace HomeFrame {
namespace {
// One small cached choice; Home reads it on every render.
char chosen[MAX_NAME] = "";
bool loaded = false;

bool isFrameFileName(const char* name, const size_t len) {
  if (len < 5 || len >= MAX_NAME || name[0] == '.') return false;
  if (std::strchr(name, '/') || std::strchr(name, '\\')) return false;
  const char* ext = name + len - 4;
  return std::tolower(static_cast<unsigned char>(ext[1])) == 'b' &&
         std::tolower(static_cast<unsigned char>(ext[2])) == 'm' &&
         std::tolower(static_cast<unsigned char>(ext[3])) == 'p' && ext[0] == '.';
}

void load() {
  if (loaded) return;
  loaded = true;
  chosen[0] = '\0';
  if (!Storage.exists(CHOICE_PATH)) return;
  char buffer[MAX_NAME] = {};
  const size_t n = Storage.readFileToBuffer(CHOICE_PATH, buffer, sizeof(buffer), sizeof(buffer) - 1);
  size_t len = std::min(n, sizeof(buffer) - 1);
  while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r' || buffer[len - 1] == ' ')) --len;
  buffer[len] = '\0';
  if (isFrameFileName(buffer, len)) {
    std::memcpy(chosen, buffer, len + 1);
  } else if (len > 0) {
    LOG_ERR("FRM", "Ignoring invalid frame choice");
  }
}
}  // namespace

const char* current() {
  load();
  return chosen;
}

bool set(const char* fileName) {
  load();
  const size_t len = fileName ? std::strlen(fileName) : 0;
  if (len == 0) {
    chosen[0] = '\0';
    if (Storage.exists(CHOICE_PATH) && !Storage.remove(CHOICE_PATH)) {
      LOG_ERR("FRM", "Cannot clear frame choice");
      return false;
    }
    return true;
  }
  if (!isFrameFileName(fileName, len)) {
    LOG_ERR("FRM", "Invalid frame name");
    return false;
  }
  if (!Storage.writeFile(CHOICE_PATH, String(fileName))) {
    LOG_ERR("FRM", "Cannot save frame choice");
    return false;
  }
  std::memcpy(chosen, fileName, len + 1);
  return true;
}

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
    if (!isDir && isFrameFileName(name, len)) {
      out.emplace_back(name, len);
      if (out.size() >= MAX_FRAMES) break;
    }
  }
  dir.close();
  std::sort(out.begin(), out.end());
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

InsetScope::InsetScope(GfxRenderer& renderer) : renderer(renderer), saved(renderer.getViewableInsets()) {
  if (current()[0] == '\0') return;
  ScreenInsets widened = saved;
  for (auto& edge : widened.edges) edge = std::max(edge, INSET);
  if (!widened.valid()) return;
  renderer.setViewableInsets(widened);
  active = true;
}

InsetScope::~InsetScope() {
  if (active) renderer.setViewableInsets(saved);
}

bool draw(GfxRenderer& renderer) {
  const char* name = current();
  if (name[0] == '\0') return false;
  char path[sizeof("/frames/") + MAX_NAME];
  std::snprintf(path, sizeof(path), "%s/%s", DIR, name);
  HalFile file;
  if (!Storage.openFileForRead("FRM", path, file)) {
    LOG_ERR("FRM", "Frame not found: %s", path);
    return false;
  }
  // Dithering stays off: white must remain transparent over the theme.
  Bitmap bitmap(file);
  const BmpReaderError parsed = bitmap.parseHeaders();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  bool drawn = false;
  if (parsed != BmpReaderError::Ok) {
    LOG_ERR("FRM", "Frame header invalid: %s (%s)", path, Bitmap::errorToString(parsed));
  } else if (bitmap.getWidth() != width || bitmap.getHeight() != height) {
    // Portrait artwork only; skip rather than stretch in landscape.
    LOG_DBG("FRM", "Frame %dx%d does not match screen %dx%d", bitmap.getWidth(), bitmap.getHeight(), width, height);
  } else {
    drawn = renderer.drawBitmap(bitmap, 0, 0, width, height);
    if (!drawn) LOG_ERR("FRM", "Frame draw failed: %s", path);
  }
  file.close();
  return drawn;
}
}  // namespace HomeFrame
