// entity_state_pinata_squash, native: the squash state: a pinata squashed flat by a heavy landing, its scale effect and
// dust.

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_squash.h"

#include <bit>

#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_support.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rotate.h"
#include "ml/ml_spline.h"

namespace detip::native::entity {

using namespace statehelp;

namespace {

using State = entityStatePinataSquashInst_s;

constexpr int32_t kCalloutSquashOutOf = 139;
constexpr int32_t kCalloutSquashLoop = 140;
constexpr uint32_t kTransitionUnavailable = 96;  // asked about while squashed: not taken
constexpr uint32_t kTransitionSquashed = 98;      // the transition the squash leaves by
constexpr int32_t kWantedNone = 0;                // a remote owner's wanted transitions that keep it down: none and 96

// The bits of the body's flag bytes the squash sets (byte 1, bit 6: actorBodyFlagId 14; byte 8, bit 0: 64) and the
// target group's squashed bit.
constexpr uint32_t kFlagByteA = 1;
constexpr uint8_t kFlagBitA = 0x40;
constexpr uint32_t kFlagByteB = 8;
constexpr uint8_t kFlagBitB = 0x01;
constexpr uint8_t kTargetDisableSquashed = 0x02;

constexpr float kOvershadowMargin = 2.0f;

// avatarTimerCountDown, inlined (its result unused): a running timer (its bits nonzero) counted down by the avatar's
// time step, stopping at 0.
void TimerCountDown(float* timer, const avatar::avatarInst_s* avatar) {
  if (std::bit_cast<uint32_t>(*timer) == 0) {
    return;
  }
  const float left = *timer - TimeStep(avatar);
  *timer = -left >= 0.0f ? 0.0f : left;
}

// The state's function table (0x83EDEC78) and whether it is filled (the byte at 0x83EDED28).
actor::ClassFuncTable<actor::actorStateFunc_s>& SquashFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

// The class slots in the obj and state table types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return entityStatePinataSquash_meInstConstruct(StateOf<State>(inst), reinterpret_cast<const entityStatePinataSquashParams_s*>(params), fromStream);
}

void Destruct(obj::objInst_s* inst) {
  entityStatePinataSquash_meInstDestruct(StateOf<State>(inst));
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataSquash_meInstMessage(StateOf<State>(inst), msg);
  return 0;
}

void PreAnim(actor::actorStateInst_s* state, pad::padInfo_s* pad) {
  entityStatePinataSquash_meInstPreAnim(StateOf<State>(state), pad);
}

}  // namespace

// entityStatePinataSquash_meGetSize(sizeInfo): the sizes of the state and of its parameters (616 and 648 bytes on the
// guest).
void entityStatePinataSquash_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(State);
  sizeInfo->parameters = sizeof(entityStatePinataSquashParams_s);
}
DETIP_NATIVE(sub_8242E620, entityStatePinataSquash_meGetSize);

// entityStatePinataSquashClassFuncGet(): the state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots. (The guest's first call returns what the base init leaves in r3; the
// table is returned here.)
obj::objFunc_s* entityStatePinataSquashClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = SquashFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataSquash_meGetSize;
    funcs->obj.constructor = Construct;
    funcs->obj.destructor = Destruct;
    funcs->obj.message = Message;
    funcs->preAnim = PreAnim;
  });
}
DETIP_NATIVE(sub_8242E638, entityStatePinataSquashClassFuncGet);

// entityStatePinataSquash_meInstConstruct(state, params, fromStream): a new squash state copies its parameters (448
// bytes), keeps the actor's scale to restore it, sets both sticks' translation modes, turns the look at off, starts
// the squash and marks its target group squashed. Always succeeds.
int32_t entityStatePinataSquash_meInstConstruct(State* state, const entityStatePinataSquashParams_s* params, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  actor::actorBodyInst_s* body = state->state.body;
  if (&state->params != &params->params) {
    state->params = params->params;
  }
  NetSyncConstructState(EntityPinataBodyOf(body));
  avatar::avatarInst_s* actor = body->actor;
  state->originalScaleVec = actor->scale;
  SetBothStickTranslationModes(body, 1);
  AddLookAtDisables(body, 1);
  state->mode = 0;
  entityStatePinataSquash_meSetMode(state, body, kSquashModeStart);
  SetTargetGroupDisableBits(EntityPinataBodyOf(body), kTargetDisableSquashed, true);
  return 1;
}
DETIP_NATIVE(sub_8242E6C0, entityStatePinataSquash_meInstConstruct);

// entityStatePinataSquash_meInstDestruct(state): the actor's scale restored, the squash's body flags (14, 64 and the
// pinata's squashed flag) cleared, the look at back on and the target group no longer squashed.
void entityStatePinataSquash_meInstDestruct(State* state) {
  actor::actorBodyInst_s* body = state->state.body;
  avatar::avatarInst_s* actor = body->actor;
  avatar::avatarScaleSetVec(actor, &state->originalScaleVec);
  avatar::avatarMtxBuild(actor);
  uint8_t* flags = actor::BodyFlags(body);
  flags[kFlagByteA] = static_cast<uint8_t>(flags[kFlagByteA] & ~kFlagBitA);
  uint8_t* flagsAgain = actor::BodyFlags(body);
  flagsAgain[kFlagByteB] = static_cast<uint8_t>(flagsAgain[kFlagByteB] & ~kFlagBitB);
  BodyFlag(EntityPinataBodyOf(body), kFlagSquashed) = 0;
  AddLookAtDisables(body, 0xFF);
  SetTargetGroupDisableBits(EntityPinataBodyOf(body), kTargetDisableSquashed, false);
}
DETIP_NATIVE(sub_8242E7C0, entityStatePinataSquash_meInstDestruct);

// entityStatePinataSquash_meInstPreAnim(state, pad): the state's clock (_actorStateInstPreAnim, inlined), the squash
// effect, then the mode.
void entityStatePinataSquash_meInstPreAnim(State* state, pad::padInfo_s* pad) {
  AdvanceClock(&state->state);
  entityStatePinataSquash_meUpdateSquashEffect(state);
  entityStatePinataSquash_meUpdateState(state, pad);
}
DETIP_NATIVE(sub_8242E888, entityStatePinataSquash_meInstPreAnim);

// entityStatePinataSquash_meInstMessage(state, msg): the buttons of a transition asked about while squashed:
// transition 96 is not taken (125), any other takes the stand transition's buttons.
void entityStatePinataSquash_meInstMessage(State* state, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return;
  }
  entityMsgStateTransition_s* transition = AsTransitionMsg(msg);
  if (transition->transition == kTransitionUnavailable) {
    transition->value = 0;
    transition->transition = kTransitionNotTaken;
    return;
  }
  transition->value = static_cast<int32_t>(state->params.standTransition.buttonState);
}
DETIP_NATIVE(sub_8242E8E8, entityStatePinataSquash_meInstMessage);

// entityStatePinataSquash_meSetMode(state, body, mode): the squash moves to a mode: the start flags the body squashed
// (on the owning box it goes straight to done by the squashed transition, the original's tail call being the loop), into,
// loop (with the dust and the stay down time) and out of play their effect and callout with the cocoon stand anim, done
// sends the wanted transition and sets the wanted state (the stand or swimming stand for the stand transitions, else
// none on the owning box and the stand on a remote copy).
void entityStatePinataSquash_meSetMode(State* state, actor::actorBodyInst_s* body, uint32_t mode) {
  entityStatePinataSquashScaleEffect_s effect;
  for (;;) {
    avatar::avatarInst_s* actor = body->actor;
    state->mode = mode;
    switch (mode) {
      case kSquashModeStart: {
        BodyFlag(EntityPinataBodyOf(body), kFlagSquashed) = 1;
        const uint8_t* flags = actor::BodyFlags(body);
        if ((flags[kFlagByteA] & kFlagBitA) != 0 && (flags[kFlagByteB] & kFlagBitB) != 0) {
          return;
        }
        if (IsLocal(actor)) {
          state->exitStateTransition = kTransitionSquashed;
          mode = kSquashModeDone;
          continue;
        }
        uint8_t* setFlags = actor::BodyFlags(body);
        setFlags[kFlagByteA] = static_cast<uint8_t>(setFlags[kFlagByteA] | kFlagBitA);
        uint8_t* setFlagsAgain = actor::BodyFlags(body);
        setFlagsAgain[kFlagByteB] = static_cast<uint8_t>(setFlagsAgain[kFlagByteB] | kFlagBitB);
        return;
      }
      case kSquashModeInto:
        entityStatePinataSquash_meSquashEffectGet(state, mode, &effect);
        state->timer = effect.core->duration;
        actor::actorBodyAnimSetAnimSafe(body, "cocoonstand");
        return;
      case kSquashModeLoop:
        entityStatePinataSquash_meSquashEffectGet(state, mode, &effect);
        state->timer = effect.core->duration;
        state->stayDownTimer = state->params.stayDownTimeMin;
        entityStatePinataSquash_meCreateDustFx(state);
        avatar::avatarCalloutExec(&actor->_callout, kCalloutSquashLoop, nullptr, nullptr, actor, actor);
        actor::actorBodyAnimSetAnimSafe(body, "cocoonstand");
        return;
      case kSquashModeOutOf:
        entityStatePinataSquash_meSquashEffectGet(state, mode, &effect);
        state->timer = effect.core->duration;
        avatar::avatarCalloutExec(&actor->_callout, kCalloutSquashOutOf, nullptr, nullptr, actor, actor);
        actor::actorBodyAnimSetAnimSafe(body, "cocoonstand");
        return;
      case kSquashModeDone:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(pinataactor::PinataBodyOf(body), state->exitStateTransition);
        state->state.wantedStateId = StateAfterExit(state->state.body, static_cast<int32_t>(state->exitStateTransition));
        return;
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_8242E920, entityStatePinataSquash_meSetMode);

// entityStatePinataSquash_meUpdateSquashEffect(state): the squash runs through its modes: the start goes straight
// into the squash, the into and out of effects play until their timer runs out (then loop, and done), the loop plays
// on.
void entityStatePinataSquash_meUpdateSquashEffect(State* state) {
  entityStatePinataSquashScaleEffect_s effect;
  const uint32_t mode = state->mode;
  actor::actorBodyInst_s* body = state->state.body;
  entityStatePinataSquash_meSquashEffectGet(state, mode, &effect);
  switch (mode) {
    case kSquashModeStart:
      entityStatePinataSquash_meSetMode(state, body, kSquashModeInto);
      return;
    case kSquashModeInto:
      entityStatePinataSquash_meSquashEffectApply(state, &effect, body);
      if (!(state->timer > 0.0f)) {
        entityStatePinataSquash_meSetMode(state, body, kSquashModeLoop);
      }
      return;
    case kSquashModeLoop:
      entityStatePinataSquash_meSquashEffectApply(state, &effect, body);
      return;
    case kSquashModeOutOf:
      entityStatePinataSquash_meSquashEffectApply(state, &effect, body);
      if (!(state->timer > 0.0f)) {
        entityStatePinataSquash_meSetMode(state, body, kSquashModeDone);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8242EB48, entityStatePinataSquash_meUpdateSquashEffect);

// entityStatePinataSquash_meUpdateState(state, pad): outside the into and out of effects, the swim location ends the
// squash at once; while it loops, the owning box gets up once it has stayed down long enough and its target avatar
// does not overshadow it, a remote copy when its owner's wanted transition says so. Either way it leaves by the
// squashed transition.
void entityStatePinataSquash_meUpdateState(State* state, pad::padInfo_s* pad) {
  supportPinataActorStateWorkspace_s workspace;
  actor::actorBodyInst_s* body = state->state.body;
  const uint32_t mode = state->mode;
  avatar::avatarInst_s* actor = body->actor;
  if (mode == kSquashModeOutOf || mode == kSquashModeInto) {
    return;
  }
  support::supportPinataActorStateGetWorkspace(body, pad, &workspace);
  uint32_t next;
  if (static_cast<int32_t>(workspace.controlled) == state->params.swimTransition.location) {
    next = kSquashModeDone;
  } else {
    if (mode != kSquashModeLoop) {
      return;
    }
    if (IsLocal(actor)) {
      TimerCountDown(&state->stayDownTimer, actor);
      if (state->stayDownTimer > 0.0f) {
        return;
      }
      avatar::avatarInst_s* target = EntityPinataBodyOf(body)->pinataBody.targetAvatar;
      if (target != nullptr && support::supportAvatarVolumeAreSolidOvershadowingOtherAvatar(target, actor, kOvershadowMargin) != 0) {
        return;
      }
    } else {
      const int32_t wanted = pinataactor::PinataActorOf(actor)->stateTransitionGoal;
      if (wanted == static_cast<int32_t>(kTransitionUnavailable) || wanted == kWantedNone) {
        return;
      }
    }
    next = kSquashModeOutOf;
  }
  state->exitStateTransition = kTransitionSquashed;
  entityStatePinataSquash_meSetMode(state, body, next);
}
DETIP_NATIVE(sub_8242EC38, entityStatePinataSquash_meUpdateState);

// entityStatePinataSquash_meSquashEffectApply(state, effect, body): the timer counted down, then the actor scaled to
// the original scale with its Y from the effect's spline at the share of the time done (0 to 1; 1 for an effect without
// a duration) times its maximum.
void entityStatePinataSquash_meSquashEffectApply(State* state, const entityStatePinataSquashScaleEffect_s* effect, [[maybe_unused]] actor::actorBodyInst_s* body) {
  avatar::avatarInst_s* actor = state->state.body->actor;
  TimerCountDown(&state->timer, actor);
  const entityStatePinataSquashScaleEffectCore_s* core = effect->core;
  const float duration = core->duration;
  double done = 1.0;
  if (!(duration == 0.0f)) {
    const float fraction = (state->timer - duration) / -duration;
    if (!(fraction > 1.0f)) {
      done = fraction >= 0.0f ? static_cast<double>(fraction) : 0.0;
    }
  }
  const float spline = ml::mlSplineCatmullRom(static_cast<uint32_t>(effect->numScaleYControlPoints), static_cast<float>(done), effect->scaleYControlPoints, 0);
  const float scaleY = spline * core->scaleYControlPointsMax;
  state->squashedScaleVec = state->originalScaleVec;
  state->squashedScaleVec.y = state->originalScaleVec.y * scaleY;
  avatar::avatarScaleSetVec(actor, &state->squashedScaleVec);
  avatar::avatarMtxBuild(actor);
}
DETIP_NATIVE(sub_8242ED48, entityStatePinataSquash_meSquashEffectApply);

// entityStatePinataSquash_meSquashEffectGet(state, mode, effect): the scale effect of a squash mode from the state's
// parameters (into: four scale Y control points, loop: one, out of: sixty, each with its core). 0 for a mode without
// one.
uint32_t entityStatePinataSquash_meSquashEffectGet(State* state, uint32_t mode, entityStatePinataSquashScaleEffect_s* effect) {
  float* points;
  int32_t count;
  entityStatePinataSquashScaleEffectCore_s* core;
  entityStatePinataSquashOwnParams_s& params = state->params;
  if (mode == kSquashModeInto) {
    points = params.intoScaleYControlPoints;
    count = static_cast<int32_t>(kSquashIntoPoints);
    core = &params.intoCore;
  } else if (mode == kSquashModeLoop) {
    points = params.loopScaleYControlPoints;
    count = static_cast<int32_t>(kSquashLoopPoints);
    core = &params.loopCore;
  } else if (mode == kSquashModeOutOf) {
    points = params.outOfScaleYControlPoints;
    count = static_cast<int32_t>(kSquashOutOfPoints);
    core = &params.outOfCore;
  } else {
    return 0;
  }
  effect->scaleYControlPoints = points;
  effect->core = core;
  effect->numScaleYControlPoints = count;
  return 1;
}
DETIP_NATIVE(sub_8242EE20, entityStatePinataSquash_meSquashEffectGet);

// entityStatePinataSquash_meCreateDustFx(state): the dust puffs of a squash, evenly round the actor's animated cylinder
// at its radius.
void entityStatePinataSquash_meCreateDustFx(State* state) {
  float radius;
  ml::mlVec centre;
  ml::mlVec pos;
  uint8_t aid[asset::kAidSize];
  avatar::avatarInst_s* actor = state->state.body->actor;
  if (state->params.numEmitters == 0) {
    return;
  }
  avatar::avatarExtentGetAnimatedCylinderRadiusAndPosition(actor, &radius, &centre);
  const uint32_t count = state->params.numEmitters;
  const float step = ml::kTwoPi / static_cast<float>(count);
  if (count == 0) {
    return;
  }
  const float distance = radius;
  for (uint32_t i = 0; i < state->params.numEmitters; ++i) {
    const float yaw = static_cast<float>(i) * step;
    ml::mlVecAddYawDist(&pos, &centre, yaw, distance);
    asset::statsCommonGetStatsAidFromTag(state->params.dustFXAid.text, aid);
    support::supportFxNextGenQuickPos(actor->scene, aid, &pos);
  }
}
DETIP_NATIVE(sub_8242EEA0, entityStatePinataSquash_meCreateDustFx);

// entityStatePinataSquashInst_Serialise(stream, state): a squash state instance (616 bytes on the guest):
// exitStateTransition, mode, timer, stayDownTimer, originalScaleVec, squashedScaleVec, params.
int32_t entityStatePinataSquashInst_Serialise(serialise::serialiseStream_s* stream, State* state) {
  using namespace serialise;
  constexpr uint32_t kNodeOwnParams = 0xFFFFA02Eu;  // entityStatePinataSquashOwnParams_s (-24530)
  actor::SetSize<State>(stream);
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWFloat(stream, &state->timer, "timer");
  RWFloat(stream, &state->stayDownTimer, "stayDownTimer");
  actor::SerialiseMember(stream, &state->originalScaleVec, "originalScaleVec", kNodeVec, 1, ml::mlVec_Serialise);
  actor::SerialiseMember(stream, &state->squashedScaleVec, "squashedScaleVec", kNodeVec, 1, ml::mlVec_Serialise);
  actor::SerialiseMember(stream, &state->params, "params", kNodeOwnParams, 1, entityStatePinataSquashOwnParams_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8242EF78, entityStatePinataSquashInst_Serialise);

// entityStatePinataSquashScaleEffectCore_Serialise(stream, scaleEffectCore): a phase's core (12 bytes):
// scaleYControlPointsMax, duration, xzScaleMax.
int32_t entityStatePinataSquashScaleEffectCore_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSquashScaleEffectCore_s* scaleEffectCore) {
  using namespace serialise;
  actor::SetSize<entityStatePinataSquashScaleEffectCore_s>(stream);
  RWFloat(stream, &scaleEffectCore->scaleYControlPointsMax, "scaleYControlPointsMax");
  RWFloat(stream, &scaleEffectCore->duration, "duration");
  RWFloat(stream, &scaleEffectCore->xzScaleMax, "xzScaleMax");
  return 1;
}
DETIP_NATIVE(sub_8242F788, entityStatePinataSquashScaleEffectCore_Serialise);

// entityStatePinataSquashScaleEffect_Serialise(stream, scaleEffect): a phase's effect (12 bytes): scaleYControlPoints,
// numScaleYControlPoints, core.
int32_t entityStatePinataSquashScaleEffect_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSquashScaleEffect_s* scaleEffect) {
  using namespace serialise;
  actor::SetSize<entityStatePinataSquashScaleEffect_s>(stream);
  RWPointer(stream, &scaleEffect->scaleYControlPoints, "scaleYControlPoints");
  RWInt(stream, &scaleEffect->numScaleYControlPoints, "numScaleYControlPoints");
  RWPointer(stream, &scaleEffect->core, "core");
  return 1;
}
DETIP_NATIVE(sub_8242F8C8, entityStatePinataSquashScaleEffect_Serialise);

namespace {

// count float control points with the stream's loop flag set around them.
void SerialiseControlPoints(serialise::serialiseStream_s* stream, float* points, uint32_t count, const char* name) {
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint32_t i = 0; i < count; ++i) {
    serialise::RWFloat(stream, &points[i], name);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
}

}  // namespace

// entityStatePinataSquashOwnParams_Serialise(stream, params): the squash state's own parameters (448 bytes): the scale
// control points and core of the into (4 points), loop (1) and out of (60) phases, the dust effect's asset id (as its
// text; assetId_Serialise inlined), the emitter count (its write inlined), the least time to stay down and the stand
// and swim transitions. Returns 1.
int32_t entityStatePinataSquashOwnParams_Serialise(serialise::serialiseStream_s* stream, entityStatePinataSquashOwnParams_s* params) {
  using namespace serialise;
  constexpr uint32_t kNodeScaleEffectCore = 41007;  // entityStatePinataSquashScaleEffectCore_s
  constexpr uint32_t kNodeAidText = 1001;           // the asset id node type assetId_Serialise is given here
  actor::SetSize<entityStatePinataSquashOwnParams_s>(stream);
  SerialiseControlPoints(stream, params->intoScaleYControlPoints, kSquashIntoPoints, "intoScaleYControlPoints");
  actor::SerialiseMember(stream, &params->intoCore, "intoCore", kNodeScaleEffectCore, 1, entityStatePinataSquashScaleEffectCore_Serialise);
  SerialiseControlPoints(stream, params->loopScaleYControlPoints, kSquashLoopPoints, "loopScaleYControlPoints");
  actor::SerialiseMember(stream, &params->loopCore, "loopCore", kNodeScaleEffectCore, 1, entityStatePinataSquashScaleEffectCore_Serialise);
  SerialiseControlPoints(stream, params->outOfScaleYControlPoints, kSquashOutOfPoints, "outOfScaleYControlPoints");
  actor::SerialiseMember(stream, &params->outOfCore, "outOfCore", kNodeScaleEffectCore, 1, entityStatePinataSquashScaleEffectCore_Serialise);
  actor::SerialiseMember(stream, &params->dustFXAid, "dustFXAid", kNodeAidText, 1, [&] {
    actor::SetSize<entityStatePinataSquashAidText_s>(stream);
    RWString(stream, params->dustFXAid.text, kSquashAidTextSize, "text");
  });
  RWInt(stream, &params->numEmitters, "numEmitters");
  RWFloat(stream, &params->stayDownTimeMin, "stayDownTimeMin");
  actor::SerialiseMember(stream, &params->standTransition, "standTransition", kNodeStand, 1, support::supportPinataActorStateStand_Serialise);
  actor::SerialiseMember(stream, &params->swimTransition, "swimTransition", kNodeLocation, 1, support::supportPinataActorStateLocation_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8242F228, entityStatePinataSquashOwnParams_Serialise);

}  // namespace detip::native::entity
