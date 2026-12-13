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
// Every layout keeps at least this many pixels clear of each screen edge when a
// frame is chosen. Thicker frames are measured (see insets()).
constexpr uint8_t INSET = 30;
constexpr size_t MAX_FRAMES = 32;
constexpr size_t MAX_NAME = 64;

// How far the chosen frame's artwork reaches in from each screen edge, so a
// layout can use the clear area inside it. Measured once per chosen frame by
// scanning the BMP (never less than INSET; capped at ScreenInsets::MAX_FRAME_INSET).
struct Insets {
  uint8_t top = INSET;
  uint8_t right = INSET;
  uint8_t bottom = INSET;
  uint8_t left = INSET;
};
// All INSET when no frame is chosen or it cannot be measured.
Insets insets(const GfxRenderer& renderer);

// Chosen frame file name (no directory), or "" for none.
const char* current();
// Saves the choice; "" removes it. Returns false when the choice file cannot be written.
bool set(const char* fileName);
// Shows a frame (or none, for "") without saving the choice: the theme picker's live
// preview. Pass the saved choice back to undo it, or call set() to keep it.
void preview(const char* fileName);
// Frame files in DIR, sorted by name (so a "01 " prefix sets the order).
void list(std::vector<std::string>& out);
// "03 Ovals.bmp" -> "Ovals".
std::string displayName(const std::string& fileName);

// A frame whose artwork reaches more than INSET from some edge (a "thick" frame)
// would squeeze the four front-button hints, which sit at fixed physical spots.
// While such a frame is laid out, hints use the screen calibration alone and are
// drawn again on top of the frame (see HomeActivity::render).
const ScreenInsets& hintInsets(const GfxRenderer& renderer);
bool hintsIgnoreFrame();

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

// True when the chosen frame is a 4-tone (2-bit) BMP. Home then adds a grey pass
// after its black-and-white refresh so the frame shows its true greys; a 1-bit
// frame needs no extra refresh.
bool hasGreys(const GfxRenderer& renderer);
}  // namespace HomeFrame
