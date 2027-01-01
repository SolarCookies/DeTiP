#include "platform/platform_input.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bitset>
#include <cstdlib>
#include <vector>

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_video.h>

#include "platform/platform_input_bindings.h"
#include "platform/platform_input_guide_buttons.h"
#include "platform/platform_input_script.h"
#include "platform/platform_internal.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"
#include "platform/platform_window.h"

namespace detip::native::platform::input {

// Key is the USB HID usage id, which SDL's scancodes are too, so a scancode is a Key as it is.
static_assert(static_cast<int>(Key::kA) == SDL_SCANCODE_A && static_cast<int>(Key::k0) == SDL_SCANCODE_0);
static_assert(static_cast<int>(Key::kReturn) == SDL_SCANCODE_RETURN && static_cast<int>(Key::kCapsLock) == SDL_SCANCODE_CAPSLOCK);
static_assert(static_cast<int>(Key::kF12) == SDL_SCANCODE_F12 && static_cast<int>(Key::kPageDown) == SDL_SCANCODE_PAGEDOWN);
static_assert(static_cast<int>(Key::kUp) == SDL_SCANCODE_UP && static_cast<int>(Key::kNumpadEnter) == SDL_SCANCODE_KP_ENTER);
static_assert(static_cast<int>(Key::kNumpadPeriod) == SDL_SCANCODE_KP_PERIOD && static_cast<int>(Key::kApplication) == SDL_SCANCODE_APPLICATION);
static_assert(static_cast<int>(Key::kF24) == SDL_SCANCODE_F24 && static_cast<int>(Key::kRightGui) == SDL_SCANCODE_RGUI);
static_assert(kKeyCount == SDL_SCANCODE_COUNT);

namespace {

// SDL rumble stops after the time it is given (at most about a minute), where the console's held until changed: a
// rumble still set is sent again this often.
constexpr uint32_t kRumbleMilliseconds = 10'000;
constexpr Ticks kRumbleRefresh = 5 * kTicksPerSecond;

// The Rumble setting; off until the settings say otherwise.
std::atomic<bool> gRumbleEnabled{false};

struct GamepadSlot {
  SDL_Gamepad* pad = nullptr;
  SDL_JoystickID id = 0;
  uint16_t rumbleLeft = 0;
  uint16_t rumbleRight = 0;
  bool rumbleChanged = false;
  Ticks rumbleSent = 0;
};

// What the system's events have said since the frame's input was last taken (a frame's pump, platform.h): the keys and
// mouse buttons as they are, the pointer where it is, and the motion and wheel since.
struct RawInput {
  std::bitset<kKeyCount> keys;
  std::array<bool, kMouseButtonCount> buttons{};
  float x = 0.0f;
  float y = 0.0f;
  bool hasPosition = false;
  float deltaX = 0.0f;
  float deltaY = 0.0f;
  float wheelX = 0.0f;
  float wheelY = 0.0f;
  // A tap can begin and end between two frames: its press is kept until a frame has seen it.
  bool tapUnseen = false;
  bool tapEnded = false;
};

struct InputState {
  RawInput raw;
  // The frame's input, as everything reads it until the next frame's pump.
  std::bitset<kKeyCount> keys;        // the keys and the script's keys
  std::bitset<kKeyCount> keysBefore;  // the same of the frame before
  std::array<bool, kMouseButtonCount> buttons{};
  std::array<bool, kMouseButtonCount> buttonsBefore{};
  std::array<bool, kMouseButtonCount> claimsWanted{};   // ClaimMouseButton, for the next frame
  std::array<bool, kMouseButtonCount> buttonsClaimed{}; // MouseButtonClaimed
  MouseState mouse;
  std::array<GamepadSlot, kPadCount> gamepads;
  std::array<PadState, kPadCount> pads;     // what the game reads: neutral while the pads are held
  std::array<PadState, kPadCount> menuPads; // what the controls give, held or not
  std::array<bool, kPadCount> padConnected{};
  bool padsHeld = false;  // SetPadsHeld
  bool guideButtonsKept = false;  // SetGuideButtonsKept
  std::array<GuideButtons, kPadCount> guideButtons;
  uint32_t keyboardPadUser = 0;
  uint32_t scriptPadUser = 0;  // SetScriptPadUser
  bool keyboardTyping = false;  // SetKeyboardTyping
  bool captureWanted = false;  // the game's wish (SetMouseCaptureWanted)
  bool captured = false;       // MouseCaptured: the capture as last applied
  bool playback = false;       // SetInputPlayback: the frames' input comes from a recording
};

InputState& State() {
  static InputState state;
  return state;
}

// The frame's buttons made, whose their presses are: one that went down this frame is the claim's of the frame before, one
// still held stays whose it was. The claims are taken.
void TakeButtonClaims(InputState& state) {
  for (size_t button = 0; button < kMouseButtonCount; ++button) {
    const bool pressed = state.buttons[button] && !state.buttonsBefore[button];
    state.buttonsClaimed[button] = state.buttons[button] && (pressed ? state.claimsWanted[button] : state.buttonsClaimed[button]);
  }
  state.claimsWanted.fill(false);
}

int16_t ClampAxis(int32_t value) {
  return static_cast<int16_t>(std::clamp(value, -32768, 32767));
}

// SDL's buttons by XINPUT bit.
struct ButtonMap {
  SDL_GamepadButton sdl;
  uint16_t bit;
};

constexpr ButtonMap kGamepadButtons[] = {
    {SDL_GAMEPAD_BUTTON_SOUTH, pad_button::kA},
    {SDL_GAMEPAD_BUTTON_EAST, pad_button::kB},
    {SDL_GAMEPAD_BUTTON_WEST, pad_button::kX},
    {SDL_GAMEPAD_BUTTON_NORTH, pad_button::kY},
    {SDL_GAMEPAD_BUTTON_BACK, pad_button::kBack},
    {SDL_GAMEPAD_BUTTON_START, pad_button::kStart},
    {SDL_GAMEPAD_BUTTON_LEFT_STICK, pad_button::kLeftThumb},
    {SDL_GAMEPAD_BUTTON_RIGHT_STICK, pad_button::kRightThumb},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, pad_button::kLeftShoulder},
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, pad_button::kRightShoulder},
    {SDL_GAMEPAD_BUTTON_DPAD_UP, pad_button::kDpadUp},
    {SDL_GAMEPAD_BUTTON_DPAD_DOWN, pad_button::kDpadDown},
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, pad_button::kDpadLeft},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, pad_button::kDpadRight},
};

// The bound controls that are buttons, by XINPUT bit.
struct ControlButton {
  PadControl control;
  uint16_t bit;
};

constexpr ControlButton kControlButtons[] = {
    {PadControl::kA, pad_button::kA},
    {PadControl::kB, pad_button::kB},
    {PadControl::kX, pad_button::kX},
    {PadControl::kY, pad_button::kY},
    {PadControl::kLeftShoulder, pad_button::kLeftShoulder},
    {PadControl::kRightShoulder, pad_button::kRightShoulder},
    {PadControl::kBack, pad_button::kBack},
    {PadControl::kStart, pad_button::kStart},
    {PadControl::kLeftStickPress, pad_button::kLeftThumb},
    {PadControl::kRightStickPress, pad_button::kRightThumb},
    {PadControl::kDpadUp, pad_button::kDpadUp},
    {PadControl::kDpadDown, pad_button::kDpadDown},
    {PadControl::kDpadLeft, pad_button::kDpadLeft},
    {PadControl::kDpadRight, pad_button::kDpadRight},
};

PadState ReadGamepad(SDL_Gamepad* pad) {
  PadState state;
  for (const ButtonMap& map : kGamepadButtons) {
    if (SDL_GetGamepadButton(pad, map.sdl)) state.buttons |= map.bit;
  }
  // SDL's triggers run 0 to 32767, its sticks' Y down positive; the console's triggers 0 to 255, its Y up positive.
  state.leftTrigger = static_cast<uint8_t>(std::max<int32_t>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER), 0) * 255 / 32767);
  state.rightTrigger = static_cast<uint8_t>(std::max<int32_t>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER), 0) * 255 / 32767);
  state.thumbLX = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
  state.thumbLY = ClampAxis(-static_cast<int32_t>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY)));
  state.thumbRX = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
  state.thumbRY = ClampAxis(-static_cast<int32_t>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY)));
  return state;
}

bool ControlHeld(const Bindings& bindings, PadControl control) {
  for (const Chord& chord : bindings.Get(control)) {
    if (ChordHeld(chord)) return true;
  }
  return false;
}

// A stick pushed all the way one way: full over, and back to the middle when it is pushed the other way too.
int16_t Pushed(int16_t axis, bool positive) {
  return ClampAxis(axis + (positive ? 32767 : -32767));
}

PadState ReadKeyboardPad() {
  const Bindings& bindings = CurrentBindings();
  PadState state;
  for (uint32_t i = 0; i < kPadControlCount; ++i) {
    const PadControl control = static_cast<PadControl>(i);
    if (ControlHeld(bindings, control)) PressControl(state, control);
  }
  return state;
}

// The farther of two deflections.
int16_t Farther(int16_t a, int16_t b) {
  return std::abs(static_cast<int32_t>(a)) >= std::abs(static_cast<int32_t>(b)) ? a : b;
}

PadState Merge(const PadState& a, const PadState& b) {
  PadState state;
  state.buttons = a.buttons | b.buttons;
  state.leftTrigger = std::max(a.leftTrigger, b.leftTrigger);
  state.rightTrigger = std::max(a.rightTrigger, b.rightTrigger);
  state.thumbLX = Farther(a.thumbLX, b.thumbLX);
  state.thumbLY = Farther(a.thumbLY, b.thumbLY);
  state.thumbRX = Farther(a.thumbRX, b.thumbRX);
  state.thumbRY = Farther(a.thumbRY, b.thumbRY);
  return state;
}

bool SameInputs(const PadState& a, const PadState& b) {
  return a.buttons == b.buttons && a.leftTrigger == b.leftTrigger && a.rightTrigger == b.rightTrigger && a.thumbLX == b.thumbLX && a.thumbLY == b.thumbLY && a.thumbRX == b.thumbRX && a.thumbRY == b.thumbRY;
}

void OpenGamepad(SDL_JoystickID id) {
  InputState& state = State();
  for (const GamepadSlot& slot : state.gamepads) {
    if (slot.pad && slot.id == id) return;
  }
  for (uint32_t user = 0; user < kPadCount; ++user) {
    GamepadSlot& slot = state.gamepads[user];
    if (slot.pad) continue;
    slot = {};
    slot.pad = SDL_OpenGamepad(id);
    if (!slot.pad) {
      LogWarn("input: a gamepad could not be opened: {}", SDL_GetError());
      return;
    }
    slot.id = id;
    SDL_SetGamepadPlayerIndex(slot.pad, static_cast<int>(user));
    LogInfo("input: gamepad \"{}\" in slot {}", SDL_GetGamepadName(slot.pad), user);
    return;
  }
  LogInfo("input: a gamepad was connected with every slot taken");
}

void CloseGamepad(SDL_JoystickID id) {
  for (uint32_t user = 0; user < kPadCount; ++user) {
    GamepadSlot& slot = State().gamepads[user];
    if (!slot.pad || slot.id != id) continue;
    SDL_CloseGamepad(slot.pad);
    slot = {};
    LogInfo("input: gamepad in slot {} removed", user);
  }
}

int MouseButtonIndex(uint8_t sdlButton) {
  switch (sdlButton) {
    case SDL_BUTTON_LEFT: return static_cast<int>(MouseButton::kLeft);
    case SDL_BUTTON_RIGHT: return static_cast<int>(MouseButton::kRight);
    case SDL_BUTTON_MIDDLE: return static_cast<int>(MouseButton::kMiddle);
    case SDL_BUTTON_X1: return static_cast<int>(MouseButton::kX1);
    case SDL_BUTTON_X2: return static_cast<int>(MouseButton::kX2);
    default: return -1;
  }
}

// A test run: one the player is not at, whose mouse is never captured (SetMouseCaptureWanted).
bool IsTestRun(SDL_Window* window) {
  return InputScriptLoaded() || (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN) != 0;
}

// The system's relative mode on or off.
void SetRelativeMode(SDL_Window* window, MouseState& mouse, bool relative) {
  if (!SDL_SetWindowRelativeMouseMode(window, relative)) {
    LogWarn("input: the mouse's relative mode could not be turned {}: {}", relative ? "on" : "off", SDL_GetError());
    return;
  }
  mouse.relative = relative;
}

// The pointer put in the window's middle, where the menus that free the mouse have their centre: where the events have
// it, and in the frame's input at once.
void PointerToMiddle(const Window& window, InputState& state) {
  state.raw.x = state.mouse.x = static_cast<float>(window.Width()) * 0.5f;
  state.raw.y = state.mouse.y = static_cast<float>(window.Height()) * 0.5f;
  state.raw.hasPosition = state.mouse.hasPosition = true;
}

// A scripted mouse's motion, as events would have brought it: a captured mouse's goes to the camera as it is; a free
// one's moves the pointer too, from the window's middle the first time, kept in the window.
void MoveScriptedMouse(InputState& state, const ScriptedMouse& scripted) {
  RawInput& raw = state.raw;
  raw.deltaX += scripted.deltaX;
  raw.deltaY += scripted.deltaY;
  raw.wheelY += scripted.wheelY;
  const Window* window = Window::Main();
  if (state.captured || !window || (scripted.deltaX == 0.0f && scripted.deltaY == 0.0f)) return;
  if (!raw.hasPosition) PointerToMiddle(*window, state);
  raw.x = std::clamp(raw.x + scripted.deltaX, 0.0f, static_cast<float>(window->Width()));
  raw.y = std::clamp(raw.y + scripted.deltaY, 0.0f, static_cast<float>(window->Height()));
}

// A finger beside the touch controls: a captured mouse's motion is the camera's and presses nothing; a free one is the
// pointer with its left button down.
void TakeTouchPointer(InputState& state, const detail::TouchPointer& pointer) {
  RawInput& raw = state.raw;
  bool& left = raw.buttons[static_cast<size_t>(MouseButton::kLeft)];
  if (state.captured) {
    raw.deltaX += pointer.deltaX;
    raw.deltaY += pointer.deltaY;
    left = false;
    return;
  }
  raw.x = pointer.x;
  raw.y = pointer.y;
  raw.hasPosition = true;
  if (pointer.down) {
    raw.tapUnseen |= !left;
    left = true;
  } else if (raw.tapUnseen) {
    raw.tapEnded = true;
  } else {
    left = false;
  }
}

// A frame has the press of a tap: one that ended already is let go of for the next.
void EndTouchTap(RawInput& raw) {
  if (raw.tapEnded) raw.buttons[static_cast<size_t>(MouseButton::kLeft)] = false;
  raw.tapUnseen = raw.tapEnded = false;
}

}  // namespace

bool KeyDown(Key key) {
  const size_t index = static_cast<size_t>(key);
  return index < kKeyCount && State().keys[index];
}

bool KeyPressed(Key key) {
  const size_t index = static_cast<size_t>(key);
  return KeyDown(key) && !State().keysBefore[index];
}

bool KeyReleased(Key key) {
  const size_t index = static_cast<size_t>(key);
  return index < kKeyCount && !KeyDown(key) && State().keysBefore[index];
}

uint8_t ModifiersHeld() {
  uint8_t held = 0;
  if (KeyDown(Key::kLeftShift) || KeyDown(Key::kRightShift)) held |= kModShift;
  if (KeyDown(Key::kLeftCtrl) || KeyDown(Key::kRightCtrl)) held |= kModCtrl;
  if (KeyDown(Key::kLeftAlt) || KeyDown(Key::kRightAlt)) held |= kModAlt;
  return held;
}

const MouseState& Mouse() {
  return State().mouse;
}

bool MouseButtonDown(MouseButton button) {
  return State().buttons[static_cast<size_t>(button)];
}

bool MouseButtonPressed(MouseButton button) {
  const size_t index = static_cast<size_t>(button);
  return State().buttons[index] && !State().buttonsBefore[index];
}

bool MouseButtonReleased(MouseButton button) {
  const size_t index = static_cast<size_t>(button);
  return !State().buttons[index] && State().buttonsBefore[index];
}

void ClaimMouseButton(MouseButton button) {
  State().claimsWanted[static_cast<size_t>(button)] = true;
}

bool MouseButtonClaimed(MouseButton button) {
  return State().buttonsClaimed[static_cast<size_t>(button)];
}

void SetMouseCaptureWanted(bool wanted) {
  State().captureWanted = wanted;
}

bool MouseCaptured() {
  return State().captured;
}

bool GetPadState(uint32_t user, PadState& state) {
  if (user >= kPadCount || !State().padConnected[user]) {
    state = {};
    return false;
  }
  state = State().pads[user];
  return true;
}

void SetPadsHeld(bool held) {
  State().padsHeld = held;
}

void SetGuideButtonsKept(bool kept) {
  State().guideButtonsKept = kept;
}

bool PadsHeld() {
  return State().padsHeld;
}

bool GetMenuPadState(uint32_t user, PadState& state) {
  if (user >= kPadCount || !State().padConnected[user]) {
    state = {};
    return false;
  }
  state = State().menuPads[user];
  return true;
}

void PressControl(PadState& state, PadControl control) {
  switch (control) {
    case PadControl::kLeftTrigger: state.leftTrigger = 255; return;
    case PadControl::kRightTrigger: state.rightTrigger = 255; return;
    case PadControl::kLeftStickUp: state.thumbLY = Pushed(state.thumbLY, true); return;
    case PadControl::kLeftStickDown: state.thumbLY = Pushed(state.thumbLY, false); return;
    case PadControl::kLeftStickRight: state.thumbLX = Pushed(state.thumbLX, true); return;
    case PadControl::kLeftStickLeft: state.thumbLX = Pushed(state.thumbLX, false); return;
    case PadControl::kRightStickUp: state.thumbRY = Pushed(state.thumbRY, true); return;
    case PadControl::kRightStickDown: state.thumbRY = Pushed(state.thumbRY, false); return;
    case PadControl::kRightStickRight: state.thumbRX = Pushed(state.thumbRX, true); return;
    case PadControl::kRightStickLeft: state.thumbRX = Pushed(state.thumbRX, false); return;
    default: break;
  }
  for (const ControlButton& button : kControlButtons) {
    if (button.control == control) state.buttons |= button.bit;
  }
}

bool IsPadConnected(uint32_t user) {
  return user < kPadCount && State().padConnected[user];
}

bool HasGamepad(uint32_t user) {
  return user < kPadCount && State().gamepads[user].pad != nullptr;
}

std::string GamepadName(uint32_t user) {
  if (!HasGamepad(user)) return {};
  const char* name = SDL_GetGamepadName(State().gamepads[user].pad);
  return name ? name : "";
}

int GamepadType(uint32_t user) {
  return HasGamepad(user) ? static_cast<int>(SDL_GetGamepadType(State().gamepads[user].pad)) : 0;
}

void SetPadRumble(uint32_t user, uint16_t leftMotor, uint16_t rightMotor) {
  if (user >= kPadCount) return;
  GamepadSlot& slot = State().gamepads[user];
  if (slot.rumbleLeft == leftMotor && slot.rumbleRight == rightMotor) return;
  slot.rumbleLeft = leftMotor;
  slot.rumbleRight = rightMotor;
  slot.rumbleChanged = true;
}

void SetPadRumbleEnabled(bool enabled) {
  if (gRumbleEnabled.exchange(enabled, std::memory_order_relaxed) == enabled) return;
  for (GamepadSlot& slot : State().gamepads) slot.rumbleChanged = true;
}

void SetKeyboardPadUser(uint32_t user) {
  State().keyboardPadUser = std::min(user, kPadCount);
}

uint32_t KeyboardPadUser() {
  return State().keyboardPadUser;
}

void SetScriptPadUser(uint32_t user) {
  State().scriptPadUser = std::min(user, kPadCount - 1);
}

void SetKeyboardTyping(bool typing) {
  State().keyboardTyping = typing;
}

void CaptureInputFrame(InputFrame& frame) {
  const InputState& state = State();
  frame.keys = state.keys;
  frame.mouseButtons = 0;
  for (uint32_t button = 0; button < kMouseButtonCount; ++button) {
    if (state.buttons[button]) frame.mouseButtons |= static_cast<uint8_t>(1u << button);
  }
  frame.mouse = state.mouse;
  frame.padsConnected = 0;
  for (uint32_t user = 0; user < kPadCount; ++user) {
    frame.pads[user] = state.pads[user];
    frame.menuPads[user] = state.menuPads[user];
    if (state.padConnected[user]) frame.padsConnected |= static_cast<uint8_t>(1u << user);
  }
  frame.captured = state.captured;
}

void ApplyInputFrame(const InputFrame& frame) {
  InputState& state = State();
  state.keys = frame.keys;
  for (uint32_t button = 0; button < kMouseButtonCount; ++button) {
    state.buttons[button] = (frame.mouseButtons & (1u << button)) != 0;
  }
  TakeButtonClaims(state);
  state.mouse = frame.mouse;
  for (uint32_t user = 0; user < kPadCount; ++user) {
    state.pads[user] = frame.pads[user];
    state.menuPads[user] = frame.menuPads[user];
    state.padConnected[user] = (frame.padsConnected & (1u << user)) != 0;
  }
  state.captured = frame.captured;
}

void ResetInputHistory() {
  InputState& state = State();
  for (uint32_t user = 0; user < kPadCount; ++user) {
    state.pads[user].packet = 0;
    state.menuPads[user].packet = 0;
  }
  KeystrokesReset();
}

void SetInputPlayback(bool playback) {
  State().playback = playback;
}

}  // namespace detip::native::platform::input

namespace detip::native::platform::detail {

using namespace input;

void InputHandleEvent(const SDL_Event& event) {
  RawInput& raw = State().raw;
  switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
      if (event.key.scancode > SDL_SCANCODE_UNKNOWN && event.key.scancode < SDL_SCANCODE_COUNT) raw.keys[event.key.scancode] = event.key.down;
      break;
    case SDL_EVENT_MOUSE_MOTION:
      raw.x = event.motion.x;
      raw.y = event.motion.y;
      raw.hasPosition = true;
      raw.deltaX += event.motion.xrel;
      raw.deltaY += event.motion.yrel;
      break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
      if (const int index = MouseButtonIndex(event.button.button); index >= 0) raw.buttons[static_cast<size_t>(index)] = event.button.down;
      break;
    case SDL_EVENT_MOUSE_WHEEL: {
      const float flip = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
      raw.wheelX += event.wheel.x * flip;
      raw.wheelY += event.wheel.y * flip;
      break;
    }
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
      if constexpr (!kTouchControls) break;
      if (const std::optional<TouchPointer> pointer = TouchHandleEvent(event.tfinger)) TakeTouchPointer(State(), *pointer);
      break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: TouchHide(); break;
    case SDL_EVENT_GAMEPAD_ADDED: OpenGamepad(event.gdevice.which); break;
    case SDL_EVENT_GAMEPAD_REMOVED: CloseGamepad(event.gdevice.which); break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
      // Keys let go of in another window never send their release here.
      raw.keys.reset();
      raw.buttons.fill(false);
      TouchHide();
      break;
    default: break;
  }
}

void InputTakeFrame() {
  InputState& state = State();
  const Ticks now = Now();
  state.keysBefore = state.keys;
  state.buttonsBefore = state.buttons;
  ScriptedMouse scriptedMouse;
  std::vector<Key> scriptedKeys;
  const PadState scripted = InputScriptTick(scriptedMouse, scriptedKeys);
  MoveScriptedMouse(state, scriptedMouse);
  RawInput& raw = state.raw;
  state.keys = raw.keys;
  for (const Key key : scriptedKeys) {
    if (static_cast<size_t>(key) < kKeyCount) state.keys.set(static_cast<size_t>(key));
  }
  state.buttons = raw.buttons;
  EndTouchTap(raw);
  for (size_t button = 0; button < kMouseButtonCount; ++button) state.buttons[button] |= scriptedMouse.buttons[button];
  // A replay's presses are its recording's (ApplyInputFrame).
  if (!state.playback) TakeButtonClaims(state);
  MouseState& mouse = state.mouse;
  mouse.x = raw.x;
  mouse.y = raw.y;
  mouse.hasPosition = raw.hasPosition;
  mouse.deltaX = raw.deltaX;
  mouse.deltaY = raw.deltaY;
  mouse.wheelX = raw.wheelX;
  mouse.wheelY = raw.wheelY;
  if (const Window* window = Window::Main()) {
    mouse.spaceWidth = static_cast<float>(window->Width());
    mouse.spaceHeight = static_cast<float>(window->Height());
  }
  raw.deltaX = raw.deltaY = raw.wheelX = raw.wheelY = 0.0f;
  const PadState touched = TouchTakeFrame();
  const bool readGamepads = !InputScriptLoaded() && !state.playback;
  for (uint32_t user = 0; user < kPadCount; ++user) {
    GamepadSlot& slot = state.gamepads[user];
    const bool keyboard = user == state.keyboardPadUser;
    PadState next;
    if (slot.pad && readGamepads) next = ReadGamepad(slot.pad);
    if (keyboard && !state.keyboardTyping) next = Merge(next, ReadKeyboardPad());
    if (keyboard && !state.playback) next = Merge(next, touched);
    if (user == state.scriptPadUser) next = Merge(next, scripted);
    state.padConnected[user] = slot.pad || keyboard || user == state.scriptPadUser;
    PadState& menuPad = state.menuPads[user];
    next.packet = SameInputs(next, menuPad) ? menuPad.packet : menuPad.packet + 1;
    menuPad = next;
    // While held the game reads a pad with nothing pressed, its packet its own so the release reads as a change.
    PadState shown = state.padsHeld ? PadState{} : next;
    if (state.guideButtonsKept) {
      const uint16_t buttons = state.guideButtons[user].Take(next.buttons, now);
      if (!state.padsHeld) shown.buttons = buttons;
    }
    PadState& pad = state.pads[user];
    const uint32_t packet = SameInputs(shown, pad) ? pad.packet : pad.packet + 1;
    pad = shown;
    pad.packet = packet;
    if (!slot.pad) continue;
    const bool enabled = gRumbleEnabled.load(std::memory_order_relaxed);
    const uint16_t left = enabled ? slot.rumbleLeft : 0;
    const uint16_t right = enabled ? slot.rumbleRight : 0;
    const bool rumbling = left || right;
    if (slot.rumbleChanged || (rumbling && now - slot.rumbleSent >= kRumbleRefresh)) {
      SDL_RumbleGamepad(slot.pad, left, right, rumbling ? kRumbleMilliseconds : 0);
      slot.rumbleChanged = false;
      slot.rumbleSent = now;
    }
  }
}

void InputApplyMouseCapture() {
  InputState& state = State();
  Window* window = Window::Main();
  if (!window || !window->IsOpen() || state.playback) return;
  SDL_Window* sdlWindow = static_cast<SDL_Window*>(window->SdlWindow());
  const bool test = IsTestRun(sdlWindow);
  const bool focused = window->HasFocus() && !window->IsMinimised();
  const bool captured = state.captureWanted && (test || focused);
  if (captured == state.captured) return;
  state.captured = captured;
  if (captured) {
    // The motion and wheel taken before the capture were the pointer's.
    state.mouse.deltaX = state.mouse.deltaY = 0.0f;
    state.mouse.wheelX = state.mouse.wheelY = 0.0f;
  }
  if (test) {
    if (!captured) PointerToMiddle(*window, state);
    LogInfo("input: the mouse is {} (a test run: the player's mouse is left alone)", captured ? "the camera's" : "freed");
    return;
  }
  SetRelativeMode(sdlWindow, state.mouse, captured);
  if (captured) {
    LogInfo("input: the mouse is captured for the camera");
  } else if (state.captureWanted) {
    LogInfo("input: the mouse is freed (the window lost the focus)");
  } else {
    // The cursor itself too, unless another window has the focus and the cursor is that window's.
    PointerToMiddle(*window, state);
    if (focused) SDL_WarpMouseInWindow(sdlWindow, state.mouse.x, state.mouse.y);
    LogInfo("input: the mouse is freed (the game let go of it)");
  }
}

void InputShutdown() {
  for (GamepadSlot& slot : State().gamepads) {
    if (!slot.pad) continue;
    SDL_RumbleGamepad(slot.pad, 0, 0, 0);
    SDL_CloseGamepad(slot.pad);
    slot = {};
  }
}

}  // namespace detip::native::platform::detail
