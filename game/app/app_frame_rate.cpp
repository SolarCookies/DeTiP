// app_frame_rate, native: the frame rate fixes (stage 1's support module frame_rate, docs/detip.md, Frame rate fixes).
// The game was written for the console's 30 frames a second and steps once per rendered frame by the frame's measured
// length (app_ticker.h); most logic multiplies by it and keeps its pace at any frame rate. What steps a fixed amount
// each frame instead asks Enabled() and scales the amount to the frame's length in console frames, so the game runs at
// the console's speed with vsync on, off or at any refresh rate. They are always on.

#include "game/app/app_frame_rate.h"

#include <algorithm>
#include <cmath>

#include "core/native_libm.h"
#include "game/app/app_ticker.h"
#include "platform/platform_time.h"

namespace detip::native::frame_rate {

namespace {

// The console frame clock: whether a console frame falls due in this frame, and how many console frames this frame lies
// past the last one (before it when negative).
struct ConsoleFrameClock_s {
  bool due = true;
  float phase = 0.0f;
};
ConsoleFrameClock_s g_consoleFrameClock;

// This frame's step of the rings of samples, which all fill in time with each other.
SampleStep_s g_sampleStep = {0.0f, 1.0f};

// Moves the rings' step on to a frame of `frames` console frames. A frame about as long as a console frame fills one
// whole slot, as every frame does in the original, so that at 30 frames a second the rings are the original's however
// unevenly the frames come.
void StartSampleStep(float frames) {
  constexpr float kUneven = 0.1f;
  if (std::fabs(frames - 1.0f) <= kUneven) {
    g_sampleStep = {0.0f, 1.0f};
    return;
  }
  const float reached = g_sampleStep.filled + g_sampleStep.slots;
  g_sampleStep = {reached - std::floor(reached), frames};
}

}  // namespace

bool Enabled() {
  return true;
}

// The frame's seconds as the game steps by them, at most five 60 Hz retraces.
float FrameSeconds() {
  return app::appGetDeltaTick();
}

// Moves the console frame clock and the rings' step on by the frame's seconds; called once a frame, as soon as they are
// measured. A console frame falls due on the frame nearest to its time, so at 30 frames a second every frame is one,
// however unevenly they come. Never more than one a frame: below 30 frames a second every frame is one too, as in the
// original.
void StartFrame() {
  constexpr float kNearest = 0.5f;
  const float frames = ConsoleFrames(FrameSeconds());
  StartSampleStep(frames);
  ConsoleFrameClock_s& clock = g_consoleFrameClock;
  clock.phase += frames;
  clock.due = clock.phase >= kNearest;
  if (clock.due) {
    clock.phase = std::min(clock.phase - 1.0f, kNearest);
  }
}

// Whether a console frame falls due in this frame: for what the original does once a frame and no share of a frame can
// stand for, such as a change of sign, a random draw or a count of frames.
bool ConsoleFrameDue() {
  return g_consoleFrameClock.due;
}

// How many console frames this frame lies past the last one due, from -0.5 to 0.5 (0 on every frame at exactly 30 frames
// a second): added to a count of console frames, it gives a time that moves evenly at any frame rate.
float ConsoleFramePhase() {
  return g_consoleFrameClock.phase;
}

// This frame's step of a ring of samples the original adds one to each frame (the cameras' smoothing), so the ring spans
// the same time at any frame rate.
SampleStep_s SampleStep() {
  return g_sampleStep;
}

// How many of the console's frames `seconds` is.
float ConsoleFrames(float seconds) {
  return seconds * static_cast<float>(platform::kConsoleFrameRate);
}

// A share of a gap closed once per console frame, as the share closed over `seconds`: over one console frame the share
// itself to the last bit, and a share of the whole gap or more as it is.
float ShareOver(float share, float seconds) {
  const float frames = ConsoleFrames(seconds);
  if (frames == 1.0f || share >= 1.0f) {
    return share;
  }
  return 1.0f - libm::Pow(1.0f - share, frames);
}

// A factor kept once per console frame, as the factor kept over `seconds`.
float KeepOver(float keep, float seconds) {
  return libm::Pow(keep, ConsoleFrames(seconds));
}

}  // namespace detip::native::frame_rate

namespace detip::native::platform {

// The same, as the animals' walk to a destination names them.
bool FrameRateFixesEnabled() {
  return frame_rate::Enabled();
}

float FrameRateFrameSeconds() {
  return frame_rate::FrameSeconds();
}

float FrameRateKeepOver(float keep, float seconds) {
  return frame_rate::KeepOver(keep, seconds);
}

}  // namespace detip::native::platform
