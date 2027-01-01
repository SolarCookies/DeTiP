// entity_state_pinata_strafe, native: the strafe state: a pinata steps sideways, forwards or back while it keeps facing
// the same way (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_strafe.cpp).

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_strafe.h"

#include <bit>
#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk_pending.h"
#include "game/entity/entity_support.h"
#include "game/ml/ml_angle.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

// strafe_Mode_e.
constexpr int32_t kModeStand = 1;
constexpr int32_t kModeStart = 2;
constexpr int32_t kModeInto = 3;
constexpr int32_t kModeStepStand = 4;
constexpr int32_t kModeStep = 5;
constexpr int32_t kModeUnused = 6;
constexpr int32_t kModeOutOf = 7;
constexpr int32_t kModeDone = 8;
constexpr int32_t kModeFinished = 9;

// strafe_Direction_e.
constexpr int32_t kDirectionLeft = 1;
constexpr int32_t kDirectionRight = 2;
constexpr int32_t kDirectionForward = 3;
constexpr int32_t kDirectionBack = 4;

// The pinata body's flag byte set while it walks, strafes or tiptoes.
constexpr uint32_t kFlagMoving = 63;

// The objInst_s dirty flag the strafe sets on its actor every frame (objNetSyncInst_s.actualDirtyFlags).
constexpr uint32_t kDirtyMoving = 0x2000;

// statsActorMovementType_e and statsActorMovementStyle_e of the strafe's anim speed.
constexpr uint32_t kMovementWalk = 1;
constexpr uint32_t kStyleWalk = 2;

constexpr uint32_t kTransitionLeave = 30;
constexpr uint32_t kTransitionStand = 98;
constexpr uint32_t kTransitionStandQuick = 99;
constexpr uint32_t kTransitionTurn = 113;
constexpr uint32_t kButtonsLeave = 16394;
constexpr uint32_t kButtonsTurn = 16384;
constexpr uint32_t kTransitionStrafe = 100;
constexpr uint32_t kTransitionNotTaken = 125;  // the answer to a transition the state does not take
constexpr uint32_t kTransitionDefault = 127;   // any other transition: the stand transition's buttons

constexpr float kStickDeadZone = std::bit_cast<float>(0x3A83126Fu);    // 8204A4A0, 0.001
constexpr float kStickMinimum = std::bit_cast<float>(0x3A83126Fu);     // 0.001 (8204A4A0)
constexpr float kStopShare = std::bit_cast<float>(0x3C23D70Au);        // 0.01 (820E62A4): of the max speed
constexpr float kDefaultMaxSpeed = 20.0f;                              // 8215C718

// The four strafe sectors of the stick's angle from the pinata's yaw, by their bounds: forward between the quarter
// and minus quarter bounds, left, back and right around from there. The current direction's sector is widened from
// 45 to 65 degrees each side, so the strafe does not flip at a border.
constexpr float kQuarterLeft = std::bit_cast<float>(0x3F490FDBu);      // pi / 4 (821613E4)
constexpr float kBackLeft = std::bit_cast<float>(0x4016CBE4u);         // 3 pi / 4 (821613E8)
constexpr float kBackRight = std::bit_cast<float>(0xC016CBE4u);        // -3 pi / 4 (8216150C)
constexpr float kQuarterRight = std::bit_cast<float>(0xBF490FDBu);     // -pi / 4 (82161510)
constexpr float kLeftWideFront = std::bit_cast<float>(0x3EDF66F4u);    // 25 degrees (82161D00)
constexpr float kLeftWideBack = std::bit_cast<float>(0x402D22FCu);     // 155 degrees (82161CFC)
constexpr float kForwardWideLeft = std::bit_cast<float>(0x3F91361Eu);  // 65 degrees (82161CF8)
constexpr float kForwardWideRight = std::bit_cast<float>(0xBF91361Eu); // -65 degrees (82161CF4)
constexpr float kRightWideFront = std::bit_cast<float>(0xBEDF66F4u);   // -25 degrees (82161CF0)
constexpr float kRightWideBack = std::bit_cast<float>(0xC02D22FCu);    // -155 degrees (82161CEC)
constexpr float kBackWideLeft = std::bit_cast<float>(0x400074CCu);     // 115 degrees (82161CE8)
constexpr float kBackWideRight = std::bit_cast<float>(0xC00074CCu);    // -115 degrees (82161CE4)

constexpr const char* kNameStand1 = "stand1";                // 0x8212D958
constexpr const char* kNameMoveInto = "moveinto";            // 0x8213396C
constexpr const char* kNameMoveOutOf = "moveoutof";          // 0x82133960
constexpr const char* kNameSidestepLeft = "sidestepleft";    // 0x82133F60
constexpr const char* kNameSidestepRight = "sidestepright";  // 0x82133F70
constexpr const char* kNameWalkBackwards = "walkbackwards";  // 0x82133F80
constexpr const char* kNameWalk = "walk";                    // 0x82123BB4
constexpr const char* kNameSwimSlow = "swimslow";            // 0x8212CB44

// The class node types' base and the stand transition's node type (as the guest passes it).
constexpr uint32_t kClassNodeTypeBase = 10000;
constexpr uint32_t kNodeStandTransition = 4294942774u;

// The strafe state's table (0x83EDD168) and whether it is filled (the byte at 0x83EDD218).
actor::ClassFuncTable<actor::actorStateFunc_s>& StrafeFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataStrafeInst_s* StrafeOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataStrafeInst_s*>(inst);
}

entityStatePinataStrafeInst_s* StrafeOf(actor::actorStateInst_s* state) {
  return reinterpret_cast<entityStatePinataStrafeInst_s*>(state);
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

// actorBodyAnimSetAnimSafe: whether the body had the anim and plays it.
bool SetAnimSafe(actor::actorBodyInst_s* body, const char* name) {
  return actor::actorBodyAnimSetAnimSafe(body, name) != 0;
}

bool AngleInRange(float angle, float low, float high) {
  return ml::mlAngleInRangeIE(angle, low, high) != 0;
}

}  // namespace

// entityStatePinataStrafe_meGetSize(sizeInfo): the sizes of a strafe state and of its parameters (160 and 208 bytes on
// the guest). Native only, unmarked: the guest's table points at entitySceneControlPinataLive's getter (sub_823E7A28),
// which the linker shares.
void entityStatePinataStrafe_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataStrafeInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataStrafeParams_s);
}

// entityStatePinataStrafeClassFuncGet(): the strafe state's function table, filled on the first call: the actor
// state's (actorStateClassFuncInit), with its own slots. (The original's first call hands back what the base init
// leaves in r3; natively it is the table.)
obj::objFunc_s* entityStatePinataStrafeClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = StrafeFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* const funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataStrafe_meGetSize;
    funcs->obj.constructor = entityStatePinataStrafe_meInstConstruct;
    funcs->obj.destructor = entityStatePinataStrafe_meInstDestruct;
    funcs->obj.message = entityStatePinataStrafe_meInstMessage;
    funcs->preAnim = entityStatePinataStrafe_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_82430BD0, entityStatePinataStrafeClassFuncGet);

// entityStatePinataStrafe_meInstConstruct(state, params, fromStream): a new strafe state takes its stand transition
// buttons, no direction yet, the body's net sync state reset (pinataactorBodyNetSyncConstructState, inlined), the walk
// set up and the stand mode; the body takes its moving flag. Always succeeds.
int32_t entityStatePinataStrafe_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  entityStatePinataStrafeInst_s* const state = StrafeOf(inst);
  actor::actorBodyInst_s* const body = state->state.body;
  avatar::avatarInst_s* const actor = body->actor;
  if (fromStream != 0) {
    return 1;
  }
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(actor, &rotation);  // the rotation is not used
  const auto* const params = reinterpret_cast<const entityStatePinataStrafeParams_s*>(objParams);
  const supportPinataActorStateButtonTransition_s buttons = params->standTransition;
  state->direction = 0;
  state->standTransition = buttons;
  EntityPinataBodyOf(body)->pinataBody._netsync.isStateTransitionSet = 0;
  support::supportPinataActorStateWalkConstruct(actor, body, kMovementWalk, 0);
  state->mode = 0;
  entityStatePinataStrafe_meSetMode(state, kModeStand);
  BodyFlag(EntityPinataBodyOf(body), kFlagMoving) = 1;
  return 1;
}
DETIP_NATIVE(sub_82430F10, entityStatePinataStrafe_meInstConstruct);

// entityStatePinataStrafe_meInstDestruct(state): the body's move acceleration and rotation blend values popped
// (actorBodyMovePopMoveAcceleration and actorBodyRotationPopBlendValues, inlined) and its moving flag cleared.
void entityStatePinataStrafe_meInstDestruct(obj::objInst_s* inst) {
  actor::actorBodyInst_s* const body = StrafeOf(inst)->state.body;
  PopMoveAcceleration(body);
  PopRotationBlendValues(body);
  BodyFlag(EntityPinataBodyOf(body), kFlagMoving) = 0;
}
DETIP_NATIVE(sub_82430F90, entityStatePinataStrafe_meInstDestruct);

// entityStatePinataStrafe_meInstPreAnim(state, pad): the state's clock (inlined), the actor marked moving, the anim and
// the strafe updated; a pushed sub stick turns the body to its angle (or, while standing, leaves by transition 113);
// until the strafe has an exit transition, the stand transition buttons (98), a turn (113) and buttons 16394 (30) end
// it.
void entityStatePinataStrafe_meInstPreAnim(actor::actorStateInst_s* baseState, pad::padInfo_s* pad) {
  entityStatePinataStrafeInst_s* const state = StrafeOf(baseState);
  float magnitude;
  float angle;
  supportPinataActorStateWorkspace_s workspace;
  actor::actorBodyInst_s* const body = state->state.body;
  avatar::avatarInst_s* const actor = body->actor;
  state->state.time += actor->_timer.secs;
  actor->objectInstance._netsync.actualDirtyFlags |= kDirtyMoving;
  entityStatePinataStrafe_meUpdateAnimation(state, pad);
  entityStatePinataStrafe_meGenerateStrafe(state, actor, body, pad);
  support::supportActorBodyInputGetStickSubPolar(body, pad, &angle, &magnitude);
  if (!(magnitude <= kStickDeadZone)) {
    if (state->mode == kModeStand) {
      state->exitStateTransition = kTransitionTurn;
      entityStatePinataStrafe_meSetMode(state, kModeDone);
    } else {
      actor::actorBodyRotationSetWantedYaw(body, angle);
    }
  }
  if (state->exitStateTransition != 0) {
    return;
  }
  support::supportPinataActorStateGetWorkspace(state->state.body, pad, &workspace);
  if (workspace.buttons == state->standTransition.buttonState) {
    state->exitStateTransition = kTransitionStand;
    entityStatePinataStrafe_meSetMode(state, kModeDone);
  }
  if (support::supportPinataActorStateCheckForTurn(&state->state, &workspace) != 0) {
    state->exitStateTransition = kTransitionTurn;
    entityStatePinataStrafe_meSetMode(state, kModeDone);
  }
  if (workspace.buttons == kButtonsLeave) {
    state->exitStateTransition = kTransitionLeave;
    entityStatePinataStrafe_meSetMode(state, kModeDone);
  }
}
DETIP_NATIVE(sub_82430FD0, entityStatePinataStrafe_meInstPreAnim);

// entityStatePinataStrafe_meProcessTransitionMsg(state, msg): the buttons that take a transition from the strafe (the
// message's value): leaving (30) and a turn their own; the stand (98) and quick stand (99) the stand transition's; a
// strafe is not taken (125, none) while strafing; any other becomes 127 with the stand transition's buttons. Split off
// the message handler in retail (0x82431550).
void entityStatePinataStrafe_meProcessTransitionMsg(actor::actorStateInst_s* baseState, obj::objMsg_s* msg) {
  entityStatePinataStrafeInst_s* const state = StrafeOf(baseState);
  auto* const transition = actor::AsMsg<entityMsgStateTransition_s>(msg);
  switch (transition->transition) {
    case kTransitionLeave:
      transition->value = static_cast<int32_t>(kButtonsLeave);
      return;
    case kTransitionStand:
    case kTransitionStandQuick:
      transition->value = static_cast<int32_t>(state->standTransition.buttonState);
      return;
    case kTransitionStrafe:
      transition->value = 0;
      transition->transition = kTransitionNotTaken;
      return;
    case kTransitionTurn:
      transition->value = static_cast<int32_t>(kButtonsTurn);
      return;
    default:
      transition->transition = kTransitionDefault;
      transition->value = static_cast<int32_t>(state->standTransition.buttonState);
      return;
  }
}
DETIP_NATIVE(sub_82431550, entityStatePinataStrafe_meProcessTransitionMsg);

// entityStatePinataStrafe_meInstMessage(state, msg): the transition message goes to the strafe state's transition code.
uint32_t entityStatePinataStrafe_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id == kMsgStateTransition) {
    entityStatePinataStrafe_meProcessTransitionMsg(&StrafeOf(inst)->state, msg);
  }
  return 0;
}
DETIP_NATIVE(sub_82431108, entityStatePinataStrafe_meInstMessage);

// entityStatePinataStrafe_meUpdateAnimation(state, pad): at the end of the into anim (mode 3) the strafe moves out (7,
// for a direction of 1 or 2) or steps (4); while stepping (5) the anim follows the actor's ground speed (the walk anim
// for its urgency, its stream cycle time over the anim's speed); at the end of the out of anim (7) it is finished (9,
// with an exit transition) or stands again (1).
void entityStatePinataStrafe_meUpdateAnimation(entityStatePinataStrafeInst_s* state, [[maybe_unused]] pad::padInfo_s* pad) {
  actor::actorBodyInst_s* const body = state->state.body;
  const int32_t mode = state->mode;
  avatar::avatarInst_s* const actor = body->actor;
  if (mode == kModeInto) {
    if (avatar::avatarAnimIsStreamAtEnd(actor, 0) == 0) {
      return;
    }
    const int32_t direction = state->direction;
    entityStatePinataStrafe_meSetMode(state, direction > 0 && direction <= kDirectionRight ? kModeOutOf : kModeStepStand);
  } else if (mode == kModeStep) {
    float animSpeed;
    uint32_t anim;
    const float speed = LengthXZ(actor->velocity);
    support::supportPinataActorStateMovementGetAnimationFromUrgency(body, actor, kMovementWalk, kStyleWalk, 0, &anim, &animSpeed, &state->maxSpeed, EntityPinataBodyOf(body)->urgency, speed);
    const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(actor);
    anim::animMixer_s* const mixer = actor->_anim.mixer;
    const float time = cycle / animSpeed;
    if (mixer != nullptr) {
      avatar::animMixerSetStreamCycleTime(mixer, 0, time);
    }
  } else if (mode == kModeOutOf) {
    if (avatar::avatarAnimIsStreamAtEnd(actor, 0) == 0) {
      return;
    }
    entityStatePinataStrafe_meSetMode(state, state->exitStateTransition != 0 ? kModeFinished : kModeStand);
  }
}
DETIP_NATIVE(sub_82431420, entityStatePinataStrafe_meUpdateAnimation);

// entityStatePinataStrafeInst_Serialise(stream, state): a strafe state (160 bytes on the guest): exitStateTransition,
// mode, direction, maxSpeed, blendWalk, blendSidestep, standTransition, slowdown.
int32_t entityStatePinataStrafeInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataStrafeInst_s* state) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStatePinataStrafeInst_s)));
  serialise::RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  serialise::RWIntLeaveSuccess(stream, &state->mode, "mode");
  serialise::RWIntLeaveSuccess(stream, &state->direction, "direction");
  serialise::RWFloat(stream, &state->maxSpeed, "maxSpeed");
  serialise::RWFloat(stream, &state->blendWalk, "blendWalk");
  serialise::RWFloat(stream, &state->blendSidestep, "blendSidestep");
  serialise::RWStructure(stream, &state->standTransition, "standTransition", kNodeStandTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  serialise::RWFloat(stream, &state->slowdown, "slowdown");
  return 1;
}
DETIP_NATIVE(sub_82431928, entityStatePinataStrafeInst_Serialise);

// entityStatePinataStrafe_meSetMode(state, mode): the strafe moves to `mode` (nothing when it is already in it) and
// plays its anim, falling through the modes that have none: 1 stands with no direction; 2 goes into 3; 3 moves into a
// forward or backward strafe (moveinto, its max speed 20 when it has none), else 4; 4 goes on to 5; 5 steps (sidestep
// left or right, walk forward, or swimslow under water, walk backwards), leaving through mode 8 with the stand
// transition when the body has no such anim; 7 moves out (moveoutof); 8 sends the exit transition on and clears the
// direction; after 7 and 8 the strafe is finished (9) with an exit transition, else stands (1); 9 picks the next state
// from the exit transition.
void entityStatePinataStrafe_meSetMode(entityStatePinataStrafeInst_s* state, int32_t mode) {
  int32_t next = mode;
  while (state->mode != next) {
    state->mode = next;
    if (static_cast<uint32_t>(next) - 1u > 8u) {
      return;
    }
    actor::actorBodyInst_s* const body = state->state.body;
    switch (next) {
      case kModeStand:
        state->direction = 0;
        actor::actorBodyAnimSetAnimSafe(body, kNameStand1);
        return;
      case kModeStart:
        next = kModeInto;
        break;
      case kModeInto: {
        const int32_t direction = state->direction;
        if (direction >= kDirectionForward && direction <= kDirectionBack) {
          const bool played = SetAnimSafe(body, kNameMoveInto);
          if (state->maxSpeed == 0.0f) {
            state->maxSpeed = kDefaultMaxSpeed;
          }
          if (played) {
            return;
          }
        }
        next = kModeStepStand;
        break;
      }
      case kModeStepStand:
        next = kModeStep;
        break;
      case kModeStep: {
        const char* name;
        switch (state->direction) {
          case kDirectionLeft:
            name = kNameSidestepLeft;
            break;
          case kDirectionRight:
            name = kNameSidestepRight;
            break;
          case kDirectionForward:
            // Retail quirk: under water a body with a swimslow anim plays it twice.
            name = kNameWalk;
            if (state->state.body->_hit.water.isUnderWater != 0 && SetAnimSafe(body, kNameSwimSlow)) {
              name = kNameSwimSlow;
            }
            break;
          case kDirectionBack:
            name = kNameWalkBackwards;
            break;
          default:
            return;
        }
        if (SetAnimSafe(body, name)) {
          return;
        }
        next = kModeDone;
        state->exitStateTransition = kTransitionStand;
        break;
      }
      case kModeUnused:
        return;
      case kModeOutOf:
        if (SetAnimSafe(body, kNameMoveOutOf)) {
          return;
        }
        next = state->exitStateTransition != 0 ? kModeFinished : kModeStand;
        break;
      case kModeDone:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
        state->direction = 0;
        next = state->exitStateTransition != 0 ? kModeFinished : kModeStand;
        break;
      default:  // kModeFinished
        state->state.wantedStateId = entityStatePinataStrafe_meGetStateFromTransition(state, state->exitStateTransition);
        return;
    }
  }
}
DETIP_NATIVE(sub_82430C58, entityStatePinataStrafe_meSetMode);

// entityStatePinataStrafe_meGetStateFromTransition(state, transition): the state the strafe hands over to: 46 for the
// leave transition (30), 120 for a turn (113), a swimming or the stand state for 98 and 99 by whether the body is under
// water, and for any other the stand state (106) on another box or 0 (none) on the box that owns the pinata.
uint32_t entityStatePinataStrafe_meGetStateFromTransition(entityStatePinataStrafeInst_s* state, uint32_t transition) {
  actor::actorBodyInst_s* const body = state->state.body;
  switch (transition) {
    case kTransitionLeave:
      return 46;
    case kTransitionStand:
    case kTransitionStandQuick:
      return body->_hit.water.isUnderWater != 0 ? 48u : 106u;
    case kTransitionTurn:
      return 120;
    default:
      return pinataactor::IsLocal(body->actor) ? 0u : 106u;
  }
}
DETIP_NATIVE(sub_82431718, entityStatePinataStrafe_meGetStateFromTransition);

// entityStatePinataStrafe_meGenerateStrafe(state, actor, body, pad): unless the strafe is leaving, the stick drives the
// body's wanted velocity (the max speed times the stick along the stick's angle). Slower than 1% of the max speed the
// strafe stops: a forward or backward step moves out (7), anything but moving out stands (1). Moving, the stick's angle
// from the pinata's yaw picks the direction (forward, left, back, right sectors, the current one widened); a new
// direction restarts the strafe (mode 2), but while stepping forward or back only the opposite one keeps stepping (4)
// and any other moves out (7).
void entityStatePinataStrafe_meGenerateStrafe(entityStatePinataStrafeInst_s* state, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, pad::padInfo_s* pad) {
  if (state->exitStateTransition != 0) {
    return;
  }
  float magnitude;
  float angle;
  ml::mlVec velocity;
  ml::mlRot_s rotation;
  support::supportActorBodyInputGetStickMainPolar(body, pad, &angle, &magnitude);
  const float push = magnitude;
  bool steering = false;
  float stickAngle = 0.0f;
  if (push > kStickMinimum) {
    const float speed = state->maxSpeed * push;
    velocity = {};
    stickAngle = angle;
    ml::mlVecMeAddYawDist(&velocity, stickAngle, speed);
    steering = true;
  } else {
    velocity = {};
  }
  actor::actorBodyMoveSetWantedVelocity(body, &velocity);
  const avatar::avatarInst_s* const mover = body->actor;
  const float vx = mover->velocity.x;
  const float vz = mover->velocity.z;
  const float threshold = state->maxSpeed * kStopShare;
  if (std::sqrt(vx * vx + vz * vz) < threshold) {
    const int32_t mode = state->mode;
    if (mode == kModeOutOf) {
      return;
    }
    const int32_t direction = state->direction;
    const bool stepsAway = mode == kModeStep && direction >= kDirectionForward && direction <= kDirectionBack;
    entityStatePinataStrafe_meSetMode(state, stepsAway ? kModeOutOf : kModeStand);
    return;
  }
  avatar::avatarRotGetPYR(actor, &rotation);
  // mlAngleSub, inlined: the stick's angle less the yaw, taken into (-pi, pi].
  const float offset = ml::angle::ModPI(stickAngle - rotation.y);
  if (!steering) {
    return;
  }
  const int32_t direction = state->direction;
  float quarterLeft = kQuarterLeft;
  float quarterRight = kQuarterRight;
  float backLeft = kBackLeft;
  float backRight = kBackRight;
  switch (direction) {
    case kDirectionLeft:
      quarterLeft = kLeftWideFront;
      backLeft = kLeftWideBack;
      break;
    case kDirectionRight:
      quarterRight = kRightWideFront;
      backRight = kRightWideBack;
      break;
    case kDirectionForward:
      quarterLeft = kForwardWideLeft;
      quarterRight = kForwardWideRight;
      break;
    case kDirectionBack:
      backLeft = kBackWideLeft;
      backRight = kBackWideRight;
      break;
    default:
      break;
  }
  int32_t wanted = 0;
  if (AngleInRange(offset, quarterRight, quarterLeft)) {
    wanted = kDirectionForward;
  } else if (AngleInRange(offset, quarterLeft, backLeft)) {
    wanted = kDirectionLeft;
  } else if (AngleInRange(offset, backLeft, backRight)) {
    wanted = kDirectionBack;
  } else if (AngleInRange(offset, backRight, quarterRight)) {
    wanted = kDirectionRight;
  }
  if (wanted == direction) {
    return;
  }
  const int32_t mode = state->mode;
  if (mode == kModeInto || mode == kModeOutOf) {
    return;
  }
  if (mode == kModeStep && (direction == kDirectionForward || direction == kDirectionBack)) {
    const int32_t opposite = direction == kDirectionForward ? kDirectionBack : kDirectionForward;
    if (wanted != opposite) {
      entityStatePinataStrafe_meSetMode(state, kModeOutOf);
      return;
    }
    state->direction = opposite;
    entityStatePinataStrafe_meSetMode(state, kModeStepStand);
    return;
  }
  state->direction = wanted;
  entityStatePinataStrafe_meSetMode(state, kModeStart);
}
DETIP_NATIVE(sub_82431120, entityStatePinataStrafe_meGenerateStrafe);

// The strafe state's instance serialiser under its class node type (10095). Native only, unmarked: the guest's table
// of them is constant data. Runs once before a native load.
void entityStatePinataStrafeSerialiseInstall() {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityStatePinataStrafe)), serialise::SerialiseFuncOf<entityStatePinataStrafeInst_s, entityStatePinataStrafeInst_Serialise>);
}

}  // namespace detip::native::entity
