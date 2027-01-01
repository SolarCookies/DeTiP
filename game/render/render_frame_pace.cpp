// render_frame_pace, native only (render_frame_pace.h).

#include "game/render/render_frame_pace.h"

#include <thread>

namespace detip::native::render {

namespace {

// How long before a precise wait's time the sleep ends and the spin starts: more than the system's sleep oversleeps by.
constexpr std::chrono::microseconds kSpinMargin{2000};

}  // namespace

void FramePace::Wait(uint32_t framesPerSecond, bool precise) {
  const std::chrono::nanoseconds frame{1'000'000'000 / framesPerSecond};
  const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
  if (now >= next_) {
    next_ = now + frame;
    return;
  }
  if (precise) {
    const std::chrono::steady_clock::time_point wake = next_ - kSpinMargin;
    if (now < wake) {
      std::this_thread::sleep_until(wake);
    }
    while (std::chrono::steady_clock::now() < next_) {
      std::this_thread::yield();
    }
  } else {
    std::this_thread::sleep_until(next_);
  }
  next_ += frame;
}

}  // namespace detip::native::render
