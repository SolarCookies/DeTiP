#pragma once

// Keyboard and mouse bindings for the pad: which keys and mouse buttons press each control of the keyboard pad slot.
//
// A control's bindings are written as text, a comma separated list of chords, each a key or mouse button name after any
// modifiers: "W,Shift+W", "Mouse4,Tab", "Ctrl+Space". The names are the ones the current game's config file uses
// (KeyFromName lists them), so its keybind settings carry over as they are. A chord counts while its key is down and
// exactly its modifiers are held, so W alone stops while Shift is held, and a binding meant to work with Shift held
// lists that chord too, as the defaults do for walking while the sprint (Shift) is held.
//
// The control names are those of the current game's settings after "keybind_": a, b, x, y, left_trigger,
// right_trigger, left_shoulder, right_shoulder, lstick_press, rstick_press, lstick_up and the other stick directions,
// dpad_up and the other pad directions, back and start.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "platform/platform_input.h"

namespace detip::native::platform::input {

enum class PadControl : uint8_t {
  kA, kB, kX, kY,
  kLeftShoulder, kRightShoulder, kLeftTrigger, kRightTrigger,
  kBack, kStart, kLeftStickPress, kRightStickPress,
  kDpadUp, kDpadDown, kDpadLeft, kDpadRight,
  kLeftStickUp, kLeftStickDown, kLeftStickLeft, kLeftStickRight,
  kRightStickUp, kRightStickDown, kRightStickLeft, kRightStickRight,
  kCount,
};

inline constexpr uint32_t kPadControlCount = static_cast<uint32_t>(PadControl::kCount);

struct Chord {
  enum class Source : uint8_t { kKey, kMouseButton, kWheelUp, kWheelDown };
  Source source = Source::kKey;
  uint16_t code = 0;      // a Key, or a MouseButton
  uint8_t modifiers = 0;  // kModShift, kModCtrl, kModAlt
};

class Bindings {
 public:
  // The current game's defaults.
  static Bindings Defaults();

  // Replaces a control's chords with those `text` lists. A name it does not know is logged and passed over; returns
  // false when there was one.
  bool Set(PadControl control, std::string_view text);
  void Clear(PadControl control);
  std::span<const Chord> Get(PadControl control) const;
  // The control's chords as text, in the form Set reads.
  std::string Text(PadControl control) const;

 private:
  std::array<std::vector<Chord>, kPadControlCount> chords_;
};

// The bindings the keyboard pad uses. Defaults until set.
void SetBindings(const Bindings& bindings);
const Bindings& CurrentBindings();

std::string_view PadControlName(PadControl control);
std::optional<PadControl> PadControlFromName(std::string_view name);

// A key's name in binding text ("NumpadMinus", "Return", "A"), empty for a key without one.
std::string_view KeyName(Key key);
std::optional<Key> KeyFromName(std::string_view name);

// Whether a chord is held this frame.
bool ChordHeld(const Chord& chord);

}  // namespace detip::native::platform::input
