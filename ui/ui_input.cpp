// ui, input: XuiProcessInput (826B2DE0), a pad keystroke handed to the element of the pad's focus (or the any
// user focus) as XM_KEYDOWN or XM_KEYUP, bubbled up its parents until one handles it.

#include "game/ui/ui_xui/ui_xui_pinata_types.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui {

namespace {

constexpr uint16_t kKeystrokeDown = 0x0001;  // XINPUT_KEYSTROKE_KEYDOWN (a repeat comes with it)
constexpr uint16_t kKeystrokeUp = 0x0002;    // XINPUT_KEYSTROKE_KEYUP

// XUIMessageInput (16 bytes): the key, its character, the flags XUI keeps of the keystroke's and the user.
struct InputData {
  uint32_t keyCode;
  uint16_t character;
  uint16_t unused;
  uint32_t flags;
  uint8_t user;
  uint8_t pad[3];
};
static_assert(sizeof(InputData) == 16);

}  // namespace

using namespace runtime;

// XuiProcessInput(keystroke): nothing without a focus or while the focus's input is held; E_UNEXPECTED for a keystroke
// neither down nor up. The character message of a key with one is not sent (the pads give none).
void uiXuiProcessInput(const uiXuiKeystroke_s* keystroke) {
  if (keystroke == nullptr) {
    return;
  }
  Element* focus = UserFocus(keystroke->userIndex);
  if (focus == nullptr) {
    focus = UserFocus(kXuiAnyUser);
  }
  if (focus == nullptr || focus->inputDisabled) {
    return;
  }
  const uint16_t flags = keystroke->flags;
  bool up = false;
  if ((flags & kKeystrokeDown) == 0) {
    if ((flags & kKeystrokeUp) == 0) {
      return;
    }
    up = true;
  }
  if (keystroke->virtualKey == 0) {
    return;
  }
  uiXuiMessage_s msg{};
  InputData data{};
  uiXuiMessageInit(&msg, up ? kXmKeyUp : kXmKeyDown);
  uiXuiMessageExtra(&msg, &data, sizeof(data));
  data.keyCode = keystroke->virtualKey;
  data.character = keystroke->unicode;
  data.flags = ((((static_cast<uint32_t>(flags) >> 9) & 0x40u) | (flags & ~0x40u)) >> 2) & 0x1Fu;
  data.user = keystroke->userIndex;
  Bubble(focus, &msg);
}

}  // namespace detip::native::ui
