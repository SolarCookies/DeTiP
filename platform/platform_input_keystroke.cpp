// Keystrokes: a pad's state turned into one event at a time, as the console's XInputGetKeystroke gave them
// (platform_input.h, NextKeystroke). A held key repeats by the game's clock (platform_time.h, GameNow), so a recorded
// run repeats it on the same frames when it is played back.

#include <array>
#include <cstdlib>

#include "platform/platform_input.h"
#include "platform/platform_time.h"

namespace detip::native::platform::input {
namespace {

// A key held repeats after the first time, then at the second.
constexpr Ticks kRepeatDelay = 400 * kTicksPerSecond / 1000;
constexpr Ticks kRepeatEvery = 100 * kTicksPerSecond / 1000;

// How far a trigger or a stick goes before it counts as pressed.
constexpr uint8_t kTriggerPressed = 30;
constexpr int32_t kStickPressed = 0x4000;

struct ButtonKey {
  uint16_t button;
  uint16_t key;
};

// XINPUT_GAMEPAD's button bits and their virtual keys (VK_PAD_*).
constexpr ButtonKey kButtonKeys[] = {
    {pad_button::kA, 0x5800},            {pad_button::kB, 0x5801},         {pad_button::kX, 0x5802},          {pad_button::kY, 0x5803},
    {pad_button::kRightShoulder, 0x5804}, {pad_button::kLeftShoulder, 0x5805}, {pad_button::kDpadUp, 0x5810},   {pad_button::kDpadDown, 0x5811},
    {pad_button::kDpadLeft, 0x5812},     {pad_button::kDpadRight, 0x5813}, {pad_button::kStart, 0x5814},      {pad_button::kBack, 0x5815},
    {pad_button::kLeftThumb, 0x5816},    {pad_button::kRightThumb, 0x5817},
};
constexpr uint16_t kLeftTriggerKey = 0x5806;
constexpr uint16_t kRightTriggerKey = 0x5807;
constexpr uint16_t kLeftStickKeys = 0x5820;
constexpr uint16_t kRightStickKeys = 0x5830;

// A pad's slots for keys: each button, the two triggers and the two sticks. A slot holds one key at a time or none; a
// stick's slot holds one of its eight directions.
constexpr size_t kButtonSlots = std::size(kButtonKeys);
constexpr size_t kSlots = kButtonSlots + 4;
using HeldKeys = std::array<uint16_t, kSlots>;

// What a pad's keystrokes have told so far, and the key that repeats.
struct KeystrokeState {
  HeldKeys held{};
  uint16_t repeatKey = 0;
  Ticks repeatAt = 0;
};

// A stick's direction as its virtual key, 0 at rest. The keys run up, down, right, left, up left, up right, down
// right, down left from the stick's first.
uint16_t StickKey(uint16_t first, int16_t x, int16_t y) {
  const bool left = x < -kStickPressed;
  const bool right = x > kStickPressed;
  if (y > kStickPressed) return first + (left ? 4 : right ? 5 : 0);
  if (y < -kStickPressed) return first + (left ? 7 : right ? 6 : 1);
  return right ? first + 2 : left ? first + 3 : 0;
}

HeldKeys KeysHeld(const PadState& pad) {
  HeldKeys held{};
  for (size_t i = 0; i < kButtonSlots; ++i) {
    held[i] = (pad.buttons & kButtonKeys[i].button) != 0 ? kButtonKeys[i].key : 0;
  }
  held[kButtonSlots] = pad.leftTrigger > kTriggerPressed ? kLeftTriggerKey : 0;
  held[kButtonSlots + 1] = pad.rightTrigger > kTriggerPressed ? kRightTriggerKey : 0;
  held[kButtonSlots + 2] = StickKey(kLeftStickKeys, pad.thumbLX, pad.thumbLY);
  held[kButtonSlots + 3] = StickKey(kRightStickKeys, pad.thumbRX, pad.thumbRY);
  return held;
}

std::array<KeystrokeState, kPadCount>& States() {
  static std::array<KeystrokeState, kPadCount> states;
  return states;
}

}  // namespace

bool NextKeystroke(uint32_t user, Keystroke& keystroke) {
  std::array<KeystrokeState, kPadCount>& states = States();
  keystroke = {};
  if (user >= kPadCount) return false;
  PadState pad;
  GetPadState(user, pad);  // a pad taken away reads as nothing held, so its keys go up
  KeystrokeState& state = states[user];
  const HeldKeys held = KeysHeld(pad);
  const Ticks now = GameNow();
  for (size_t slot = 0; slot < kSlots; ++slot) {
    uint16_t& told = state.held[slot];
    if (held[slot] == told) continue;
    if (told != 0) {
      // Up first, also when a stick goes straight from one direction to another: the new one is the next call's.
      if (state.repeatKey == told) state.repeatKey = 0;
      keystroke = {.key = told, .flags = keystroke_flag::kUp, .user = static_cast<uint8_t>(user)};
      told = 0;
      return true;
    }
    told = held[slot];
    state.repeatKey = told;
    state.repeatAt = now + kRepeatDelay;
    keystroke = {.key = told, .flags = keystroke_flag::kDown, .user = static_cast<uint8_t>(user)};
    return true;
  }
  if (state.repeatKey != 0 && now >= state.repeatAt) {
    state.repeatAt = now + kRepeatEvery;
    keystroke = {.key = state.repeatKey, .flags = keystroke_flag::kDown | keystroke_flag::kRepeat, .user = static_cast<uint8_t>(user)};
    return true;
  }
  return false;
}

void KeystrokesReset() {
  States().fill({});
}

}  // namespace detip::native::platform::input
