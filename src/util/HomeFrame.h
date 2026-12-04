#pragma once

#include <ScreenInsets.h>

#include <string>
#include <vector>

class GfxRenderer;

// Decorative frame drawn around Home on every theme. Frames are full-screen
// 1-bit BMPs in /frames on the SD card; white pixels are transparent. The
// chosen file name is kept in a small text file so it survives restarts
// without touching the settings format.
namespace HomeFrame {
constexpr const char* DIR = "/frames";
constexpr const char* CHOICE_PATH = "/.crosspoint/home_frame.txt";
// Frame artwork must stay within this many pixels of each screen edge.
// Within ScreenInsets::MAX_INSET so it can ride on screen calibration.
constexpr uint8_t INSET = 30;
constexpr size_t MAX_FRAMES = 32;
constexpr size_t MAX_NAME = 64;

// Chosen frame file name (no directory), or "" for none.
const char* current();
// Saves the choice; "" removes it. Returns false when the choice file cannot be written.
bool set(const char* fileName);
// Frame files in DIR, sorted by name (so a "01 " prefix sets the order).
void list(std::vector<std::string>& out);
// "03 Ovals.bmp" -> "Ovals".
std::string displayName(const std::string& fileName);

// While alive, widens the renderer's viewable insets so theme layouts keep
// clear of the frame, then restores the user's screen calibration.
class InsetScope {
 public:
  explicit InsetScope(GfxRenderer& renderer);
  ~InsetScope();
  InsetScope(const InsetScope&) = delete;
  InsetScope& operator=(const InsetScope&) = delete;

 private:
  GfxRenderer& renderer;
  ScreenInsets saved;
  bool active = false;
};

// Draws the chosen frame over the frame buffer. Returns false when no frame
// is chosen or it cannot be drawn (wrong size, missing or unreadable file).
bool draw(GfxRenderer& renderer);
}  // namespace HomeFrame
