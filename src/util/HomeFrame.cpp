#include "HomeFrame.h"

#include <Bitmap.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace HomeFrame {
namespace {
// One small cached choice; Home reads it on every render.
char chosen[MAX_NAME] = "";
bool loaded = false;

// Insets measured for `measuredFor`; recomputed when the choice changes.
Insets measured;
char measuredFor[MAX_NAME] = "";
bool haveMeasured = false;
bool measuredGreys = false;  // the measured frame is a 2-bit (4-tone) BMP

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
  haveMeasured = false;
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
  out.reserve(MAX_FRAMES);  // bounded below, so one allocation covers the whole listing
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

namespace {
// Clear column the artwork leaves around the screen's centre (see below).
bool measureInsets(const GfxRenderer& renderer, const char* name, Insets& out) {
  char path[sizeof("/frames/") + MAX_NAME];
  std::snprintf(path, sizeof(path), "%s/%s", DIR, name);
  HalFile file;
  if (!Storage.openFileForRead("FRM", path, file)) return false;
  Bitmap bitmap(file);
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  bool ok = bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() == width && bitmap.getHeight() == height;
  measuredGreys = ok && bitmap.hasGreyscale();
  // Two int16 bounds per row plus one packed row; ~3.5 KB, freed on return.
  const size_t rowBytes = static_cast<size_t>(bitmap.getRowBytes());
  const size_t packedBytes = static_cast<size_t>((width + 3) / 4);
  auto bounds = ok ? makeUniqueNoThrow<int16_t[]>(static_cast<size_t>(height) * 2) : nullptr;
  auto row = ok ? makeUniqueNoThrow<uint8_t[]>(rowBytes + packedBytes) : nullptr;
  if (!bounds || !row) {
    if (ok) LOG_ERR("FRM", "OOM measuring frame");
    file.close();
    return false;
  }
  int16_t* leftBound = bounds.get();            // first free x, scanning left from the centre
  int16_t* rightBound = bounds.get() + height;  // first dark x, scanning right from the centre
  const int centre = width / 2;
  for (int fileRow = 0; fileRow < height && ok; ++fileRow) {
    if (bitmap.readNextRow(row.get() + rowBytes, row.get()) != BmpReaderError::Ok) {
      ok = false;
      break;
    }
    const int y = bitmap.isTopDown() ? fileRow : height - 1 - fileRow;
    const uint8_t* packed = row.get() + rowBytes;
    const auto dark = [packed](const int x) {
      return ((packed[x >> 2] >> (6 - 2 * (x & 3))) & 3) < 3;
    };  // any grey is artwork
    int left = 0;
    for (int x = centre; x >= 0; --x) {
      if (dark(x)) {
        left = x + 1;
        break;
      }
    }
    int right = width;
    for (int x = centre; x < width; ++x) {
      if (dark(x)) {
        right = x;
        break;
      }
    }
    leftBound[y] = static_cast<int16_t>(left);
    rightBound[y] = static_cast<int16_t>(right);
  }
  file.close();
  if (!ok) return false;

  // The layout column is centred on the screen, so what matters per row is how
  // far it can reach either way before the artwork (the smaller of the two gaps).
  // Rows are taken outward from the middle while that column stays at least 55%
  // of the screen wide: a corner ornament (an elf on a ledge, a hanging bauble)
  // ends the usable area at its row instead of squeezing one side and pushing
  // everything off-centre.
  const int minHalf = width * 55 / 200;
  const auto reach = [&](const int y) { return std::min<int>(centre - leftBound[y], rightBound[y] - centre); };
  const int mid = height / 2;
  int half = reach(mid);
  if (half < minHalf) return false;
  int top = mid;
  int bottom = mid;
  bool up = true;
  bool down = true;
  for (int up_y = mid - 1, down_y = mid + 1; up || down; --up_y, ++down_y) {
    if (up) {
      if (up_y < 0 || std::min(half, reach(up_y)) < minHalf) {
        up = false;
      } else {
        half = std::min(half, reach(up_y));
        top = up_y;
      }
    }
    if (down) {
      if (down_y >= height || std::min(half, reach(down_y)) < minHalf) {
        down = false;
      } else {
        half = std::min(half, reach(down_y));
        bottom = down_y;
      }
    }
  }
  // A few pixels of breathing room, but leave thin frames exactly as before.
  const auto edge = [](const int clear) {
    const int value = clear > INSET ? clear + 6 : INSET;
    return static_cast<uint8_t>(std::min<int>(value, ScreenInsets::MAX_FRAME_INSET));
  };
  out.top = edge(top);
  out.bottom = edge(height - 1 - bottom);
  out.left = out.right = edge(centre - half);
  LOG_INF("FRM", "Frame %s clear area insets T%u R%u B%u L%u", name, out.top, out.right, out.bottom, out.left);
  return true;
}
}  // namespace

namespace {
// Outermost InsetScope only: the calibration the frame was widened from.
int scopeDepth = 0;
ScreenInsets calibration;
bool thickFrame = false;
}  // namespace

bool hintsIgnoreFrame() { return scopeDepth > 0 && thickFrame; }

const ScreenInsets& hintInsets(const GfxRenderer& renderer) {
  return hintsIgnoreFrame() ? calibration : renderer.getViewableInsets();
}

Insets insets(const GfxRenderer& renderer) {
  const char* name = current();
  if (name[0] == '\0') return Insets{};
  if (!haveMeasured || std::strcmp(measuredFor, name) != 0) {
    Insets result;  // all INSET unless measuring succeeds
    measuredGreys = false;
    if (!measureInsets(renderer, name, result)) result = Insets{};
    measured = result;
    std::strncpy(measuredFor, name, sizeof(measuredFor) - 1);
    measuredFor[sizeof(measuredFor) - 1] = '\0';
    haveMeasured = true;
  }
  return measured;
}

InsetScope::InsetScope(GfxRenderer& renderer) : renderer(renderer), saved(renderer.getViewableInsets()) {
  if (current()[0] == '\0') return;
  const Insets frame = insets(renderer);
  ScreenInsets widened = saved;
  widened.edges[0] = std::max(widened.edges[0], frame.top);
  widened.edges[1] = std::max(widened.edges[1], frame.right);
  widened.edges[2] = std::max(widened.edges[2], frame.bottom);
  widened.edges[3] = std::max(widened.edges[3], frame.left);
  if (!widened.fitsFrame()) return;
  renderer.setViewableInsets(widened);
  active = true;
  if (scopeDepth++ == 0) {
    calibration = saved;
    thickFrame = frame.top > INSET || frame.right > INSET || frame.bottom > INSET || frame.left > INSET;
  }
}

InsetScope::~InsetScope() {
  if (!active) return;
  --scopeDepth;
  renderer.setViewableInsets(saved);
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
void preview(const char* fileName) {
  load();
  const size_t len = fileName ? std::strlen(fileName) : 0;
  if (len == 0) {
    chosen[0] = '\0';
  } else if (isFrameFileName(fileName, len)) {
    std::memcpy(chosen, fileName, len + 1);
  } else {
    return;
  }
  haveMeasured = false;
}

bool hasGreys(const GfxRenderer& renderer) {
  if (current()[0] == '\0') return false;
  (void)insets(renderer);  // measures (and notes greys) once per chosen frame
  return measuredGreys;
}
}  // namespace HomeFrame
