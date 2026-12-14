#pragma once
#include <cstdint>
#include <string>

#include "activities/Activity.h"

// Home > Shorts: one short passage from a random EPUB in the library at a time.
// Select shows another; Left saves the passage to My Board; Right jumps into
// the book at the passage. A jump is a visit: Back in the reader returns to
// the reader's own place, and saved reading progress is not moved.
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
  void savePassage();
  void jumpToPassage();
  uint32_t nextRandom();

  State state = State::Start;
  uint32_t rngState = 0;
  std::string bookPath;
  std::string bookTitle;
  std::string bookAuthor;
  std::string passage;
  uint16_t passageSpine = 0;
  float passageProgress = 0.0f;
  bool saved = false;
};
