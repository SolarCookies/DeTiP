#pragma once

// entity move, native: what the native move controller files (entity_move_pinata, entity_move_xyznog,
// entity_move_xzgravity) call that has no native version yet. Declared only, with the guest symbol each stands for;
// they get their definitions when their modules go native. Declarations other pending headers already have are
// repeated here word for word.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::support {

// supportMotionUpdateVelocity(velocity, target, gain, limit, slowGain, scene) (sub_8228CBC8): velocity steered toward
// target over the scene's time steps, with an acceleration of gain per unit of difference (slowGain when target is the
// slower of the two) clamped to limit.
void supportMotionUpdateVelocity(ml::mlVec* velocity, const ml::mlVec* target, float gain, float limit, float slowGain, app::appScene_s* scene);

// supportPinataActorMoveAdjustForWater(body, speed) (sub_825510F0): a swimming pinata's vertical speed adjusted by how
// deep it is. Nonzero when it adjusted the speed.
uint32_t supportPinataActorMoveAdjustForWater(actor::actorBodyInst_s* body, float* speed);

}  // namespace detip::native::support

namespace detip::native::d3dx {

// D3DXMatrixInverse(out, determinant, m) (sub_82711658, render_mlMtxInverse).
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx
