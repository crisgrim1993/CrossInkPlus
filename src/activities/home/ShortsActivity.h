#pragma once
#include <cstdint>
#include <string>

#include "activities/Activity.h"

// Home > Shorts: one short passage from a random EPUB in the library at a time.
// Select shows another; Right opens the book at the reader's own place (the
// saved reading position is never changed by browsing passages).
class ShortsActivity final : public Activity {
 public:
  ShortsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput);
  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class State : uint8_t { Start, Showing, Empty };

  bool pickBook(std::string& path);
  bool loadPassage(const std::string& path);
  void showAnother();
  uint32_t nextRandom();

  State state = State::Start;
  uint32_t rngState = 0;
  std::string bookPath;
  std::string bookTitle;
  std::string bookAuthor;
  std::string passage;
};
