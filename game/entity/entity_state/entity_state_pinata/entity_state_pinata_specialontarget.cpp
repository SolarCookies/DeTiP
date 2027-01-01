// entity_state_pinata_specialontarget, native: the special on target state: a pinata uses its special ability on a
// target.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_eat/entity_state_pinata_eat_netsync.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_specialontarget.h"
#include "game/pinataactor/pinataactor_types.h"
#include "ml/ml_constants.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

constexpr uint32_t kNoEmitter = 0xFFFFFFFFu;
constexpr uint32_t kSpecialLocator = 5;  // the locator the special's effect comes from

// The messages the state handles: the anim event (11), a live message (124) and an avatar removed (160), and the live
// message of the special's target.
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgLive = 124;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint16_t kLiveMsgTarget = 140;

// The special on target state's table (0x83EE0C18) and its ready byte (0x83EE0CC8).
actor::ClassFuncTable<actor::actorStateFunc_s>& SpecialOnTargetFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataSpecialOnTargetInst_s* SpecialOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataSpecialOnTargetInst_s*>(inst);
}

// An avatar that is no target while its word at +0x920 (its delete list node) is set.
bool TargetBusy(const avatar::avatarInst_s* avatar) {
  return avatar->deleteListNode.prevPtr != nullptr;
}

}  // namespace

// entityStatePinataSpecialOnTarget_meGetSize(sizeInfo): the sizes of a special on target state and of its parameters
// (256 and 336 bytes on the guest).
void entityStatePinataSpecialOnTarget_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataSpecialOnTargetInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataAnim2StandParams_s);
}
DETIP_NATIVE(sub_8242DCF0, entityStatePinataSpecialOnTarget_meGetSize);

// entityStatePinataSpecialOnTargetClassFuncGet(): the special on target state's function table, filled on the first
// call: entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataSpecialOnTargetClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = SpecialOnTargetFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataSpecialOnTarget_meGetSize;
    funcs->obj.constructor = entityStatePinataSpecialOnTarget_meInstConstruct;
    funcs->obj.destructor = entityStatePinataSpecialOnTarget_meInstDestruct;
    funcs->obj.message = entityStatePinataSpecialOnTarget_meInstMessage;
    funcs->preAnim = entityStatePinataSpecialOnTarget_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8242DD08, entityStatePinataSpecialOnTargetClassFuncGet);

// entityStatePinataSpecialOnTarget_meInstConstruct(inst, params, fromStream): a new special on target state opens the
// special's parameters (the asset id in the actor's stats, pinataobjGetStats inlined), takes their duration when it has
// one, has no emitter yet, sets both sticks' translation modes, turns the look at off and finds its target. Always
// succeeds.
int32_t entityStatePinataSpecialOnTarget_meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  entityStatePinataSpecialOnTargetInst_s* state = SpecialOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  avatar::avatarInst_s* actor = BodyActor(body);
  const stats::statsCommon_s* stats = JuiceStats(actor);
  if (fromStream != 0) {
    return 1;
  }
  uint8_t aid[stats::kAidSize];
  const uint8_t* source = stats::statsGetSpecialParamsAid(stats);
  if (aid != source) {
    std::memcpy(aid, source, sizeof(aid));
  }
  auto* data = static_cast<entityStatePinataSpecialParams_s*>(asset::assetManOpen_821D1CD0(aid));
  state->paramsData = data;
  const float duration = data->duration;
  if (!(duration <= 0.0f)) {
    state->anim2Stand.loopTime = duration;
  }
  state->emitterRef = kNoEmitter;
  SetBothStickTranslationModes(ActorBodyOf(body));
  AddLookAtDisables(ActorBodyOf(body), 1);
  entityStatePinataSpecialOnTarget_meUpdateRemoteTarget(state, actor, body);
  return 1;
}
DETIP_NATIVE(sub_8242DD98, entityStatePinataSpecialOnTarget_meInstConstruct);

// entityStatePinataSpecialOnTarget_meInstDestruct(inst): the body's look at back on (inlined), the state's scene look
// at removed, the remote target's game id cleared (gameIdCompleteClear, inlined), the special's effect killed, its
// emitter released (fxNextGenEmitterRelease, inlined) and its parameters closed (entityStrategyPinataIdParamsClose,
// inlined).
void entityStatePinataSpecialOnTarget_meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataSpecialOnTargetInst_s* state = SpecialOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  AddLookAtDisables(ActorBodyOf(body), 0xFF);
  avatar::avatarInst_s* actor = BodyActor(body);
  scene::sceneLookAt_s* lookAt = state->lookAt;
  if (lookAt != nullptr) {
    scene::sceneLookAtRemove(lookAt, actor->scene);
  }
  ClearGameId(&body->remoteTargets.remoteTarget);
  fx::effectBase* effect = state->effect;
  if (effect != nullptr) {
    fx::effectMainKillEffect(effect);
    state->effect = nullptr;
  }
  const uint32_t emitterRef = state->emitterRef;
  if (emitterRef != kNoEmitter) {
    ReleaseFxEmitter(FxEmitter(actor->scene, emitterRef));
    state->emitterRef = kNoEmitter;
  }
  asset::assetManCloseData(state->paramsData);
}
DETIP_NATIVE(sub_8242DEC0, entityStatePinataSpecialOnTarget_meInstDestruct);

// meEntityStatePinataSpecialOnTargetUpdateTarget(state, actor, body): a local actor's target follows the body's target
// avatar, none while the target avatar is busy (its word at 0x920); a new target is sent to the other boxes.
void meEntityStatePinataSpecialOnTargetUpdateTarget(entityStatePinataSpecialOnTargetInst_s* state, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  if (!pinataactor::IsLocal(actor)) {
    return;
  }
  avatar::avatarInst_s* target = body->pinataBody.targetAvatar;
  avatar::avatarInst_s* previous = state->remoteLookAt;
  state->remoteLookAt = target;
  const bool changed = target != nullptr && previous != target;
  if (target != nullptr && TargetBusy(target)) {
    state->remoteLookAt = nullptr;
    return;
  }
  if (changed) {
    entityStatePinataSpecialOnTargetNetSyncSendTarget(actor, target);
  }
}
DETIP_NATIVE(sub_8242E358, meEntityStatePinataSpecialOnTargetUpdateTarget);

// entityStatePinataSpecialOnTarget_meUpdateRemoteTarget(state, actor, body): the target of a local actor updated as
// above; a remote one's is the owner of the game id its box sent (gameIdFindOwner), none while the target avatar is
// busy (its word at 0x920).
void entityStatePinataSpecialOnTarget_meUpdateRemoteTarget(entityStatePinataSpecialOnTargetInst_s* state, avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  state->remoteLookAt = nullptr;
  if (pinataactor::IsLocal(actor)) {
    meEntityStatePinataSpecialOnTargetUpdateTarget(state, actor, body);
    return;
  }
  avatar::avatarInst_s* owner = game::gameIdFindOwner(&body->remoteTargets.remoteTarget, 1, 1);
  state->remoteLookAt = owner;
  if (owner != nullptr && TargetBusy(owner)) {
    state->remoteLookAt = nullptr;
  }
}
DETIP_NATIVE(sub_8242E400, entityStatePinataSpecialOnTarget_meUpdateRemoteTarget);

// entityStatePinataSpecialOnTarget_meInstPreAnim(state, pad): the anim to stand state's step (its clock, the yaw kept
// with no other rotation wanted, the animation and the state), the target kept up to date, and while there is a target
// the pinata's head looks at it (a scene look at the state keeps, at priority 5 unless the head has a higher one) and
// the special's emitter follows the effect locator, its pitch turned half a circle when the locator rolls past a
// quarter turn.
void entityStatePinataSpecialOnTarget_meInstPreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  auto* own = reinterpret_cast<entityStatePinataSpecialOnTargetInst_s*>(state);
  ml::mlVec position;
  ml::mlRot_s rotation;
  entityBodyPinataInst_s* body = StateBody(state);
  avatar::avatarInst_s* actor = BodyActor(body);
  PreAnimStep(&own->anim2Stand, pad);
  if (own->remoteLookAt == nullptr) {
    entityStatePinataSpecialOnTarget_meUpdateRemoteTarget(own, actor, body);
  }
  actor::actorBodyRotationSetZeroWantedRotButKeepYaw(ActorBodyOf(body));
  meEntityStatePinataSpecialOnTargetUpdateTarget(own, actor, body);
  avatar::avatarInst_s* looker = StateActor(state);
  avatar::avatarInst_s* target = own->remoteLookAt;
  if (target != nullptr) {
    avatar::avatarPosGet(target, &position);
    PlaceLookAt(&own->lookAt, looker, &position);
    SetHeadLookAt(looker, &own->lookAt);
  }
  const uint32_t handle = own->emitterRef;
  if (handle == kNoEmitter) {
    return;
  }
  fx::fxNextGenEmitter_s* emitter = FxEmitter(actor->scene, handle);
  if (fx::fxNextGenAvatarGetLocator(actor, &position, &rotation, kSpecialLocator, nullptr) == 0) {
    return;
  }
  const float roll = rotation.r;
  const float pitch = (roll > ml::kHalfPi || roll < -ml::kHalfPi) ? ml::kPi : 0.0f;
  emitter->basePos = position;
  emitter->rot = {pitch, rotation.y, roll};
}
DETIP_NATIVE(sub_8242DFB0, entityStatePinataSpecialOnTarget_meInstPreAnim);

// entityStatePinataSpecialOnTarget_meInstMessage(inst, msg): the state transition message goes to the anim to stand
// state first. A removed target is forgotten; a remote box's target message is read (the eat state's handler, on the
// look at and target the two states share); anim event 86 creates the special's effect on the target (phase 0, after a
// local actor's target is brought up to date) or ends it (phase 1: the effect killed, its emitter released); event 87
// uses the special on the target, for a local actor that is not a pest. Returns the last call's answer (-1 after an
// emitter is released); where the original leaves a pointer or the state in r3, 0.
uint32_t entityStatePinataSpecialOnTarget_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataSpecialOnTargetInst_s* state = SpecialOf(inst);
  avatar::avatarInst_s* actor = StateActor(&state->anim2Stand.state);
  uint32_t result = 0;
  if (msg->id == kMsgStateTransition) {
    result = entityStatePinataAnim2Stand_meProcessTransitionMsg(&state->anim2Stand, reinterpret_cast<entityMsgStateTransition_s*>(msg));
  }
  const uint32_t id = msg->id;
  if (id == kMsgAvatarRemoved) {
    if (state->remoteLookAt.get() == reinterpret_cast<const pinataactor::pinataactorMsgAvatar_s*>(msg)->avatar.get()) {
      state->remoteLookAt = nullptr;
    }
    return result;
  }
  if (id == kMsgLive) {
    const auto* live = reinterpret_cast<const pinataactor::pinataactorMsgLive_s*>(msg);
    if (live->liveId == kLiveMsgTarget) {
      entityStatePinataEatNetSyncHandleTarget(reinterpret_cast<entityStatePinataEatInst_s*>(state), live->msg, live->offset);
      return 0;
    }
    return result;
  }
  if (id != kMsgAnimEvent) {
    return result;
  }
  const auto* event = reinterpret_cast<const actor::actorAnimEventMsg_s*>(msg);
  const uint16_t kind = event->event->eventId;
  if (kind == kAnimEventSpecialEffect) {
    const uint32_t phase = event->phase;
    if (phase == 0) {
      result = pinataactor::IdIsLocal(actor);
      if (IsLocalAnswer(result)) {
        meEntityStatePinataSpecialOnTargetUpdateTarget(state, actor, StateBody(&state->anim2Stand.state));
        result = 0;
      }
      avatar::avatarInst_s* target = state->remoteLookAt;
      if (target != nullptr) {
        state->effect = support::supportPinataSpecialAbilityCreateEffect(state->paramsData, actor, target, &state->emitterRef);
        result = 0;
      }
      return result;
    }
    if (phase != 1) {
      return result;
    }
    fx::effectBase* effect = state->effect;
    if (effect != nullptr) {
      fx::effectMainKillEffect(effect);
      result = 0;
      state->effect = nullptr;
    }
    const uint32_t handle = state->emitterRef;
    if (handle == kNoEmitter) {
      return result;
    }
    ReleaseFxEmitter(FxEmitter(actor->scene, handle));
    state->emitterRef = kNoEmitter;
    return kNoEmitter;
  }
  if (kind != kAnimEventSpecialUse || state->remoteLookAt == nullptr) {
    return result;
  }
  actor::actorBodyInst_s* body = state->anim2Stand.state.body;
  result = pinataactor::IdIsLocal(actor);
  if (!IsLocalAnswer(result)) {
    return result;
  }
  result = static_cast<uint32_t>(support::supportPinataTagIsPest(actor->_pinata.tag));
  if (result != 0) {
    return result;
  }
  const auto* use = anim::animEventAs<entityStatePinataAnimEventValue_s>(event->event.get());
  return support::supportPinataSpecialAbilityUse(state->paramsData, body, state->remoteLookAt, use->msg);
}
DETIP_NATIVE(sub_8242E188, entityStatePinataSpecialOnTarget_meInstMessage);

// entityStatePinataSpecialOnTargetInst_Serialise(stream, state): a special on target state instance (256 bytes on the
// guest): its look at (made in the body's scene when it is read), playingSfx and the ability's parameters asset. A
// read state has no effect and no emitter yet. Returns 1.
int32_t entityStatePinataSpecialOnTargetInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSpecialOnTargetInst_s* state) {
  app::appScene_s* scene = StateActor(&state->anim2Stand.state)->scene;
  actor::SetSize<entityStatePinataSpecialOnTargetInst_s>(stream);
  SerialiseOwnedLookAt(stream, &state->lookAt, scene);
  serialise::RWBool(stream, &state->playingSfx, "playingSfx");
  serialise::RWAssetPointer(stream, &state->paramsData, "abilityParams");
  const bool read = stream->streamType == serialise::kStreamRead;
  state->effect = read ? nullptr : state->effect.get();
  state->emitterRef = read ? kNoEmitter : state->emitterRef;
  return 1;
}
DETIP_NATIVE(sub_8242E480, entityStatePinataSpecialOnTargetInst_Serialise);

}  // namespace detip::native::entity
