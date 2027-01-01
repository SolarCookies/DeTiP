// entity_state_pinata_humanrocket, native: the human rocket state: a pinata hit by a rhino is thrown away from it,
// flies and is removed once it is high enough or falling.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_humanrocket.h"

#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataHumanRocketInst_s;

constexpr float kRiseGravity = 60.0f;     // the fall of the wanted velocity per second
constexpr float kRemoveHeight = 1500.0f;  // removed once it flies this high
constexpr float kThrowSpeed = 150.0f;     // away from what hit it
constexpr float kThrowLift = 350.0f;

constexpr int32_t kCalloutHit = 99;
constexpr int32_t kCalloutThrown = 100;

// The transitions the transition message answers (the linker split the answers off meInstMessage, 824229C8).
constexpr uint32_t kTransitionUnavailable = 45;
constexpr uint32_t kTransitionOther = 96;
constexpr uint32_t kButtonsOther = 0x5001;
constexpr uint32_t kButtonsStand = 0x8000;

// The state's function table (0x83EDE7E8) and whether it is filled (the byte at 0x83EDE898).
actor::ClassFuncTable<actor::actorStateFunc_s>& HumanRocketFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataHumanRocket_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataHumanRocketParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityStatePinataHumanRocket_meInstDestruct(StateOf<State>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityStatePinataHumanRocket_meInstMessage(StateOf<State>(inst), msg);
}

void PreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataHumanRocket_meInstPreAnim(StateOf<State>(state), pad);
}

}  // namespace

// entityStatePinataHumanRocket_meGetSize(sizeInfo): the sizes of the state and of its parameters (136 and 232 bytes on
// the guest).
void entityStatePinataHumanRocket_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(State);
  sizeInfo->parameters = sizeof(entityStatePinataHumanRocketParams_s);
}
DETIP_NATIVE(sub_824223A0, entityStatePinataHumanRocket_meGetSize);

// entityStatePinataHumanRocketClassFuncGet(): the state's function table, filled on the first call:
// entityStatePinataAnim2StandClassFuncInit's, with its own slots.
obj::objFunc_s* entityStatePinataHumanRocketClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = HumanRocketFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    entityStatePinataAnim2StandClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataHumanRocket_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->obj.message = Message;
    funcs->preAnim = PreAnim;
  });
}
DETIP_NATIVE(sub_824223B8, entityStatePinataHumanRocketClassFuncGet);

// entityStatePinataHumanRocket_meInstConstruct(state, params, fromStream): a new human rocket state stops the body's
// own looking about and its hit resolver, takes the actor out of path finding, and marks the body hovering and knocked
// back. Always succeeds.
int32_t entityStatePinataHumanRocket_meInstConstruct(State* state, [[maybe_unused]] const entityStatePinataHumanRocketParams_s* params, int32_t fromStream) {
  actor::actorBodyInst_s* body = state->state.body;
  avatar::avatarInst_s* actor = body->actor;
  if (fromStream != 0) {
    return 1;
  }
  AddLookAtDisables(body, 1);
  DisableHitResolver(body);
  pinataobj::pinataobjAffectAStar(actor, 0);
  BodyFlag(EntityPinataBodyOf(body), kFlagHovering) = 1;
  BodyFlag(EntityPinataBodyOf(body), kFlagKnockedBack) = 1;
  return 1;
}
DETIP_NATIVE(sub_82422448, entityStatePinataHumanRocket_meInstConstruct);

// entityStatePinataHumanRocket_meInstDestruct(state): the body's own looking about and its hit resolver back, no
// longer hovering or knocked back, moved by its velocity.
void entityStatePinataHumanRocket_meInstDestruct(State* state) {
  actor::actorBodyInst_s* body = state->state.body;
  AddLookAtDisables(body, 0xFF);
  actor::actorBodyHitEnableHitResolver(body);
  BodyFlag(EntityPinataBodyOf(body), kFlagHovering) = 0;
  BodyFlag(EntityPinataBodyOf(body), kFlagKnockedBack) = 0;
  support::supportPinataActorMoveSetAddVelocityToPosition(body, 1, 1, 0);
}
DETIP_NATIVE(sub_824224D8, entityStatePinataHumanRocket_meInstDestruct);

// entityStatePinataHumanRocket_meInstPreAnim(state, pad): the state ticked; when the tick asks to leave, the exit
// transition is asked for and the next state picked: the stand for the stand transitions, none for any other on the
// owning box and the stand on a remote copy. (The tick never asks.)
void entityStatePinataHumanRocket_meInstPreAnim(State* state, [[maybe_unused]] pad::padInfo_s* pad) {
  if (entityStatePinataHumanRocket_meTickState(state) == 0) {
    return;
  }
  pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(state->state.body), state->exitStateTransition);
  const int32_t exit = static_cast<int32_t>(state->exitStateTransition);
  actor::actorBodyInst_s* body = state->state.body;
  uint32_t next = kStateIdStand;
  if (!(exit >= static_cast<int32_t>(kTransitionStand) && exit <= static_cast<int32_t>(kTransitionStandQuick)) && IsLocal(body->actor)) {
    next = 0;
  }
  state->state.wantedStateId = next;
}
DETIP_NATIVE(sub_82422560, entityStatePinataHumanRocket_meInstPreAnim);

// entityStatePinataHumanRocket_meTickState(state): Init starts the hit; the hit flies until its anim ends, then the
// flight's anim plays; the flight removes the actor once it is high or falling. Always returns 0.
uint32_t entityStatePinataHumanRocket_meTickState(State* state) {
  ml::mlVec position;
  actor::actorBodyInst_s* body = state->state.body;
  avatar::avatarInst_s* actor = body->actor;
  avatar::avatarPosGet(actor, &position);
  const uint32_t mode = state->mode;
  if (mode == kHumanRocketModeInit) {
    entityStatePinataHumanRocket_meSetMode(state, kHumanRocketModeHit);
  } else if (mode == kHumanRocketModeHit) {
    entityStatePinataHumanRocket_meTickFlying(state, actor, body);
    if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
      actor::actorBodyInst_s* stateBody = state->state.body;
      avatar::avatarPosGet(stateBody->actor, &position);
      state->mode = kHumanRocketModeFly;
      actor::actorBodyAnimSetAnimSafe(stateBody, "humanrocket");
    }
  } else if (mode == kHumanRocketModeFly) {
    if (entityStatePinataHumanRocket_meTickFlying(state, actor, body) != 0) {
      scene::sceneAvatarRemoveInstX(actor);
    }
  }
  return 0;
}
DETIP_NATIVE(sub_824225E0, entityStatePinataHumanRocket_meTickState);

// entityStatePinataHumanRocket_meTickFlying(state, actor, body): the body wants the actor's velocity with the rise
// slowed by 60 a second. Returns 1 once the actor is over 1500 high or its rise is spent (or not a number).
uint32_t entityStatePinataHumanRocket_meTickFlying([[maybe_unused]] State* state, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  ml::mlVec position;
  const float step = TimeStep(actor);
  avatar::avatarPosGet(actor, &position);
  const avatar::avatarInst_s* owner = body->actor;
  const float rise = owner->velocity.y - step * kRiseGravity;
  ml::mlVec velocity{owner->velocity.x, rise, owner->velocity.z};
  actor::actorBodyMoveSetWantedVelocity(body, &velocity);
  if (position.y > kRemoveHeight) {
    return 1;
  }
  return rise >= 0.0f ? 0u : 1u;
}
DETIP_NATIVE(sub_824226B0, entityStatePinataHumanRocket_meTickFlying);

// entityStatePinataHumanRocket_meSetMode(state, mode): the state's mode and its entry. Init stops the body; the hit
// turns the actor to face what hit it and throws it away from that (150 across, 350 up), with the hit anim and its two
// callouts; the flight plays its anim.
void entityStatePinataHumanRocket_meSetMode(State* state, uint32_t mode) {
  ml::mlVec position;
  actor::actorBodyInst_s* body = state->state.body;
  avatar::avatarInst_s* actor = body->actor;
  avatar::avatarPosGet(actor, &position);
  state->mode = mode;
  if (mode == kHumanRocketModeInit) {
    const ml::mlVec still{0.0f, 0.0f, 0.0f};
    actor::actorBodyMoveSetWantedVelocity(body, &still);
    avatar::avatarVelocitySet(body->actor, &still);
    return;
  }
  if (mode == kHumanRocketModeFly) {
    actor::actorBodyAnimSetAnimSafe(body, "humanrocket");
    return;
  }
  if (mode != kHumanRocketModeHit) {
    return;
  }
  const ml::mlVec target = EntityPinataBodyOf(body)->pinataBody.targetPosition;
  ml::mlVec vector = target - position;
  ml::mlRot_s rotation{};
  ml::mlVecGetYaw(&vector, &rotation.y);
  avatar::avatarRotSetPYR(actor, &rotation);
  actor::actorBodyInst_s* actorBody = actor::ActorOf(actor)->body;
  if (actorBody != nullptr) {
    actor::actorBodyRotationClearWantedRotation(actorBody);
  }
  const ml::mlVec away = position - target;
  const float speed = ml::mlFastInvSqrt(LengthSqXZ(away)) * kThrowSpeed;
  vector = {away.x * speed, kThrowLift, away.z * speed};
  actor::actorBodyMoveSetWantedVelocity(body, &vector);
  avatar::avatarVelocitySet(body->actor, &vector);
  support::supportPinataActorMoveSetAddVelocityToPosition(body, 1, 1, 1);
  actor::actorBodyAnimSetAnimSafe(body, "hitbyrhino");
  avatar::avatarCalloutExec(&actor->_callout, kCalloutHit, nullptr, nullptr, actor, actor);
  avatar::avatarCalloutExec(&actor->_callout, kCalloutThrown, nullptr, nullptr, actor, actor);
}
DETIP_NATIVE(sub_82422748, entityStatePinataHumanRocket_meSetMode);

// entityStatePinataHumanRocket_meInstMessage(state, msg): the state transition message answered with the buttons of
// the transition asked about (the code the linker split off at 824229C8, part of this function): 45 is not taken and
// offers none, 96 offers 0x5001, the stand transitions 0x8000, any other none. Any other message is not handled. (The
// guest leaves the state in r3; no caller reads it.)
uint32_t entityStatePinataHumanRocket_meInstMessage([[maybe_unused]] State* state, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  entityMsgStateTransition_s* transition = AsTransitionMsg(msg);
  switch (transition->transition) {
    case kTransitionUnavailable:
      transition->transition = kTransitionNotTaken;
      transition->value = 0;
      break;
    case kTransitionOther:
      transition->value = static_cast<int32_t>(kButtonsOther);
      break;
    case kTransitionStand:
    case kTransitionStandQuick:
      transition->value = static_cast<int32_t>(kButtonsStand);
      break;
    default:
      transition->value = 0;
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_824229B0, entityStatePinataHumanRocket_meInstMessage);

// entityStatePinataHumanRocketInst_Serialise(stream, state): a human rocket state instance (136 bytes on the guest):
// exitStateTransition, mode.
int32_t entityStatePinataHumanRocketInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  actor::SetSize<State>(stream);
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  return 1;
}
DETIP_NATIVE(sub_82422B00, entityStatePinataHumanRocketInst_Serialise);

}  // namespace detip::native::entity
