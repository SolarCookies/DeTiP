// entity_move_xzgravity, native: the move controller that steers the body on the ground plane and lets gravity pull it
// down.

#include "game/entity/entity_move/entity_move_xzgravity.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_move/entity_move_pending.h"
#include "game/entity/entity_move/entity_move_xyznog.h"

namespace detip::native::entity {

namespace {

// The x z gravity move's function table (0x83EB2A38) and whether it is filled (the byte at 0x83EB2AE4).
actor::ClassFuncTable<actor::actorMoveFunc_s>& MoveFuncs() {
  static actor::ClassFuncTable<actor::actorMoveFunc_s> table{New<actor::actorMoveFunc_s>(), false};
  return table;
}

// The constructor slot: a shared function that returns 1 (ReturnOne, 0x8237ACF8).
int32_t ConstructNothing([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return 1;
}

}  // namespace

// entityMoveXZGravityClassFuncGet(): the x z gravity move's function table, filled on the first call:
// actorMoveClassFuncInit's, with its own slots. The original's first call returns what the base init leaves in r3
// rather than the table; the native one returns the table every time.
obj::objFunc_s* entityMoveXZGravityClassFuncGet() {
  actor::ClassFuncTable<actor::actorMoveFunc_s>& table = MoveFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorMoveFunc_s* funcs = table.funcs;
    actor::actorMoveClassFuncInit(funcs);
    funcs->obj.getSize = actorMove_meGetSize;
    funcs->obj.constructor = ConstructNothing;
    funcs->obj.destructor = obj::objNullDestructor;
    funcs->preAnim = entityMoveXZGravity_meInstPreAnim;
    funcs->postAnim = entityMoveXZGravity_meInstPostAnim;
  });
}
DETIP_NATIVE(sub_8220DC20, entityMoveXZGravityClassFuncGet);

// entityMoveXZGravity_meInstPreAnim(move, pad): the controller's clock advanced (_actorMoveInstPreAnim, inlined), then
// the body's velocity steered towards its wanted velocity (supportActorBodyMoveUpdateVelocity, inlined), its vertical
// part replaced by the old one plus the body's gravity over the time step.
void entityMoveXZGravity_meInstPreAnim(actor::actorMoveInst_s* move, [[maybe_unused]] pad::padInfo_s* pad) {
  actor::actorBodyInst_s* body = move->body;
  move->time += body->actor->_timer.secs;
  avatar::avatarInst_s* avatar = body->actor;
  const float acceleration = body->_move.acceleration.current.accelScale;
  const float accelerationMax = body->_move.acceleration.current.accelMax;
  ml::mlVec wanted = body->_move.wantedVelocity;
  const float fallSpeed = avatar->velocity.y;
  ml::mlVec velocity;
  velocity.x = avatar->velocity.x;
  velocity.y = fallSpeed;
  velocity.z = avatar->velocity.z;
  const float step = avatar->_timer.secs;
  support::supportMotionUpdateVelocity(&velocity, &wanted, acceleration, accelerationMax, acceleration, avatar->scene);
  velocity.y = fallSpeed + body->_move.gravity * step;
  avatar::avatarVelocitySet(body->actor, &velocity);
}
DETIP_NATIVE(sub_8220DCA8, entityMoveXZGravity_meInstPreAnim);

// entityMoveXZGravity_meInstPostAnim(move): the actor move controller's newer post anim step
// (_actorMoveInstPostAnimNew) with the simple slope adjustment (supportActorMoveAdjustDeltaForSlopeSimple) and no
// flags. The native _actorMoveInstPostAnimNew always uses that adjustment, so the callback and flags are not passed.
void entityMoveXZGravity_meInstPostAnim(actor::actorMoveInst_s* move) {
  actor::_actorMoveInstPostAnimNew(move);
}
DETIP_NATIVE(sub_8220DD70, entityMoveXZGravity_meInstPostAnim);

}  // namespace detip::native::entity
