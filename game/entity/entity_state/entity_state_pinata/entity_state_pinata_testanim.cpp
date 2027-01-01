// entity_state_pinata_testanim, native: the test anim state: a debug state that plays any anim a message asks for.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_testanim.h"

#include <algorithm>
#include <bit>

#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"
#include "game/stats/stats.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataTestAnimInst_s;

// The anim event (objMsg_e 11) of a turn the test anim's anim tags (its event id), and the transitions it answers.
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint16_t kEventTestAnimTurn = 64;
constexpr uint32_t kTransitionUnavailable = 107;
constexpr uint32_t kTransitionSeek = 117;
constexpr uint32_t kStateIdSeekSwim = 110;
constexpr uint32_t kStateIdSeek = 123;

// The object dirty flag the state sets on its actor every frame (objNetSyncInst_s.actualDirtyFlags).
constexpr uint32_t kDirtyTestAnim = 0x2000;

// The pinata body flag that is set in the mate mini game (+0x480).
constexpr uint32_t kFlagMateMiniGame = 112;

constexpr float kMaxMoveAcceleration = std::bit_cast<float>(0x497423FEu);  // 8210AA00, 1000000

// The stick and move scale constants of the wanted rotation.
constexpr float kStickDeadZone = std::bit_cast<float>(0x3D4CCCCDu);  // 820CC434, 0.05
constexpr float kFullPush = std::bit_cast<float>(0x3F666666u);       // 82048198, 0.9
constexpr float kMinMoveScale = std::bit_cast<float>(0x3E4CCCCDu);   // 820C92DC, 0.2
constexpr double kTwoPiDouble = std::bit_cast<double>(0x401921FB60000000ull);  // 821612B0

// meUpdateSettings' tuning.
constexpr float kTurnRateScale = 2.0f;          // 820E6F80
constexpr float kBlendTime = 16.0f;             // 8200843C
constexpr float kFreeTurnBlendTime = 4.0f;      // 8216118C
constexpr float kMoveBlend = 5.0f;              // 820E6E90
constexpr float kAccelerationScale = 20.0f;     // 8215C718
constexpr float kFlyAccelerationScale = 50.0f;  // 820E74EC
constexpr uint32_t kMovementFly = 4;            // statsActorMovementType_e

// The state's function table (0x83EDD0B0) and whether it is filled (the byte at 0x83EDD160).
actor::ClassFuncTable<actor::actorStateFunc_s>& TestAnimFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataTestAnim_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataTestAnimParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityStatePinataTestAnim_meInstDestruct(StateOf<State>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataTestAnim_meInstMessage(StateOf<State>(inst), msg);
  return 0;
}

void PreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataTestAnim_meInstPreAnim(StateOf<State>(state), pad);
}

}  // namespace

// entityStatePinataTestAnim_meGetSize(sizeInfo): the sizes of the state and of its parameters (208 and 216 bytes on
// the guest).
void entityStatePinataTestAnim_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(State);
  sizeInfo->parameters = sizeof(entityStatePinataTestAnimParams_s);
}
DETIP_NATIVE(sub_82431BD0, entityStatePinataTestAnim_meGetSize);

// entityStatePinataTestAnimClassFuncGet(): the state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots. (The guest's first call returns what the base init leaves in r3; the
// table is returned here.)
obj::objFunc_s* entityStatePinataTestAnimClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = TestAnimFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataTestAnim_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->obj.message = Message;
    funcs->preAnim = PreAnim;
  });
}
DETIP_NATIVE(sub_82431BE8, entityStatePinataTestAnimClassFuncGet);

// entityStatePinataTestAnim_meSetMode(state, body, mode): the test anim state moves to a mode: the start plays the anim
// (as the anim mode), the anim mode plays the state's anim from the anim table, done sends the wanted transition and
// sets the wanted state (the stand or the swimming stand for the stand transitions, 110 under water or else 123 for
// the seek; else none on the owning box and the stand on a remote copy).
void entityStatePinataTestAnim_meSetMode(State* state, actor::actorBodyInst_s* body, uint32_t mode) {
  state->mode = mode;
  if (mode == kTestAnimModeStart || mode == kTestAnimModeAnim) {
    if (mode == kTestAnimModeStart) {
      state->mode = kTestAnimModeAnim;
    }
    const anim::animTableEntry_s* entry = actor::actorBodyAnimGetAnimTableEntry(body, state->settings.animLabel);
    state->animEntry = entry;
    if (entry != nullptr) {
      actor::actorBodyAnimSetAnimFromTableEntry(body, entry);
    }
    return;
  }
  if (mode != kTestAnimModeDone) {
    return;
  }
  pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
  const int32_t transition = static_cast<int32_t>(state->exitStateTransition);
  const actor::actorBodyInst_s* stateBody = state->state.body;
  if (transition >= static_cast<int32_t>(kTransitionStand) && transition <= static_cast<int32_t>(kTransitionStandQuick)) {
    state->state.wantedStateId = stateBody->_hit.water.isUnderWater != 0 ? kStateIdSwimStand : kStateIdStand;
  } else if (transition == static_cast<int32_t>(kTransitionSeek)) {
    state->state.wantedStateId = stateBody->_hit.water.isUnderWater != 0 ? kStateIdSeekSwim : kStateIdSeek;
  } else {
    state->state.wantedStateId = IsLocal(stateBody->actor) ? 0u : kStateIdStand;
  }
}
DETIP_NATIVE(sub_82431C70, entityStatePinataTestAnim_meSetMode);

// entityStatePinataTestAnim_meInstConstruct(state, params, fromStream): the state takes its stand transition from the
// parameters; a new one resets the body's net sync state, pushes default rotation blend values and a move acceleration
// of 1 up to 1000000 (actorBodyRotationPushBlendValues and actorBodyMovePushMoveAcceleration, inlined), sets both
// sticks' translation modes and starts the test anim. Always succeeds.
int32_t entityStatePinataTestAnim_meInstConstruct(State* state, const entityStatePinataTestAnimParams_s* params, int32_t fromStream) {
  state->standTransition = params->standTransition;
  actor::actorBodyInst_s* body = state->state.body;
  if (fromStream != 0) {
    return 1;
  }
  NetSyncConstructState(EntityPinataBodyOf(body));
  ++body->_rotation.blend.index;
  actor::actorBodyRotationSetBlendDefaults(body);
  actor::actorBodyMoveAcceleration_s& acceleration = body->_move.acceleration;
  ++acceleration.stackSize;
  acceleration.stacked.accelMax = acceleration.current.accelMax;
  SetBothStickTranslationModes(body, 1);
  acceleration.current.accelMax = kMaxMoveAcceleration;
  const float scale = acceleration.current.accelScale;
  acceleration.current.accelScale = 1.0f;
  acceleration.stacked.accelScale = scale;
  state->mode = kTestAnimModeStart;
  entityStatePinataTestAnim_meSetMode(state, body, kTestAnimModeAnim);
  return 1;
}
DETIP_NATIVE(sub_82431D80, entityStatePinataTestAnim_meInstConstruct);

// entityStatePinataTestAnim_meInstDestruct(state): the body's rotation blend values and move acceleration popped
// (actorBodyRotationPopBlendValues and actorBodyMovePopMoveAcceleration, inlined).
void entityStatePinataTestAnim_meInstDestruct(State* state) {
  actor::actorBodyInst_s* body = state->state.body;
  --body->_rotation.blend.index;
  actor::actorBodyMoveAcceleration_s& acceleration = body->_move.acceleration;
  --acceleration.stackSize;
  acceleration.current = acceleration.stacked;
}
DETIP_NATIVE(sub_82431E50, entityStatePinataTestAnim_meInstDestruct);

// entityStatePinataTestAnim_meInstPreAnim(state, pad): the state's clock (inlined), the actor flagged dirty (0x2000),
// the settings and wanted rotation updated, the stand transition taken when the workspace asks for it, and the test
// anim's stream cycle time divided by the anim speed while it plays.
void entityStatePinataTestAnim_meInstPreAnim(State* state, pad::padInfo_s* pad) {
  actor::actorBodyInst_s* body = state->state.body;
  const float time = state->state.time;
  avatar::avatarInst_s* actor = body->actor;
  state->state.time = TimeStep(actor) + time;
  actor->objectInstance._netsync.actualDirtyFlags |= kDirtyTestAnim;
  entityStatePinataTestAnim_meUpdateSettings(state);
  entityStatePinataTestAnim_meGenerateWantedRotation(state, body, pad);
  if (state->mode != kTestAnimModeDone) {
    actor::actorBodyInst_s* stateBody = state->state.body;
    supportPinataActorStateWorkspace_s workspace;
    support::supportPinataActorStateGetWorkspace(stateBody, pad, &workspace);
    if (support::supportPinataActorStateCheckForStand(&state->state, &workspace, &state->standTransition) != 0) {
      state->exitStateTransition = kTransitionStand;
      entityStatePinataTestAnim_meSetMode(state, stateBody, kTestAnimModeDone);
    }
  }
  if (state->mode != kTestAnimModeAnim) {
    return;
  }
  const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(actor);
  anim::animMixer_s* mixer = actor->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  avatar::animMixerSetStreamCycleTime(mixer, 0, cycle / state->settings.animSpeed);
}
DETIP_NATIVE(sub_82431E88, entityStatePinataTestAnim_meInstPreAnim);

// entityStatePinataTestAnim_meInstMessage(state, msg): a turn anim event (id 64) sets the body's rotation blend values
// (a full half turn rate as it starts, phase 0, else twice the state's turn rate); the transition message goes to the
// transition code; the test anim message copies its anim settings, plays them and answers whether the anim was found
// (1) or not (-1).
void entityStatePinataTestAnim_meInstMessage(State* state, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  actor::actorBodyInst_s* body = state->state.body;
  if (id == kMsgAnimEvent) {
    const actor::actorAnimEventMsg_s* event = reinterpret_cast<const actor::actorAnimEventMsg_s*>(msg);
    if (event->event->eventId != kEventTestAnimTurn) {
      return;
    }
    if (event->phase == 0) {
      state->turnFree = 1;
      actor::actorBodyRotationSetBlendValues(body, 0.0f, ml::kPi, 4.0f);
      return;
    }
    state->turnFree = 0;
    actor::actorBodyRotationSetBlendValues(body, 0.0f, state->turnRate * 2.0f, 4.0f);
  } else if (id == kMsgStateTransition) {
    entityStatePinataTestAnim_meProcessTransitionMsg(state, AsTransitionMsg(msg));
  } else if (id == kMsgTestAnim) {
    entityMsgTestAnim_s* test = reinterpret_cast<entityMsgTestAnim_s*>(msg);
    if (&state->settings != &test->settings) {
      state->settings = test->settings;
    }
    state->mode = kTestAnimModeStart;
    entityStatePinataTestAnim_meSetMode(state, body, kTestAnimModeAnim);
    test->answer = state->animEntry != nullptr ? 1 : -1;
  }
}
DETIP_NATIVE(sub_82431F60, entityStatePinataTestAnim_meInstMessage);

// entityStatePinataTestAnim_meGenerateWantedRotation(state, body, pad): the body turns to the main stick's angle when it
// is pushed (else keeps its yaw); while the state's turn flag is set, its move data scale follows the stick: half the
// push (at least 0.2) for a light push, and for a full one 0.2 when the wanted yaw is more than a quarter turn from the
// current one.
void entityStatePinataTestAnim_meGenerateWantedRotation(State* state, actor::actorBodyInst_s* body, pad::padInfo_s* pad) {
  float magnitude;
  float angle;
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(body->actor, &rot);
  support::supportActorBodyInputGetStickMainPolar(body, pad, &angle, &magnitude);
  const float yaw = rot.y;
  const float push = magnitude;
  const float stickYaw = angle;
  actor::actorBodyRotationSetWantedYaw(body, !(push <= kStickDeadZone) ? stickYaw : yaw);
  float scale = 1.0f;
  if (state->turnFree != 0) {
    if (!(push >= kFullPush)) {
      scale = std::max(push * 0.5f, kMinMoveScale);
    } else {
      // The yaw difference in turns, its whole turns taken off (fctid), back in radians.
      const float turns = (yaw - stickYaw) * ml::kInverseTwoPi;
      const float whole = static_cast<float>(ml::fpu::ConvertToInt64(turns));
      const float difference = static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPiDouble);
      if (!(difference < -ml::kHalfPi) && difference <= ml::kHalfPi) {
        return;
      }
      scale = kMinMoveScale;
    }
  }
  support::supportPinataActorMoveSetMoveDataScale(body, scale);
}
DETIP_NATIVE(sub_82432288, entityStatePinataTestAnim_meGenerateWantedRotation);

// entityStatePinataTestAnim_meProcessTransitionMsg(state, msg): the buttons of a transition asked about during the
// test anim: transition 107 is not taken (125), any other takes the stand transition's.
void entityStatePinataTestAnim_meProcessTransitionMsg(State* state, entityMsgStateTransition_s* msg) {
  if (msg->transition == kTransitionUnavailable) {
    msg->value = 0;
    msg->transition = kTransitionNotTaken;
    return;
  }
  msg->value = static_cast<int32_t>(state->standTransition.buttonState);
}
DETIP_NATIVE(sub_824323B8, entityStatePinataTestAnim_meProcessTransitionMsg);

// entityStatePinataTestAnimInst_Serialise(stream, state): a test anim state instance (208 bytes on the guest):
// exitStateTransition, isLeaping, animationData, settings, mode, turnRate, standTransition.
int32_t entityStatePinataTestAnimInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  constexpr uint32_t kNodeSettings = 0xFFFFA032u;  // entityStatePinataTestAnimSettings_s (-24526)
  actor::SetSize<State>(stream);
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWBool(stream, &state->turnFree, "isLeaping");
  RWPointer(stream, &state->animEntry, "animationData");
  actor::SerialiseMember(stream, &state->settings, "settings", kNodeSettings, 1, entityStatePinataTestAnimSettings_Serialise);
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWFloat(stream, &state->turnRate, "turnRate");
  actor::SerialiseMember(stream, &state->standTransition, "standTransition", kNodeStand, 1, support::supportPinataActorStateStand_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82432638, entityStatePinataTestAnimInst_Serialise);

// entityStatePinataTestAnim_meUpdateSettings(state): once the test anim's settings name a movement type and style, the
// turn rate and the move acceleration come from the stats for them: the body's rotation blend at twice the turn rate
// (flying, the three axes set with their own blend times; actorBodyRotationSetBlendValues inlined), a full half turn
// rate when the turn event let the pinata turn freely, and the move acceleration blend at 5 with the acceleration times
// 20 (50 flying).
void entityStatePinataTestAnim_meUpdateSettings(State* state) {
  const entityStatePinataTestAnimSettings_s& settings = state->settings;
  actor::actorBodyInst_s* body = state->state.body;
  const uint32_t mateMiniGame = BodyFlag(EntityPinataBodyOf(body), kFlagMateMiniGame);
  const stats::statsActorCommon_s* stats = ActorStats(body->actor);
  const uint32_t type = settings.movementType;
  if (type == 0 || settings.movementStyle == 0) {
    return;
  }
  const float turnRate = stats::statsActorMovementGetTurnRate(&stats->movement, static_cast<int32_t>(type), mateMiniGame);
  state->turnRate = turnRate;
  const uint32_t movementType = settings.movementType;
  const float acceleration = stats::statsActorMovementGetAcceleration(stats, static_cast<int32_t>(movementType), mateMiniGame);
  float scaled;
  if (movementType != kMovementFly) {
    actor::actorBodyRotationSetBlendValues(body, 0.0f, turnRate * kTurnRateScale, kBlendTime);
    scaled = acceleration * kAccelerationScale;
  } else {
    scaled = acceleration * kFlyAccelerationScale;
    actor::actorBodyRotationBlend_s& blend = body->_rotation.blend;
    const float times[actor::kBodyRotationAxes] = {kMoveBlend, kBlendTime, kFreeTurnBlendTime};
    for (uint32_t axis = 0; axis < actor::kBodyRotationAxes; ++axis) {
      actor::actorBodyRotationBlendValues_s& values = blend.values[axis][blend.index];
      values.min = 0.0f;
      values.max = axis == 0 ? turnRate : state->turnRate;
      values.scaling = times[axis];
    }
  }
  if (state->turnFree != 0) {
    actor::actorBodyRotationSetBlendValues(body, 0.0f, ml::kPi, kFreeTurnBlendTime);
  }
  body->_move.acceleration.current.accelScale = kMoveBlend;
  body->_move.acceleration.current.accelMax = scaled;
}
DETIP_NATIVE(sub_82432080, entityStatePinataTestAnim_meUpdateSettings);

// entityStatePinataTestAnimSettings_Serialise(stream, settings): a test anim settings block (44 bytes): animLabel (32
// bytes, each as a byte of a loop), movementType, movementStyle and animSpeed.
int32_t entityStatePinataTestAnimSettings_Serialise(serialise::serialiseStream_s* stream, entityStatePinataTestAnimSettings_s* settings) {
  using namespace serialise;
  actor::SetSize<entityStatePinataTestAnimSettings_s>(stream);
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint32_t i = 0; i < kTestAnimLabelSize; ++i) {
    RWByte(stream, reinterpret_cast<uint8_t*>(&settings->animLabel[i]), "animLabel");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWIntLeaveSuccess(stream, &settings->movementType, "movementType");
  RWIntLeaveSuccess(stream, &settings->movementStyle, "movementStyle");
  RWFloat(stream, &settings->animSpeed, "animSpeed");
  return 1;
}
DETIP_NATIVE(sub_824324B0, entityStatePinataTestAnimSettings_Serialise);

}  // namespace detip::native::entity
