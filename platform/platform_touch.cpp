#include "platform/platform_touch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <unordered_map>

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_touch.h>
#include <SDL3/SDL_video.h>

#include "platform/platform_input_bindings.h"
#include "platform/platform_internal.h"
#include "platform/platform_window.h"

namespace detip::native::platform {

namespace {

using namespace input;

// Where a control hangs from: the screen's sides move with its shape, the pad's halves with them.
enum class Side : uint8_t { kLeft, kMiddle, kRight };

// The pad's layout, in screen heights: x from the side it hangs from (to the right of it on the left and in the middle, to
// the left of it on the right), y from the top.
struct Placement {
  TouchShape shape;
  PadControl control;  // a stick's is its press, which a touch never makes
  const char* label;
  uint32_t colour;
  Side side;
  float x;
  float y;
  float radius;
};

constexpr uint32_t kWhite = 0xFFFFFF;
constexpr float kFace = 0.075f;   // a face button
constexpr float kSmall = 0.055f;  // the shoulders, the triggers and the direction pad
constexpr float kTiny = 0.045f;   // back, start and the stick presses

// Clear of what the game shows in its corners: the clock and the menu button at the top right, the two leaves at the bottom right.
constexpr Placement kLayout[] = {
    {TouchShape::kStick, PadControl::kLeftStickPress, "", kWhite, Side::kLeft, 0.27f, 0.72f, 0.17f},
    {TouchShape::kButton, PadControl::kA, "A", 0x7CD66B, Side::kRight, 0.27f, 0.69f, kFace},
    {TouchShape::kButton, PadControl::kB, "B", 0xF0665A, Side::kRight, 0.13f, 0.55f, kFace},
    {TouchShape::kButton, PadControl::kX, "X", 0x6FA8F5, Side::kRight, 0.41f, 0.55f, kFace},
    {TouchShape::kButton, PadControl::kY, "Y", 0xF5D35A, Side::kRight, 0.27f, 0.41f, kFace},
    {TouchShape::kButton, PadControl::kLeftTrigger, "LT", kWhite, Side::kLeft, 0.09f, 0.09f, kSmall},
    {TouchShape::kButton, PadControl::kLeftShoulder, "LB", kWhite, Side::kLeft, 0.22f, 0.09f, kSmall},
    {TouchShape::kButton, PadControl::kRightTrigger, "RT", kWhite, Side::kRight, 0.38f, 0.09f, kSmall},
    {TouchShape::kButton, PadControl::kRightShoulder, "RB", kWhite, Side::kRight, 0.51f, 0.09f, kSmall},
    {TouchShape::kButton, PadControl::kDpadUp, "+", kWhite, Side::kLeft, 0.17f, 0.24f, kSmall},
    {TouchShape::kButton, PadControl::kDpadDown, "-", kWhite, Side::kLeft, 0.17f, 0.42f, kSmall},
    {TouchShape::kButton, PadControl::kDpadLeft, "<", kWhite, Side::kLeft, 0.08f, 0.33f, kSmall},
    {TouchShape::kButton, PadControl::kDpadRight, ">", kWhite, Side::kLeft, 0.26f, 0.33f, kSmall},
    {TouchShape::kButton, PadControl::kBack, "Back", kWhite, Side::kMiddle, -0.08f, 0.07f, kTiny},
    {TouchShape::kButton, PadControl::kStart, "Start", kWhite, Side::kMiddle, 0.08f, 0.07f, kTiny},
    {TouchShape::kButton, PadControl::kRightStickPress, "R3", kWhite, Side::kRight, 0.47f, 0.75f, kTiny},
};
constexpr size_t kControls = std::size(kLayout);

// A finger takes hold of a control this much beyond its edge.
constexpr float kReach = 1.25f;
// A stick's push below this is a finger resting on it.
constexpr float kStickRest = 0.12f;

struct Finger {
  std::optional<size_t> control;  // the control it holds; none for a finger that is the mouse
  float x = 0.0f;
  float y = 0.0f;
  bool seen = false;    // a frame has had it: a tap shorter than a frame is held until one has
  bool lifted = false;  // off the screen already
};

struct TouchState {
  std::unordered_map<SDL_FingerID, Finger> fingers;
  std::optional<SDL_FingerID> pointer;  // the finger that is the mouse, the first to land beside the controls
  std::array<TouchControl, kControls> controls;
  bool shown = false;
};

TouchState& State() {
  static TouchState state;
  return state;
}

// The part of the window clear of the screen's notch and rounded corners.
SDL_Rect UsableArea(const Window& window) {
  SDL_Rect area = {0, 0, int(window.Width()), int(window.Height())};
  SDL_GetWindowSafeArea(static_cast<SDL_Window*>(window.SdlWindow()), &area);
  return area;
}

// The controls put where the window's size has them, each with what the fingers do to it.
void Place(TouchState& state, const Window& window) {
  const SDL_Rect area = UsableArea(window);
  const float unit = float(area.h);
  for (size_t i = 0; i < kControls; ++i) {
    const Placement& placement = kLayout[i];
    TouchControl& control = state.controls[i];
    control = {.shape = placement.shape, .label = placement.label, .colour = placement.colour, .radius = placement.radius * unit};
    const float across = placement.x * unit;
    control.x = float(area.x) + (placement.side == Side::kLeft ? across : placement.side == Side::kRight ? float(area.w) - across : float(area.w) * 0.5f + across);
    control.y = float(area.y) + placement.y * unit;
  }
  for (const auto& [id, finger] : state.fingers) {
    if (!finger.control) continue;
    TouchControl& control = state.controls[*finger.control];
    control.held = true;
    if (control.shape != TouchShape::kStick) continue;
    const float x = (finger.x - control.x) / control.radius;
    const float y = (finger.y - control.y) / control.radius;
    const float length = std::hypot(x, y);
    if (length < kStickRest) continue;
    const float scale = 1.0f / std::max(length, 1.0f);
    control.pushX = x * scale;
    control.pushY = y * scale;
  }
}

std::optional<size_t> ControlAt(const TouchState& state, float x, float y) {
  for (size_t i = 0; i < kControls; ++i) {
    const TouchControl& control = state.controls[i];
    if (std::hypot(x - control.x, y - control.y) <= control.radius * kReach) return i;
  }
  return std::nullopt;
}

int16_t Axis(float push) {
  return int16_t(std::lround(std::clamp(push, -1.0f, 1.0f) * 32767.0f));
}

}  // namespace

namespace input {

std::span<const TouchControl> TouchControls() {
  const TouchState& state = State();
  return state.shown ? std::span<const TouchControl>(state.controls) : std::span<const TouchControl>();
}

}  // namespace input

namespace detail {

std::optional<TouchPointer> TouchHandleEvent(const SDL_TouchFingerEvent& event) {
  const Window* window = Window::Main();
  if (!window) return std::nullopt;
  TouchState& state = State();
  const float x = event.x * float(window->Width());
  const float y = event.y * float(window->Height());
  if (event.type == SDL_EVENT_FINGER_DOWN) {
    // The touch that brings the pad up presses nothing on it: the player has not seen it yet.
    const bool wasShown = state.shown;
    state.shown = true;
    Place(state, *window);
    Finger& finger = state.fingers[event.fingerID];
    finger = {.control = wasShown ? ControlAt(state, x, y) : std::nullopt, .x = x, .y = y};
    if (finger.control || state.pointer) return std::nullopt;
    state.pointer = event.fingerID;
    return TouchPointer{x, y, 0.0f, 0.0f, true};
  }
  const auto found = state.fingers.find(event.fingerID);
  if (found == state.fingers.end()) return std::nullopt;
  Finger& finger = found->second;
  const TouchPointer pointer = {x, y, x - finger.x, y - finger.y, event.type == SDL_EVENT_FINGER_MOTION};
  finger.x = x;
  finger.y = y;
  const bool isPointer = state.pointer == event.fingerID;
  if (event.type != SDL_EVENT_FINGER_MOTION) {
    finger.lifted = true;
    if (finger.seen || !finger.control) state.fingers.erase(found);
    if (isPointer) state.pointer.reset();
  }
  return isPointer ? std::optional(pointer) : std::nullopt;
}

PadState TouchTakeFrame() {
  PadState pad;
  TouchState& state = State();
  const Window* window = Window::Main();
  if (!state.shown || !window) return pad;
  Place(state, *window);
  for (size_t i = 0; i < kControls; ++i) {
    const TouchControl& control = state.controls[i];
    if (!control.held) continue;
    if (control.shape == TouchShape::kStick) {
      pad.thumbLX = Axis(control.pushX);
      pad.thumbLY = Axis(-control.pushY);
    } else {
      PressControl(pad, kLayout[i].control);
    }
  }
  std::erase_if(state.fingers, [](const auto& entry) { return entry.second.lifted; });
  for (auto& [id, finger] : state.fingers) finger.seen = true;
  return pad;
}

void TouchHide() {
  TouchState& state = State();
  state.shown = false;
  state.fingers.clear();
  state.pointer.reset();
}

}  // namespace detail

}  // namespace detip::native::platform
