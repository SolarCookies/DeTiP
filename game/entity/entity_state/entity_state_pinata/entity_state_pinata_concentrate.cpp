// entity_state_pinata_concentrate, native: the concentrate state: an into, loop and out of anim the player holds a
// button through, walking slowly meanwhile, then the transition the state was given.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_concentrate.h"

#include <bit>
#include <cstdio>

#include "core/native_alloc.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"
#include "lib/anim/anim.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataConcentrateInst_s;

// A transition message asking for the stand transition, and the transitions the state answers it with.
constexpr int32_t kTransitionQueryStand = 13;
constexpr uint32_t kTransitionStandOffered = 125;
constexpr uint32_t kTransitionButtonPressed = 98;  // the two button transitions, 98 and 99

constexpr float kPushedAccelerationMax = std::bit_cast<float>(0x497423FEu);  // 0x8210AA00: practically no limit
constexpr float kAnimCycleEnd = std::bit_cast<float>(0x3F7FBE77u);           // 0.999 (0x821618F8)
constexpr uint32_t kPlayModeClamp = 1;                                       // ANIM_PLAYMODE_CLAMP

// The turning circle the state walks with (statsActorMovementType_e walk, statsActorMovementStyle_e walk).
constexpr uint32_t kMovementWalk = 1;
constexpr uint32_t kStyleWalk = 2;

// The state's function table (0x83EDD898) and whether it is filled (the byte at 0x83EDD948).
actor::ClassFuncTable<actor::actorStateFunc_s>& ConcentrateFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataConcentrate_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataConcentrateParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityStatePinataConcentrate_meInstDestruct(StateOf<State>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  return entityStatePinataConcentrate_meInstMessage(StateOf<State>(inst), msg);
}

void PreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataConcentrate_meInstPreAnim(StateOf<State>(state), pad);
}

}  // namespace

// entityStatePinataConcentrate_meGetSize(sizeInfo): the sizes of the state and of its parameters (200 and 320 bytes on
// the guest).
void entityStatePinataConcentrate_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(State);
  sizeInfo->parameters = sizeof(entityStatePinataConcentrateParams_s);
}
DETIP_NATIVE(sub_824192D8, entityStatePinataConcentrate_meGetSize);

// entityStatePinataConcentrateClassFuncGet(): the state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots. (The guest's first call returns what the base init leaves in r3; the
// table is returned here.)
obj::objFunc_s* entityStatePinataConcentrateClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = ConcentrateFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataConcentrate_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->obj.message = Message;
    funcs->preAnim = PreAnim;
  });
}
DETIP_NATIVE(sub_824192F0, entityStatePinataConcentrateClassFuncGet);

// entityStatePinataConcentrate_meSetMode(state, mode): a change of mode (an end the button still holds back starts
// over) and its anim: the into anim (running at once without one), the loop anim, the out of anim after telling the
// net sync the wanted transition (done at once without one), and at the end the state to go to
// (meGetStateFromTransition, inlined: the stand state for a remote pinata or a button transition, none otherwise).
void entityStatePinataConcentrate_meSetMode(State* state, uint32_t mode) {
  char label[kConcentrateLabelSize];
  actor::actorBodyInst_s* body = state->state.body;
  if (state->mode == mode) {
    return;
  }
  const int32_t wanted = static_cast<int32_t>(mode);
  if (wanted >= static_cast<int32_t>(kConcentrateModeOutOf) && wanted <= static_cast<int32_t>(kConcentrateModeOutOfQuick) && state->waitForButton == 1 && state->mustEndNow == 0) {
    mode = kConcentrateModeInit;
  }
  state->mode = mode;
  switch (mode) {
    case kConcentrateModeInto:
      MakeAnimName(label, kConcentrateLabelSize, state->animLabel, "into");
      if (actor::actorBodyAnimSetAnimSafe(body, label) == 0) {
        entityStatePinataConcentrate_meSetMode(state, kConcentrateModeRunning);
      }
      break;
    case kConcentrateModeRunning:
      MakeAnimName(label, kConcentrateLabelSize, state->animLabel, "");
      actor::actorBodyAnimSetAnimSafe(body, label);
      // The loop's name formatted into the static buffer and never used, as the original does.
      std::snprintf(gl::glStringGetStaticBuffer(), gl::kStaticBufferSize, "%sloop", label);
      break;
    case kConcentrateModeOutOf:
    case kConcentrateModeOutOfQuick:
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
      MakeAnimName(label, kConcentrateLabelSize, state->animLabel, "outof");
      if (actor::actorBodyAnimSetAnimSafe(body, label) == 0) {
        entityStatePinataConcentrate_meSetMode(state, kConcentrateModeDone);
      }
      break;
    case kConcentrateModeDone: {
      const int32_t transition = static_cast<int32_t>(state->exitStateTransition);
      uint32_t next = kStateIdStand;
      if ((transition < static_cast<int32_t>(kTransitionStand) || transition > static_cast<int32_t>(kTransitionStandQuick)) && IsLocal(body->actor)) {
        next = 0;
      }
      state->state.wantedStateId = next;
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_82419378, entityStatePinataConcentrate_meSetMode);

// entityStatePinataConcentrate_meInstConstruct(state, params, fromStream): the state's anim label, loop time, button
// and end settings and transition from its parameters. A new state also clears the body's net sync state, pushes its
// move acceleration (the walk acceleration of its stats, with practically no limit; actorBodyMovePushMoveAcceleration,
// inlined) and its rotation blend values, starts and sets the concentrating flag. Always succeeds.
int32_t entityStatePinataConcentrate_meInstConstruct(State* state, const entityStatePinataConcentrateParams_s* params, int32_t fromStream) {
  actor::actorBodyInst_s* body = state->state.body;
  const stats::statsActorCommon_s* stats = ActorStats(body->actor);
  if (fromStream == 0) {
    actor::actorBodyMoveAcceleration_s& acceleration = body->_move.acceleration;
    const float scale = acceleration.current.accelScale;
    const float max = acceleration.current.accelMax;
    NetSyncConstructState(EntityPinataBodyOf(body));
    acceleration.current.accelScale = stats->movement.db.walk.acceleration;
    acceleration.stacked.accelScale = scale;
    acceleration.current.accelMax = kPushedAccelerationMax;
    acceleration.stacked.accelMax = max;
    ++acceleration.stackSize;
    actor::actorBodyRotationPushBlendValues(body, 1);
  }
  CopyLabel(state->animLabel, kConcentrateLabelSize, params->animLabel);
  state->loopTime = params->loopTime;
  state->useLoopTime = params->useLoopTime;
  state->waitForButton = params->waitForButton;
  state->waitForEnd = params->waitForEnd;
  state->transitionId = support::supportPinataActorStateGetTransitionFromDb(reinterpret_cast<const char*>(params->transitionDb.data));
  state->standTransition = params->standTransition;
  if (fromStream == 0) {
    entityStatePinataConcentrate_meSetMode(state, kConcentrateModeInit);
    BodyFlag(EntityPinataBodyOf(body), kFlagConcentrating) = 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82419548, entityStatePinataConcentrate_meInstConstruct);

// entityStatePinataConcentrate_meInstDestruct(state): the body's move acceleration popped
// (actorBodyMovePopMoveAcceleration, inlined), its rotation blend values popped and its concentrating flag cleared.
void entityStatePinataConcentrate_meInstDestruct(State* state) {
  actor::actorBodyInst_s* body = state->state.body;
  actor::actorBodyMoveAcceleration_s& acceleration = body->_move.acceleration;
  --acceleration.stackSize;
  acceleration.current.accelScale = acceleration.stacked.accelScale;
  acceleration.current.accelMax = acceleration.stacked.accelMax;
  --body->_rotation.blend.index;
  BodyFlag(EntityPinataBodyOf(body), kFlagConcentrating) = 0;
}
DETIP_NATIVE(sub_82419640, entityStatePinataConcentrate_meInstDestruct);

// entityStatePinataConcentrate_meInstPreAnim(state, pad): the state's clock advanced (_actorStateInstPreAnim,
// inlined); until it is ending, the stand transition's button ends it (meUpdateState, inlined: straight to the quick
// out of anim from the into anim, else waiting for the end or going out); then the anim updated and the body turned
// the way the pad walks it, or kept on its yaw.
void entityStatePinataConcentrate_meInstPreAnim(State* state, pad::padInfo_s* pad) {
  actor::actorBodyInst_s* body = state->state.body;
  const float time = state->state.time;
  const int32_t mode = static_cast<int32_t>(state->mode);
  avatar::avatarInst_s* actor = body->actor;
  state->state.time = TimeStep(actor) + time;
  if (mode < static_cast<int32_t>(kConcentrateModeOutOfQuick) || mode > static_cast<int32_t>(kConcentrateModeDone)) {
    supportPinataActorStateWorkspace_s workspace;
    support::supportPinataActorStateGetWorkspace(body, pad, &workspace);
    if (mode != static_cast<int32_t>(kConcentrateModeWaitForEnd) && mode != static_cast<int32_t>(kConcentrateModeOutOf) && workspace.buttons == state->standTransition.buttonState) {
      state->exitStateTransition = kTransitionButtonPressed;
      state->mustEndNow = 1;
      uint32_t next;
      if (mode == static_cast<int32_t>(kConcentrateModeInto)) {
        next = kConcentrateModeOutOfQuick;
      } else {
        next = state->waitForEnd != 0 ? kConcentrateModeWaitForEnd : kConcentrateModeOutOf;
      }
      entityStatePinataConcentrate_meSetMode(state, next);
    }
  }
  entityStatePinataConcentrate_meUpdateAnimation(state, EntityPinataBodyOf(body));
  float yaw;
  float magnitude;
  ml::mlRot_s& wanted = body->_rotation.wantedRot;
  if (support::supportPinataActorStateWalkGenerateVelocity(body, pad, &yaw, &magnitude, 1.0f) == 0) {
    ml::mlRot_s rotation;
    avatar::avatarRotGetPYR(actor, &rotation);
    wanted = {0.0f, rotation.y, 0.0f};
  } else {
    wanted = {0.0f, yaw, 0.0f};
  }
}
DETIP_NATIVE(sub_82419680, entityStatePinataConcentrate_meInstPreAnim);

// entityStatePinataConcentrate_meUpdateAnimation(state, body): the modes that move on: init to into, then into to
// running, waiting to out of and out of to done once the anim is at its end; then the body's turning circle for a
// walk.
void entityStatePinataConcentrate_meUpdateAnimation(State* state, entityBodyPinataInst_s* body) {
  avatar::avatarInst_s* actor = BodyActor(body);
  switch (state->mode) {
    case kConcentrateModeInit:
      entityStatePinataConcentrate_meSetMode(state, kConcentrateModeInto);
      break;
    case kConcentrateModeInto:
      if (entityStatePinataConcentrate_meAnimIsAtEnd(actor) != 0) {
        entityStatePinataConcentrate_meSetMode(state, kConcentrateModeRunning);
      }
      break;
    case kConcentrateModeWaitForEnd:
      if (entityStatePinataConcentrate_meAnimIsAtEnd(actor) != 0) {
        entityStatePinataConcentrate_meSetMode(state, kConcentrateModeOutOf);
      }
      break;
    case kConcentrateModeOutOf:
    case kConcentrateModeOutOfQuick:
      if (entityStatePinataConcentrate_meAnimIsAtEnd(actor) != 0) {
        entityStatePinataConcentrate_meSetMode(state, kConcentrateModeDone);
      }
      break;
    default:
      break;
  }
  entityBodyPinataUpdateTurningCircleRadius(body, kMovementWalk, kStyleWalk, kStyleWalk, 1.0f);
}
DETIP_NATIVE(sub_824197A8, entityStatePinataConcentrate_meUpdateAnimation);

// entityStatePinataConcentrate_meInstMessage(state, msg): the state transition message (meProcessTransitionMsg,
// inlined): a query for the stand transition is answered with it, any other with the state's stand transition.
// (The guest leaves the state in r3 on every path; no caller reads it.)
uint32_t entityStatePinataConcentrate_meInstMessage(State* state, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  entityMsgStateTransition_s* transition = AsTransitionMsg(msg);
  if (static_cast<int32_t>(transition->transition) == kTransitionQueryStand) {
    transition->value = 0;
    transition->transition = kTransitionStandOffered;
  } else {
    transition->value = static_cast<int32_t>(state->standTransition.buttonState);
  }
  return 0;
}
DETIP_NATIVE(sub_82419888, entityStatePinataConcentrate_meInstMessage);

// entityStatePinataConcentrate_meAnimIsAtEnd(avatar): whether the avatar's first anim stream is done: at its end when
// it clamps, past 0.999 of its cycle otherwise (avatarAnimGetStreamPlayMode, inlined: no mixer or controller counts as
// not clamping).
uint32_t entityStatePinataConcentrate_meAnimIsAtEnd(avatar::avatarInst_s* avatar) {
  const anim::animMixer_s* mixer = avatar->_anim.mixer;
  const anim::animCtrl_s* controller = mixer != nullptr ? mixer->streamUnits[0].anCtrl.get() : nullptr;
  if (controller != nullptr && anim::animGetPlayMode(&controller->state.header) == kPlayModeClamp) {
    return avatar::avatarAnimIsStreamAtEnd(avatar, 0) != 0 ? 1u : 0u;
  }
  return avatar::avatarAnimHasStreamJustPassedCycle(avatar, 0, kAnimCycleEnd) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_824198C0, entityStatePinataConcentrate_meAnimIsAtEnd);

// entityStatePinataConcentrateInst_Serialise(stream, state): a concentrate state instance (200 bytes on the guest):
// animLabel, loopTime, useLoopTime, waitForButton, waitForEnd, mustEndNow, standTransition, standQuickTransition,
// mode, exitStateTransition, transitionId.
int32_t entityStatePinataConcentrateInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  actor::SetSize<State>(stream);
  RWString(stream, state->animLabel, kConcentrateLabelSize, "animLabel");
  RWFloat(stream, &state->loopTime, "loopTime");
  RWBool(stream, &state->useLoopTime, "useLoopTime");
  RWBool(stream, &state->waitForButton, "waitForButton");
  RWBool(stream, &state->waitForEnd, "waitForEnd");
  RWBool(stream, &state->mustEndNow, "mustEndNow");
  actor::SerialiseMember(stream, &state->standTransition, "standTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  actor::SerialiseMember(stream, &state->standQuickTransition, "standQuickTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWIntLeaveSuccess(stream, &state->transitionId, "transitionId");
  return 1;
}
DETIP_NATIVE(sub_82419968, entityStatePinataConcentrateInst_Serialise);

}  // namespace detip::native::entity
