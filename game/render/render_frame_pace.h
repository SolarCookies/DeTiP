#pragma once

// render_frame_pace, native only: the main loop's frames kept to a rate, at the end of each frame (render_device.cpp):
// the PC settings' Frame Rate Limit for a window on screen, and 60 a second for a hidden window with v-sync on, whose
// present never waits for a display. A frame that came late starts the count again rather than being made up for, so a
// slow stretch is never followed by a burst of quick frames.

#include <chrono>
#include <cstdint>

namespace detip::native::render {

class FramePace {
 public:
  // Waits until the next frame of `framesPerSecond` is due. `precise` sleeps to just short of it and spins the rest,
  // for a limit the player sees, where the system's sleep would wake a millisecond or more late; otherwise the whole
  // wait is slept, which is close enough for a hidden window and costs no processor time.
  void Wait(uint32_t framesPerSecond, bool precise);

 private:
  std::chrono::steady_clock::time_point next_{};  // when the next frame is due
};

}  // namespace detip::native::render
