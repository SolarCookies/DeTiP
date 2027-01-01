// pad_hardware_xtl_state, native: a controller state turned into a history page: buttons, the triggers as buttons, the
// sticks with their dead zone and as directions.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "game/pad/pad.h"
#include "ml/ml_fpu.h"

#pragma clang fp contract(off)

namespace detip::native::pad {

namespace {

constexpr float kStickDeadZone = 7849.0f;                           // 0x8216176C, and -7849 at 0x82161770
constexpr float kStickScale = std::bit_cast<float>(0x38000000u);    // 0x82161128: 1 / 32768
constexpr float kTriggerScale = std::bit_cast<float>(0x3B808081u);  // 0x82161114: 1 / 255
constexpr float kTriggerThreshold = 32.0f;                          // 0x8210A9EC: a trigger past this is a button

constexpr uint32_t kButtonLeftTrigger = 0x10000;
constexpr uint32_t kButtonRightTrigger = 0x20000;

// The buttons a stick's direction sets (switch tables at 0x822533BC and 0x82253494): by horizontal (1 left, 2 right)
// plus vertical (3 up, 6 down), 0 for centred.
constexpr uint32_t kMainStickButtons[9] = {0, 0x40000, 0x400000, 0x400, 0x800, 0x800000, 0x100000, 0x80000, 0x200000};
constexpr uint32_t kSubStickButtons[9] = {0, 0x4000000, 0x40000000, 0x1000000, 0x2000000, 0x80000000, 0x10000000, 0x8000000, 0x20000000};

// The inlined clamp to -1..1 by fsel (a NaN gives -1).
float ClampUnit(float value) {
  return std::min(std::max(-1.0f, value), 1.0f);
}

// An axis outside the dead zone, scaled to -1..1; 0 inside it.
float StickAxis(float value) {
  if (value < -kStickDeadZone || value > kStickDeadZone) {
    return value * kStickScale;
  }
  return 0.0f;
}

// A stick's direction as the switch index: vertical (3 up, 6 down) plus horizontal (1 left, 2 right). NaN counts as
// centred.
uint32_t StickDirection(const ml::mlVec2& stick) {
  uint32_t vertical = 0;
  if (stick.y > 0.0f) {
    vertical = 3;
  } else if (stick.y < 0.0f) {
    vertical = 6;
  }
  uint32_t horizontal = 0;
  if (stick.x < 0.0f) {
    horizontal = 1;
  } else if (stick.x > 0.0f) {
    horizontal = 2;
  }
  return horizontal + vertical;
}

}  // namespace

// meUpdateWithState(history, state): history's next page from a controller state. The triggers are also buttons past
// 32, and each stick's direction sets a set of direction buttons.
void meUpdateWithState(padHistory_s* history, const XINPUT_STATE* state) {
  const uint32_t previous = CurrentPage(history)->buttons;
  padHistoryPage_s page;
  page.buttons = 0;
  page.pressed = 0;
  page.released = 0;
  page.held = 0;
  for (ml::mlVec2& stick : page.sticks) {
    stick = {};
  }
  page.analogues[0] = 0.0f;
  page.analogues[1] = 0.0f;
  const XINPUT_GAMEPAD& pad = state->Gamepad;
  meSetStick(static_cast<float>(pad.sThumbLX), static_cast<float>(pad.sThumbLY), &page, 0);
  meSetStick(static_cast<float>(pad.sThumbRX), static_cast<float>(pad.sThumbRY), &page, 1);
  const float left = static_cast<float>(pad.bLeftTrigger);
  const float right = static_cast<float>(pad.bRightTrigger);
  uint32_t buttons = pad.wButtons;
  page.analogues[0] = left * kTriggerScale;
  page.analogues[1] = right * kTriggerScale;
  if (left > kTriggerThreshold) {
    buttons |= kButtonLeftTrigger;
  }
  if (right > kTriggerThreshold) {
    buttons |= kButtonRightTrigger;
  }
  buttons |= kMainStickButtons[StickDirection(page.sticks[0])];
  buttons |= kSubStickButtons[StickDirection(page.sticks[1])];
  page.buttons = buttons;
  page.pressed = buttons & ~previous;
  page.released = previous & ~buttons;
  page.held = buttons & previous;
  padHistoryUpdateWithPage(history, &page);
}
DETIP_NATIVE(sub_82253200, meUpdateWithState);

// meSetStick(x, y, page, stick): page's stick from raw axes: outside the dead zone of 7849 scaled by 1/32768, then
// clamped to -1..1.
void meSetStick(float x, float y, padHistoryPage_s* page, uint32_t stick) {
  const float scaledX = StickAxis(x);
  const float scaledY = StickAxis(y);
  ml::mlVec2& out = page->sticks[stick];
  out.x = ClampUnit(scaledX);
  out.y = ClampUnit(scaledY);
}
DETIP_NATIVE(sub_82253540, meSetStick);

}  // namespace detip::native::pad
