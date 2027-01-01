#pragma once

// Touch controls (docs/native_android.md): a pad drawn on the screen of a device without one, whose buttons and sticks fill
// the keyboard pad slot. A finger anywhere else is the mouse: it turns the camera while the game has the mouse, and is
// the pointer and its left button in a menu.
//
// The pad shows once the screen has been touched, and goes away when a game controller is used in its place.

#include <span>

#include "platform/platform_input.h"

namespace detip::native::platform::input {

enum class TouchShape : uint8_t { kButton, kStick };

// One control of the pad as it is drawn this frame, in window coordinates.
struct TouchControl {
  TouchShape shape = TouchShape::kButton;
  const char* label = "";
  uint32_t colour = 0xFFFFFF;  // its label's, as 0xRRGGBB
  float x = 0.0f;              // its middle
  float y = 0.0f;
  float radius = 0.0f;
  bool held = false;
  float pushX = 0.0f;  // a stick's push, each -1 to 1, right and down positive
  float pushY = 0.0f;
};

// The pad's controls, none while it is hidden.
std::span<const TouchControl> TouchControls();

}  // namespace detip::native::platform::input
