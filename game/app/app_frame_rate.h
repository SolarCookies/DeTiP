#pragma once

// app_frame_rate, native: per frame amounts taken by time, so the game keeps the console's speed at any frame rate
// (app_frame_rate.cpp says how and why).

namespace detip::native::frame_rate {

// How a ring that keeps one sample a console frame moves on in this frame: the part of its next slot the frames before
// have filled, and the slots this frame fills from there.
struct SampleStep_s {
  float filled;
  float slots;
};

bool Enabled();
float FrameSeconds();
void StartFrame();
bool ConsoleFrameDue();
float ConsoleFramePhase();
SampleStep_s SampleStep();
float ConsoleFrames(float seconds);
float ShareOver(float share, float seconds);
float KeepOver(float keep, float seconds);

}  // namespace detip::native::frame_rate
