#include "platform/platform_input_bindings.h"

#include <algorithm>
#include <cctype>

#include "platform/platform_log.h"

namespace detip::native::platform::input {
namespace {

struct KeyNameEntry {
  std::string_view name;
  Key key;
};

// The names binding text uses, the current game's config file's. A key with two names has its first written back.
constexpr KeyNameEntry kKeyNames[] = {
    {"A", Key::kA}, {"B", Key::kB}, {"C", Key::kC}, {"D", Key::kD}, {"E", Key::kE}, {"F", Key::kF}, {"G", Key::kG},
    {"H", Key::kH}, {"I", Key::kI}, {"J", Key::kJ}, {"K", Key::kK}, {"L", Key::kL}, {"M", Key::kM}, {"N", Key::kN},
    {"O", Key::kO}, {"P", Key::kP}, {"Q", Key::kQ}, {"R", Key::kR}, {"S", Key::kS}, {"T", Key::kT}, {"U", Key::kU},
    {"V", Key::kV}, {"W", Key::kW}, {"X", Key::kX}, {"Y", Key::kY}, {"Z", Key::kZ},
    {"0", Key::k0}, {"1", Key::k1}, {"2", Key::k2}, {"3", Key::k3}, {"4", Key::k4},
    {"5", Key::k5}, {"6", Key::k6}, {"7", Key::k7}, {"8", Key::k8}, {"9", Key::k9},
    {"F1", Key::kF1}, {"F2", Key::kF2}, {"F3", Key::kF3}, {"F4", Key::kF4}, {"F5", Key::kF5}, {"F6", Key::kF6},
    {"F7", Key::kF7}, {"F8", Key::kF8}, {"F9", Key::kF9}, {"F10", Key::kF10}, {"F11", Key::kF11}, {"F12", Key::kF12},
    {"F13", Key::kF13}, {"F14", Key::kF14}, {"F15", Key::kF15}, {"F16", Key::kF16}, {"F17", Key::kF17}, {"F18", Key::kF18},
    {"F19", Key::kF19}, {"F20", Key::kF20}, {"F21", Key::kF21}, {"F22", Key::kF22}, {"F23", Key::kF23}, {"F24", Key::kF24},
    {"Backtick", Key::kGrave}, {"Minus", Key::kMinus}, {"Plus", Key::kEquals}, {"Comma", Key::kComma},
    {"Period", Key::kPeriod}, {"Semicolon", Key::kSemicolon}, {"Slash", Key::kSlash}, {"Backslash", Key::kBackslash},
    {"LBracket", Key::kLeftBracket}, {"RBracket", Key::kRightBracket}, {"Quote", Key::kApostrophe},
    {"Escape", Key::kEscape}, {"Return", Key::kReturn}, {"Space", Key::kSpace}, {"Tab", Key::kTab},
    {"Backspace", Key::kBackspace}, {"Delete", Key::kDelete}, {"Insert", Key::kInsert}, {"Home", Key::kHome},
    {"End", Key::kEnd}, {"PageUp", Key::kPageUp}, {"PageDown", Key::kPageDown},
    {"Left", Key::kLeft}, {"Right", Key::kRight}, {"Up", Key::kUp}, {"Down", Key::kDown},
    {"Shift", Key::kLeftShift}, {"Control", Key::kLeftCtrl}, {"Ctrl", Key::kLeftCtrl}, {"Alt", Key::kLeftAlt},
    {"Numpad0", Key::kNumpad0}, {"Numpad1", Key::kNumpad1}, {"Numpad2", Key::kNumpad2}, {"Numpad3", Key::kNumpad3},
    {"Numpad4", Key::kNumpad4}, {"Numpad5", Key::kNumpad5}, {"Numpad6", Key::kNumpad6}, {"Numpad7", Key::kNumpad7},
    {"Numpad8", Key::kNumpad8}, {"Numpad9", Key::kNumpad9}, {"NumpadEnter", Key::kNumpadEnter},
    {"NumpadPlus", Key::kNumpadPlus}, {"NumpadMinus", Key::kNumpadMinus}, {"NumpadStar", Key::kNumpadMultiply},
    {"NumpadSlash", Key::kNumpadDivide}, {"NumpadPeriod", Key::kNumpadPeriod},
    {"PrintScreen", Key::kPrintScreen}, {"Pause", Key::kPause}, {"CapsLock", Key::kCapsLock},
    {"NumLock", Key::kNumLock}, {"ScrollLock", Key::kScrollLock},
};

struct MouseNameEntry {
  std::string_view name;
  Chord::Source source;
  MouseButton button;
};

constexpr MouseNameEntry kMouseNames[] = {
    {"LMB", Chord::Source::kMouseButton, MouseButton::kLeft},
    {"RMB", Chord::Source::kMouseButton, MouseButton::kRight},
    {"MMB", Chord::Source::kMouseButton, MouseButton::kMiddle},
    {"Mouse4", Chord::Source::kMouseButton, MouseButton::kX1},
    {"Mouse5", Chord::Source::kMouseButton, MouseButton::kX2},
    {"WheelUp", Chord::Source::kWheelUp, MouseButton::kLeft},
    {"WheelDown", Chord::Source::kWheelDown, MouseButton::kLeft},
};

struct ModifierNameEntry {
  std::string_view name;
  uint8_t modifier;
};

constexpr ModifierNameEntry kModifierNames[] = {{"Shift", kModShift}, {"Ctrl", kModCtrl}, {"Control", kModCtrl}, {"Alt", kModAlt}};

constexpr std::string_view kPadControlNames[kPadControlCount] = {
    "a", "b", "x", "y",
    "left_shoulder", "right_shoulder", "left_trigger", "right_trigger",
    "back", "start", "lstick_press", "rstick_press",
    "dpad_up", "dpad_down", "dpad_left", "dpad_right",
    "lstick_up", "lstick_down", "lstick_left", "lstick_right",
    "rstick_up", "rstick_down", "rstick_left", "rstick_right",
};

// The current game's bindings: its own defaults over its SDK's (the right stick on the arrow keys comes from the SDK).
// Q is both the left shoulder and the pad's down, as there.
constexpr std::string_view kDefaultBindings[kPadControlCount] = {
    "LMB", "RMB", "Return,MMB", "Mouse5,I",
    "Q", "E", "NumpadPlus", "NumpadMinus",
    "Mouse4,Tab", "Escape", "", "M",
    "1", "Q", "3", "2",
    "W,Shift+W", "S,Shift+S", "A,Shift+A", "D,Shift+D",
    "Up", "Down", "Left", "Right",
};

bool EqualsIgnoringCase(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
}

std::string_view Trim(std::string_view text) {
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.remove_prefix(1);
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.remove_suffix(1);
  return text;
}

// One chord: "Shift+W", "LMB". Empty when a name is unknown.
std::optional<Chord> ParseChord(std::string_view text) {
  Chord chord;
  for (;;) {
    const size_t plus = text.find('+');
    // A trailing "+" is the key itself (no key is named so today, but the split must not lose it).
    if (plus == std::string_view::npos || plus + 1 == text.size()) break;
    const std::string_view modifier = Trim(text.substr(0, plus));
    const auto entry = std::find_if(std::begin(kModifierNames), std::end(kModifierNames), [&](const ModifierNameEntry& e) { return EqualsIgnoringCase(e.name, modifier); });
    if (entry == std::end(kModifierNames)) return std::nullopt;
    chord.modifiers |= entry->modifier;
    text = text.substr(plus + 1);
  }
  text = Trim(text);
  for (const MouseNameEntry& entry : kMouseNames) {
    if (EqualsIgnoringCase(entry.name, text)) {
      chord.source = entry.source;
      chord.code = static_cast<uint16_t>(entry.button);
      return chord;
    }
  }
  if (const std::optional<Key> key = KeyFromName(text)) {
    chord.source = Chord::Source::kKey;
    chord.code = static_cast<uint16_t>(*key);
    return chord;
  }
  return std::nullopt;
}

std::string ChordText(const Chord& chord) {
  std::string text;
  if (chord.modifiers & kModCtrl) text += "Ctrl+";
  if (chord.modifiers & kModAlt) text += "Alt+";
  if (chord.modifiers & kModShift) text += "Shift+";
  switch (chord.source) {
    case Chord::Source::kKey: text += KeyName(static_cast<Key>(chord.code)); break;
    case Chord::Source::kWheelUp: text += "WheelUp"; break;
    case Chord::Source::kWheelDown: text += "WheelDown"; break;
    case Chord::Source::kMouseButton:
      for (const MouseNameEntry& entry : kMouseNames) {
        if (entry.source == Chord::Source::kMouseButton && static_cast<uint16_t>(entry.button) == chord.code) {
          text += entry.name;
          break;
        }
      }
      break;
  }
  return text;
}

// The modifier a key is, if it is one.
uint8_t ModifierOfKey(Key key) {
  switch (key) {
    case Key::kLeftShift:
    case Key::kRightShift: return kModShift;
    case Key::kLeftCtrl:
    case Key::kRightCtrl: return kModCtrl;
    case Key::kLeftAlt:
    case Key::kRightAlt: return kModAlt;
    default: return 0;
  }
}

Bindings& Current() {
  static Bindings bindings = Bindings::Defaults();
  return bindings;
}

}  // namespace

Bindings Bindings::Defaults() {
  Bindings bindings;
  for (uint32_t i = 0; i < kPadControlCount; ++i) bindings.Set(static_cast<PadControl>(i), kDefaultBindings[i]);
  return bindings;
}

bool Bindings::Set(PadControl control, std::string_view text) {
  std::vector<Chord>& chords = chords_[static_cast<size_t>(control)];
  chords.clear();
  bool allKnown = true;
  while (!text.empty()) {
    const size_t comma = text.find(',');
    const std::string_view part = Trim(text.substr(0, comma));
    text = comma == std::string_view::npos ? std::string_view() : text.substr(comma + 1);
    if (part.empty()) continue;
    if (const std::optional<Chord> chord = ParseChord(part)) {
      chords.push_back(*chord);
    } else {
      LogWarn("input: binding {} names an unknown key \"{}\"", PadControlName(control), part);
      allKnown = false;
    }
  }
  return allKnown;
}

void Bindings::Clear(PadControl control) {
  chords_[static_cast<size_t>(control)].clear();
}

std::span<const Chord> Bindings::Get(PadControl control) const {
  return chords_[static_cast<size_t>(control)];
}

std::string Bindings::Text(PadControl control) const {
  std::string text;
  for (const Chord& chord : Get(control)) {
    if (!text.empty()) text += ',';
    text += ChordText(chord);
  }
  return text;
}

void SetBindings(const Bindings& bindings) {
  Current() = bindings;
}

const Bindings& CurrentBindings() {
  return Current();
}

std::string_view PadControlName(PadControl control) {
  const size_t index = static_cast<size_t>(control);
  return index < kPadControlCount ? kPadControlNames[index] : std::string_view();
}

std::optional<PadControl> PadControlFromName(std::string_view name) {
  for (uint32_t i = 0; i < kPadControlCount; ++i) {
    if (EqualsIgnoringCase(kPadControlNames[i], name)) return static_cast<PadControl>(i);
  }
  return std::nullopt;
}

std::string_view KeyName(Key key) {
  for (const KeyNameEntry& entry : kKeyNames) {
    if (entry.key == key) return entry.name;
  }
  return {};
}

std::optional<Key> KeyFromName(std::string_view name) {
  for (const KeyNameEntry& entry : kKeyNames) {
    if (EqualsIgnoringCase(entry.name, name)) return entry.key;
  }
  return std::nullopt;
}

bool ChordHeld(const Chord& chord) {
  uint8_t ownModifier = 0;
  bool down = false;
  switch (chord.source) {
    case Chord::Source::kKey: {
      const Key key = static_cast<Key>(chord.code);
      ownModifier = ModifierOfKey(key);
      // A modifier key bound by its name counts on either side.
      if (key == Key::kLeftShift || key == Key::kLeftCtrl || key == Key::kLeftAlt) {
        down = (ModifiersHeld() & ownModifier) != 0;
      } else {
        down = KeyDown(key);
      }
      break;
    }
    case Chord::Source::kMouseButton: down = MouseButtonDown(static_cast<MouseButton>(chord.code)) && !MouseButtonClaimed(static_cast<MouseButton>(chord.code)); break;
    case Chord::Source::kWheelUp: down = Mouse().wheelY > 0.0f; break;
    case Chord::Source::kWheelDown: down = Mouse().wheelY < 0.0f; break;
  }
  // Exactly the chord's modifiers, leaving out the one the chord's own key is.
  return down && (ModifiersHeld() & ~ownModifier) == chord.modifiers;
}

}  // namespace detip::native::platform::input
