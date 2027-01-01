// gl_ticker, native: the frame clock, from the performance counter to the game's fixed 60 Hz steps.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/gl/gl.h"
#include "game/gl/gl_pending.h"
#include "game/video/video.h"
#include "ml/ml_fpu.h"

#pragma clang fp contract(off)

namespace detip::native::gl {

namespace {

constexpr float kMaxRetracesPerFrame = 5.0f;                          // 0x820E6E90: the longest frame the game steps
constexpr float kStepsPerSecond = std::bit_cast<float>(0x426FFFFFu);  // 0x821612C8: 60 less one ulp

}  // namespace

glTickerWorkspace_s* glTickerGetWorkspace() {
  static glTickerWorkspace_s workspace{};
  return &workspace;
}

float glTickerGetSecs() {
  return glTickerGetWorkspace()->secs;
}

// glTickerTick(): measures the last frame. realSecs is its real length; secs the same clamped to five retraces (a NaN
// is not clamped); count and remainder split secs plus the carried remainder into whole 60 Hz steps and a fraction.
void glTickerTick() {
  const float retrace = glTickerGetRetraceSecs();
  const uint64_t counter = platform::QueryPerformanceCounter();
  glTickerWorkspace_s& ticker = *glTickerGetWorkspace();
  const uint64_t elapsed = counter - platform::StartupPerformanceCounter();
  const uint64_t ticks = elapsed - ticker.prev;
  ticker.prev = elapsed;
  const double tickSecs = static_cast<double>(ticks);
  const double frequency = static_cast<double>(platform::PerformanceFrequency());
  ticker.realSecs = static_cast<float>(tickSecs / frequency);
  ticker.secsPrev = ticker.secs;
  const float maxSecs = retrace * kMaxRetracesPerFrame;
  const float secs = std::min(ticker.realSecs, maxSecs);
  const float steps = ticker.remainder + secs * kStepsPerSecond;
  ticker.secs = secs;
  ticker.count = ml::fpu::ConvertToInt32TowardZero(steps);
  ticker.remainder = steps - static_cast<float>(ticker.count);
}
DETIP_NATIVE(sub_82227880, glTickerTick);

// glTickerGetRetraceSecs(): the length of one display retrace, 1/50 s in 50 Hz video modes, else 1/60 s.
float glTickerGetRetraceSecs() {
  const uint32_t* videoMode = video::videoMainGetModeFlags();
  const bool pal = videoMode[0] != 0 && videoMode[1] == 0;
  const int32_t hertz = pal ? 50 : 60;
  return 1.0f / static_cast<float>(hertz);
}
DETIP_NATIVE(sub_822279A0, glTickerGetRetraceSecs);

}  // namespace detip::native::gl
