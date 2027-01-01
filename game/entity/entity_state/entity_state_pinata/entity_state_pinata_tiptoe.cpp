// entity_state_pinata_tiptoe, native: the tiptoe state: a pinata sneaks along slowly, with its own turning and anims
// (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_tiptoe.cpp).

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_tiptoe.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk_pending.h"
#include "game/entity/entity_support.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/turningcircle/turningcircle.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

using ml::fpu::Select;

// The tiptoe sub states.
constexpr int32_t kSubStateInto = 1;
constexpr int32_t kSubStateMove = 2;
constexpr int32_t kSubStateStep = 3;
constexpr int32_t kSubStateStepFast = 4;
constexpr int32_t kSubStateOutOf = 5;
constexpr int32_t kSubStateDone = 6;

// The pinata body's flag bytes the tiptoe sets: moving (walk, strafe or tiptoe), tiptoeing, and the mate mini game's.
constexpr uint32_t kFlagMoving = 63;
constexpr uint32_t kFlagTiptoe = 94;
constexpr uint32_t kFlagMateMiniGame = 112;

// The objInst_s dirty flag the tiptoe sets on its actor every frame (objNetSyncInst_s.actualDirtyFlags).
constexpr uint32_t kDirtyMoving = 0x2000;

// statsActorMovementType_e of the tiptoe.
constexpr int32_t kMovementTiptoe = 1;

// The radii without a turning circle (with one, they come from its tiptoe gait).
constexpr float kDefaultRadius = 10.0f;
constexpr float kDefaultRadiusLimit = 20.0f;

constexpr float kStickDeadZone = std::bit_cast<float>(0x3D4CCCCDu);       // 820CC434, 0.05
constexpr float kTurnRateScale = 2.0f;                                     // 820E6F80
constexpr float kRotationBlendTime = 16.0f;                                // 8200843C
constexpr float kNoAccelerationLimit = std::bit_cast<float>(0x497423FEu);  // 8210AA00: 999999.9

constexpr uint32_t kTransitionStand = 98;
constexpr uint32_t kTransitionStandQuick = 99;
constexpr uint32_t kTransitionWalk = 117;
constexpr uint32_t kTransitionTiptoe = 111;
constexpr uint32_t kTransitionNotTaken = 125;  // the answer to a transition the state does not take

constexpr const char* kNameMoveInto = "moveinto";    // 0x8213396C
constexpr const char* kNameMoveOutOf = "moveoutof";  // 0x82133960
constexpr const char* kNameWalk = "walk";            // 0x82123BB4
constexpr const char* kNameSwimSlow = "swimslow";    // 0x8212CB44

// The class node types' base and the transitions' node types (as the guest passes them).
constexpr uint32_t kClassNodeTypeBase = 10000;
constexpr uint32_t kNodeStandTransition = 4294942776u;
constexpr uint32_t kNodeWalkTransition = 4294942775u;

// The tiptoe state's table (0x83EDCFF8) and whether it is filled (the byte at 0x83EDD0A8).
actor::ClassFuncTable<actor::actorStateFunc_s>& TiptoeFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataTiptoeInst_s* TiptoeOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataTiptoeInst_s*>(inst);
}

entityStatePinataTiptoeInst_s* TiptoeOf(actor::actorStateInst_s* state) {
  return reinterpret_cast<entityStatePinataTiptoeInst_s*>(state);
}

stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  return stats::StatsAs<stats::statsActorCommon_s>(pinataactor::OwnJuiceStats(actor));
}

// actorBodyMovePopMoveAcceleration, inlined: one acceleration push dropped, the saved values current again.
void PopMoveAcceleration(actor::actorBodyInst_s* body) {
  actor::actorBodyMoveAcceleration_s& acceleration = body->_move.acceleration;
  --acceleration.stackSize;
  acceleration.current = acceleration.stacked;
}

// actorBodyRotationPopBlendValues, inlined: one blend push dropped.
void PopRotationBlendValues(actor::actorBodyInst_s* body) {
  --body->_rotation.blend.index;
}

}  // namespace

// entityStatePinataTiptoe_meGetSize(sizeInfo): the sizes of a tiptoe state and of its parameters (176 and 256 bytes on
// the guest).
void entityStatePinataTiptoe_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataTiptoeInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataTiptoeParams_s);
}
DETIP_NATIVE(sub_824329A8, entityStatePinataTiptoe_meGetSize);

// entityStatePinataTiptoeClassFuncGet(): the tiptoe state's function table, filled on the first call: the actor
// state's (actorStateClassFuncInit), with its own slots. (The original's first call hands back what the base init
// leaves in r3; natively it is the table.)
obj::objFunc_s* entityStatePinataTiptoeClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = TiptoeFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* const funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataTiptoe_meGetSize;
    funcs->obj.constructor = entityStatePinataTiptoe_meInstConstruct;
    funcs->obj.destructor = entityStatePinataTiptoe_meInstDestruct;
    funcs->obj.message = entityStatePinataTiptoe_meInstMessage;
    funcs->preAnim = entityStatePinataTiptoe_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_824329C0, entityStatePinataTiptoeClassFuncGet);

// entityStatePinataTiptoe_meSetSubState(state, body, subState): the tiptoe moves to a sub state: into and out of play
// their anims when the body has them (else move straight on, the original's tail call being a loop), the two moving sub
// states play the state's anims, done sends the wanted transition and sets the wanted state (for the stand transitions
// 48 or 106, for 117 110 or 123, by whether the body is under water; else 0 locally and 106 remotely).
void entityStatePinataTiptoe_meSetSubState(entityStatePinataTiptoeInst_s* state, actor::actorBodyInst_s* body, int32_t subState) {
  for (;;) {
    state->subState = subState;
    switch (subState) {
      case kSubStateInto:
      case kSubStateOutOf: {
        const anim::animTableEntry_s* const entry = actor::actorBodyAnimGetAnimTableEntry(body, subState == kSubStateInto ? kNameMoveInto : kNameMoveOutOf);
        if (entry != nullptr) {
          actor::actorBodyAnimSetAnimFromTableEntry(body, entry);
          return;
        }
        subState = subState == kSubStateInto ? kSubStateMove : kSubStateDone;
        continue;
      }
      case kSubStateMove:
        return;
      case kSubStateStep:
        actor::actorBodyAnimSetAnimFromTableEntry(body, state->tiptoeAnim);
        return;
      case kSubStateStepFast:
        actor::actorBodyAnimSetAnimFromTableEntry(body, state->swimslowAnim);
        return;
      case kSubStateDone: {
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
        const int32_t transition = static_cast<int32_t>(state->exitStateTransition);
        actor::actorBodyInst_s* const stateBody = state->state.body;
        if (transition >= static_cast<int32_t>(kTransitionStand) && transition <= static_cast<int32_t>(kTransitionStandQuick)) {
          state->state.wantedStateId = stateBody->_hit.water.isUnderWater != 0 ? 48u : 106u;
        } else if (transition == static_cast<int32_t>(kTransitionWalk)) {
          state->state.wantedStateId = stateBody->_hit.water.isUnderWater != 0 ? 110u : 123u;
        } else {
          state->state.wantedStateId = pinataactor::IsLocal(stateBody->actor) ? 0u : 106u;
        }
        return;
      }
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_82432A48, entityStatePinataTiptoe_meSetSubState);

// entityStatePinataTiptoe_meInstDestruct(state): the body's rotation blend values and move acceleration popped
// (inlined), its default turning circle back, and its tiptoe and moving flags cleared.
void entityStatePinataTiptoe_meInstDestruct(obj::objInst_s* inst) {
  actor::actorBodyInst_s* const body = TiptoeOf(inst)->state.body;
  PopRotationBlendValues(body);
  PopMoveAcceleration(body);
  entityBodyPinataInst_s* const pinataBody = EntityPinataBodyOf(body);
  entityBodyPinataSetDefaultTurningCircleRadius(pinataBody);
  BodyFlag(pinataBody, kFlagTiptoe) = 0;
  BodyFlag(pinataBody, kFlagMoving) = 0;
}
DETIP_NATIVE(sub_82432DC0, entityStatePinataTiptoe_meInstDestruct);

// entityStatePinataTiptoe_meProcessTransitionMsg(state, msg): the buttons that take a transition from the tiptoe (the
// message's value): a tiptoe is not taken (125, none) while tiptoeing; any other the stand transition's buttons. Split
// off the message handler in retail (0x82433228).
void entityStatePinataTiptoe_meProcessTransitionMsg(actor::actorStateInst_s* baseState, obj::objMsg_s* msg) {
  entityStatePinataTiptoeInst_s* const state = TiptoeOf(baseState);
  auto* const transition = actor::AsMsg<entityMsgStateTransition_s>(msg);
  if (transition->transition == kTransitionTiptoe) {
    transition->value = 0;
    transition->transition = kTransitionNotTaken;
    return;
  }
  transition->value = static_cast<int32_t>(state->standTransition.buttonState);
}
DETIP_NATIVE(sub_82433228, entityStatePinataTiptoe_meProcessTransitionMsg);

// entityStatePinataTiptoe_meInstMessage(state, msg): the transition message goes to the tiptoe state's transition code.
uint32_t entityStatePinataTiptoe_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id == kMsgStateTransition) {
    entityStatePinataTiptoe_meProcessTransitionMsg(&TiptoeOf(inst)->state, msg);
  }
  return 0;
}
DETIP_NATIVE(sub_82433020, entityStatePinataTiptoe_meInstMessage);

// entityStatePinataTiptoe_meGeneratedWantedVelocity(state, body, pad): the actor keeps its ground speed along its yaw
// (its height speed kept); a pushed main stick sets the wanted rotation to the stick's angle and the wanted velocity
// along the yaw at the state's rate maximum times its default speed times the push, else the body keeps its yaw and
// wants to stand still.
void entityStatePinataTiptoe_meGeneratedWantedVelocity(entityStatePinataTiptoeInst_s* state, actor::actorBodyInst_s* body, pad::padInfo_s* pad) {
  float magnitude;
  float angle;
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(body->actor, &rot);
  const float yaw = rot.y;
  const ml::mlVec& current = body->actor->velocity;
  ml::mlVec velocity{0.0f, current.y, 0.0f};
  ml::mlVecMeAddYawDist(&velocity, yaw, LengthXZ(current));
  avatar::avatarVelocitySet(body->actor, &velocity);
  support::supportActorBodyInputGetStickMainPolar(body, pad, &angle, &magnitude);
  velocity = {};
  const float push = magnitude;
  if (!(push <= kStickDeadZone)) {
    const float stickYaw = angle;
    body->_rotation.wantedRot = {0.0f, stickYaw, 0.0f};
    const float speed = state->animSpeedMax * state->defaultSpeed;
    ml::mlVecMeAddYawDist(&velocity, yaw, speed * push);
  } else {
    actor::actorBodyRotationSetWantedYaw(body, yaw);
  }
  actor::actorBodyMoveSetWantedVelocity(body, &velocity);
}
DETIP_NATIVE(sub_82433038, entityStatePinataTiptoe_meGeneratedWantedVelocity);

// entityStatePinataTiptoe_meUpdateAnimation(state, body, actor): the tiptoe anim's stream cycle time set by the actor's
// ground speed over the state's default speed (clamped to its range), and the body's turning circle radii: from its
// turning circle at that rate (10 and 20 without one), the second no more than the first.
void entityStatePinataTiptoe_meUpdateAnimation(entityStatePinataTiptoeInst_s* state, actor::actorBodyInst_s* body, avatar::avatarInst_s* actor) {
  const float divisor = state->defaultSpeed;
  const float rateMin = state->animSpeedMin;
  const float rateMax = state->animSpeedMax;
  const avatar::avatarInst_s* const bodyActor = body->actor;
  const float speed = LengthXZ(bodyActor->velocity);
  const float ratio = speed / divisor;
  const float rate = std::min(std::max(rateMin, ratio), rateMax);
  const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(actor);
  anim::animMixer_s* const mixer = actor->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0, cycle / rate);
  }
  entityBodyPinataInst_s* const pinataBody = EntityPinataBodyOf(body);
  turningcircle::turningCircleInst_s* const circles = pinataBody->_turningCircle.circles;
  float radius;
  float limit;
  if (circles == nullptr) {
    radius = kDefaultRadius;
    limit = kDefaultRadiusLimit;
  } else {
    radius = turningcircle::turningCircleGetRadiusForAnim(&circles->tiptoe, rate);
    limit = circles->tiptoe.radius[0];
  }
  pinataBody->_turningCircle.currentRadius = radius;
  pinataBody->_turningCircle.smallestRadius = std::min(limit, radius);
}
DETIP_NATIVE(sub_82433148, entityStatePinataTiptoe_meUpdateAnimation);

// entityStatePinataTiptoeInst_Serialise(stream, state): a tiptoe state (176 bytes on the guest): exitStateTransition,
// tiptoeAnim, swimslowAnim, defaultSpeed, animSpeedMin, animSpeedMax, subState, standTransition, walkTransition.
int32_t entityStatePinataTiptoeInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataTiptoeInst_s* state) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStatePinataTiptoeInst_s)));
  serialise::RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  serialise::RWPointer(stream, &state->tiptoeAnim, "tiptoeAnim");
  serialise::RWPointer(stream, &state->swimslowAnim, "swimslowAnim");
  serialise::RWFloat(stream, &state->defaultSpeed, "defaultSpeed");
  serialise::RWFloat(stream, &state->animSpeedMin, "animSpeedMin");
  serialise::RWFloat(stream, &state->animSpeedMax, "animSpeedMax");
  serialise::RWIntLeaveSuccess(stream, &state->subState, "subState");
  serialise::RWStructure(stream, &state->standTransition, "standTransition", kNodeStandTransition, 1, support::supportPinataActorStateStand_Serialise);
  serialise::RWStructure(stream, &state->walkTransition, "walkTransition", kNodeWalkTransition, 1, support::supportPinataActorStateWalk_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82433320, entityStatePinataTiptoeInst_Serialise);

// entityStatePinataTiptoe_meInstConstruct(state, params, fromStream): the transitions copied; a new tiptoe (not one
// read from a stream) finds its anims (the parameters' tiptoe anim, else "walk": with neither the construct fails and
// returns 0; "swimslow" for the fast step, else the step anim), pushes a rotation blend at twice the tiptoe turn rate
// and a move acceleration from the stats, takes its rates from the body's anim speeds (the stats' in the mate mini
// game) and its default speed from the stats scaled by the actor's size, turns the stick translation on, flags the body
// and moves into the tiptoe (sub state 1). Returns 1.
int32_t entityStatePinataTiptoe_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  entityStatePinataTiptoeInst_s* const state = TiptoeOf(inst);
  const auto* const params = reinterpret_cast<const entityStatePinataTiptoeParams_s*>(objParams);
  actor::actorBodyInst_s* const body = state->state.body;
  entityBodyPinataInst_s* const pinataBody = EntityPinataBodyOf(body);
  avatar::avatarInst_s* const actor = body->actor;
  state->standTransition = params->standTransition;
  state->walkTransition = params->walkTransition;
  if (fromStream == 0) {
    pinataBody->pinataBody._netsync.isStateTransitionSet = 0;
    const anim::animTableEntry_s* step = actor::actorBodyAnimGetAnimTableEntry(body, params->tiptoeAnim);
    state->tiptoeAnim = step;
    if (step == nullptr) {
      step = actor::actorBodyAnimGetAnimTableEntry(body, kNameWalk);
      state->tiptoeAnim = step;
      if (step == nullptr) {
        return 0;
      }
    }
    const anim::animTableEntry_s* const fast = actor::actorBodyAnimGetAnimTableEntry(body, kNameSwimSlow);
    state->swimslowAnim = fast;
    if (fast == nullptr) {
      state->swimslowAnim = state->tiptoeAnim;
    }
  }
  const stats::statsActorCommon_s* const stats = ActorStats(actor);
  const uint32_t mateMiniGame = BodyFlag(pinataBody, kFlagMateMiniGame);
  if (fromStream != 0) {
    return 1;
  }
  const float turnRate = stats::statsActorMovementGetTurnRate(&stats->movement, kMovementTiptoe, mateMiniGame);
  ++body->_rotation.blend.index;
  actor::actorBodyRotationSetBlendDefaults(body);
  actor::actorBodyRotationSetBlendValues(body, 0.0f, turnRate * kTurnRateScale, kRotationBlendTime);
  const float acceleration = stats::statsActorMovementGetAcceleration(stats, kMovementTiptoe, mateMiniGame);
  // actorBodyMovePushMoveAcceleration, inlined: the current values saved, the new ones current.
  actor::actorBodyMoveAcceleration_s& move = body->_move.acceleration;
  const actor::actorBodyMoveAccelerationItem_s saved = move.current;
  move.current.accelScale = acceleration;
  avatar::avatarInst_s* const bodyActor = body->actor;
  move.stacked = saved;
  move.current.accelMax = kNoAccelerationLimit;
  ++move.stackSize;
  state->animSpeedMin = pinataBody->currentSpeeds.walk.tiptoeAnimSpeedMin;
  state->animSpeedMax = pinataBody->currentSpeeds.walk.tiptoeAnimSpeedMax;
  if (mateMiniGame != 0) {
    const stats::statsActorCommon_s* const mateStats = ActorStats(bodyActor);
    state->animSpeedMax = mateStats->movement.db.playerControlled.walk.runAnimSpeedMax;
  }
  const float divisor = stats->movement.runTime.speeds.walk.defaultTiptoe;
  state->defaultSpeed = divisor;
  state->defaultSpeed = (actor->_model.scale.z * actor->scale.z) * divisor;
  body->_input.mainStickTranslationMode = 1;
  body->_input.subStickTranslationMode = 1;
  entityStatePinataTiptoe_meSetSubState(state, body, kSubStateInto);
  BodyFlag(pinataBody, kFlagTiptoe) = 1;
  BodyFlag(pinataBody, kFlagMoving) = 1;
  return 1;
}
DETIP_NATIVE(sub_82432BD8, entityStatePinataTiptoe_meInstConstruct);

// entityStatePinataTiptoe_meInstPreAnim(state, pad): a frame of the tiptoe: the time runs on, the actor is marked
// moving, the wanted velocity is generated, and before the way out the stand transition or the walk transition (its
// button with the stick past its threshold, the actor's anim told to keep its cycle) leaves through sub state 5. Then by
// sub state: into and out of the tiptoe wait for their anim to end; moving picks the step (or under water the fast
// step); stepping keeps the step anim matched and swaps to the other step when the body goes into or out of the water.
void entityStatePinataTiptoe_meInstPreAnim(actor::actorStateInst_s* baseState, pad::padInfo_s* pad) {
  entityStatePinataTiptoeInst_s* const state = TiptoeOf(baseState);
  supportPinataActorStateWorkspace_s workspace;
  actor::actorBodyInst_s* const body = state->state.body;
  avatar::avatarInst_s* const actor = body->actor;
  state->state.time += actor->_timer.secs;
  actor->objectInstance._netsync.actualDirtyFlags |= kDirtyMoving;
  entityStatePinataTiptoe_meGeneratedWantedVelocity(state, body, pad);
  if (state->subState < kSubStateOutOf) {
    actor::actorBodyInst_s* const stateBody = state->state.body;
    support::supportPinataActorStateGetWorkspace(stateBody, pad, &workspace);
    bool leave = false;
    if (support::supportPinataActorStateCheckForStand(&state->state, &workspace, &state->standTransition) != 0) {
      state->exitStateTransition = kTransitionStand;
      leave = true;
    } else if (workspace.buttons == state->walkTransition.buttonState) {
      const float threshold = state->walkTransition.stickTolerance;
      if (!(workspace.mainStickSqr < threshold * threshold)) {
        state->exitStateTransition = kTransitionWalk;
        stateBody->actor->_anim.forceKeepCycle = 1;
        leave = true;
      }
    }
    if (leave) {
      entityStatePinataTiptoe_meSetSubState(state, stateBody, kSubStateOutOf);
    }
  }
  switch (state->subState) {
    case kSubStateInto:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataTiptoe_meSetSubState(state, body, kSubStateMove);
      }
      return;
    case kSubStateMove:
      entityStatePinataTiptoe_meSetSubState(state, body, body->_hit.water.isUnderWater != 0 ? kSubStateStepFast : kSubStateStep);
      return;
    case kSubStateStep:
      entityStatePinataTiptoe_meUpdateAnimation(state, body, actor);
      if (body->_hit.water.isUnderWater != 0) {
        entityStatePinataTiptoe_meSetSubState(state, body, kSubStateStepFast);
      }
      return;
    case kSubStateStepFast:
      entityStatePinataTiptoe_meUpdateAnimation(state, body, actor);
      if (body->_hit.water.isUnderWater == 0) {
        entityStatePinataTiptoe_meSetSubState(state, body, kSubStateStep);
      }
      return;
    case kSubStateOutOf:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataTiptoe_meSetSubState(state, body, kSubStateDone);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82432E20, entityStatePinataTiptoe_meInstPreAnim);

// The tiptoe state's instance serialiser under its class node type (10100). Native only, unmarked: the guest's table
// of them is constant data. Runs once before a native load.
void entityStatePinataTiptoeSerialiseInstall() {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityStatePinataTiptoe)), serialise::SerialiseFuncOf<entityStatePinataTiptoeInst_s, entityStatePinataTiptoeInst_Serialise>);
}

}  // namespace detip::native::entity
