// entity_state_pinata_flyinto, native: the fly into state: a flyer plays its anim into the air (or rises to hover) and
// flies on from there (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_flyinto.cpp).

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_pending.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_flyinto.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "ml/ml_rotate.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace statepinata;
namespace {

using FlyIntoInst = entityStatePinataFlyIntoInst_s;

// supportPinataActorStateTransition_e (retail numbers): on into flying, and out by the stand button.
constexpr uint32_t kTransitionFly = 50;
constexpr uint32_t kTransitionButton = 106;
constexpr uint32_t kTransitionQuickStand = 99;

// The abilities the state suspends (supportPinataMsg_Send_AbilityModify ids): select and hit by the spade.
constexpr uint32_t kAbilitySelectBySpade = 5;
constexpr uint32_t kAbilityHitBySpade = 6;

// The objInst_s dirty flag a moving state sets on its actor each frame.
constexpr uint32_t kDirtyMoving = 0x2000;

constexpr char kAnimHover[] = "hover";

constexpr float kAnimDone = std::bit_cast<float>(0x3F733333u);   // 0.95: the anim into the air flies on once this has played
constexpr float kHoverTime = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2
constexpr float kRiseScale = 5.0f;

FlyIntoInst* AsFlyInto(obj::objInst_s* inst) {
  return reinterpret_cast<FlyIntoInst*>(inst);
}

}  // namespace

// entityStatePinataFlyInto_meGetSize(sizeInfo): the sizes of a pinata fly into state and of its parameters (168 and 240
// bytes on the guest).
void entityStatePinataFlyInto_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataFlyIntoInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataFlyIntoParams_s);
}
DETIP_NATIVE(sub_8241F7D0, entityStatePinataFlyInto_meGetSize);

// entityStatePinataFlyIntoClassFuncGet(): the pinata fly into state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots. (The original's first call returns what the base init leaves in r3;
// natively every call returns the table.)
obj::objFunc_s* entityStatePinataFlyIntoClassFuncGet() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return actor::ClassFuncGet(table, [] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataFlyInto_meGetSize;
    funcs->obj.constructor = entityStatePinataFlyInto_meInstConstruct;
    funcs->obj.destructor = entityStatePinataFlyInto_meInstDestruct;
    funcs->obj.message = entityStatePinataFlyInto_meInstMessage;
    funcs->preAnim = entityStatePinataFlyInto_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8241F7E8, entityStatePinataFlyIntoClassFuncGet);

// entityStatePinataFlyInto_meInstConstruct(state, params, fromStream): a new fly into state takes its anim and stand
// button from the parameters, starts still, suspends the actor's spade abilities (keeping what they were), sets its
// mode and marks the body hovering and knocked back, moving it by its velocity except upwards. Always succeeds.
int32_t entityStatePinataFlyInto_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  FlyIntoInst* state = AsFlyInto(inst);
  const auto* params = reinterpret_cast<const entityStatePinataFlyIntoParams_s*>(objParams);
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  if (fromStream != 0) {
    return 1;
  }
  const uint32_t* abilities = JuiceOf(actor)->abilities;
  state->standTransition = params->standTransition;
  state->anim = actor::actorBodyAnimGetAnimTableEntry(actorBody, params->animLabel);
  state->averageVelocity = {};
  state->oldSelectBySpade = abilities[kAbilitySelectBySpade];
  state->oldHitBySpade = abilities[kAbilityHitBySpade];
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilitySelectBySpade, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityHitBySpade, 0);
  entityStatePinataFlyInto_meSetMode(state, kFlyIntoModeInit);
  BodyFlag(body, kFlagKnockedBack) = 1;
  BodyFlag(body, kFlagHovering) = 1;
  support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 1, 1, 0);
  return 1;
}
DETIP_NATIVE(sub_8241F870, entityStatePinataFlyInto_meInstConstruct);

// entityStatePinataFlyInto_meInstDestruct(state): the body moved by its whole velocity again and given the state's
// velocity, no longer hovering or knocked back, and the actor's spade abilities back. (The velocity rotated into the
// actor's frame is worked out and dropped.)
void entityStatePinataFlyInto_meInstDestruct(obj::objInst_s* inst) {
  FlyIntoInst* state = AsFlyInto(inst);
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  ml::mlRot_s rotation;
  ml::mlVec rotated;
  avatar::avatarRotGetPYR(actor, &rotation);
  ml::mlVecRotateByRotMtx(&rotated, &rotation, &state->averageVelocity);
  support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 1, 1, 1);
  avatar::avatarVelocitySet(actorBody->actor, &state->averageVelocity);
  BodyFlag(body, kFlagKnockedBack) = 0;
  BodyFlag(body, kFlagHovering) = 0;
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilitySelectBySpade, state->oldSelectBySpade);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityHitBySpade, state->oldHitBySpade);
}
DETIP_NATIVE(sub_8241F930, entityStatePinataFlyInto_meInstDestruct);

// entityStatePinataFlyInto_meInstMessage(state, msg): the state transition message answered with the stand button for
// quick stand (retail transition 99), no button for any other. (The original leaves the state in r3; natively 0.)
uint32_t entityStatePinataFlyInto_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  auto* transition = reinterpret_cast<entityMsgStateTransition_s*>(msg);
  transition->value = transition->transition == kTransitionQuickStand ? static_cast<int32_t>(AsFlyInto(inst)->standTransition.buttonState) : 0;
  return 0;
}
DETIP_NATIVE(sub_8241F9C0, entityStatePinataFlyInto_meInstMessage);

// entityStatePinataFlyInto_meInstPreAnim(state, pad): the actor marked dirty for net sync; the anim into the air flies
// on once 95% of it has played, the hover keeps its velocity and flies on when its time runs out; the stand button
// leaves; and the body's distance counters advance by its speed.
void entityStatePinataFlyInto_meInstPreAnim(actor::actorStateInst_s* base, pad::padInfo_s* pad) {
  auto* state = reinterpret_cast<FlyIntoInst*>(base);
  avatar::avatarInst_s* actor = StateActor(base);
  uint32_t& dirty = actor::AsObj(actor)->_netsync.actualDirtyFlags;
  dirty |= kDirtyMoving;
  const uint32_t mode = state->mode;
  bool flyOn = false;
  if (mode == kFlyIntoModeAnim) {
    const float cycle = avatar::avatarAnimGetStreamCycle(actor);
    flyOn = !(cycle < kAnimDone);
  } else if (mode == kFlyIntoModeHover) {
    actor::actorBodyMoveSetWantedVelocity(ActorBodyOf(actor), &state->averageVelocity);
    // The original tests the timer's bits, so a negative zero still counts down.
    if (std::bit_cast<uint32_t>(state->timer) != 0) {
      const float left = state->timer - actor->_timer.secs;
      state->timer = std::max(left, 0.0f);
      flyOn = state->timer == 0.0f;
    }
  }
  if (flyOn) {
    state->exitState = kTransitionFly;
    entityStatePinataFlyInto_meSetMode(state, kFlyIntoModeOutOf);
  }
  if (state->mode != kFlyIntoModeOutOf) {
    supportPinataActorStateWorkspace_s workspace;
    support::supportPinataActorStateGetWorkspace(ActorBody(base), pad, &workspace);
    if (workspace.buttons == state->standTransition.buttonState) {
      state->exitState = kTransitionButton;
      entityStatePinataFlyInto_meSetMode(state, kFlyIntoModeOutOfButton);
    }
  }
  pinataactor::pinataactorBodyInst_s& own = EntityPinataBodyOf(ActorBodyOf(actor))->pinataBody;
  const ml::mlVec& delta = own.actorBody._move.deltaLast;
  const float speed = Length(delta);
  own.distanceTravelled += speed;
  own.distanceTravelledSinceLastRomance += speed;
  own.distanceTravelledSinceLastFight += speed;
}
DETIP_NATIVE(sub_8241F9E8, entityStatePinataFlyInto_meInstPreAnim);

// entityStatePinataFlyInto_meSetMode(state, mode): the state's mode and its entry: Init goes on to the anim, or to the
// hover without one; the anim plays with the velocity that covers its move in one cycle; the hover lasts 0.2 seconds,
// rising at ten times the fly radius; both ways out go on to Done, which takes the exit transition as the next state.
void entityStatePinataFlyInto_meSetMode(entityStatePinataFlyIntoInst_s* state, uint32_t mode) {
  state->mode = mode;
  while (mode <= kFlyIntoModeDone) {
    switch (mode) {
      case kFlyIntoModeInit:
        mode = kFlyIntoModeAnim;
        break;
      case kFlyIntoModeAnim: {
        if (state->anim == nullptr) {
          mode = kFlyIntoModeHover;
          break;
        }
        actor::actorBodyInst_s* body = ActorBody(&state->state);
        avatar::avatarInst_s* actor = body->actor;
        ml::mlVec delta;
        actor::actorBodyAnimSetAnimFromTableEntry(body, state->anim);
        avatar::avatarAnimGetTotalMoveDeltaForStream(actor, 0, &delta);
        const float cycleTime = avatar::avatarAnimGetStreamCycleTime(actor, 0);
        const float scale = 1.0f / cycleTime;
        state->averageVelocity = delta * scale;
        return;
      }
      case kFlyIntoModeHover: {
        actor::actorBodyInst_s* body = ActorBody(&state->state);
        const float radius = support::supportPinataActorStateMovementGetFlyRadius(body->actor);
        ml::mlVec& velocity = state->averageVelocity;
        state->timer = kHoverTime;
        velocity = {0.0f, 1.0f, 0.0f};
        const float rise = (radius * 2.0f) * kRiseScale;
        velocity = {0.0f * rise, velocity.y * rise, 0.0f * rise};
        actor::actorBodyAnimSetAnimSafe(body, kAnimHover);
        return;
      }
      case kFlyIntoModeOutOf:
      case kFlyIntoModeOutOfButton:
        mode = kFlyIntoModeDone;
        break;
      case kFlyIntoModeDone:
        state->state.wantedStateId = state->exitState;
        return;
      default:
        return;
    }
    state->mode = mode;
  }
}
DETIP_NATIVE(sub_8241FB30, entityStatePinataFlyInto_meSetMode);

// entityStatePinataFlyIntoInst_Serialise(stream, state): a pinata fly into state instance (168 bytes on the guest):
// mode, anim, exitState, timer, averageVelocity, standQuickTransition (the stand button), oldSelectBySpade,
// oldHitBySpade.
int32_t entityStatePinataFlyIntoInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataFlyIntoInst_s* state) {
  using namespace serialise;
  actor::SetSize<entityStatePinataFlyIntoInst_s>(stream);
  RWInt(stream, &state->mode, "mode");
  RWPointer(stream, &state->anim, "anim");
  RWIntLeaveSuccess(stream, &state->exitState, "exitState");
  RWFloat(stream, &state->timer, "timer");
  actor::SerialiseMember(stream, &state->averageVelocity, "averageVelocity", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  actor::SerialiseMember(stream, &state->standTransition, "standQuickTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  RWBool(stream, &state->oldSelectBySpade, "oldSelectBySpade");
  RWBool(stream, &state->oldHitBySpade, "oldHitBySpade");
  return 1;
}
DETIP_NATIVE(sub_8241FCC8, entityStatePinataFlyIntoInst_Serialise);

// The fly into state's instance serialiser handed to the serialise module by its class node type (10000 and the class
// id). Native only, unmarked: the guest's table of them is constant data. Runs once before a native load.
void entityStatePinataFlyIntoSerialiseInstall() {
  constexpr uint32_t kClassNodeTypeBase = 10000;
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + kDefIdEntityStatePinataFlyInto), serialise::SerialiseFuncOf<entityStatePinataFlyIntoInst_s, entityStatePinataFlyIntoInst_Serialise>);
}

}  // namespace detip::native::entity
