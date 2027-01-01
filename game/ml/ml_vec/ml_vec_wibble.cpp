// ml_vec_wibble, native: a vector wobbling about a base value.
//
// The original works on x, y and z at once in the vector unit, where a multiply add is a product rounded to float and
// then a sum (vmaddfp as the generated code performs it), never fused. Each component here does the same operations in
// the same order. The guest runs them with the vector unit's non Java mode, flushing denormals; host code keeps them.

#include "game/ml/ml_vec/ml_vec_wibble.h"

#include <bit>
#include <cmath>

#include "core/native.h"
#include "ml/ml_constants.h"

#pragma clang fp contract(off)

namespace detip::native::ml {

namespace {

// sin(p) ~ p + p^3 * kSine3 + p^5 * kSine5 + p^7 * kSine7: elements 1 to 3 of the series at 0x820B35E0.
constexpr float kSine3 = std::bit_cast<float>(0xBE2A84B5u);
constexpr float kSine5 = std::bit_cast<float>(0x3C0658EEu);
constexpr float kSine7 = std::bit_cast<float>(0xB92951DEu);
// Elements 1 and 3 of the pi table at 0x820B35F0: 2 pi and 1 / (2 pi).

// One component of the update: the value from the current phase, and the phase advanced and wrapped.
struct Component {
  float value;
  float phase;
};

Component UpdateComponent(float rate, float phase, float base, float range, float dt) {
  const float advanced = rate * dt + phase;
  const float phase2 = phase * phase;
  const float phase3 = phase2 * phase;
  const float phase5 = phase3 * phase2;
  const float turns = advanced * ml::kInverseTwoPi;
  const float sum5 = kSine5 * phase5 + kSine3 * phase3 + phase;
  const float phase7 = phase5 * phase2;
  const float whole_turns = std::nearbyint(turns);  // vrfin: to nearest, ties to even
  const float sine = kSine7 * phase7 + sum5;
  const float wrapped = -(ml::kTwoPi * whole_turns - advanced);
  return {range * sine + base, wrapped};
}

}  // namespace

// mlVecWibbleUpdate(wibble, dt): value = base + range * sin(phase), the sine by its series to the seventh power, then
// phase advanced by rate * dt and wrapped into -pi..pi.
void mlVecWibbleUpdate(mlVecWibble_s* wibble, float dt) {
  const Component x = UpdateComponent(wibble->rate.x, wibble->phase.x, wibble->base.x, wibble->range.x, dt);
  const Component y = UpdateComponent(wibble->rate.y, wibble->phase.y, wibble->base.y, wibble->range.y, dt);
  const Component z = UpdateComponent(wibble->rate.z, wibble->phase.z, wibble->base.z, wibble->range.z, dt);
  wibble->value = {x.value, y.value, z.value};
  wibble->phase = {x.phase, y.phase, z.phase};
}
DETIP_NATIVE(sub_8224BEC0, mlVecWibbleUpdate);

}  // namespace detip::native::ml
