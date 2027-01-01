// entity_state_pinata_impact, native: the impact state: a pinata hit from above is squashed by a scale effect along a
// spline, kicks up dust and recovers (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_impact.cpp).
//
// The update net sync packs the state's mode with the mode pack (0x83DBE198), reached through the net pending
// accessor until the net module is native.

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/asset/asset.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_pending.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_impact.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rotate.h"
#include "ml/ml_scalar.h"
#include "ml/ml_spline.h"

namespace detip::native::entity {

using namespace statepinata;
namespace fpu = ml::fpu;

namespace {

using ImpactInst = entityStatePinataImpactInst_s;

// The node type of the impact's own parameters.
constexpr uint32_t kNodeParamsOwn = static_cast<uint32_t>(-24533);

// The transition the impact leaves by and the states it leads to (retail numbers): stand, or 48 under water.
constexpr uint32_t kTransitionImpactDone = 98;
constexpr uint32_t kStateStand = 106;
constexpr uint32_t kStateUnderWater = 48;

// The transitions the message answer turns (retail numbers), and the one a remote actor's sent transition is let pass.
constexpr uint32_t kTransitionImpact = 48;
constexpr uint32_t kTransitionImpactAnswer = 125;

// The impact's anim labels by label index (0x82BD3BF4: "", "dizzy", "stand") and the suffixes of the into and recover
// labels.
constexpr const char* kAnimLabels[] = {"", "dizzy", "stand"};
constexpr char kLabelInto[] = "into";
constexpr char kLabelRecover[] = "";

// The bytes the impact's anim label is built in (the original's frame).
constexpr uint32_t kLabelBufferSize = 96;

constexpr float kImpactTime = 10.0f;
constexpr uint32_t kSplineKeys = 3;                          // mlSplineCatmullRom over the own parameters' keys
constexpr float kMinFall = 2.0f;                             // 0x820E6F80: a fall below it skips the squash
constexpr float kUpright = 0.0f;                             // 0x8215C724: the pitch and roll of an upright avatar
constexpr float kDustFallMin = 2.0f;                         // 0x820E6F80: no dust from a fall this low
constexpr float kDustFallMax = 40.0f;                        // 0x820E6E9C: every emitter from a fall this high
constexpr float kDustEmittersMin = 0.0f;                     // 0x8215C724

ImpactInst* AsImpact(obj::objInst_s* inst) {
  return reinterpret_cast<ImpactInst*>(inst);
}

// The label of the current impact anim: its table name by label index, its number and the suffix, into buffer.
const char* ImpactAnimLabel(const ImpactInst* state, const char* suffix, char* buffer) {
  return avatar::avatarAnimTableGetLabel(kAnimLabels[state->animLabelIndex], state->animationNumber, suffix, buffer);
}

// The body under water: its states pick their alternative anims and transitions (actorBodyHit_s water.isUnderWater).
bool UnderWater(const actor::actorBodyInst_s* body) {
  return body->_hit.water.isUnderWater != 0;
}

// The actor body flag the impact waits on (byte 5 of the body's flag bits, bit 1): set while on the floor.
bool OnFloor(actor::actorBodyInst_s* body) {
  return (actor::BodyFlags(body)[5] & 2) != 0;
}

}  // namespace

// entityStatePinataImpact_meGetSize(sizeInfo): the sizes of a pinata impact state and of its parameters (336 and 368
// bytes on the guest).
void entityStatePinataImpact_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataImpactInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataImpactParams_s);
}
DETIP_NATIVE(sub_82422BD8, entityStatePinataImpact_meGetSize);

// entityStatePinataImpactClassFuncGet(): the pinata impact state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots (its destructor the groom state's) and its update net sync (set 1:
// pack, unpack, size, the parameters' size and the execute).
obj::objFunc_s* entityStatePinataImpactClassFuncGet() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return actor::ClassFuncGet(table, [] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataImpact_meGetSize;
    funcs->obj.constructor = entityStatePinataImpact_meInstConstruct;
    funcs->obj.destructor = entityStatePinataGroom_meInstDestruct;
    funcs->preAnim = entityStatePinataImpact_meInstPreAnim;
    funcs->obj.message = entityStatePinataImpact_meInstMessage;
    actor::SetNetSync(funcs->obj.netsync[obj::kSetUpdate], entityStatePinataImpactNetSyncPackUpdate, entityStatePinataImpactNetSyncUnpackUpdate, entityStatePinataImpactNetSyncGetUpdateSize, entityStatePinataImpactNetSyncGetUpdateParamsSize, entityStatePinataImpactNetSyncExecuteUpdate);
  });
}
DETIP_NATIVE(sub_82422BF0, entityStatePinataImpactClassFuncGet);

// entityStatePinataImpact_meInstConstruct(state, params, fromStream): a new impact state copies its own parameters,
// clears the body's net sync state, draws the scale effect's length between the parameters' bounds, fixes the body's
// sticks and stops its own looking about, keeps the height it fell from, and goes Into with the full impact time.
// Always succeeds.
int32_t entityStatePinataImpact_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  ImpactInst* state = AsImpact(inst);
  const auto* params = reinterpret_cast<const entityStatePinataImpactParams_s*>(objParams);
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  if (fromStream != 0) {
    return 1;
  }
  if (&state->params != &params->own) {
    state->params = params->own;
  }
  body->pinataBody._netsync.isStateTransitionSet = 0;
  state->duration = support::supportPinataActorStateAnimRandomGetTime(params->durationMin, params->durationMax);
  actorBody->_input.mainStickTranslationMode = 1;
  actorBody->_input.subStickTranslationMode = 1;
  for (uint8_t& disabled : actorBody->_lookAt.disabled) {
    disabled = static_cast<uint8_t>(disabled + 1);
  }
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  state->animLabelIndex = 0;
  state->timer = kImpactTime;
  state->startHeight = position.y;
  meEntityStatePinataImpactSetMode(state, body, kImpactModeInto);
  return 1;
}
DETIP_NATIVE(sub_82422CB8, entityStatePinataImpact_meInstConstruct);

// entityStatePinataImpact_meInstPreAnim(state, pad): the clock advanced and the scale effect updated; squashing or
// recovering, a body under water leaves at once.
void entityStatePinataImpact_meInstPreAnim(actor::actorStateInst_s* base, [[maybe_unused]] pad::padInfo_s* pad) {
  auto* state = reinterpret_cast<ImpactInst*>(base);
  const float time = base->time;
  base->time = StateActor(base)->_timer.secs + time;
  entityStatePinataImpact_meUpdateImpactEffect(state);
  const int32_t mode = static_cast<int32_t>(state->mode);
  if (mode < static_cast<int32_t>(kImpactModeHold) && mode > static_cast<int32_t>(kImpactModeInto) && UnderWater(ActorBody(base))) {
    meEntityStatePinataImpactSetMode(state, PinataBody(base), kImpactModeOutOf);
  }
}
DETIP_NATIVE(sub_82422DA8, entityStatePinataImpact_meInstPreAnim);

// entityStatePinataImpact_meInstMessage(state, msg): the state transition message answered with no button, transition
// 48 turned into 125. (The original leaves the state in r3; natively 0.)
uint32_t entityStatePinataImpact_meInstMessage([[maybe_unused]] obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  auto* transition = reinterpret_cast<entityMsgStateTransition_s*>(msg);
  const uint32_t asked = transition->transition;
  transition->value = 0;
  if (asked == kTransitionImpact) {
    transition->transition = kTransitionImpactAnswer;
  }
  return 0;
}
DETIP_NATIVE(sub_82422E20, entityStatePinataImpact_meInstMessage);

// entityStatePinataImpact_meUpdateImpactEffect(state): the scale effect's timer run down; Into waits while off the
// floor and out of the water until the timer runs out and leaves, or squashes at once; a remote actor sent another
// transition leaves too. The squash, recover and hold modes apply the effect: squash and recover hold once the timer
// runs out, squash and hold recover once their anim ends.
void entityStatePinataImpact_meUpdateImpactEffect(entityStatePinataImpactInst_s* state) {
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  // The original tests the timer's bits, so a negative zero still counts down.
  if (std::bit_cast<uint32_t>(state->timer) != 0) {
    const float left = state->timer - actor->_timer.secs;
    state->timer = std::max(left, 0.0f);
  }
  bool checkAnim = false;
  switch (state->mode) {
    case kImpactModeInto:
      if (!OnFloor(actorBody) && actorBody->_hit.water.isUnderWater == 0) {
        if (!(state->timer > 0.0f)) {
          meEntityStatePinataImpactSetMode(state, body, kImpactModeOutOf);
        }
      } else {
        meEntityStatePinataImpactSetMode(state, body, kImpactModeSquash);
      }
      if (!IsLocal(actor)) {
        const int32_t sent = pinataactor::PinataActorOf(actor)->stateTransitionGoal;
        if (sent != static_cast<int32_t>(kTransitionImpact) && sent != 0) {
          meEntityStatePinataImpactSetMode(state, body, kImpactModeOutOf);
        }
      }
      return;
    case kImpactModeSquash:
      entityStatePinataImpact_meImpactEffectApply(state);
      if (!(state->timer > 0.0f)) {
        meEntityStatePinataImpactSetMode(state, body, kImpactModeHold);
      }
      checkAnim = true;
      break;
    case kImpactModeRecover:
      entityStatePinataImpact_meImpactEffectApply(state);
      if (!(state->timer > 0.0f)) {
        meEntityStatePinataImpactSetMode(state, body, kImpactModeHold);
      }
      return;
    case kImpactModeHold:
      entityStatePinataImpact_meImpactEffectApply(state);
      checkAnim = true;
      break;
    default:
      return;
  }
  if (checkAnim && avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
    meEntityStatePinataImpactSetMode(state, body, kImpactModeRecover);
  }
}
DETIP_NATIVE(sub_824230F8, entityStatePinataImpact_meUpdateImpactEffect);

// entityStatePinataImpact_meImpactEffectApply(state): the avatar's height scaled by the spline at the effect's progress
// (1 with no length, clamped to 0 to 1), its width and depth kept at the original scale.
void entityStatePinataImpact_meImpactEffectApply(entityStatePinataImpactInst_s* state) {
  const float duration = state->duration;
  avatar::avatarInst_s* actor = StateActor(&state->state);
  float progress = 1.0f;
  if (!(duration == 0.0f)) {
    const float ratio = (state->timer - duration) / -duration;
    if (!(ratio > 1.0f)) {
      progress = std::max(0.0f, ratio);
    }
  }
  ml::mlVec scale;
  scale.x = state->originalScaleVec.x;
  scale.z = state->originalScaleVec.z;
  const float height = ml::mlSplineCatmullRom(kSplineKeys, progress, state->params.scaleYControlPoints, 0);
  scale.y = height * state->originalScaleVec.y;
  avatar::avatarScaleSetVec(actor, &scale);
}
DETIP_NATIVE(sub_82423278, entityStatePinataImpact_meImpactEffectApply);

// entityStatePinataImpactNetSyncGetUpdateSize(state): the bits of an update, the mode's pack.
uint32_t entityStatePinataImpactNetSyncGetUpdateSize([[maybe_unused]] const obj::objInst_s* inst) {
  return net::netPackInstGetBits(net::netPackGetEntityStateImpactModePack());
}
DETIP_NATIVE(sub_82423448, entityStatePinataImpactNetSyncGetUpdateSize);

// entityStatePinataImpactNetSyncPackUpdate(state, buffer, offset): the mode packed at *offset, which moves past it.
void entityStatePinataImpactNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  ImpactInst* state = AsImpact(inst);
  live::netPackInst_s* pack = net::netPackGetEntityStateImpactModePack();
  net::netPackInstCompressTo(pack, buffer, &state->mode, 0, *offset);
  *offset += net::netPackInstGetBits(pack);
}
DETIP_NATIVE(sub_82423458, entityStatePinataImpactNetSyncPackUpdate);

// entityStatePinataImpactNetSyncUnpackUpdate(state, params, buffer, offset): the mode unpacked from *offset into the
// parameters, *offset moving past it.
void entityStatePinataImpactNetSyncUnpackUpdate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* objParams, const uint8_t* buffer, uint32_t* offset) {
  auto* params = reinterpret_cast<entityStatePinataImpactNetSyncUpdateParams_s*>(objParams);
  live::netPackInst_s* pack = net::netPackGetEntityStateImpactModePack();
  net::netPackInstCompressFrom(pack, buffer, &params->mode, 0, *offset);
  *offset += net::netPackInstGetBits(pack);
}
DETIP_NATIVE(sub_824234B8, entityStatePinataImpactNetSyncUnpackUpdate);

// entityStatePinataImpactNetSyncExecuteUpdate(state, params): the unpacked mode applied. Returns the state.
obj::objInst_s* entityStatePinataImpactNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* objParams) {
  ImpactInst* state = AsImpact(inst);
  const auto* params = reinterpret_cast<const entityStatePinataImpactNetSyncUpdateParams_s*>(objParams);
  meEntityStatePinataImpactSetMode(state, PinataBody(&state->state), params->mode);
  return inst;
}
DETIP_NATIVE(sub_82423520, entityStatePinataImpactNetSyncExecuteUpdate);

// The size of the impact's update parameters: the guest's table points at a constant getter the linker shares with
// other classes (0x8236D498). Native only, unmarked.
uint32_t entityStatePinataImpactNetSyncGetUpdateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return sizeof(entityStatePinataImpactNetSyncUpdateParams_s);
}

// entityStatePinataImpactInst_Serialise(stream, state): a pinata impact state instance (336 bytes on the guest):
// originalScaleVec, mode, timer, duration, animLabelIndex, startHeight, fallHeight, numOfAnims, animationCounter,
// animationNumber, params.
int32_t entityStatePinataImpactInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataImpactInst_s* state) {
  using namespace serialise;
  actor::SetSize<entityStatePinataImpactInst_s>(stream);
  actor::SerialiseMember(stream, &state->originalScaleVec, "originalScaleVec", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWFloat(stream, &state->timer, "timer");
  RWFloat(stream, &state->duration, "duration");
  RWInt(stream, &state->animLabelIndex, "animLabelIndex");
  RWFloat(stream, &state->startHeight, "startHeight");
  RWFloat(stream, &state->fallHeight, "fallHeight");
  RWInt(stream, &state->numOfAnims, "numOfAnims");
  RWInt(stream, &state->animationCounter, "animationCounter");
  RWInt(stream, &state->animationNumber, "animationNumber");
  actor::SerialiseMember(stream, &state->params, "params", kNodeParamsOwn, 1, entityStatePinataImpactParamsOwn_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82423560, entityStatePinataImpactInst_Serialise);

// entityStatePinataImpactParamsOwn_Serialise(stream, paramsOwn): the impact's own parameters (156 bytes):
// standTransition, scaleYControlPoints (three, as a loop), dustFXAid (its text), numEmitters.
int32_t entityStatePinataImpactParamsOwn_Serialise(serialise::serialiseStream_s* stream, entityStatePinataImpactParamsOwn_s* paramsOwn) {
  using namespace serialise;
  actor::SetSize<entityStatePinataImpactParamsOwn_s>(stream);
  actor::SerialiseMember(stream, &paramsOwn->standTransition, "standTransition", kNodeStand, 1, support::supportPinataActorStateStand_Serialise);
  stream->isSerialisingLoop = 1;
  for (float& point : paramsOwn->scaleYControlPoints) {
    RWFloat(stream, &point, "scaleYControlPoints");
  }
  stream->isSerialisingLoop = 0;
  actor::SerialiseMember(stream, &paramsOwn->dustFXAid, "dustFXAid", kNodeAssetIdText, 1, [&] {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(paramsOwn->dustFXAid)));
    RWString(stream, paramsOwn->dustFXAid, kImpactDustAidSize, "text");
  });
  RWInt(stream, &paramsOwn->numEmitters, "numEmitters");
  return 1;
}
DETIP_NATIVE(sub_82423928, entityStatePinataImpactParamsOwn_Serialise);

// meEntityStatePinataImpactSetMode(state, body, mode): the impact moves to a mode. Into keeps the avatar's scale and
// goes on to squash once the pinata is on the floor. Squash measures the fall, stands the avatar upright, and, for a
// real fall, starts the timer and plays a random impact anim ("dizzy<n>into"; the "stand" table when the count is
// negative) and the dust, recovering at once when the anim cannot play; a fall below 2 units holds. Recover plays the
// impact anim's recovery, or holds without one. Hold goes out of the state; out of it the avatar gets its scale back
// and the actor goes on to stand (state 48 under water).
void meEntityStatePinataImpactSetMode(entityStatePinataImpactInst_s* state, entityBodyPinataInst_s* body, uint32_t mode) {
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  avatar::avatarInst_s* actor = actorBody->actor;
  char label[kLabelBufferSize];
  state->mode = mode;
  switch (mode) {
    case kImpactModeInto:
      state->originalScaleVec = actor->scale;
      if (OnFloor(actorBody)) {
        meEntityStatePinataImpactSetMode(state, body, kImpactModeSquash);
      }
      return;
    case kImpactModeSquash: {
      ml::mlVec position;
      avatar::avatarPosGet(actor, &position);
      state->fallHeight = state->startHeight - position.y;
      ml::mlRot_s rotation;
      avatar::avatarRotGetPYR(actor, &rotation);
      rotation.r = kUpright;
      rotation.p = kUpright;
      avatar::avatarRotSetPYR(actor, &rotation);
      if (actor::actorBodyInst_s* rotator = ActorBodyOf(actor); rotator != nullptr) {
        actor::actorBodyRotationClearWantedRotation(rotator);
      }
      avatar::avatarMtxBuild(actor);
      if (state->fallHeight < kMinFall) {
        meEntityStatePinataImpactSetMode(state, body, kImpactModeHold);
        return;
      }
      state->timer = state->duration;
      state->animLabelIndex = 1;
      state->numOfAnims = avatar::avatarAnimTableGetAnimCount(BodyActor(body), kAnimLabels[1]);
      state->animationCounter = 1;
      const int32_t count = state->numOfAnims;
      if (count > 0) {
        state->animationNumber = support::supportPinataActorStateAnimRandomGetNew(count, &state->animationCounter, 0);
      } else if (count == 0) {
        state->animationNumber = 0;
      } else {
        state->animationNumber = 1;
        state->animLabelIndex = 2;
      }
      if (actor::actorBodyAnimSetAnimSafe(actorBody, ImpactAnimLabel(state, kLabelInto, label)) == 0) {
        meEntityStatePinataImpactSetMode(state, body, kImpactModeRecover);
      }
      entityStatePinataImpact_meCreateDustFx(state, actor);
      return;
    }
    case kImpactModeRecover: {
      const char* recover = ImpactAnimLabel(state, kLabelRecover, label);
      if (recover[0] != 0 && actor::actorBodyAnimSetAnimSafe(actorBody, recover) != 0) {
        return;
      }
      meEntityStatePinataImpactSetMode(state, body, kImpactModeHold);
      return;
    }
    case kImpactModeHold:
      meEntityStatePinataImpactSetMode(state, body, kImpactModeOutOf);
      return;
    case kImpactModeOutOf:
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, kTransitionImpactDone);
      avatar::avatarScaleSetVec(actor, &state->originalScaleVec);
      state->state.wantedStateId = UnderWater(ActorBody(&state->state)) ? kStateUnderWater : kStateStand;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82422E50, meEntityStatePinataImpactSetMode);

// entityStatePinataImpact_meCreateDustFx(state, actor): dust puffs in a ring around the landed pinata: as many as the
// fall's height maps to (2 to 40 onto 0 to numEmitters), spread evenly around the actor's cylinder at its radius.
void entityStatePinataImpact_meCreateDustFx(entityStatePinataImpactInst_s* state, avatar::avatarInst_s* actor) {
  if (state->params.numEmitters == 0) {
    return;
  }
  float radius = 0.0f;
  ml::mlVec centre;
  avatar::avatarExtentGetAnimatedCylinderRadiusAndPosition(actor, &radius, &centre);
  const float emitters = static_cast<float>(static_cast<uint32_t>(state->params.numEmitters));
  const float mapped = ml::mlMap(state->fallHeight, kDustFallMin, kDustFallMax, kDustEmittersMin, emitters);
  const int32_t count = fpu::ConvertToInt32TowardZero(mapped);
  if (count <= 0) {
    return;
  }
  const float step = ml::kTwoPi / static_cast<float>(count);
  const float distance = radius;
  for (int32_t i = 0; i < count; ++i) {
    ml::mlVec puff;
    uint8_t aid[stats::kAidSize];
    ml::mlVecAddYawDist(&puff, &centre, static_cast<float>(i) * step, distance);
    asset::statsCommonGetStatsAidFromTag(state->params.dustFXAid, aid);
    support::supportFxNextGenQuickPos(actor->scene, aid, &puff);
  }
}
DETIP_NATIVE(sub_82423330, entityStatePinataImpact_meCreateDustFx);

// The impact state's instance serialiser handed to the serialise module by its class node type (10000 and the class
// id). Native only, unmarked: the guest's table of them is constant data. Runs once before a native load.
void entityStatePinataImpactSerialiseInstall() {
  constexpr uint32_t kClassNodeTypeBase = 10000;
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + kDefIdEntityStatePinataImpact), serialise::SerialiseFuncOf<entityStatePinataImpactInst_s, entityStatePinataImpactInst_Serialise>);
}

}  // namespace detip::native::entity
