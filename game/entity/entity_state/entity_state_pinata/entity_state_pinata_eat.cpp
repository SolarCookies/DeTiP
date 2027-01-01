// entity_state_pinata_eat, native: the eat state, an anim to stand state that keeps the pinata looking at what it eats.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_drink.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_eat.h"
#include "game/pinataactor/pinataactor_types.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

// The messages the state reads: a live message (124) and an avatar removed (160), and the eat target's live message.
constexpr uint32_t kMsgLive = 124;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint16_t kLiveMsgEatTarget = 139;

// The eat state's table (0x83EDE080) and its ready byte (0x83EDE130).
actor::ClassFuncTable<actor::actorStateFunc_s>& EatFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataEatInst_s* EatOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataEatInst_s*>(inst);
}

}  // namespace

// entityStatePinataEat_meGetSize(sizeInfo): the sizes of an eat state and of its parameters (248 and 336 bytes on the
// guest).
void entityStatePinataEat_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataEatInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataAnim2StandParams_s);
}
DETIP_NATIVE(sub_8241A0F8, entityStatePinataEat_meGetSize);

// entityStatePinataEatClassFuncGet(): the eat state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataEatClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = EatFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataEat_meGetSize;
    funcs->obj.constructor = entityStatePinataEat_meInstConstruct;
    funcs->obj.destructor = entityStatePinataEat_meInstDestruct;
    funcs->obj.message = entityStatePinataEat_meInstMessage;
    funcs->preAnim = entityStatePinataEat_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8241A670, entityStatePinataEatClassFuncGet);

// entityStatePinataEat_meInstConstruct(inst, params, fromStream): a new eat state fixes the body's sticks, stops its
// own looking about and takes the body's target as what it eats: a local pinata through
// meEntityStatePinataEatUpdateTarget, a remote one by the id it was sent, which is forgotten when that avatar is in no
// scene or being deleted. Always succeeds.
int32_t entityStatePinataEat_meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  entityStatePinataEatInst_s* state = EatOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  avatar::avatarInst_s* actor = BodyActor(body);
  if (fromStream != 0) {
    return 1;
  }
  SetBothStickTranslationModes(ActorBodyOf(body));
  AddLookAtDisables(ActorBodyOf(body), 1);
  state->remoteLookAt = nullptr;
  if (pinataactor::IsLocal(actor)) {
    meEntityStatePinataEatUpdateTarget(state, actor, body);
    return 1;
  }
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&body->remoteTargets.eatTarget, 1, 1);
  state->remoteLookAt = owner;
  if (owner != nullptr && (owner->scene == nullptr || avatar::IsBeingDeleted(owner))) {
    state->remoteLookAt = nullptr;
    ClearGameId(&body->remoteTargets.eatTarget);
  }
  return 1;
}
DETIP_NATIVE(sub_8241A700, entityStatePinataEat_meInstConstruct);

// entityStatePinataEat_meInstDestruct(inst): the body's own looking about allowed again (actorBodyLookAtEnable,
// inlined), the state's look at removed from its scene and the eat target's id cleared. The drink state uses it too.
void entityStatePinataEat_meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataEatInst_s* state = EatOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  AddLookAtDisables(ActorBodyOf(body), 0xFF);
  avatar::avatarInst_s* actor = BodyActor(body);
  scene::sceneLookAt_s* lookAt = state->lookAt;
  if (lookAt != nullptr) {
    scene::sceneLookAtRemove(lookAt, actor->scene);
  }
  ClearGameId(&body->remoteTargets.eatTarget);
}
DETIP_NATIVE(sub_8241A7F8, entityStatePinataEat_meInstDestruct);

// entityStatePinataEat_meInstPreAnim(state, pad): the anim to stand state's step (entityStatePinataAnim2StandInstPreAnim,
// inlined: the clock, the yaw kept with no other rotation wanted, the animation and the state), then the target kept
// and looked at.
void entityStatePinataEat_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  auto* own = reinterpret_cast<entityStatePinataEatInst_s*>(state);
  entityBodyPinataInst_s* body = StateBody(state);
  PreAnimStep(&own->anim2Stand, pad);
  avatar::avatarInst_s* actor = BodyActor(body);
  actor::actorBodyRotationSetZeroWantedRotButKeepYaw(ActorBodyOf(body));
  meEntityStatePinataEatUpdateTarget(own, actor, body);
  entityStatePinataEatSetLookAtFromTarget(own, own->remoteLookAt);
}
DETIP_NATIVE(sub_8241A888, entityStatePinataEat_meInstPreAnim);

// entityStatePinataEat_meInstMessage(inst, msg): the target and its id are forgotten when it is removed, a remote
// pinata's eat target message is read, and the state transition message goes to the anim to stand state's transition
// code. Returns the transition code's answer; the original leaves the last call's r3 or the state otherwise, 0 here.
uint32_t entityStatePinataEat_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataEatInst_s* state = EatOf(inst);
  uint32_t result = 0;
  const uint32_t id = msg->id;
  if (id == kMsgLive) {
    const auto* live = reinterpret_cast<const pinataactor::pinataactorMsgLive_s*>(msg);
    if (live->liveId == kLiveMsgEatTarget) {
      entityStatePinataEatNetSyncHandleTarget(state, live->msg, live->offset);
    }
  } else if (id == kMsgAvatarRemoved) {
    if (state->remoteLookAt.get() == reinterpret_cast<const pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar.get()) {
      ClearGameId(&StateBody(&state->anim2Stand.state)->remoteTargets.eatTarget);
      state->remoteLookAt = nullptr;
    }
  }
  if (msg->id == kMsgStateTransition) {
    result = entityStatePinataAnim2Stand_meProcessTransitionMsg(&state->anim2Stand, reinterpret_cast<entityMsgStateTransition_s*>(msg));
  }
  return result;
}
DETIP_NATIVE(sub_8241A908, entityStatePinataEat_meInstMessage);

// meEntityStatePinataEatUpdateTarget(state, actor, body): a local pinata eats its body's target, unless that is being
// deleted; a new target is sent to the other boxes.
void meEntityStatePinataEatUpdateTarget(entityStatePinataEatInst_s* state, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  if (!pinataactor::IsLocal(actor)) {
    return;
  }
  avatar::avatarInst_s* target = body->pinataBody.targetAvatar;
  avatar::avatarInst_s* previous = state->remoteLookAt;
  state->remoteLookAt = target;
  const bool changed = target != nullptr && previous != target;
  if (target != nullptr && avatar::IsBeingDeleted(target)) {
    state->remoteLookAt = nullptr;
    return;
  }
  if (changed) {
    entityStatePinataEatNetSyncSendTarget(actor, target);
  }
}
DETIP_NATIVE(sub_8241AAA0, meEntityStatePinataEatUpdateTarget);

// entityStatePinataEatInst_Serialise(stream, state): an eat state instance (248 bytes on the guest): its look at (made
// in the body's scene when it is read), remoteLookAt, playingSfx. Read streams of either kind look for the look at's
// node; every other stream writes it when there is one.
int32_t entityStatePinataEatInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataEatInst_s* state) {
  app::appScene_s* scene = StateActor(&state->anim2Stand.state)->scene;
  actor::SetSize<entityStatePinataEatInst_s>(stream);
  SerialiseOwnedLookAt(stream, &state->lookAt, scene);
  serialise::RWPointer(stream, &state->remoteLookAt, "remoteLookAt");
  serialise::RWBool(stream, &state->playingSfx, "playingSfx");
  return 1;
}
DETIP_NATIVE(sub_8241AB48, entityStatePinataEatInst_Serialise);

}  // namespace detip::native::entity
