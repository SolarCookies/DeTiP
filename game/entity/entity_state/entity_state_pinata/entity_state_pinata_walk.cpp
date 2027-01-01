// entity_state_pinata_walk, native: the walk state: a pinata walks or runs where its pad steers it (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk.cpp).

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_support.h"
#include "game/anim/anim.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_walk_pending.h"
#include "game/entity/entity_support.h"
#include "game/ml/ml_angle.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_actor.h"
#include "lib/anim/anim.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

namespace {

using ml::fpu::Select;

// The walk's modes (entityStatePinataWalk_meSetMode).
constexpr int32_t kModeStart = 1;
constexpr int32_t kModeIntoA = 2;
constexpr int32_t kModeIntoB = 3;
constexpr int32_t kModeWalking = 4;
constexpr int32_t kModeChangingAnim = 5;
constexpr int32_t kModeAfterChange = 6;
constexpr int32_t kModeOutA = 7;
constexpr int32_t kModeOutB = 8;
constexpr int32_t kModeOut = 9;

// statsActorMovementStyle_e: the walk (its anims are anims[2]) and the run (anims[3]).
constexpr uint32_t kStyleWalk = 2;
constexpr uint32_t kStyleRun = 3;

// statsActorMovementType_e 2: the swimming walk.
constexpr int32_t kMovementSwim = 2;

// The pinata body's flag bytes the walk sets and tests.
constexpr uint32_t kFlagMoving = 63;       // set while the pinata walks, strafes or tiptoes
constexpr uint32_t kFlagForceExit = 98;    // set, the walk takes transition 51
constexpr uint32_t kFlagMateMiniGame = 112;  // the body is in the mate mini game, whose anims are prefixed

// actorBodyFlag 59, the walk's: bit 3 of the eighth flag byte; actorBodyFlag 64 (pushed off): bit 0 of the ninth.
constexpr uint32_t kWalkFlagByte = 7;
constexpr uint8_t kWalkFlagBit = 0x08;
constexpr uint32_t kFlag64Byte = 8;
constexpr uint8_t kFlag64Bit = 0x01;

// The actor's sound channel the state's looping sound plays on (avatarInst_s +0x508).
constexpr uint32_t kLoopSfxChannel = 4;

// The objInst_s dirty flag the walk sets on its actor every frame (objNetSyncInst_s.actualDirtyFlags).
constexpr uint32_t kDirtyWalking = 0x2000;

// The juice's movement flags (pinatajuiceInst_s runtime.hasFlagsTo): bit 1 for a pinata that may fly.
constexpr uint32_t kJuiceFlagCanFly = 0x2;

// The mate mini game's pinata: tag 25, played by the player at times, whose juice's owner is 14. It has no move into
// or out of anims.
constexpr int32_t kTagMateMiniGame = 25;
constexpr int32_t kOwnerMateMiniGame = 14;

// The strategies (actorStrategyId_e) whose pinata charges instead of running (the stage 1 file reads them as leaders).
constexpr int32_t kStrategyCharges1 = 1171;
constexpr int32_t kStrategyCharges2 = 1222;

// The anim event (objMsg_e 11) of a leap: its start (phase 0) lets the pinata turn freely.
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint16_t kAnimEventLeap = 64;

// The pinata scene's tick counter the walk's load balance key comes from (scenePinataGetTickCounters +8).
constexpr uint32_t kCounterWalk = 8;
constexpr uint8_t kCounterLast = 127;

// The skeleton's wanted effects while walking (31) and running (16), and the reach of its body turn.
constexpr uint32_t kBodyTurnWalk = 31;
constexpr uint32_t kBodyTurnRun = 16;
constexpr float kBodyTurnReach = 100.0f;  // 8215C72C

constexpr float kSlowdownStep = std::bit_cast<float>(0x3DCCCCCDu);             // 0.1 (8215C720): also the least slowdown factor
constexpr float kSlowdownHalf = 0.5f;                                          // 820CC70C
constexpr float kLookAheadSeconds = 0.5f;                                      // 820CC70C: the probe reaches half a second ahead
constexpr float kStillTolerance = std::bit_cast<float>(0x3A83126Fu);           // 0.001 (8204A4A0)
constexpr uint32_t kProbeHitMask = 6;
constexpr float kCycleEnd = std::bit_cast<float>(0x3F7FF972u);                 // 0.9999 (820CC470)
constexpr float kLeapSlowSpeed = std::bit_cast<float>(0x3F666666u);            // 0.9 (82048198)
constexpr float kLeapMoveScale = std::bit_cast<float>(0x3E4CCCCDu);            // 0.2 (820C92DC)
constexpr float kHalfMoveScale = 0.5f;                                         // 820CC70C
constexpr float kBlendTime = 4.0f;

constexpr uint32_t kPlayModeLoop = 1;  // animGetPlayMode of a looping anim

constexpr uint32_t kTransitionFly = 32;
constexpr uint32_t kTransitionForced = 51;
constexpr uint32_t kTransitionPath1 = 63;
constexpr uint32_t kTransitionPath2 = 64;
constexpr uint32_t kTransitionPushed = 96;
constexpr uint32_t kTransitionStand = 98;
constexpr uint32_t kTransitionStandQuick = 99;
constexpr uint32_t kTransitionTiptoe = 111;
constexpr uint32_t kTransitionTurn = 113;
constexpr uint32_t kTransitionWalk = 117;
constexpr uint32_t kTransitionNotTaken = 125;  // the answer to a transition the state does not take

constexpr uint32_t kButtonPushed = 20481;
constexpr uint32_t kButtonTiptoe = 4352;
constexpr uint32_t kButtonTurn = 16384;
constexpr uint32_t kButtonPath1 = 32774;
constexpr uint32_t kButtonPath2 = 12289;
constexpr uint32_t kButtonFly = 4096;
constexpr uint32_t kButtonForced = 61704;

// The workspace's walk range (supportPinataActorStateWorkspace_s.controlled).
constexpr uint32_t kStickRangeWalk = 1;

constexpr const char* kNameMoveInto = "moveinto";          // 0x8213396C
constexpr const char* kNameMoveOutOf = "moveoutof";        // 0x82133960
constexpr const char* kNameCharge = "charge";              // 0x8213CD54
constexpr const char* kNameMateMiniGame = "mateminigame";  // 0x821340AC
constexpr const char* kNameWalk = "walk";                  // 0x82123BB4
constexpr const char* kNameInto = "into";                  // 0x8212DA50
constexpr const char* kNameOutOf = "outof";                // 0x8212DA58
constexpr const char* kFormatTwoStrings = "%s%s";          // 0x82111144
constexpr const char* kNameWalkLoop = "walkloop";          // 0x821340BC

// The class node types' base and the transitions' node types (as the guest passes them).
constexpr uint32_t kClassNodeTypeBase = 10000;
constexpr uint32_t kNodeStandTransition = 4294942776u;
constexpr uint32_t kNodeTiptoeTransition = 4294942778u;

// The walk state's table (0x83EDCE88) and whether it is filled (the byte at 0x83EDCF38).
actor::ClassFuncTable<actor::actorStateFunc_s>& WalkFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataWalkInst_s* WalkOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataWalkInst_s*>(inst);
}

entityStatePinataWalkInst_s* WalkOf(actor::actorStateInst_s* state) {
  return reinterpret_cast<entityStatePinataWalkInst_s*>(state);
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

// The body's speed over the ground: the length of its actor's velocity in x and z.
float GroundSpeed(actor::actorBodyInst_s* body) {
  const avatar::avatarInst_s* mover = body->actor;
  return LengthXZ(mover->velocity);
}

// Whether the walk's changing anim has reached the end of its cycle: a looping anim's position past 0.9999, any other
// anim just past that point of its cycle (animCtrlIsJustPassedCycle). False without a mixer or an anim.
bool ChangeAnimDone(avatar::avatarInst_s* actor) {
  anim::animMixer_s* const mixer = actor->_anim.mixer;
  if (mixer == nullptr) {
    return false;
  }
  anim::animCtrl_s* const control = mixer->streamUnits->anCtrl;
  if (anim::animGetPlayMode(&control->state.header) == kPlayModeLoop) {
    const float position = anim::animGetPosition(&control->state.header);
    return position > kCycleEnd;
  }
  anim::animCtrl_s* const current = mixer->streamUnits->anCtrl;
  if (current == nullptr) {
    return false;
  }
  return anim::animCtrlIsJustPassedCycle(current, kCycleEnd) != 0;
}

// Whether the actor is the mate mini game's pinata, which skips its move into and out of anims.
bool SkipsMoveAnims(avatar::avatarInst_s* actor) {
  if (actor->_pinata.tag != kTagMateMiniGame || actor::ActorOf(actor)->playerControlledSometimes == 0) {
    return false;
  }
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(actor);
  return juice != nullptr && juice->owner == kOwnerMateMiniGame;
}

// The body's anim table entry of `name` played (actorBodyAnimGetAnimTableEntry, actorBodyAnimSetAnimFromTableEntry),
// unless the actor skips its move anims or the body has none of that name: whether it was.
bool PlayMoveAnim(actor::actorBodyInst_s* body, const char* name) {
  if (SkipsMoveAnims(body->actor)) {
    return false;
  }
  const anim::animTableEntry_s* entry = actor::actorBodyAnimGetAnimTableEntry(body, name);
  if (entry == nullptr) {
    return false;
  }
  actor::actorBodyAnimSetAnimFromTableEntry(body, entry);
  return true;
}

void CopyName(char* to, const char* from) {
  libcmt::strncpy_s(to, kWalkAnimNameSize, from, kWalkAnimNameSize - 1);
}

void AppendName(char* to, const char* from) {
  libcmt::strncat_s(to, kWalkAnimNameSize, from, kWalkAnimNameSize - 1);
}

const anim::animTableEntry_s* AnimEntry(actor::actorBodyInst_s* body, const char* name) {
  return actor::actorBodyAnimGetAnimTableEntry(body, name);
}

// The anim table entry of `base` followed by `suffix` ("%s%s" into `scratch`).
const anim::animTableEntry_s* SuffixedAnimEntry(actor::actorBodyInst_s* body, char* scratch, const char* base, const char* suffix) {
  libcmt::sprintf_s(scratch, kWalkAnimNameSize, kFormatTwoStrings, base, suffix);
  return AnimEntry(body, scratch);
}

// The state's looping sound started; support hands back the request as a signed handle, which the state keeps in its
// playing word.
uint32_t StartLoopingSound(avatar::avatarInst_s* actor, const char* name) {
  int32_t request = 0;
  support::supportPinataActorStateSfxStartLoopingSound(actor, name, &request);
  return static_cast<uint32_t>(request);
}

}  // namespace

// entityStatePinataWalk_meGetSize(sizeInfo): the sizes of a walk state and of its parameters (248 and 424 bytes on the
// guest).
void entityStatePinataWalk_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataWalkInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataWalkParams_s);
}
DETIP_NATIVE(sub_82434CF0, entityStatePinataWalk_meGetSize);

// entityStatePinataWalkClassFuncGet(): the walk state's function table, filled on the first call: the actor state's
// (actorStateClassFuncInit), with its own slots. (The original's first call hands back what the base init leaves in r3;
// natively it is the table.)
obj::objFunc_s* entityStatePinataWalkClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = WalkFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* const funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataWalk_meGetSize;
    funcs->obj.constructor = entityStatePinataWalk_meInstConstruct;
    funcs->obj.destructor = entityStatePinataWalk_meInstDestruct;
    funcs->obj.message = entityStatePinataWalk_meInstMessage;
    funcs->preAnim = entityStatePinataWalk_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_82434D08, entityStatePinataWalkClassFuncGet);

// entityStatePinataWalk_meInstDestruct(state): the body's move acceleration and rotation blend values popped (inlined),
// its default turning circle back, the walk's looping sound stopped (supportPinataActorStateSfxStopLoopingSound,
// inlined; the original tests the flag's address, never null), the moving flag and body flag 59 cleared.
void entityStatePinataWalk_meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataWalkInst_s* const state = WalkOf(inst);
  actor::actorBodyInst_s* const body = state->state.body;
  PopMoveAcceleration(body);
  avatar::avatarInst_s* const actor = body->actor;
  --body->_rotation.blend.index;
  entityBodyPinataSetDefaultTurningCircleRadius(EntityPinataBodyOf(body));
  scene::sceneSfxUnitRelease(app::appSceneGetSfx(actor->scene), &actor->_sfx.channelData[kLoopSfxChannel].sfxUnit);
  state->playingSfx = 0;
  BodyFlag(EntityPinataBodyOf(body), kFlagMoving) = 0;
  uint8_t* const flags = body->_flag.bitArray.base;
  flags[kWalkFlagByte] = static_cast<uint8_t>(flags[kWalkFlagByte] & ~kWalkFlagBit);
}
DETIP_NATIVE(sub_82435480, entityStatePinataWalk_meInstDestruct);

// entityStatePinataWalk_meProcessTransitionMsg(state, msg): the buttons that take a transition from the walk (the
// message's value): fly, tiptoe and turn their own; the path queries (63, 64) the node's; a walk is not taken (125,
// none) while walking; any other the stand transition's buttons. Split off the message handler in retail (0x82435D78).
void entityStatePinataWalk_meProcessTransitionMsg(actor::actorStateInst_s* baseState, obj::objMsg_s* msg) {
  entityStatePinataWalkInst_s* const state = WalkOf(baseState);
  auto* const transition = actor::AsMsg<entityMsgStateTransition_s>(msg);
  switch (transition->transition) {
    case kTransitionFly:
      transition->value = static_cast<int32_t>(kButtonFly);
      return;
    case kTransitionPath1:
    case kTransitionPath2:
      support::supportPinataActorStatePathProcessGetButtonsMsg(baseState, msg, 0);
      return;
    case kTransitionTiptoe:
      transition->value = static_cast<int32_t>(kButtonTiptoe);
      return;
    case kTransitionTurn:
      transition->value = static_cast<int32_t>(kButtonTurn);
      return;
    case kTransitionWalk:
      transition->value = 0;
      transition->transition = kTransitionNotTaken;
      return;
    default:
      transition->value = static_cast<int32_t>(state->standTransition.buttonState);
      return;
  }
}
DETIP_NATIVE(sub_82435D78, entityStatePinataWalk_meProcessTransitionMsg);

// entityStatePinataWalk_meInstMessage(state, msg): the leap anim event (id 64) sets the body's rotation blend values
// (at its start, phase 0, a half turn rate and the pinata leaping; else twice the state's turn rate); the transition
// message goes to the walk state's transition code (not decompiled).
uint32_t entityStatePinataWalk_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataWalkInst_s* const state = WalkOf(inst);
  const uint32_t id = msg->id;
  actor::actorBodyInst_s* const body = state->state.body;
  if (id == kMsgAnimEvent) {
    const auto* const event = actor::AsMsg<actor::actorAnimEventMsg_s>(msg);
    if (event->event->eventId != kAnimEventLeap) {
      return 0;
    }
    if (event->phase == 0) {
      state->isLeaping = 1;
      actor::actorBodyRotationSetBlendValues(body, 0.0f, ml::kPi, kBlendTime);
      return 0;
    }
    state->isLeaping = 0;
    actor::actorBodyRotationSetBlendValues(body, 0.0f, state->turnRate * 2.0f, kBlendTime);
  } else if (id == kMsgStateTransition) {
    entityStatePinataWalk_meProcessTransitionMsg(&state->state, msg);
  }
  return 0;
}
DETIP_NATIVE(sub_824359C8, entityStatePinataWalk_meInstMessage);

// entityStatePinataWalk_meUpdateState(state, pad): before the walk's out of modes, the workspace picks its exit
// transition (the inlined and shared checks in the original's order: stand 98, turn 113, 96 for a pushed off body or
// buttons 20481, 117 when the workspace's walk flag and the walk type 2 disagree, path 63, 64, fly 32 when the actor
// may, tiptoe 111, and 51 for body flag 98 or buttons 61704); a transition leaves through mode 5.
void entityStatePinataWalk_meUpdateState(entityStatePinataWalkInst_s* state, pad::padInfo_s* pad) {
  supportPinataActorStateWorkspace_s workspace;
  if (state->mode >= kModeChangingAnim) {
    return;
  }
  actor::actorBodyInst_s* const body = state->state.body;
  support::supportPinataActorStateGetWorkspace(body, pad, &workspace);
  uint32_t transition;
  if (support::supportPinataActorStateCheckForStand(&state->state, &workspace, &state->standTransition) != 0) {
    transition = kTransitionStand;
  } else if (support::supportPinataActorStateCheckForTurn(&state->state, &workspace) != 0) {
    transition = kTransitionTurn;
  } else {
    const uint32_t walkFlag = workspace.controlled;
    const uint32_t buttons = workspace.buttons;
    const bool pushed = (state->state.body->_flag.bitArray.base[kFlag64Byte] & kFlag64Bit) != 0;
    if (walkFlag != kStickRangeWalk && (pushed || buttons == kButtonPushed)) {
      transition = kTransitionPushed;
    } else if ((walkFlag == kStickRangeWalk) != (state->movementType == static_cast<uint32_t>(kMovementSwim))) {
      transition = kTransitionWalk;
    } else if (buttons == kButtonPath1) {
      transition = kTransitionPath1;
    } else if (buttons == kButtonPath2) {
      transition = kTransitionPath2;
    } else if ((pinatajuice::JuiceOf(state->state.body->actor)->runtime.hasFlagsTo & kJuiceFlagCanFly) != 0 && buttons == kButtonFly) {
      transition = kTransitionFly;
    } else if (support::supportPinataActorStateCheckForTiptoe(&state->state, &workspace, &state->tiptoeTransition) != 0) {
      transition = kTransitionTiptoe;
    } else if (BodyFlag(EntityPinataBodyOf(state->state.body.get()), kFlagForceExit) != 0 || workspace.buttons == kButtonForced) {
      transition = kTransitionForced;
    } else {
      return;
    }
  }
  state->exitStateTransition = transition;
  entityStatePinataWalk_meSetMode(state, body, kModeChangingAnim);
}
DETIP_NATIVE(sub_82435A50, entityStatePinataWalk_meUpdateState);

// entityStatePinataWalk_meUpdateCurrentAnimation(state, body, speed): the walk anim for the body's urgency and the
// speed (the change anim countdown, avatarTimerCountDownNoStop inlined, lets the plain walk be chosen once it runs out
// and the pinata is not leaping), its max speed scaled by the slowdown factor; a new anim restarts the countdown, moves
// to mode 5 and, when neither anim has its own into or out of data and the stats keep no walk cycle, marks the actor's
// anim to keep its cycle; the same anim keeps its cycle time over the anim's speed and sets the body's turning circle.
void entityStatePinataWalk_meUpdateCurrentAnimation(entityStatePinataWalkInst_s* state, actor::actorBodyInst_s* body, float speed) {
  float animSpeed;
  avatar::avatarInst_s* const actor = body->actor;
  state->changeAnimTimer -= actor->_timer.secs;
  uint32_t plainWalk = state->changeAnimTimer <= 0.0f ? 1u : 0u;
  if (state->isLeaping != 0) {
    plainWalk = 0;
  }
  support::supportPinataActorStateMovementGetAnimationFromUrgency(body, actor, state->movementType, state->currentAnimStyle, plainWalk, &state->wantedAnimStyle, &animSpeed, &state->maxSpeed, EntityPinataBodyOf(body)->urgency, speed);
  state->maxSpeed *= state->slowdownFactor;
  const uint32_t current = state->wantedAnimStyle;
  const uint32_t previous = state->currentAnimStyle;
  if (current != previous) {
    state->changeAnimTimer = 1.0f;
    if (state->anims[current][kWalkAnimInto] == nullptr && state->anims[previous][kWalkAnimOutOf] == nullptr) {
      const stats::statsActorCommon_s* const stats = ActorStats(actor);
      if (stats->movement.db.walk.resetCycle == 0) {
        body->actor->_anim.forceKeepCycle = 1;
      }
    }
    entityStatePinataWalk_meSetMode(state, body, kModeChangingAnim);
    return;
  }
  const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(actor);
  anim::animMixer_s* const mixer = actor->_anim.mixer;
  const float time = cycle / animSpeed;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0, time);
  }
  entityBodyPinataUpdateTurningCircleRadius(EntityPinataBodyOf(body), state->movementType, state->currentAnimStyle, kStyleWalk, animSpeed);
}
DETIP_NATIVE(sub_82435BF0, entityStatePinataWalk_meUpdateCurrentAnimation);

// entityStatePinataWalkInst_Serialise(stream, state): a walk state (248 bytes on the guest): exitStateTransition,
// isLeaping, movementType, currentAnimStyle, wantedAnimStyle, playingSfx, moveUsingCurrentYaw, changeAnimTimer,
// maxSpeed, turnRate, slowdownFactor, mode, requiredState, standTransition, tiptoeTransition.
int32_t entityStatePinataWalkInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataWalkInst_s* state) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStatePinataWalkInst_s)));
  serialise::RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  serialise::RWBool(stream, &state->isLeaping, "isLeaping");
  serialise::RWIntLeaveSuccess(stream, &state->movementType, "movementType");
  serialise::RWIntLeaveSuccess(stream, &state->currentAnimStyle, "currentAnimStyle");
  serialise::RWIntLeaveSuccess(stream, &state->wantedAnimStyle, "wantedAnimStyle");
  serialise::RWBool(stream, &state->playingSfx, "playingSfx");
  serialise::RWBool(stream, &state->moveUsingCurrentYaw, "moveUsingCurrentYaw");
  serialise::RWFloat(stream, &state->changeAnimTimer, "changeAnimTimer");
  serialise::RWFloat(stream, &state->maxSpeed, "maxSpeed");
  serialise::RWFloat(stream, &state->turnRate, "turnRate");
  serialise::RWFloat(stream, &state->slowdownFactor, "slowdownFactor");
  serialise::RWIntLeaveSuccess(stream, &state->mode, "mode");
  serialise::RWInt(stream, &state->requiredState, "requiredState");
  serialise::RWStructure(stream, &state->standTransition, "standTransition", kNodeStandTransition, 1, support::supportPinataActorStateStand_Serialise);
  serialise::RWStructure(stream, &state->tiptoeTransition, "tiptoeTransition", kNodeTiptoeTransition, 1, support::supportPinataActorStateTiptoe_Serialise);
  return 1;
}
DETIP_NATIVE(sub_824361F0, entityStatePinataWalkInst_Serialise);

// entityStatePinataWalk_meCarrotOnAStickTest(state, actor): the walk's slowdown factor for a pinata led along (the
// carrot on a stick). A probe from the pinata half a second ahead at its speed along its yaw is tested against the
// scene (the pinata itself left out); when it hits something the factor halves, else it grows by 0.1, kept within
// [0.1, 1]. A pinata that is not moving does not probe and speeds up.
void entityStatePinataWalk_meCarrotOnAStickTest(entityStatePinataWalkInst_s* state, avatar::avatarInst_s* actor) {
  ml::mlVec position;
  ml::mlRot_s rotation;
  const avatar::avatarInst_s* const mover = actor::ActorOf(actor)->body->actor;
  const float velocityX = mover->velocity.x;
  const float speedSquared = velocityX * velocityX + mover->velocity.z * mover->velocity.z;
  avatar::avatarPosGet(actor, &position);
  avatar::avatarRotGetPYR(actor, &rotation);
  const float yaw = rotation.y;
  ml::mlVec forward{};
  ml::mlVecMeAddYawDist(&forward, yaw, 1.0f);
  const float reach = std::sqrt(speedSquared) * kLookAheadSeconds;
  const ml::mlVec movedProbe = position + forward * reach;
  ml::mlVec probe = movedProbe;
  ml::mlVec step = movedProbe - position;
  static constexpr ml::mlVec kOrigin{0.0f, 0.0f, 0.0f};  // mlVecConstOrigin (0x820EB760)
  bool blocked = false;
  if (!ml::mlVecIsNearlyEqual(&step, &kOrigin, kStillTolerance)) {
    scene::sceneObjHitWorkspace_s* const hits = scene::sceneObjHitLock(app::appSceneGetObjHits(actor->scene));
    *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(scene::sceneObjHitWorkspaceGetIgnoreList(hits))) = actor;
    blocked = scene::sceneObjHitTestMovingPointVol(hits, &position, &probe, kProbeHitMask) != 0;
    scene::sceneObjHitUnlock(hits);
  }
  // Frame rate fix (stage 1's): the original halves the factor or adds 0.1 to it each frame, so above 30 fps a led
  // pinata slowed down and picked up again faster. Both are taken per console frame over the frame's seconds instead.
  const bool timed = frame_rate::Enabled();
  const float frames = timed ? frame_rate::ConsoleFrames(frame_rate::FrameSeconds()) : 1.0f;
  const float factor = state->slowdownFactor;
  float next;
  if (blocked) {
    next = factor * (timed ? frame_rate::KeepOver(kSlowdownHalf, frame_rate::FrameSeconds()) : kSlowdownHalf);
  } else {
    next = factor + (timed ? kSlowdownStep * frames : kSlowdownStep);
  }
  state->slowdownFactor = next;
  state->slowdownFactor = std::min(std::max(kSlowdownStep, next), 1.0f);
}
DETIP_NATIVE(sub_824366A8, entityStatePinataWalk_meCarrotOnAStickTest);

// entityStatePinataWalk_meUpdateAnimation(state, actor, body): the walk's anim by its mode. Starting, the anim for the
// body's ground speed is picked and the walk goes into its first into mode; each into, after change and out mode moves
// on once its anim stream ends (to the next into mode, walking, and out); walking keeps the anim matched to the speed;
// a changed anim, once its cycle ends, goes on to mode 6 unless the pinata is leaping.
void entityStatePinataWalk_meUpdateAnimation(entityStatePinataWalkInst_s* state, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body) {
  switch (state->mode) {
    case kModeStart:
      entityStatePinataWalk_meUpdateCurrentAnimation(state, body, GroundSpeed(body));
      entityStatePinataWalk_meSetMode(state, body, kModeIntoA);
      return;
    case kModeIntoA:
    case kModeAfterChange:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataWalk_meSetMode(state, body, kModeIntoB);
      }
      return;
    case kModeIntoB:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataWalk_meSetMode(state, body, kModeWalking);
      }
      return;
    case kModeWalking:
      entityStatePinataWalk_meUpdateCurrentAnimation(state, body, GroundSpeed(body));
      return;
    case kModeChangingAnim:
      if (ChangeAnimDone(actor) && state->isLeaping == 0) {
        entityStatePinataWalk_meSetMode(state, body, kModeAfterChange);
      }
      return;
    case kModeOutA:
    case kModeOutB:
      if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
        entityStatePinataWalk_meSetMode(state, body, kModeOut);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824357F8, entityStatePinataWalk_meUpdateAnimation);

// entityStatePinataWalk_meSetMode(state, body, mode): the walk moves to `mode` and plays its anim, falling through the
// modes that have none: 2 moving into the walk (moveinto), 3 picking the anim of the wanted style (its into anim, else
// straight to 4) or, with an exit transition, leaving through 7; 4 the style's moving anim; 5 a changed anim (the exit
// transition sent on, back to 3 unless the style has an out of anim or the pinata is leaping); 6 the style's out of
// anim, else 3; 7 the exit transition sent on, then 8; 8 moving out of the walk (moveoutof, from modes 3 to 7 or above
// 9); 9 the walk's next state picked from the exit transition.
void entityStatePinataWalk_meSetMode(entityStatePinataWalkInst_s* state, actor::actorBodyInst_s* body, int32_t mode) {
  for (int32_t next = mode;;) {
    const uint32_t previous = static_cast<uint32_t>(state->mode);
    state->mode = next;
    if (static_cast<uint32_t>(next) - 2u > 7u) {
      return;
    }
    const uint32_t style = state->currentAnimStyle;
    switch (next) {
      case kModeIntoA:
        if (PlayMoveAnim(body, kNameMoveInto)) {
          return;
        }
        next = kModeIntoB;
        break;
      case kModeIntoB: {
        if (state->exitStateTransition != 0) {
          next = kModeOutA;
          break;
        }
        const uint32_t wanted = state->wantedAnimStyle;
        state->currentAnimStyle = wanted;
        const anim::animTableEntry_s* const into = state->anims[wanted][kWalkAnimInto];
        if (into != nullptr) {
          actor::actorBodyAnimSetAnimFromTableEntry(body, into);
          return;
        }
        next = kModeWalking;
        break;
      }
      case kModeWalking:
        actor::actorBodyAnimSetAnimFromTableEntry(body, state->anims[style][kWalkAnimMove]);
        return;
      case kModeChangingAnim:
        if (state->exitStateTransition != 0) {
          pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
        }
        if (state->anims[state->currentAnimStyle][kWalkAnimOutOf] != nullptr || state->isLeaping != 0) {
          return;
        }
        next = kModeIntoB;
        break;
      case kModeAfterChange: {
        const anim::animTableEntry_s* const outOf = state->anims[style][kWalkAnimOutOf];
        if (outOf != nullptr) {
          actor::actorBodyAnimSetAnimFromTableEntry(body, outOf);
          return;
        }
        next = kModeIntoB;
        break;
      }
      case kModeOutA:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
        next = kModeOutB;
        break;
      case kModeOutB:
        if ((previous > 9u || (previous >= 3u && previous <= 7u)) && PlayMoveAnim(body, kNameMoveOutOf)) {
          return;
        }
        next = kModeOut;
        break;
      default:  // kModeOut
        state->state.wantedStateId = entityStatePinataWalk_meGetStateFromTransition(state, state->exitStateTransition);
        return;
    }
  }
}
DETIP_NATIVE(sub_82434D90, entityStatePinataWalk_meSetMode);

// entityStatePinataWalk_meGetStateFromTransition(state, transition): the state the walk hands over to for its exit
// transition: fixed ones for 32, 51, 96, 111 and 113, the path state of the body's path for 63 and 64 (106 without
// one), a swimming or a land state for 98, 99 and 117 by whether the body is under water, and for any other the stand
// state (106) on another box or 0 (none) on the box that owns the pinata.
uint32_t entityStatePinataWalk_meGetStateFromTransition(entityStatePinataWalkInst_s* state, uint32_t transition) {
  actor::actorBodyInst_s* const body = state->state.body;
  switch (transition) {
    case kTransitionFly:
      return 51;
    case kTransitionForced:
      return 69;
    case kTransitionPath1:
    case kTransitionPath2: {
      const uint32_t next = support::supportPinataActorStatePathGetStateId(body, transition);
      return next != 0 ? next : 106u;
    }
    case kTransitionPushed:
      return 104;
    case kTransitionStand:
    case kTransitionStandQuick:
      return body->_hit.water.isUnderWater != 0 ? 48u : 106u;
    case kTransitionTiptoe:
      return 118;
    case kTransitionTurn:
      return 120;
    case kTransitionWalk:
      return body->_hit.water.isUnderWater != 0 ? 110u : 123u;
    default:
      return pinataactor::IsLocal(body->actor) ? 0u : 106u;
  }
}
DETIP_NATIVE(sub_82435F48, entityStatePinataWalk_meGetStateFromTransition);

// entityStatePinataWalk_meInstConstruct(state, params, fromStream): the walk's anims looked up by name: its walk and
// run anims from the parameters (in the mate mini game prefixed "mateminigame" first; a pinata whose strategy charges
// runs with "charge"; "walk" when an anim is missing), with "into" and "outof" anims of each. The transitions, movement
// type and the walk's looping sound are set up; a new walk (not one read from a stream) takes its turn rate from the
// stats, turns the body's stick translation on and starts in mode 1. The state takes a load balance key. Returns 1.
int32_t entityStatePinataWalk_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  char runName[kWalkAnimNameSize];
  char walkName[kWalkAnimNameSize];
  char scratch[kWalkAnimNameSize];
  entityStatePinataWalkInst_s* const state = WalkOf(inst);
  const auto* const params = reinterpret_cast<const entityStatePinataWalkParams_s*>(objParams);
  actor::actorBodyInst_s* const body = state->state.body;
  avatar::avatarInst_s* const actor = body->actor;
  const uint32_t mateMiniGame = BodyFlag(ActorEntityBody(actor), kFlagMateMiniGame);
  state->state.netSyncCharacteristics |= 1u;
  state->state.netSyncUnknown_78 |= 2u;
  state->standTransition = params->standTransition;
  state->tiptoeTransition = params->tiptoeTransition;
  if (fromStream == 0) {
    EntityPinataBodyOf(body)->pinataBody._netsync.isStateTransitionSet = 0;
  }
  Ptr<const anim::animTableEntry_s>* const walkAnim = state->anims[kStyleWalk];
  Ptr<const anim::animTableEntry_s>* const runAnim = state->anims[kStyleRun];
  Ptr<const anim::animTableEntry_s>& walkMove = walkAnim[kWalkAnimMove];
  Ptr<const anim::animTableEntry_s>& runMove = runAnim[kWalkAnimMove];
  if (mateMiniGame == 0) {
    CopyName(walkName, params->walkAnim);
    CopyName(runName, params->runAnim);
    const actor::actorStrategyInst_s* const strategy = actor::ActorOf(actor)->strategy;
    if (strategy != nullptr && live::liveSessionInstIsClient(0) == 0) {
      const int32_t strategyId = static_cast<int32_t>(strategy->strategyId);
      if (strategyId == kStrategyCharges1 || strategyId == kStrategyCharges2) {
        CopyName(runName, kNameCharge);
      }
    }
    walkMove = AnimEntry(body, walkName);
    runMove = AnimEntry(body, runName);
  } else {
    CopyName(walkName, kNameMateMiniGame);
    CopyName(runName, kNameMateMiniGame);
    AppendName(walkName, params->walkAnim);
    AppendName(runName, params->runAnim);
    walkMove = AnimEntry(body, walkName);
    if (walkMove == nullptr) {
      CopyName(walkName, params->walkAnim);
      walkMove = AnimEntry(body, walkName);
    }
    runMove = AnimEntry(body, runName);
    if (runMove == nullptr) {
      CopyName(runName, params->runAnim);
      runMove = AnimEntry(body, runName);
    }
  }
  if (walkMove == nullptr) {
    CopyName(walkName, kNameWalk);
    walkMove = AnimEntry(body, walkName);
  }
  if (runMove == nullptr) {
    CopyName(runName, kNameWalk);
    runMove = AnimEntry(body, runName);
  }
  if (static_cast<int32_t>(params->movementType) == kMovementSwim && walkMove == nullptr) {
    walkMove = AnimEntry(body, kNameWalk);
  }
  walkAnim[kWalkAnimInto] = SuffixedAnimEntry(body, scratch, walkName, kNameInto);
  runAnim[kWalkAnimInto] = SuffixedAnimEntry(body, scratch, runName, kNameInto);
  walkAnim[kWalkAnimOutOf] = SuffixedAnimEntry(body, scratch, walkName, kNameOutOf);
  runAnim[kWalkAnimOutOf] = SuffixedAnimEntry(body, scratch, runName, kNameOutOf);
  const uint32_t movementType = params->movementType;
  state->movementType = movementType;
  state->moveUsingCurrentYaw = params->moveUsingCurrentYaw;
  state->maxSpeed = 0.0f;
  state->currentAnimStyle = kStyleWalk;
  state->wantedAnimStyle = kStyleWalk;
  support::supportPinataActorStateWalkConstruct(actor, body, movementType, static_cast<uint32_t>(fromStream));
  state->playingSfx = StartLoopingSound(actor, kNameWalkLoop);
  if (fromStream == 0) {
    const stats::statsActorCommon_s* const stats = ActorStats(actor);
    state->turnRate = stats::statsActorMovementGetTurnRate(&stats->movement, static_cast<int32_t>(state->movementType), mateMiniGame);
    body->_input.mainStickTranslationMode = 1;
    body->_input.subStickTranslationMode = 1;
    entityStatePinataWalk_meSetMode(state, body, kModeStart);
    BodyFlag(EntityPinataBodyOf(body), kFlagMoving) = 1;
    uint8_t* const flags = body->_flag.bitArray.base;
    flags[kWalkFlagByte] = static_cast<uint8_t>(flags[kWalkFlagByte] | kWalkFlagBit);
  }
  uint8_t* const counters = scene::scenePinataGetTickCounters(app::appSceneGetPinata(actor->scene));
  if (state->loadBalanceKey == 0) {
    state->loadBalanceKey = counters[kCounterWalk];
    const uint8_t next = static_cast<uint8_t>(counters[kCounterWalk] + 1u);
    counters[kCounterWalk] = next;
    if (next > kCounterLast) {
      counters[kCounterWalk] = 1;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82435070, entityStatePinataWalk_meInstConstruct);

// entityStatePinataWalk_meInstPreAnim(state, pad): a frame of the walk. The actor is marked walking, the state's time
// runs on and its exit checks run (meUpdateState); every eighth tick (by its load balance key) a pinata of this box
// outside the mate mini game tests whether it can keep going (meCarrotOnAStickTest), else its slowdown factor is 1. Then
// the anim, and the velocity the walk generates with the yaw it wants: the body faces that yaw (in the mate mini game
// turning at most its turn limit), the move data is scaled (a leaping pinata 0.2, or half its speed when slow, unless
// the yaw is within a quarter turn of where it faces; else 1), while walking the skeleton turns its body towards a point
// 100 ahead, and the body's last move is added to its travelled distances.
void entityStatePinataWalk_meInstPreAnim(actor::actorStateInst_s* baseState, pad::padInfo_s* pad) {
  entityStatePinataWalkInst_s* const state = WalkOf(baseState);
  float wantedYaw;
  float wantedSpeed;
  ml::mlVec turnPoint;
  ml::mlRot_s rotation;
  ml::mlVec position;
  actor::actorBodyInst_s* const body = state->state.body;
  entityBodyPinataInst_s* const pinataBody = EntityPinataBodyOf(body);
  avatar::avatarInst_s* const actor = body->actor;
  const uint32_t mateMiniGame = BodyFlag(pinataBody, kFlagMateMiniGame);
  actor->objectInstance._netsync.actualDirtyFlags |= kDirtyWalking;
  state->state.time += state->state.body->actor->_timer.secs;
  entityStatePinataWalk_meUpdateState(state, pad);
  bool tested = false;
  if (mateMiniGame == 0 && pinataactor::IsLocal(actor)) {
    const uint32_t tick = app::appSceneGetPinataSceneTick(actor->scene);
    if (((tick ^ state->loadBalanceKey) & 7u) == 0) {
      entityStatePinataWalk_meCarrotOnAStickTest(state, actor);
      tested = true;
    }
  }
  if (!tested) {
    state->slowdownFactor = 1.0f;
  }
  entityStatePinataWalk_meUpdateAnimation(state, actor, body);
  const uint32_t moving = support::supportPinataActorStateWalkGenerateVelocity(body, pad, &wantedYaw, &wantedSpeed, state->maxSpeed);
  avatar::avatarRotGetPYR(actor, &rotation);
  const float yaw = wantedYaw;
  const float facing = rotation.y;
  if (mateMiniGame != 0) {
    const float turn = yaw - facing;
    const float limit = pinataBody->playerControlled.walkStateMoveYawTweak * ml::kDegreesToRadians;
    const float clamped = std::min(std::max(-limit, turn), limit);
    body->_move.wantedDirection = {0.0f, clamped + facing, 0.0f};
  }
  body->_rotation.wantedRot = {0.0f, moving == 0 ? facing : yaw, 0.0f};
  float scale = 1.0f;
  bool setScale = true;
  if (mateMiniGame == 0 && state->isLeaping != 0) {
    const float speed = wantedSpeed;
    if (speed < kLeapSlowSpeed) {
      scale = std::max(speed * kHalfMoveScale, kLeapMoveScale);
    } else {
      // mlAngleSub, inlined: the facing less the wanted yaw, taken into (-pi, pi].
      const float difference = ml::angle::ModPI(facing - yaw);
      if (!(difference < -ml::kHalfPi) && difference <= ml::kHalfPi) {
        setScale = false;
      } else {
        scale = kLeapMoveScale;
      }
    }
  }
  if (setScale) {
    support::supportPinataActorMoveSetMoveDataScale(body, scale);
  }
  if (state->mode == kModeWalking) {
    actor->_skeleton.wantedEffectsMask = state->currentAnimStyle == kStyleWalk ? kBodyTurnWalk : kBodyTurnRun;
    turnPoint = {};
    ml::mlVecMeAddYawDist(&turnPoint, yaw, kBodyTurnReach);
    avatar::avatarPosGet(actor, &position);
    turnPoint += position;
    avatar::avatarSkeletonBodyTurnSetPosition(actor, &turnPoint);
  }
  entityBodyPinataInst_s* const actorBody = ActorEntityBody(actor);
  const ml::mlVec& last = actorBody->pinataBody.actorBody._move.deltaLast;
  const float speed = Length(last);
  pinataactor::pinataactorBodyInst_s& travelled = actorBody->pinataBody;
  travelled.distanceTravelled += speed;
  travelled.distanceTravelledSinceLastRomance += speed;
  travelled.distanceTravelledSinceLastFight += speed;
}
DETIP_NATIVE(sub_82435510, entityStatePinataWalk_meInstPreAnim);

// The walk state's instance serialiser under its class node type (10097). Native only, unmarked: the guest's table of
// them is constant data. Runs once before a native load.
void entityStatePinataWalkSerialiseInstall() {
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityStatePinataWalk)), serialise::SerialiseFuncOf<entityStatePinataWalkInst_s, entityStatePinataWalkInst_Serialise>);
}

}  // namespace detip::native::entity
