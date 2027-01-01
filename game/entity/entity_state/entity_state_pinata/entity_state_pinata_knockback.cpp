// entity_state_pinata_knockback, native: the knock back state, an anim to stand state that makes the player angry at
// its end. The anim to stand state's size getter sits here, as on the guest.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_knockback.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

// The pinata body flag bytes (pinataactorBodyInst_s flags, from +0x410).
constexpr uint32_t kFlagKnockedBack = 63;  // +0x44F
constexpr uint32_t kFlagUnknown62 = 0x62;  // +0x472
constexpr uint32_t kFlagNoAnger = 0x6F;    // +0x47F set: the next knock back makes no one angry

// The net sync dirty flag the state sets on its actor every step.
constexpr uint32_t kDirtyKnockBack = 0x2000;

constexpr float kAngrySeconds = 10.0f;

// The knock back state's table (0x83EDDE58) and its ready byte (0x83EDDF08).
actor::ClassFuncTable<actor::actorStateFunc_s>& KnockBackFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

}  // namespace

// entityStatePinataAnim2Stand_meGetSize(sizeInfo): the sizes of an anim to stand state and of its parameters (232 and
// 336 bytes on the guest).
void entityStatePinataAnim2Stand_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataAnim2StandInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataAnim2StandParams_s);
}
DETIP_NATIVE(sub_82416470, entityStatePinataAnim2Stand_meGetSize);

// entityStatePinataKnockBackClassFuncGet(): the knock back state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataKnockBackClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = KnockBackFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataAnim2Stand_meGetSize;
    funcs->obj.constructor = entityStatePinataKnockBack_meInstConstruct;
    funcs->obj.destructor = entityStatePinataKnockBack_meInstDestruct;
    funcs->obj.message = entityStatePinataAnim2Stand_meInstMessage;
    funcs->preAnim = entityStatePinataKnockBack_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_82423B48, entityStatePinataKnockBackClassFuncGet);

// entityStatePinataKnockBack_meInstConstruct(inst, params, fromStream): a new knock back state marks the actor's body
// knocked back. Always succeeds.
int32_t entityStatePinataKnockBack_meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    avatar::avatarInst_s* actor = StateActor(&Anim2StandOf(inst)->state);
    pinataactor::PinataBodyOf(actor::ActorOf(actor)->body)->flags[kFlagKnockedBack] = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82423BD8, entityStatePinataKnockBack_meInstConstruct);

// entityStatePinataKnockBack_meInstDestruct(inst): the body's flags 0x62 and 63 (knocked back) cleared.
void entityStatePinataKnockBack_meInstDestruct(obj::objInst_s* inst) {
  entityBodyPinataInst_s* body = StateBody(&Anim2StandOf(inst)->state);
  BodyFlag(body, kFlagUnknown62) = 0;
  BodyFlag(body, kFlagKnockedBack) = 0;
}
DETIP_NATIVE(sub_82423C00, entityStatePinataKnockBack_meInstDestruct);

// entityStatePinataKnockBack_meInstPreAnim(state, pad): the anim to stand state's step (entityStatePinataAnim2StandInstPreAnim,
// inlined: the clock, the yaw kept with no other rotation wanted, the animation and the state), the actor marked dirty
// for net sync, and once the animation is done the player made angry (10 seconds) by an actor of the active scene,
// unless the body's no anger flag is set, which this clears.
void entityStatePinataKnockBack_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataAnim2StandInst_s* own = Anim2StandOf(state);
  actor::actorBodyInst_s* body = state->body;
  const float time = state->time;
  avatar::avatarInst_s* actor = body->actor;
  const float step = actor->_timer.secs;
  pinataactor::pinataactorBodyInst_s* actorBody = pinataactor::PinataBodyOf(actor::ActorOf(actor)->body);
  app::appScene_s* scene = actor->scene;
  state->time = step + time;
  actor::actorBodyRotationSetZeroWantedRotButKeepYaw(body);
  entityStatePinataAnim2Stand_meUpdateAnimation(own, EntityPinataBodyOf(body));
  entityStatePinataAnim2Stand_meUpdateState(own, pad);
  obj::objInst_s* object = actor::AsObj(actor);
  object->_netsync.actualDirtyFlags |= kDirtyKnockBack;
  if (own->mode != kAnim2StandModeDone) {
    return;
  }
  if (actorBody->flags[kFlagNoAnger] == 0 && scene == pinataactor::ActiveScene()) {
    support::supportPinataMsg_Send_SetAngry(actor, kAngrySeconds);
    return;
  }
  actorBody->flags[kFlagNoAnger] = 0;
}
DETIP_NATIVE(sub_82423C18, entityStatePinataKnockBack_meInstPreAnim);

}  // namespace detip::native::entity
