// entity_state_pinata_drink, native: the drink state, an anim to stand state that keeps the pinata looking at what it
// drinks, on the eat state's instance. The eat state's look at step sits here, as on the guest.

#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_drink.h"
#include "game/pinataactor/pinataactor_types.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

// The messages the state reads: a live message (124) and an avatar removed (160), and the drink target's live
// message.
constexpr uint32_t kMsgLive = 124;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint16_t kLiveMsgDrinkTarget = 138;

// The drink state's table (0x83EDE138) and its ready byte (0x83EDE1E8).
actor::ClassFuncTable<actor::actorStateFunc_s>& DrinkFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataDrinkInst_s* DrinkOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataDrinkInst_s*>(inst);
}

}  // namespace

// entityStatePinataDrinkClassFuncGet(): the drink state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots (the eat state's size and destructor).
obj::objFunc_s* entityStatePinataDrinkClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = DrinkFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataEat_meGetSize;
    funcs->obj.constructor = entityStatePinataDrink_meInstConstruct;
    funcs->obj.destructor = entityStatePinataEat_meInstDestruct;
    funcs->obj.message = entityStatePinataDrink_meInstMessage;
    funcs->preAnim = entityStatePinataDrink_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8241A110, entityStatePinataDrinkClassFuncGet);

// entityStatePinataDrink_meInstConstruct(inst, params, fromStream): a new drink state fixes the body's sticks, stops
// its own looking about and takes the body's target as what it drinks from: a local pinata through
// meEntityStatePinataDrinkUpdateTarget, a remote one by the id it was sent, unless that avatar is being deleted.
// Always succeeds.
int32_t entityStatePinataDrink_meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  entityStatePinataDrinkInst_s* state = DrinkOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  avatar::avatarInst_s* actor = BodyActor(body);
  if (fromStream != 0) {
    return 1;
  }
  SetBothStickTranslationModes(ActorBodyOf(body));
  AddLookAtDisables(ActorBodyOf(body), 1);
  state->remoteLookAt = nullptr;
  if (pinataactor::IsLocal(actor)) {
    meEntityStatePinataDrinkUpdateTarget(state, actor, body);
    return 1;
  }
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&body->remoteTargets.drinkTarget, 1, 1);
  state->remoteLookAt = owner;
  if (owner != nullptr && owner->deleteListNode.prevPtr != nullptr) {
    state->remoteLookAt = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_8241A1A0, entityStatePinataDrink_meInstConstruct);

// entityStatePinataDrink_meInstPreAnim(state, pad): the anim to stand state's step (entityStatePinataAnim2StandInstPreAnim,
// inlined: the clock, the yaw kept with no other rotation wanted, the animation and the state), then the target kept
// and looked at.
void entityStatePinataDrink_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  auto* own = reinterpret_cast<entityStatePinataDrinkInst_s*>(state);
  entityBodyPinataInst_s* body = StateBody(state);
  PreAnimStep(&own->anim2Stand, pad);
  avatar::avatarInst_s* actor = BodyActor(body);
  actor::actorBodyRotationSetZeroWantedRotButKeepYaw(ActorBodyOf(body));
  meEntityStatePinataDrinkUpdateTarget(own, actor, body);
  entityStatePinataEatSetLookAtFromTarget(own, own->remoteLookAt);
}
DETIP_NATIVE(sub_8241A278, entityStatePinataDrink_meInstPreAnim);

// entityStatePinataDrink_meInstMessage(inst, msg): the target is forgotten when it is removed, a remote pinata's drink
// target message is read, and the state transition message goes to the anim to stand state's transition code. Returns
// the transition code's answer; the original leaves the last call's r3 or the state otherwise, 0 here.
uint32_t entityStatePinataDrink_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataDrinkInst_s* state = DrinkOf(inst);
  uint32_t result = 0;
  const uint32_t id = msg->id;
  if (id == kMsgLive) {
    const auto* live = reinterpret_cast<const pinataactor::pinataactorMsgLive_s*>(msg);
    if (live->liveId == kLiveMsgDrinkTarget) {
      entityStatePinataDrinkNetSyncHandleTarget(state, live->msg, live->offset);
    }
  } else if (id == kMsgAvatarRemoved) {
    if (state->remoteLookAt.get() == reinterpret_cast<const pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar.get()) {
      state->remoteLookAt = nullptr;
    }
  }
  if (msg->id == kMsgStateTransition) {
    result = entityStatePinataAnim2Stand_meProcessTransitionMsg(&state->anim2Stand, reinterpret_cast<entityMsgStateTransition_s*>(msg));
  }
  return result;
}
DETIP_NATIVE(sub_8241A2F8, entityStatePinataDrink_meInstMessage);

// meEntityStatePinataDrinkUpdateTarget(state, actor, body): a local pinata drinks from its body's target, unless that
// is being deleted; a new target is sent to the other boxes.
void meEntityStatePinataDrinkUpdateTarget(entityStatePinataDrinkInst_s* state, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  if (!pinataactor::IsLocal(actor)) {
    return;
  }
  avatar::avatarInst_s* target = body->pinataBody.targetAvatar;
  avatar::avatarInst_s* previous = state->remoteLookAt;
  state->remoteLookAt = target;
  const bool changed = target != nullptr && previous != target;
  if (target != nullptr && target->deleteListNode.prevPtr != nullptr) {
    state->remoteLookAt = nullptr;
    return;
  }
  if (changed) {
    entityStatePinataDrinkNetSyncSendTarget(actor, target);
  }
}
DETIP_NATIVE(sub_8241A390, meEntityStatePinataDrinkUpdateTarget);

// entityStatePinataEatSetLookAtFromTarget(state, target): the state's look at moved to the target avatar (the body's
// target position without one), made first when it has none, and set as the head's look at at the highest priority
// unless a higher one holds it (avatarSkeletonLookAtSet, inlined). The eat and drink states share it.
void entityStatePinataEatSetLookAtFromTarget(entityStatePinataEatInst_s* state, avatar::avatarInst_s* target) {
  ml::mlVec position;
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  avatar::avatarInst_s* actor = BodyActor(body);
  if (target != nullptr) {
    avatar::avatarPosGet(target, &position);
  } else {
    position = body->pinataBody.targetPosition;
  }
  PlaceLookAt(&state->lookAt, actor, &position);
  SetHeadLookAt(actor, &state->lookAt);
}
DETIP_NATIVE(sub_8241A9B8, entityStatePinataEatSetLookAtFromTarget);

}  // namespace detip::native::entity
