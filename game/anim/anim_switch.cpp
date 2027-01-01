// anim_switch, native: the model switches an animation drives through its custom channels, two bits per switch.

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/anim/anim_pending.h"
#include "game/serialise/serialise.h"
#include "lib/anim/anim.h"
#include "ml/ml_fpu.h"

namespace detip::native::anim {

namespace {

constexpr uint32_t kSwitchMask = 3;

}  // namespace

// animSwitchUpdate(anSwitch, state, model): each custom channel's value, rounded to an integer, becomes the state of the
// switch it drives in the model. A channel past the sixteenth reads on past channelToSwitchId, as the guest does.
void animSwitchUpdate(animSwitch_s* anSwitch, const animState_s* state, model::modelInst_s* model) {
  if (anSwitch->enabled == 0) {
    return;
  }
  const int32_t numChannels = animGetNumCustomChannels(state);
  for (int32_t channel = 0; channel < numChannels; ++channel) {
    const int32_t switchId = reinterpret_cast<const int32_t*>(anSwitch)[channel];
    float value = 0.0f;
    animGetCustomChannelValue(state, static_cast<uint32_t>(channel), &value);
    // fctid, fcfid, frsp, fctiwz: the value rounded to the nearest integer, through a float.
    const float rounded = static_cast<float>(ml::fpu::ConvertToInt64(value));
    const int32_t setting = ml::fpu::ConvertToInt32TowardZero(rounded);
    const uint32_t bit = (static_cast<uint32_t>(switchId) << 1) & 0x1FE;
    const uint32_t shift = bit & 7;
    uint8_t& bits = gl::glModelGetSwitchStates(model)[bit >> 3];
    bits = static_cast<uint8_t>((bits & ~(kSwitchMask << shift)) | (static_cast<uint32_t>(setting) << shift));
  }
}
DETIP_NATIVE(sub_821C3798, animSwitchUpdate);

// animSwitch_Serialise(stream, anSwitch): the sixteen channel switch ids (a loop) and the enabled flag. Returns 1.
int32_t animSwitch_Serialise(serialise::serialiseStream_s* stream, animSwitch_s* anSwitch) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(animSwitch_s));
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint32_t i = 0; i < 16; ++i) {
    serialise::RWInt(stream, &anSwitch->channelToSwitchId[i], "channelToSwitchId");
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  serialise::RWBool(stream, &anSwitch->enabled, "enabled");
  return 1;
}
DETIP_NATIVE(sub_821C3860, animSwitch_Serialise);

}  // namespace detip::native::anim
