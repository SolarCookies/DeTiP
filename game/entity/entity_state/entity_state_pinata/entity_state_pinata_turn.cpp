// entity_state_pinata_turn, native: the turn state: a pinata turns on the spot to face where it wants to go (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_turn.cpp).

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_turn.h"

#include <bit>
#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk_pending.h"
#include "game/entity/entity_support.h"
#include "game/ml/ml_angle.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "math/math_trig.h"
#include "ml/ml_scalar.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

// turn_Mode_e.
constexpr int32_t kModeStand = 1;
constexpr int32_t kModeInto = 2;
constexpr int32_t kModeTurning = 3;
constexpr int32_t kModeStandTurned = 4;
constexpr int32_t kModeOutOf = 5;
constexpr int32_t kModeSlide = 6;
constexpr int32_t kModeDone = 7;

// The turn's direction.
constexpr int32_t kDirectionLeft = 1;
constexpr int32_t kDirectionRight = 2;

// actorBodyFlag 56 and 57, the turn's: bits 0 and 1 of the eighth flag byte (56 set once the turn is done).
constexpr uint32_t kTurnFlagByte = 7;
constexpr uint8_t kTurnDoneBit = 0x01;
constexpr uint8_t kTurningBit = 0x02;

// The pinata body's flag bytes the turn reads.
constexpr uint32_t kFlag22 = 22;
constexpr uint32_t kFlagOnPath = 52;
constexpr uint32_t kFlag56 = 56;
constexpr uint32_t kFlagMateMiniGame = 112;

// The pinata tags with their own turn slowdown, and the mate mini game's turners (tag 25 of a juice owned by 14).
constexpr int32_t kTagSlowTurner1 = 62;
constexpr int32_t kTagSlowTurner2 = 126;
constexpr int32_t kTagQuickTurner = 32;
constexpr int32_t kTagMateTurner = 25;
constexpr int32_t kOwnerMateTurner = 14;

// The slowdown from the pinata's size: mlMap of its scaled radius from [7, 20] onto [1, 1.5].
constexpr float kSizeSmall = 7.0f;          // 82161188
constexpr float kSizeLarge = 20.0f;         // 8215C718
constexpr float kSlowdownSmall = 1.0f;      // 8215C734
constexpr float kSlowdownLarge = 1.5f;      // 820F5AA8
constexpr float kSlowSlowdown = 2.5f;       // 820E75DC
constexpr float kQuickSlowdown = 0.5f;      // 820CC70C
constexpr float kRotationBlendTime = 16.0f;  // 8200843C
constexpr float kTurnScale = 2.0f;          // 820E6F80: the skeleton's rotation speed while turning
constexpr float kMateBlendTime = 20.0f;     // 8215C718
constexpr float kBlendTime = 10.0f;         // 8210A9F4

constexpr float kWalkStickMin = std::bit_cast<float>(0x3B23D70Bu);           // 82161CE0, 0.0025
constexpr float kStickDeadZoneSquared = std::bit_cast<float>(0x3C23D70Au);  // 0.01 (820E62A4)
constexpr float kQuickTurnAngle = std::bit_cast<float>(0x3EB2B8C2u);        // 20 degrees (82161A4C)
constexpr float kSlowdownAngle = std::bit_cast<float>(0x3F860A92u);         // 60 degrees (82161488)
constexpr float kSlowdownTurn = std::bit_cast<float>(0x3FA66666u);          // 1.3 (821300B0)
constexpr float kMateSlowdownTurn = std::bit_cast<float>(0x3F333333u);      // 0.7 (8204E438)
constexpr float kToleranceScale = 3.0f;                                     // 8212B3DC
constexpr float kLookAhead = 100.0f;

// The workspace buttons of the quick stand, the walk and the strafe.
constexpr uint32_t kButtonsStandQuick = 32768;
constexpr uint32_t kButtonsWalk = 33538;
constexpr uint32_t kButtonsStrafe = 20488;

constexpr uint32_t kTransitionStand = 98;
constexpr uint32_t kTransitionStandQuick = 99;
constexpr uint32_t kTransitionStrafe = 100;
constexpr uint32_t kTransitionWalk = 117;
constexpr uint32_t kTransitionTurn = 113;
constexpr uint32_t kTransitionNotTaken = 125;  // the answer to a transition the state does not take

// The model locator the turn looks at the height of (the head's), the skeleton's look at effects while turning, and
// the priority the turn takes the skeleton's look at slots at.
constexpr uint32_t kLocatorHead = 3;
constexpr uint32_t kLookAtEffects = 15;
constexpr int32_t kLookAtPriority = 5;

// The stick of the turn (the pad's second, sticks[2] and [3]) and the main stick (sticks[0] and [1]).
constexpr uint32_t kStickMain = 0;
constexpr uint32_t kStickTurn = 2;

constexpr const char* kNameStand1 = "stand1";                                // 0x8212D958
constexpr const char* kNameTurnLeftInto = "turnleftinto";                    // 0x82133FF0
constexpr const char* kNameTurnRightInto = "turnrightinto";                  // 0x82134000
constexpr const char* kNameMateMiniGameTurnLeft = "mateminigameturnleft";    // 0x82134010
constexpr const char* kNameTurnLeft = "turnleft";                            // 0x8212E964
constexpr const char* kNameMateMiniGameTurnRight = "mateminigameturnright";  // 0x82134028
constexpr const char* kNameTurnRight = "turnright";                          // 0x8212E970
constexpr const char* kNameTurnLeftOutOf = "turnleftoutof";                  // 0x82134040
constexpr const char* kNameTurnRightOutOf = "turnrightoutof";                // 0x82134050

// The class node types' base, the look at's and the stand transition's node types (as the guest passes them).
constexpr uint32_t kClassNodeTypeBase = 10000;
constexpr uint32_t kNodeSceneLookAt = 11008;
constexpr uint32_t kNodeButtonTransition = 0xFFFFA036u;
constexpr const char* kNameLookAt = "lookAt";

// The turn state's table (0x83EDCF40) and whether it is filled (the byte at 0x83EDCFF0).
actor::ClassFuncTable<actor::actorStateFunc_s>& TurnFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataTurnInst_s* TurnOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataTurnInst_s*>(inst);
}

entityStatePinataTurnInst_s* TurnOf(actor::actorStateInst_s* state) {
  return reinterpret_cast<entityStatePinataTurnInst_s*>(state);
}

stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  return stats::StatsAs<stats::statsActorCommon_s>(pinataactor::OwnJuiceStats(actor));
}

uint8_t* TurnFlags(actor::actorBodyInst_s* body) {
  return &body->_flag.bitArray.base[kTurnFlagByte];
}

bool SetAnimSafe(actor::actorBodyInst_s* body, const char* name) {
  return actor::actorBodyAnimSetAnimSafe(body, name) != 0;
}

// The head's look at cleared (avatarSkeletonLookAtClear, inlined).
void ClearHeadLookAt(actor::actorBodyInst_s* body) {
  avatar::avatarSkeletonLookAt_s& head = body->actor->_skeleton.head[0];
  head.lookAt = nullptr;
  head.priority = 0;
}

// statsActorMovementType_e of the turn: 4 on body flag 22, 3 on flag 56, 2 under water, else 1.
int32_t TurnMovementType(actor::actorBodyInst_s* body) {
  entityBodyPinataInst_s* const pinataBody = EntityPinataBodyOf(body);
  if (BodyFlag(pinataBody, kFlag22) != 0) {
    return 4;
  }
  if (BodyFlag(pinataBody, kFlag56) != 0) {
    return 3;
  }
  return body->_hit.water.isUnderWater != 0 ? 2 : 1;
}

// The turn anims of a direction: into, turning (the mate mini game's when the turn plays them) and out of.
const char* IntoAnim(int32_t direction) {
  return direction == kDirectionLeft ? kNameTurnLeftInto : kNameTurnRightInto;
}

const char* OutOfAnim(int32_t direction) {
  return direction == kDirectionLeft ? kNameTurnLeftOutOf : kNameTurnRightOutOf;
}

}  // namespace

// entityStatePinataTurn_meGetSize(sizeInfo): the sizes of a turn state and of its parameters (176 and 208 bytes on the
// guest). Native only, unmarked: the guest's table points at bifPartPerchPath_meGetSize (sub_822BB1B8), which the
// linker shares.
void entityStatePinataTurn_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataTurnInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataTurnParams_s);
}

// entityStatePinataTurnClassFuncGet(): the turn state's function table, filled on the first call: the actor state's
// (actorStateClassFuncInit), with its own slots. (The original's first call hands back what the base init leaves in r3;
// natively it is the table.)
obj::objFunc_s* entityStatePinataTurnClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = TurnFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* const funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataTurn_meGetSize;
    funcs->obj.constructor = entityStatePinataTurn_meInstConstruct;
    funcs->obj.destructor = entityStatePinataTurn_meInstDestruct;
    funcs->obj.message = entityStatePinataTurn_meInstMessage;
    funcs->preAnim = entityStatePinataTurn_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_824335E0, entityStatePinataTurnClassFuncGet);

// entityStatePinataTurn_meInstDestruct(state): the state's scene look at removed (the head look at cleared,
// avatarSkeletonLookAtClear inlined; the state keeps its pointer), the skeleton's rotation speed scale back to 1
// (avatarSkeletonSetRotSpeedScale, inlined), body flags 56 and 57 cleared and the rotation blend values popped
// (inlined).
void entityStatePinataTurn_meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataTurnInst_s* const state = TurnOf(inst);
  actor::actorBodyInst_s* const body = state->state.body;
  scene::sceneLookAt_s* const lookAt = state->lookAt;
  avatar::avatarInst_s* const actor = body->actor;
  if (lookAt != nullptr) {
    scene::sceneLookAtRemove(lookAt, actor->scene);
    actor->_skeleton.head[0].lookAt = nullptr;
    actor->_skeleton.head[0].priority = 0;
  }
  actor->_skeleton.build.rotSpeedScale = 1.0f;
  *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) & ~kTurnDoneBit);
  *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) & ~kTurningBit);
  --body->_rotation.blend.index;
}
DETIP_NATIVE(sub_82433BB0, entityStatePinataTurn_meInstDestruct);

// entityStatePinataTurn_meInstPreAnim(state, pad): the state's clock (inlined), the turn generated, then the anim and
// the mode.
void entityStatePinataTurn_meInstPreAnim(actor::actorStateInst_s* baseState, pad::padInfo_s* pad) {
  entityStatePinataTurnInst_s* const state = TurnOf(baseState);
  state->state.time += state->state.body->actor->_timer.secs;
  entityStatePinataTurn_meGenerateTurn(state, pad);
  entityStatePinataTurn_meUpdateAnimation(state);
  entityStatePinataTurn_meUpdateState(state, pad);
}
DETIP_NATIVE(sub_82433C48, entityStatePinataTurn_meInstPreAnim);

// entityStatePinataTurn_meProcessTransitionMsg(state, msg): the buttons that take a transition from the turn (the
// message's value): a strafe and a walk their own; a turn is not taken (125, none) while turning; any other the stand
// transition's buttons. Split off the message handler in retail (0x82434458).
void entityStatePinataTurn_meProcessTransitionMsg(actor::actorStateInst_s* baseState, obj::objMsg_s* msg) {
  entityStatePinataTurnInst_s* const state = TurnOf(baseState);
  auto* const transition = actor::AsMsg<entityMsgStateTransition_s>(msg);
  switch (transition->transition) {
    case kTransitionTurn:
      transition->value = 0;
      transition->transition = kTransitionNotTaken;
      return;
    case kTransitionStrafe:
      transition->value = static_cast<int32_t>(kButtonsStrafe);
      return;
    case kTransitionWalk:
      transition->value = static_cast<int32_t>(kButtonsWalk);
      return;
    default:
      transition->value = static_cast<int32_t>(state->standTransition.buttonState);
      return;
  }
}
DETIP_NATIVE(sub_82434458, entityStatePinataTurn_meProcessTransitionMsg);

// entityStatePinataTurn_meInstMessage(state, msg): the transition message goes to the turn state's transition code.
uint32_t entityStatePinataTurn_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id == kMsgStateTransition) {
    entityStatePinataTurn_meProcessTransitionMsg(&TurnOf(inst)->state, msg);
  }
  return 0;
}
DETIP_NATIVE(sub_82433CB0, entityStatePinataTurn_meInstMessage);

// entityStatePinataTurn_meUpdateState(state, pad): until the turn has an exit transition, the workspace buttons end it
// (the inlined checks for a quick stand, a walk, the stand transition and a strafe): each sets body flag 56, takes the
// default slowdown and moves the turn to sliding (6) or out of (5).
void entityStatePinataTurn_meUpdateState(entityStatePinataTurnInst_s* state, pad::padInfo_s* pad) {
  supportPinataActorStateWorkspace_s workspace;
  if (state->exitStateTransition != 0) {
    return;
  }
  actor::actorBodyInst_s* const body = state->state.body;
  support::supportPinataActorStateGetWorkspace(body, pad, &workspace);
  const uint32_t buttons = workspace.buttons;
  const auto leave = [&](uint32_t transition, int32_t mode) {
    state->exitStateTransition = transition;
    *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) | kTurnDoneBit);
    state->slowdown = state->defaultSlowdown;
    entityStatePinataTurn_meSetMode(state, mode);
  };
  if (buttons == kButtonsStandQuick) {
    leave(kTransitionStandQuick, kModeSlide);
  } else if (buttons == kButtonsWalk) {
    if (!(workspace.mainStickSqr < kWalkStickMin)) {
      leave(kTransitionWalk, kModeOutOf);
    }
  }
  if (state->mode >= kModeOutOf && state->exitStateTransition != 0) {
    return;
  }
  if (buttons == state->standTransition.buttonState) {
    leave(kTransitionStand, kModeOutOf);
  }
  if (buttons == kButtonsStrafe) {
    leave(kTransitionStrafe, kModeOutOf);
  }
}
DETIP_NATIVE(sub_82434340, entityStatePinataTurn_meUpdateState);

// entityStatePinataTurn_meGetStateFromTransition(state, transition): the body state a transition out of the turn leads
// to; the shared path code is asked first and wins for the stand (98, 99: else 48 or 106 by whether the body is under
// water) and walk (117: else 123) transitions; 100 leads to 107; any other to 0 for a local actor and 106 for a remote
// one.
uint32_t entityStatePinataTurn_meGetStateFromTransition(entityStatePinataTurnInst_s* state, uint32_t transition) {
  actor::actorBodyInst_s* const body = state->state.body;
  const uint32_t id = support::supportPinataActorStatePathGetStateId(body, transition);
  switch (transition) {
    case kTransitionStand:
    case kTransitionStandQuick:
      if (id != 0) {
        return id;
      }
      return body->_hit.water.isUnderWater != 0 ? 48u : 106u;
    case kTransitionStrafe:
      return 107;
    case kTransitionWalk:
      if (id != 0) {
        return id;
      }
      return 123;
    default:
      return pinataactor::IsLocal(body->actor) ? 0u : 106u;
  }
}
DETIP_NATIVE(sub_82434568, entityStatePinataTurn_meGetStateFromTransition);

// entityStatePinataTurn_meSetAnimationSpeed(state, useStats): the turn anim's stream cycle time: its default cycle times
// the slowdown; with useStats the default slowdown, divided by the stats' turn anim speed of the mode (2, 3 or 5; 1 for
// another).
void entityStatePinataTurn_meSetAnimationSpeed(entityStatePinataTurnInst_s* state, uint32_t useStats) {
  float recip = 1.0f;
  avatar::avatarInst_s* const actor = state->state.body->actor;
  const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(actor);
  if (useStats != 0) {
    const stats::statsActorCommon_s* const stats = ActorStats(actor);
    const int32_t mode = state->mode;
    if (mode == kModeInto) {
      recip = 1.0f / stats->movement.db.turn.turnInToSpeedUp;
    } else if (mode == kModeTurning) {
      recip = 1.0f / stats->movement.db.turn.turnSpeedUp;
    } else if (mode == kModeOutOf) {
      recip = 1.0f / stats->movement.db.turn.turnOutOfSpeedUp;
    }
    anim::animMixer_s* const mixer = actor->_anim.mixer;
    if (mixer == nullptr) {
      return;
    }
    avatar::animMixerSetStreamCycleTime(mixer, 0, state->defaultSlowdown * cycle * recip);
    return;
  }
  anim::animMixer_s* const mixer = actor->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  avatar::animMixerSetStreamCycleTime(mixer, 0, state->slowdown * cycle);
}
DETIP_NATIVE(sub_82434670, entityStatePinataTurn_meSetAnimationSpeed);

// entityStatePinataTurn_meSetLookAt(state, actor): the actor looks 100 ahead along the state's yaw, at the height of
// its locator 3 (or of its model's first volume, scaled): through the state's scene look at (inserted the first time,
// its offset changed later), with the skeleton's look at effects set to 15 and each of its four look at slots at
// priority 5 or less taken for it.
void entityStatePinataTurn_meSetLookAt(entityStatePinataTurnInst_s* state, avatar::avatarInst_s* actor) {
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  ml::mlVec target = pos;
  ml::mlVecMeAddYawDist(&target, state->desiredYaw, kLookAhead);
  const db::dbLocatorUnit_s* const locator = avatar::avatarModelLocatorGetFirst(actor, kLocatorHead);
  if (locator != nullptr) {
    model::modelInst_s* const model = actor->_model.draw;
    const anim::animPose_s* const pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
    db::dbLocatorGetPosition(locator, &actor->_mtx.basis, pose, &pos);
    target.y += pos.y;
  } else {
    const db::dbModel_s* const model = actor->_model.model;
    if (model != nullptr) {
      const db::dbExtent_s* const volume = model->runtime->unit5;
      if (volume != nullptr) {
        target.y += std::fabs(actor->_model.scale.z * volume->boundingSphereRadius * actor->scale.z);
      }
    }
  }
  scene::sceneLookAt_s* const lookAt = state->lookAt;
  if (lookAt == nullptr) {
    state->lookAt = scene::sceneLookAtInsertOffset(app::appSceneGetLookAts(actor->scene), nullptr, -1, &target);
  } else {
    *scene::sceneLookAtGetLocalOffset(lookAt) = target;
    *scene::sceneLookAtGetOffsetJoint(lookAt) = -1;
    scene::sceneLookAtChangeOffset(lookAt, -1, nullptr);
  }
  actor->_skeleton.wantedEffectsMask = kLookAtEffects;
  for (avatar::avatarSkeletonLookAt_s& slot : actor->_skeleton.head) {
    if (static_cast<int32_t>(slot.priority) <= kLookAtPriority) {
      scene::sceneLookAt_s* const current = state->lookAt;
      slot.priority = static_cast<uint32_t>(kLookAtPriority);
      slot.doHitTest = 0;
      slot.lookAt = current;
    }
  }
}
DETIP_NATIVE(sub_82434750, entityStatePinataTurn_meSetLookAt);

// entityStatePinataTurn_meInstConstruct(state, params, fromStream): a new turn (not one read from a stream) starts with
// no direction at the pinata's yaw, takes its tolerance and stand transition from the parameters and its slowdown from
// the pinata's size (tags 62 and 126 slower, 32 quicker, outside the mate mini game), its turn rate from the stats
// (pushed as the body's rotation blend), moves into the turn (mode 1) with the head's look at cleared, and sets body
// flag 57 while clearing 56's bit; the skeleton turns at twice its speed. Returns 1.
int32_t entityStatePinataTurn_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  ml::mlRot_s rotation;
  entityStatePinataTurnInst_s* const state = TurnOf(inst);
  actor::actorBodyInst_s* const body = state->state.body;
  entityBodyPinataInst_s* const pinataBody = EntityPinataBodyOf(body);
  avatar::avatarInst_s* const actor = body->actor;
  const uint32_t mateMiniGame = BodyFlag(pinataBody, kFlagMateMiniGame);
  avatar::avatarRotGetPYR(actor, &rotation);
  if (fromStream != 0) {
    return 1;
  }
  state->direction = 0;
  const auto* const params = reinterpret_cast<const entityStatePinataTurnParams_s*>(objParams);
  state->turnToleranceRads = params->turnTolerance;
  state->desiredYaw = rotation.y;
  state->standTransition = params->standTransition;
  const float size = body->actor->scale.z * body->radius;
  const float slowdown = ml::mlMap(size, kSizeSmall, kSizeLarge, kSlowdownSmall, kSlowdownLarge);
  state->slowdown = slowdown;
  state->defaultSlowdown = slowdown;
  if (mateMiniGame == 0) {
    const int32_t tag = actor->_pinata.tag;
    if (tag == kTagSlowTurner1 || tag == kTagSlowTurner2) {
      state->defaultSlowdown = kSlowSlowdown;
    } else if (tag == kTagQuickTurner) {
      state->defaultSlowdown = kQuickSlowdown;
    }
  }
  pinataBody->pinataBody._netsync.isStateTransitionSet = 0;
  bool mateTurner = false;
  if (actor->_pinata.tag == kTagMateTurner && actor::ActorOf(actor)->playerControlledSometimes != 0) {
    const auto* const juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(actor->_teamData.get());
    mateTurner = juice != nullptr && juice->owner == kOwnerMateTurner;
  }
  state->playMateMinigameTurnAnims = mateTurner ? 1u : 0u;
  const int32_t type = TurnMovementType(body);
  const stats::statsActorCommon_s* const stats = ActorStats(actor);
  state->turnRate = stats::statsActorMovementGetTurnRate(&stats->movement, type, mateMiniGame);
  ++body->_rotation.blend.index;
  actor::actorBodyRotationSetBlendDefaults(body);
  actor::actorBodyRotationSetBlendValues(body, 0.0f, state->turnRate, kRotationBlendTime);
  state->direction = 0;
  ClearHeadLookAt(body);
  state->mode = kModeStand;
  *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) & 0xFE);
  *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) | kTurningBit);
  actor->_skeleton.build.rotSpeedScale = kTurnScale;
  if (BodyFlag(pinataBody, kFlagOnPath) != 0) {
    support::supportPinataActorMoveSetOptionalGravity(body, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_824339A0, entityStatePinataTurn_meInstConstruct);

// entityStatePinataTurn_meUpdateAnimation(state): the turn's anims by mode. Starting (1 and 4) with a direction, an exit
// transition is sent on instead; else the turn goes into mode 2 with its "into" anim (straight to 3 without one, or in
// the mate mini game). Once the into anim ends (2) it turns (3) with the turning anim (the mate mini game's when the
// turn plays them; without one it slides, 6), its speed set. Turning (3) and sliding (6) the body wants the desired
// yaw, and sliding finishes (7) once the pinata faces within the tolerance; 5 goes on to 6 when its anim ends.
void entityStatePinataTurn_meUpdateAnimation(entityStatePinataTurnInst_s* state) {
  ml::mlRot_s rotation;
  actor::actorBodyInst_s* const body = state->state.body;
  const int32_t mode = state->mode;
  avatar::avatarInst_s* const actor = body->actor;
  switch (mode) {
    case kModeStand:
    case kModeStandTurned: {
      const int32_t direction = state->direction;
      if (direction <= 0 || direction > kDirectionRight) {
        return;
      }
      const uint32_t mateMiniGame = BodyFlag(EntityPinataBodyOf(body), kFlagMateMiniGame);
      const uint32_t exit = state->exitStateTransition;
      if (exit != 0) {
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), exit);
        return;
      }
      state->mode = kModeInto;
      if (mateMiniGame != 0 || state->playMateMinigameTurnAnims != 0) {
        entityStatePinataTurn_meSetMode(state, kModeTurning);
        return;
      }
      *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) & 0xFE);
      if (!SetAnimSafe(body, IntoAnim(direction))) {
        entityStatePinataTurn_meSetMode(state, kModeTurning);
        return;
      }
      entityStatePinataTurn_meSetAnimationSpeed(state, 0);
      return;
    }
    case kModeInto: {
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) == 0) {
        return;
      }
      actor::actorBodyInst_s* const stateBody = state->state.body;
      const uint32_t mateMiniGame = BodyFlag(EntityPinataBodyOf(stateBody), kFlagMateMiniGame);
      const uint32_t exit = state->exitStateTransition;
      if (exit != 0) {
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(stateBody), exit);
        return;
      }
      state->mode = kModeTurning;
      const int32_t direction = state->direction;
      const bool mateAnims = state->playMateMinigameTurnAnims != 0;
      const char* name;
      if (direction == kDirectionLeft) {
        name = mateAnims ? kNameMateMiniGameTurnLeft : kNameTurnLeft;
      } else if (direction == kDirectionRight) {
        name = mateAnims ? kNameMateMiniGameTurnRight : kNameTurnRight;
      } else {
        return;
      }
      if (!SetAnimSafe(stateBody, name)) {
        entityStatePinataTurn_meSetMode(state, kModeSlide);
      }
      entityStatePinataTurn_meSetAnimationSpeed(state, mateMiniGame);
      return;
    }
    case kModeTurning:
      actor::actorBodyRotationSetWantedYaw(body, state->desiredYaw);
      return;
    case kModeOutOf:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataTurn_meSetMode(state, kModeSlide);
      }
      return;
    case kModeSlide: {
      actor::actorBodyRotationSetWantedYaw(body, state->desiredYaw);
      avatar::avatarRotGetPYR(actor, &rotation);
      // mlAngleSub, inlined: the desired yaw less the pinata's, taken into (-pi, pi].
      const float tolerance = state->turnToleranceRads;
      const float left = ml::angle::ModPI(state->desiredYaw - rotation.y);
      if (std::fabs(left) < tolerance) {
        entityStatePinataTurn_meSetMode(state, kModeDone);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824340C0, entityStatePinataTurn_meUpdateAnimation);

// entityStatePinataTurn_meSetMode(state, mode): the turn moves to `mode` (nothing when it is already in it), falling
// through the modes that have no anim. With an exit transition it is sent on first, and only modes 5 to 7 follow. 1 and
// 4 stand (4 also setting the body's turn done flag); 2 moves into the turn ("into" anims, outside the mate mini game),
// then 3 turns (its anim, the mate mini game's when the turn plays them; 6 without one); 5 moves out ("outof" anims;
// the mate mini game's turns leave at once with the stand transition, 7); 6 stands again with the rotation blend back
// (7 with the stand transition when the turn done flag is set); 7 picks the next state from the exit transition.
void entityStatePinataTurn_meSetMode(entityStatePinataTurnInst_s* state, int32_t mode) {
  int32_t next = mode;
  actor::actorBodyInst_s* body = state->state.body;
  while (state->mode != next) {
    const uint32_t mateMiniGame = BodyFlag(EntityPinataBodyOf(body), kFlagMateMiniGame);
    const uint32_t exit = state->exitStateTransition;
    if (exit != 0) {
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), exit);
      if (next < kModeOutOf || next > kModeDone) {
        return;
      }
    }
    state->mode = next;
    if (static_cast<uint32_t>(next) - 1u > 6u) {
      return;
    }
    const int32_t direction = state->direction;
    const bool mateAnims = state->playMateMinigameTurnAnims != 0;
    switch (next) {
      case kModeStand:
        state->direction = 0;
        actor::actorBodyAnimSetAnimSafe(body, kNameStand1);
        ClearHeadLookAt(body);
        return;
      case kModeInto:
        next = kModeTurning;
        if (mateMiniGame == 0 && !mateAnims) {
          *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) & 0xFE);
          if (direction == kDirectionLeft || direction == kDirectionRight) {
            if (SetAnimSafe(body, IntoAnim(direction))) {
              entityStatePinataTurn_meSetAnimationSpeed(state, 0);
              return;
            }
          } else if (direction != 0) {
            return;
          }
        }
        break;
      case kModeTurning: {
        const char* name;
        if (direction == kDirectionLeft) {
          name = mateAnims ? kNameMateMiniGameTurnLeft : kNameTurnLeft;
        } else if (direction == kDirectionRight) {
          name = mateAnims ? kNameMateMiniGameTurnRight : kNameTurnRight;
        } else {
          return;
        }
        if (!SetAnimSafe(body, name)) {
          entityStatePinataTurn_meSetMode(state, kModeSlide);
        }
        entityStatePinataTurn_meSetAnimationSpeed(state, mateMiniGame);
        return;
      }
      case kModeStandTurned:
        state->direction = 0;
        *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) | kTurnDoneBit);
        actor::actorBodyAnimSetAnimSafe(body, kNameStand1);
        ClearHeadLookAt(body);
        return;
      case kModeOutOf:
        if (mateAnims) {
          state->exitStateTransition = kTransitionStand;
          next = kModeDone;
          break;
        }
        next = kModeSlide;
        if (mateMiniGame == 0) {
          if (direction == kDirectionLeft || direction == kDirectionRight) {
            if (SetAnimSafe(body, OutOfAnim(direction))) {
              entityStatePinataTurn_meSetAnimationSpeed(state, 0);
              return;
            }
          } else if (direction != 0) {
            return;
          }
        }
        break;
      case kModeSlide:
        state->direction = 0;
        if ((*TurnFlags(body) & kTurnDoneBit) != 0) {
          state->exitStateTransition = kTransitionStand;
          next = kModeDone;
          break;
        }
        actor::actorBodyAnimSetAnimSafe(body, kNameStand1);
        actor::actorBodyRotationSetBlendValues(body, 0.0f, state->turnRate, mateMiniGame != 0 ? kMateBlendTime : kBlendTime);
        return;
      default:  // kModeDone
        *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) | kTurnDoneBit);
        state->state.wantedStateId = entityStatePinataTurn_meGetStateFromTransition(state, state->exitStateTransition);
        return;
    }
    body = state->state.body;
  }
}
DETIP_NATIVE(sub_82433668, entityStatePinataTurn_meSetMode);

// entityStatePinataTurn_meGenerateTurn(state, pad): where the turn turns to, from the pad (the mate mini game's main
// stick, else the turn stick; a main stick pushed outside the mate mini game walks off instead, transition 100). Let go
// before the turn has finished, it stands (mode 1) or sends its exit transition on. Else the look at follows, and
// unless the turn is done (body turn done flag) the desired yaw is the stick's. Already facing (within 20 degrees at
// mode 1, or three times the tolerance) it moves out (5); a stick swung to the other side stops the turn; a new turn
// picks its direction and its slowdown by how far it has to go (mlMap of the angle from [20, 60] degrees), and moves
// into the turn as the anim step does.
void entityStatePinataTurn_meGenerateTurn(entityStatePinataTurnInst_s* state, pad::padInfo_s* pad) {
  ml::mlRot_s rotation;
  actor::actorBodyInst_s* const body = state->state.body;
  const uint32_t mateMiniGame = BodyFlag(EntityPinataBodyOf(body), kFlagMateMiniGame);
  avatar::avatarInst_s* const actor = body->actor;
  const float* const sticks = pad::padInfoGetCurrentFrameSticks(pad);
  float x;
  float y;
  if (mateMiniGame == 0) {
    const float mainX = sticks[kStickMain];
    const float mainY = sticks[kStickMain + 1];
    if (mainX * mainX + mainY * mainY > kStickDeadZoneSquared) {
      state->exitStateTransition = kTransitionStrafe;
      *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) | kTurnDoneBit);
      entityStatePinataTurn_meSetMode(state, kModeOutOf);
      return;
    }
    x = sticks[kStickTurn];
    y = sticks[kStickTurn + 1];
  } else {
    x = sticks[kStickMain];
    y = sticks[kStickMain + 1];
  }
  const int32_t mode = state->mode;
  if (mode < kModeOutOf && x * x + y * y < kStickDeadZoneSquared) {
    if (mode == kModeStand) {
      return;
    }
    const uint32_t exit = state->exitStateTransition;
    if (exit != 0) {
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), exit);
      return;
    }
    state->mode = kModeStand;
    state->direction = 0;
    actor::actorBodyAnimSetAnimSafe(body, kNameStand1);
    ClearHeadLookAt(body);
    return;
  }
  entityStatePinataTurn_meSetLookAt(state, actor);
  if (mateMiniGame == 0 && (*TurnFlags(body) & kTurnDoneBit) != 0) {
    return;
  }
  float yaw = 0.0f;
  if (x != 0.0f || y != 0.0f) {
    yaw = math::mathATan2(y, x);
  }
  avatar::avatarRotGetPYR(actor, &rotation);
  const float facing = rotation.y;
  const int32_t currentMode = state->mode;
  state->desiredYaw = yaw;
  // mlAngleSub, inlined: the pinata's yaw less the stick's, taken into (-pi, pi].
  const float offset = ml::angle::ModPI(facing - yaw);
  const float distance = std::fabs(offset);
  if (currentMode == kModeStand && distance < kQuickTurnAngle) {
    *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) | kTurnDoneBit);
    if (mateMiniGame == 0) {
      return;
    }
    state->exitStateTransition = kTransitionStand;
    state->slowdown = state->defaultSlowdown;
    entityStatePinataTurn_meSetMode(state, kModeOutOf);
    return;
  }
  if (distance < state->turnToleranceRads * kToleranceScale) {
    *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) | kTurnDoneBit);
    entityStatePinataTurn_meSetMode(state, kModeOutOf);
    return;
  }
  const int32_t wanted = offset < 0.0f ? kDirectionLeft : kDirectionRight;
  const int32_t direction = state->direction;
  if ((direction == kDirectionLeft && wanted == kDirectionRight) || (direction == kDirectionRight && wanted == kDirectionLeft)) {
    state->exitStateTransition = kTransitionStand;
    *TurnFlags(body) = static_cast<uint8_t>(*TurnFlags(body) | kTurnDoneBit);
    actor::actorBodyRotationSetWantedYaw(body, state->desiredYaw);
    entityStatePinataTurn_meSetMode(state, kModeOutOf);
    return;
  }
  if (direction != 0) {
    return;
  }
  state->direction = wanted;
  if (mateMiniGame != 0) {
    state->defaultSlowdown = ml::mlMap(distance, kQuickTurnAngle, kSlowdownAngle, kMateSlowdownTurn, 1.0f);
  } else {
    const float scale = ml::mlMap(distance, kQuickTurnAngle, kSlowdownAngle, kSlowdownTurn, 1.0f);
    state->slowdown = scale * state->defaultSlowdown;
  }
  // The anim step's start of a turn, inlined (entityStatePinataTurn_meUpdateAnimation, modes 1 and 4), on the mode read
  // before the slowdown.
  actor::actorBodyInst_s* const stateBody = state->state.body;
  const uint32_t bodyMateMiniGame = BodyFlag(EntityPinataBodyOf(stateBody), kFlagMateMiniGame);
  if (currentMode == kModeInto) {
    return;
  }
  const uint32_t exit = state->exitStateTransition;
  if (exit != 0) {
    pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(stateBody), exit);
    return;
  }
  state->mode = kModeInto;
  if (bodyMateMiniGame != 0 || state->playMateMinigameTurnAnims != 0) {
    entityStatePinataTurn_meSetMode(state, kModeTurning);
    return;
  }
  *TurnFlags(stateBody) = static_cast<uint8_t>(*TurnFlags(stateBody) & 0xFE);
  const int32_t turnDirection = state->direction;
  if (turnDirection == kDirectionLeft || turnDirection == kDirectionRight) {
    if (!SetAnimSafe(stateBody, IntoAnim(turnDirection))) {
      entityStatePinataTurn_meSetMode(state, kModeTurning);
      return;
    }
    entityStatePinataTurn_meSetAnimationSpeed(state, 0);
    return;
  }
  if (turnDirection == 0) {
    entityStatePinataTurn_meSetMode(state, kModeTurning);
  }
}
DETIP_NATIVE(sub_82433CC8, entityStatePinataTurn_meGenerateTurn);

// entityStatePinataTurnInst_Serialise(stream, state): the turn state (176 bytes on the guest): its exit transition,
// mode, direction and wanted yaw, its look at (made again in the body's scene on a read: a read stream or its stub finds
// the look at's node and makes a blank look at for it; a write saves the look at there is), the stand transition, the
// turn tolerance, rate and slowdowns, and whether it plays the mate mini game's turn animations. Returns 1.
int32_t entityStatePinataTurnInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataTurnInst_s* state) {
  app::appScene_s* const scene = state->state.body->actor->scene;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStatePinataTurnInst_s)));
  serialise::RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  serialise::RWIntLeaveSuccess(stream, &state->mode, "mode");
  serialise::RWIntLeaveSuccess(stream, &state->direction, "direction");
  serialise::RWFloat(stream, &state->desiredYaw, "desiredYaw");
  const uint32_t type = stream->streamType;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* const node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeSceneLookAt, kNameLookAt, 1);
    if (node != nullptr) {
      scene::sceneLookAt_s* const lookAt = scene::sceneLookAtInsertBlank(app::appSceneGetLookAts(scene));
      serialise::serialiseStreamReadBeginStructureX2(stream, node, lookAt, kNameLookAt, kNodeSceneLookAt);
      state->lookAt = lookAt;
      scene::sceneLookAt_Serialise(stream, lookAt);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
  } else {
    scene::sceneLookAt_s* const lookAt = state->lookAt;
    if (lookAt != nullptr) {
      serialise::serialiseStreamWriteBeginStructureX(stream, lookAt, kNameLookAt, kNodeSceneLookAt, 1);
      scene::sceneLookAt_Serialise(stream, lookAt);
      serialise::serialiseStreamRW_EndStructureX2(stream);
    }
  }
  serialise::RWStructure(stream, &state->standTransition, "standTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  serialise::RWFloat(stream, &state->turnToleranceRads, "turnToleranceRads");
  serialise::RWFloat(stream, &state->turnRate, "turnRate");
  serialise::RWFloat(stream, &state->slowdown, "slowdown");
  serialise::RWFloat(stream, &state->defaultSlowdown, "defaultSlowdown");
  serialise::RWBool(stream, &state->playMateMinigameTurnAnims, "playMateMinigameTurnAnims");
  return 1;
}
DETIP_NATIVE(sub_824348F0, entityStatePinataTurnInst_Serialise);

// The turn state's instance serialiser under its class node type (10096). Native only, unmarked: the guest's table of
// them is constant data. Runs once before a native load.
void entityStatePinataTurnSerialiseInstall() {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityStatePinataTurn)), serialise::SerialiseFuncOf<entityStatePinataTurnInst_s, entityStatePinataTurnInst_Serialise>);
}

}  // namespace detip::native::entity
