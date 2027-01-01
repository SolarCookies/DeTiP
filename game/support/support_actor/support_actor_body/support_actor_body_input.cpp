// support_actor_body_input, native: an actor's pad sticks as polar coordinates (a length of at most 1, and an angle).

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "math/math_trig.h"

namespace detip::native::support {

namespace {

// The sticks of the pad's current frame: the main stick's x and y, then the sub stick's.
constexpr uint32_t kStickMain = 0;
constexpr uint32_t kStickSub = 2;

// The stick at `stick` of the pad's current frame in polar form: *length is its length clamped to 1, *angle
// mathATan2(y, x), 0 for a centred stick. A missing pad, or a body whose input is ignored this frame, disabled or held
// by its timer, reads as centred.
void StickPolar(const actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* length, uint32_t stick) {
  float x = 0.0f;
  float y = 0.0f;
  const actor::actorBodyInput_s& input = body->_input;
  if (pad != nullptr && input.ignoreThisFrame == 0 && input.disableCount == 0 && input.disableTimer == 0.0f) {
    const float* sticks = pad::padInfoGetCurrentFrameSticks(pad);
    x = sticks[stick + 0];
    y = sticks[stick + 1];
  }
  const float magnitude = std::sqrt(x * x + y * y);
  *length = std::min(magnitude, 1.0f);
  if (x == 0.0f && y == 0.0f) {
    *angle = 0.0f;
    return;
  }
  *angle = math::mathATan2(y, x);
}

}  // namespace

// supportActorBodyInputGetStickMainPolar(body, pad, angle, length): the main stick in polar form.
void supportActorBodyInputGetStickMainPolar(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* length) {
  StickPolar(body, pad, angle, length, kStickMain);
}
DETIP_NATIVE(sub_82285AB8, supportActorBodyInputGetStickMainPolar);

// supportActorBodyInputGetStickSubPolar(body, pad, angle, length): the sub stick in polar form.
void supportActorBodyInputGetStickSubPolar(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* length) {
  StickPolar(body, pad, angle, length, kStickSub);
}
DETIP_NATIVE(sub_82285B98, supportActorBodyInputGetStickSubPolar);

}  // namespace detip::native::support
