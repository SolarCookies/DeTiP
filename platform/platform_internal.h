#pragma once

// The platform layer's own wiring between its parts: what platform.cpp calls in input and audio each frame and at
// start and end. Only the platform layer's sources include this; it names SDL types.

#include <optional>

#include <SDL3/SDL_events.h>

#include "platform/platform_input.h"

namespace detip::native::platform::detail {

// One event; input takes the keyboard, mouse and gamepad ones into what the events have said so far.
void InputHandleEvent(const SDL_Event& event);
// After a frame's pump took its events: what they said made the frame's input (the keys, the mouse and its motion and
// wheel since the last frame's pump, a script's presses), the pad states built from it and the rumble kept going.
void InputTakeFrame();
// Once the outermost pump has taken its events, on the window's thread between two frames: the mouse captured or freed
// as the game wants it and the window's focus allows (platform_input.h, SetMouseCaptureWanted).
void InputApplyMouseCapture();
void InputShutdown();

// The touch controls (platform_touch.h), on the systems whose devices are phones and tablets: elsewhere SDL makes a touch
// the mouse's.
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
inline constexpr bool kTouchControls = true;
#else
inline constexpr bool kTouchControls = false;
#endif

// A finger that is the mouse: where it is, how far it moved, and whether it is down.
struct TouchPointer {
  float x = 0.0f;
  float y = 0.0f;
  float deltaX = 0.0f;
  float deltaY = 0.0f;
  bool down = false;
};
// A finger's event taken; what it makes the mouse do, where that finger is the mouse.
std::optional<TouchPointer> TouchHandleEvent(const SDL_TouchFingerEvent& event);
// The pad on the screen as the fingers hold it this frame.
input::PadState TouchTakeFrame();
// The pad away and every finger let go of, until the screen is touched again.
void TouchHide();

void AudioShutdown();

}  // namespace detip::native::platform::detail
