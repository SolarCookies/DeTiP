#pragma once

// Input: the keyboard, the mouse and game controllers, and the Xbox 360 pad state the game reads, built from them.
//
// Each frame platform::PumpEvents brings the state up to date; everything here reads that frame's state, so the whole
// frame sees one consistent picture. Keys are named by their position on a US keyboard (USB HID usage ids, which is
// also what SDL's scancodes are), not by the character they type.
//
// The game reads pads as the console gave them: PadState is XINPUT_GAMEPAD with its button bits, 0 to 255 triggers and
// -32768 to 32767 sticks, up and right positive, no dead zone applied (the game applies its own). A pad slot is filled
// by a game controller in that slot, and the keyboard pad slot (0 unless set otherwise) also by the keyboard and mouse
// through the bindings (platform_input_bindings.h).

#include <bitset>
#include <cstdint>
#include <string>

namespace detip::native::platform::input {

// USB HID keyboard usage ids.
enum class Key : uint16_t {
  kUnknown = 0,
  kA = 4, kB, kC, kD, kE, kF, kG, kH, kI, kJ, kK, kL, kM, kN, kO, kP, kQ, kR, kS, kT, kU, kV, kW, kX, kY, kZ,
  k1 = 30, k2, k3, k4, k5, k6, k7, k8, k9, k0,
  kReturn = 40, kEscape, kBackspace, kTab, kSpace,
  kMinus = 45, kEquals, kLeftBracket, kRightBracket, kBackslash,
  kSemicolon = 51, kApostrophe, kGrave, kComma, kPeriod, kSlash, kCapsLock,
  kF1 = 58, kF2, kF3, kF4, kF5, kF6, kF7, kF8, kF9, kF10, kF11, kF12,
  kPrintScreen = 70, kScrollLock, kPause, kInsert, kHome, kPageUp, kDelete, kEnd, kPageDown,
  kRight = 79, kLeft, kDown, kUp,
  kNumLock = 83, kNumpadDivide, kNumpadMultiply, kNumpadMinus, kNumpadPlus, kNumpadEnter,
  kNumpad1 = 89, kNumpad2, kNumpad3, kNumpad4, kNumpad5, kNumpad6, kNumpad7, kNumpad8, kNumpad9, kNumpad0, kNumpadPeriod,
  kApplication = 101,
  kF13 = 104, kF14, kF15, kF16, kF17, kF18, kF19, kF20, kF21, kF22, kF23, kF24,
  kLeftCtrl = 224, kLeftShift, kLeftAlt, kLeftGui, kRightCtrl, kRightShift, kRightAlt, kRightGui,
};

inline constexpr uint32_t kKeyCount = 512;

bool KeyDown(Key key);
// Went down or up during this frame.
bool KeyPressed(Key key);
bool KeyReleased(Key key);

// The modifiers held, either side counting: a mask of these bits.
inline constexpr uint8_t kModShift = 1;
inline constexpr uint8_t kModCtrl = 2;
inline constexpr uint8_t kModAlt = 4;
uint8_t ModifiersHeld();

enum class MouseButton : uint8_t { kLeft, kRight, kMiddle, kX1, kX2 };
inline constexpr uint32_t kMouseButtonCount = 5;

struct MouseState {
  float x = 0.0f;  // in the window's client area, window coordinates
  float y = 0.0f;
  float deltaX = 0.0f;  // moved during this frame, also in relative mode
  float deltaY = 0.0f;
  float wheelX = 0.0f;  // wheel turned during this frame, in notches; up and right positive
  float wheelY = 0.0f;
  bool relative = false;     // the system's relative mode is on (MouseCaptured, outside a test run)
  bool hasPosition = false;  // x and y are where the pointer is: false until the mouse first moves over the window
  // The size of the window x and y are in (window coordinates). Map the pointer against this, never the window's own
  // size: a replay's pointer is where it was in the recorded window, whatever size the replay's window is.
  float spaceWidth = 0.0f;
  float spaceHeight = 0.0f;
};

const MouseState& Mouse();
bool MouseButtonDown(MouseButton button);
bool MouseButtonPressed(MouseButton button);
bool MouseButtonReleased(MouseButton button);

// A mouse button the game reads itself for a while (the romance maze's walk to the pointer), in place of the pad controls
// bound to it. Claimed for the next frame, so asked for every frame. A press belongs to whoever had the button as it went
// down, until it is let go: a claimed one presses no pad control even once the claim has ended, and one that went down
// before the claim stays the pad's.
void ClaimMouseButton(MouseButton button);
// Whether the button is held in a claimed press.
bool MouseButtonClaimed(MouseButton button);

// Mouse capture, for a camera the mouse turns. The game says each frame whether it wants the mouse; the platform
// captures it (relative mode: the cursor hidden and kept in the window, only the deltas move) while the game wants it
// and the window has the focus and is not minimised, and frees it (the cursor shown) otherwise. The change is made by
// platform::PumpEvents once its events are taken, on the window's thread and between two frames, never from inside a
// live resize's frame. When the game lets go of it the cursor is put in the window's middle, where a menu opened over
// the game has its centre. A frame in which the capture comes on reports no motion or wheel, so the pointer's last
// moves before it never reach the camera.
//
// A test run never grabs the player's mouse: with an input script loaded or the window hidden nothing is captured, but
// MouseCaptured answers as if it were (wanted is enough, focus or not), so a script's mouse motion
// (platform_input_script.h) turns the camera as the player's mouse would.
void SetMouseCaptureWanted(bool wanted);
// Whether the mouse is the game's now: its deltas are the camera's, and there is no pointer.
bool MouseCaptured();

// The pad slots, as the console's four users.
inline constexpr uint32_t kPadCount = 4;

// XINPUT_GAMEPAD's button bits.
namespace pad_button {
inline constexpr uint16_t kDpadUp = 0x0001;
inline constexpr uint16_t kDpadDown = 0x0002;
inline constexpr uint16_t kDpadLeft = 0x0004;
inline constexpr uint16_t kDpadRight = 0x0008;
inline constexpr uint16_t kStart = 0x0010;
inline constexpr uint16_t kBack = 0x0020;
inline constexpr uint16_t kLeftThumb = 0x0040;
inline constexpr uint16_t kRightThumb = 0x0080;
inline constexpr uint16_t kLeftShoulder = 0x0100;
inline constexpr uint16_t kRightShoulder = 0x0200;
inline constexpr uint16_t kA = 0x1000;
inline constexpr uint16_t kB = 0x2000;
inline constexpr uint16_t kX = 0x4000;
inline constexpr uint16_t kY = 0x8000;
}  // namespace pad_button

struct PadState {
  uint32_t packet = 0;  // changes whenever anything below does (XINPUT_STATE's dwPacketNumber)
  uint16_t buttons = 0;
  uint8_t leftTrigger = 0;
  uint8_t rightTrigger = 0;
  int16_t thumbLX = 0;
  int16_t thumbLY = 0;
  int16_t thumbRX = 0;
  int16_t thumbRY = 0;
};

// The pad state of a slot this frame. False, with a cleared state, when nothing fills the slot.
bool GetPadState(uint32_t user, PadState& state);

// The pads held for a screen of the program's own (the PC settings): while held, GetPadState and the keystrokes give the
// game pads with nothing pressed, as the console's game saw while the guide had the input, and the screen reads the
// controls through GetMenuPadState. Takes effect with the next frame's state.
void SetPadsHeld(bool held);
bool PadsHeld();
// Start and Back pressed together kept from the game, for the guide they open (platform_input_guide_buttons.h): each
// pressed alone reaches the game a moment later. GetMenuPadState has them as they are.
void SetGuideButtonsKept(bool kept);
// The pad state of a slot as the controls give it this frame, whether or not the pads are held.
bool GetMenuPadState(uint32_t user, PadState& state);
bool IsPadConnected(uint32_t user);
// Whether a game controller (not only the keyboard) fills the slot, its name, and its kind (an SDL_GamepadType value, 0
// when there is none), for button icons.
bool HasGamepad(uint32_t user);
std::string GamepadName(uint32_t user);
int GamepadType(uint32_t user);

// Adds a pad control (platform_input_bindings.h) to a pad state, pressed all the way.
enum class PadControl : uint8_t;
void PressControl(PadState& state, PadControl control);

// XINPUT_KEYSTROKE's flags.
namespace keystroke_flag {
inline constexpr uint16_t kDown = 1;
inline constexpr uint16_t kUp = 2;
inline constexpr uint16_t kRepeat = 4;  // with kDown: a key held
}  // namespace keystroke_flag

// A change of a pad's keys: buttons, triggers and stick directions, named by XInput's virtual keys (VK_PAD_A 0x5800 and
// the rest).
struct Keystroke {
  uint16_t key = 0;
  uint16_t flags = 0;
  uint8_t user = 0;
};

// The pad's next keystroke, as XInputGetKeystroke gave them: one a call, a key going down or up since the calls before,
// else the last key pressed repeating while it is held. False when there is none.
bool NextKeystroke(uint32_t user, Keystroke& keystroke);

// The rumble motors, 0 to 65535 each: left the heavy low frequency one, right the light high frequency one. Holds until
// set again, as on the console. Nothing happens for a slot without a game controller.
void SetPadRumble(uint32_t user, uint16_t leftMotor, uint16_t rightMotor);

// Whether the controllers rumble at all (the Rumble setting, off by default). Off, the motors stay still whatever the
// game sets; the game's own rumble state is kept, so turning it back on resumes a rumble still set.
void SetPadRumbleEnabled(bool enabled);

// The slot the keyboard and mouse fill through the bindings; kPadCount turns that off.
void SetKeyboardPadUser(uint32_t user);
uint32_t KeyboardPadUser();

// The slot an input script's presses go to (0 at first): a test run of two players on one PC joins with the second.
void SetScriptPadUser(uint32_t user);

// While typing, the keyboard and mouse press none of the pad controls bound to them, so a text entry of the program's own
// (the guide's keyboard, platform_guide.h) reads their keys as text. Their slot stays filled. Takes effect with the next
// frame's state.
void SetKeyboardTyping(bool typing);

// What the game reads of the input in one frame, all of it, for recording a run and playing it back (game/replay): the
// keys held (a script's among them), the mouse buttons and the mouse, the pads the game reads and the pads the
// program's own screens read, which slots are filled, and whether the mouse is the camera's. A frame's presses and
// releases (KeyPressed and the rest) follow from it and the frame before.
struct InputFrame {
  std::bitset<kKeyCount> keys;
  uint8_t mouseButtons = 0;  // a bit per MouseButton
  MouseState mouse;
  PadState pads[kPadCount];
  PadState menuPads[kPadCount];
  uint8_t padsConnected = 0;  // a bit per slot
  bool captured = false;
};

// The input as the game reads it this frame.
void CaptureInputFrame(InputFrame& frame);
// This frame's input replaced by a recorded one, after the frame's pump built its own (which is dropped). The frame
// before stays what it was, so presses and releases are seen as they were.
void ApplyInputFrame(const InputFrame& frame);
// The input's own history started over, as a recording starts: the pads' packet numbers from 0 and the keystrokes with
// nothing told, so a run and its replays count from the same place whatever happened before.
void ResetInputHistory();
void KeystrokesReset();
// A replay's frames: the input comes from ApplyInputFrame, so the PC's gamepads are not read and the player's mouse is
// never captured (the frames say whether the game had it).
void SetInputPlayback(bool playback);

}  // namespace detip::native::platform::input
