// pad_keystroke, native: XInputGetKeystroke (rex_XInputGetKeystroke_82B0A740) over the platform's keystrokes, as the UI
// calls it (ui_system_pending.h).

#include "game/ui/ui_system_pending.h"
#include "game/ui/ui_xui/ui_xui_pinata_types.h"
#include "platform/platform_input.h"

namespace detip::native::platform::input {

namespace {

constexpr uint32_t kErrorSuccess = 0;
constexpr uint32_t kErrorDeviceNotConnected = 1167;
constexpr uint32_t kErrorEmpty = 4306;
constexpr uint32_t kAnyUser = 0xFF;  // XUSER_INDEX_ANY

}  // namespace

// The pads are the only devices there are (the keyboard is one of them), so the flags that choose between a pad and a
// keyboard are not looked at.
uint32_t GetKeystroke(uint32_t user, [[maybe_unused]] uint32_t flags, ui::uiXuiKeystroke_s* keystroke) {
  const uint32_t first = user == kAnyUser ? 0 : user;
  const uint32_t end = user == kAnyUser ? kPadCount : user + 1;
  bool connected = false;
  for (uint32_t pad = first; pad < end; ++pad) {
    connected = connected || IsPadConnected(pad);
    Keystroke next;
    if (NextKeystroke(pad, next)) {
      *keystroke = {.virtualKey = next.key, .unicode = 0, .flags = next.flags, .userIndex = next.user, .hidCode = 0};
      return kErrorSuccess;
    }
  }
  return connected ? kErrorEmpty : kErrorDeviceNotConnected;
}

}  // namespace detip::native::platform::input
