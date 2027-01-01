#pragma once

// Start and Back pressed together are the guide's button (platform_guide.h) and no press of the game's, on a controller
// whose own guide button the program never sees (a Steam Deck's is Steam's). Nobody presses two buttons in the same
// frame, so the first of them waits a moment for the other before the game hears of it.

#include <cstdint>

#include "platform/platform_input.h"
#include "platform/platform_time.h"

namespace detip::native::platform::input {

// One controller's.
class GuideButtons {
 public:
  static constexpr uint16_t kBoth = pad_button::kStart | pad_button::kBack;
  // How long the first waits: longer than two thumbs pressing at once are apart, and too short to be felt on a pause.
  static constexpr double kWaitSeconds = 0.07;

  // What the game reads of the buttons held this frame.
  uint16_t Take(uint16_t buttons, Ticks now) {
    const uint16_t held = buttons & kBoth;
    const uint16_t others = buttons & ~kBoth;
    switch (state_) {
      case State::kIdle:
        if (held == 0) return buttons;
        first_ = held;
        since_ = now;
        state_ = held == kBoth ? State::kGuide : State::kWaiting;
        return others;
      case State::kWaiting:
        if (held == kBoth) {
          state_ = State::kGuide;
          return others;
        }
        if (held == 0) {
          // A tap shorter than the wait: the game has it for this one frame.
          state_ = State::kIdle;
          return others | first_;
        }
        if (now - since_ < SecondsToTicks(kWaitSeconds)) return others;
        state_ = State::kGame;
        return buttons;
      case State::kGame:
        if (held == 0) state_ = State::kIdle;
        if (held != kBoth) return buttons;
        // The second came late: the guide opens all the same, and both are its own until they are let go.
        state_ = State::kGuide;
        return others;
      case State::kGuide:
        if (held == 0) state_ = State::kIdle;
        return others;
    }
    return buttons;
  }

 private:
  enum class State : uint8_t { kIdle, kWaiting, kGame, kGuide };

  State state_ = State::kIdle;
  uint16_t first_ = 0;
  Ticks since_ = 0;
};

}  // namespace detip::native::platform::input
