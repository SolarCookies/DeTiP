// entity_avatar_pinata_bifplant_vibration, native: the shake of a plant or tree when it is hit: its amplitude eases
// towards a target and two phases run on, moving the avatar about its rest position.

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

namespace {

constexpr float kPhaseStep = std::bit_cast<float>(0x3FA0D97Cu);          // 0x82161728: 2 pi / 5
constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0

// A phase already advanced by the step, plus a fifth of a turn, wrapped to one turn: the turns' fraction (the turns
// less the nearest whole number, fctid) times 2 pi, in double before the single rounding.
float WrapPhase(float advanced) {
  const float turns = (advanced + kPhaseStep) * ml::kInverseTwoPi;
  const float whole = static_cast<float>(ml::fpu::ConvertToInt64(static_cast<double>(turns)));
  return static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPi);
}

}  // namespace

// _entityAvatarPinataBifTreeVibrationTick(avatar, vibration, step): the amplitude moved towards its target by step
// (onto it when closer); while it is not 0 the phases run on and the avatar is placed at its rest position plus twice
// the amplitude's sine of each phase across x and z, at its scale.
void _entityAvatarPinataBifTreeVibrationTick(avatar::avatarInst_s* avatar, entityAvatarPinataBifTreeVibration_s* vibration, float step) {
  const float target = vibration->target;
  const float current = vibration->amplitude;
  const float diff = target - current;
  const float over = std::fabs(diff) - step;
  const float towards = over >= 0.0f ? step : 0.0f;
  const float signedStep = diff >= 0.0f ? towards : -towards;
  const float moved = signedStep + current;
  vibration->amplitude = over >= 0.0f ? moved : target;
  if (vibration->amplitude == 0.0f) {
    return;
  }
  const float phaseX = WrapPhase(vibration->phaseX + step);
  const float phaseZ = WrapPhase(step + vibration->phaseZ);
  vibration->phaseX = phaseX;
  vibration->phaseZ = phaseZ;
  const float sineX = math::mathSin(phaseX);
  const float sineZ = math::mathSin(vibration->phaseZ);
  const float swingZ = sineZ * vibration->amplitude;
  const float scale = avatar->_model.scale.z * avatar->scale.z;
  const float offsetX = (sineX * vibration->amplitude) * 2.0f;
  const float offsetZ = swingZ * 2.0f;
  ml::mlVec pos;
  pos.x = vibration->rest.x + scale * offsetX;
  pos.y = vibration->rest.y + scale * 0.0f;
  pos.z = vibration->rest.z + scale * offsetZ;
  avatar::avatarPosSet(avatar, &pos);
}
DETIP_NATIVE(sub_82311458, _entityAvatarPinataBifTreeVibrationTick);

}  // namespace detip::native::entity
