// entity_move_xyznog, native: the move controller without gravity: the body's velocity steered towards its wanted
// velocity on all three axes.

#include "game/entity/entity_move/entity_move_xyznog.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_move/entity_move_pending.h"

namespace detip::native::entity {

namespace {

// The x y zno g move's function table (0x83EB2AE8) and whether it is filled (the byte at 0x83EB2B94).
actor::ClassFuncTable<actor::actorMoveFunc_s>& MoveFuncs() {
  static actor::ClassFuncTable<actor::actorMoveFunc_s> table{New<actor::actorMoveFunc_s>(), false};
  return table;
}

// The constructor slot: a shared function that returns 1 (ReturnOne, 0x8237ACF8).
int32_t ConstructNothing([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return 1;
}

}  // namespace

// actorMove_meGetSize(sizeInfo): the sizes of a move controller and of its parameters (112 and 192 bytes on the guest).
// The x y zno g and x z gravity moves share it.
void actorMove_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(actor::actorMoveInst_s);
  sizeInfo->parameters = sizeof(actor::actorMoveParams_s);
}
DETIP_NATIVE(sub_8220DAB0, actorMove_meGetSize);

// entityMoveXYZnoGClassFuncGet(): the x y zno g move's function table, filled on the first call:
// actorMoveClassFuncInit's, with its own slots. The original's first call returns what the base init leaves in r3
// rather than the table; the native one returns the table every time.
obj::objFunc_s* entityMoveXYZnoGClassFuncGet() {
  actor::ClassFuncTable<actor::actorMoveFunc_s>& table = MoveFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorMoveFunc_s* funcs = table.funcs;
    actor::actorMoveClassFuncInit(funcs);
    funcs->obj.getSize = actorMove_meGetSize;
    funcs->obj.constructor = ConstructNothing;
    funcs->obj.destructor = obj::objNullDestructor;
    funcs->preAnim = entityMoveXYZnoG_meInstPreAnim;
    funcs->postAnim = entityMoveXYZnoG_meInstPostAnim;
  });
}
DETIP_NATIVE(sub_8220DAC8, entityMoveXYZnoGClassFuncGet);

// entityMoveXYZnoG_meInstPreAnim(move, pad): the controller's clock advanced (_actorMoveInstPreAnim, inlined), then the
// body's velocity steered towards its wanted velocity (meUpdateBodyMotion, inlined) at the body's move acceleration,
// its maximum, and the acceleration again as the deceleration.
void entityMoveXYZnoG_meInstPreAnim(actor::actorMoveInst_s* move, [[maybe_unused]] pad::padInfo_s* pad) {
  actor::actorBodyInst_s* body = move->body;
  move->time += body->actor->_timer.secs;
  avatar::avatarInst_s* avatar = body->actor;
  const float acceleration = body->_move.acceleration.current.accelScale;
  const float accelerationMax = body->_move.acceleration.current.accelMax;
  ml::mlVec wanted = body->_move.wantedVelocity;
  ml::mlVec velocity = avatar->velocity;
  support::supportMotionUpdateVelocity(&velocity, &wanted, acceleration, accelerationMax, acceleration, avatar->scene);
  avatar::avatarVelocitySet(body->actor, &velocity);
}
DETIP_NATIVE(sub_8220DB50, entityMoveXYZnoG_meInstPreAnim);

// entityMoveXYZnoG_meInstPostAnim(move): the actor move controller's post anim step (_actorMoveInstPostAnim).
void entityMoveXYZnoG_meInstPostAnim(actor::actorMoveInst_s* move) {
  actor::_actorMoveInstPostAnim(move);
}
DETIP_NATIVE(sub_8220DBF0, entityMoveXYZnoG_meInstPostAnim);

}  // namespace detip::native::entity
