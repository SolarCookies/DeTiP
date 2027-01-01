// net_pack_common_input, native: a pad's input for the network: a stick as a magnitude and a sign per axis, the buttons
// as a bit each for those the receiver can use.

#include <algorithm>
#include <cmath>

#include "core/native.h"
#include "game/net/net_pack.h"
#include "ml/ml_fpu.h"

namespace detip::native::net {

namespace {

constexpr uint32_t kStickX = 0;
constexpr uint32_t kStickY = 1;
constexpr uint32_t kStickXSign = 2;
constexpr uint32_t kStickYSign = 3;
constexpr uint32_t kButtons = 32;

// One axis written: its sign (1 below 0, a NaN counts as not), then its magnitude clamped to 0..1 (a NaN gives 0).
void StickAxisTo(float value, uint8_t* buffer, uint32_t extraOffset, uint32_t magnitudeIndex, uint32_t signIndex) {
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->inputStick;
  uint32_t sign = 1u;
  const float size = std::fabs(value);
  if (!(value < 0.0f)) {
    sign = 0u;
  }
  const float magnitude = std::min(std::max(0.0f, size), 1.0f);
  netPackInstCompressTo(pack, buffer, &magnitude, magnitudeIndex, extraOffset);
  netPackInstCompressTo(pack, buffer, &sign, signIndex, extraOffset);
}

}  // namespace

// netPackCommonInputStickTo(stick, buffer, extraOffset): the stick written, x then y. Returns the stick pack's bits.
uint32_t netPackCommonInputStickTo(const ml::mlVec2* stick, uint8_t* buffer, uint32_t extraOffset) {
  StickAxisTo(stick->x, buffer, extraOffset, kStickX, kStickXSign);
  StickAxisTo(stick->y, buffer, extraOffset, kStickY, kStickYSign);
  return netPackCommonGetWorkspace()->inputStick.sizeInBits;
}
DETIP_NATIVE(sub_8224D858, netPackCommonInputStickTo);

// netPackCommonInputStickFrom(stick, buffer, extraOffset): the stick read, each magnitude negated when its sign is set.
// Returns the stick pack's bits. (The original reads the sign into a local it leaves uninitialised; it is cleared
// here.)
uint32_t netPackCommonInputStickFrom(ml::mlVec2* stick, const uint8_t* buffer, uint32_t extraOffset) {
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->inputStick;
  uint32_t sign = 0u;
  netPackInstCompressFrom(pack, buffer, &stick->x, kStickX, extraOffset);
  netPackInstCompressFrom(pack, buffer, &sign, kStickXSign, extraOffset);
  if (sign != 0) {
    stick->x = -stick->x;
  }
  netPackInstCompressFrom(pack, buffer, &stick->y, kStickY, extraOffset);
  netPackInstCompressFrom(pack, buffer, &sign, kStickYSign, extraOffset);
  if (sign != 0) {
    stick->y = -stick->y;
  }
  return pack->sizeInBits;
}
DETIP_NATIVE(sub_8224D960, netPackCommonInputStickFrom);

// netPackCommonInputButtonsTo(buttonMaskForPossibleInput, buttons, buffer, extraOffset): a bit per button in the mask,
// set when it is down, from the lowest button up. Returns the bits written. (The original first counts the mask's bits
// and never uses the count.)
uint32_t netPackCommonInputButtonsTo(uint32_t buttonMaskForPossibleInput, uint32_t buttons, uint8_t* buffer, uint32_t extraOffset) {
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->inputButton;
  uint32_t offset = 0;
  uint32_t button = 1;
  for (uint32_t i = 0; i < kButtons; ++i, button <<= 1) {
    if ((button & buttonMaskForPossibleInput) == 0) {
      continue;
    }
    const uint32_t down = (button & buttons) != 0 ? 1u : 0u;
    netPackInstCompressTo(pack, buffer, &down, 0u, offset + extraOffset);
    offset += pack->sizeInBits;
  }
  return offset;
}
DETIP_NATIVE(sub_8224DA20, netPackCommonInputButtonsTo);

// netPackCommonInputButtonsFrom(buttonMaskForPossibleInput, buttons, buffer, extraOffset): the buttons read, a bit per
// button in the mask. Returns the bits read. (The original reads each bit into a local it leaves uninitialised; it is
// cleared here.)
int32_t netPackCommonInputButtonsFrom(uint32_t buttonMaskForPossibleInput, uint32_t* buttons, const uint8_t* buffer, uint32_t extraOffset) {
  const netPackInst_s* pack = &netPackCommonGetWorkspace()->inputButton;
  uint32_t down = 0u;
  uint32_t offset = 0;
  *buttons = 0u;
  uint32_t button = 1;
  for (uint32_t i = 0; i < kButtons; ++i, button <<= 1) {
    if ((button & buttonMaskForPossibleInput) == 0) {
      continue;
    }
    netPackInstCompressFrom(pack, buffer, &down, 0u, offset + extraOffset);
    if (down != 0) {
      *buttons |= button;
    }
    offset += pack->sizeInBits;
  }
  return static_cast<int32_t>(offset);
}
DETIP_NATIVE(sub_8224DAC8, netPackCommonInputButtonsFrom);

}  // namespace detip::native::net
