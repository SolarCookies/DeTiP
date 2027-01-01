// entity_state_pinata_explode, native: the explode state: the pinata bursts into pieces, which the player can steer
// about and which reform it when they arrive (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_explode.cpp).

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_explode.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_pending.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_support.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace statepinata;
namespace {

using ExplodeInst = entityStatePinataExplodeInst_s;

// The node type of the pieces' structure (supportPinataAvatarExplodeReform_s).
constexpr uint32_t kNodeExplodeReform = static_cast<uint32_t>(-19462);

// The exploding flag of the pieces' owner (its draw flags, guest +392 +44).
constexpr uint32_t kModelFlagExploding = 2;

// The pinata body's net sync state bits the state sets on construction (in its hit resolver's ignore mask word,
// pinataactorBodyNetSyncConstructState's) and clears again.
constexpr uint32_t kNetSyncStateCleared = 8;
constexpr uint32_t kNetSyncStateSet = 0xC100;
constexpr uint32_t kNetSyncStateKept = 0xFFFF3EF7;

// The body's deflect mode while it deflects.
constexpr uint8_t kDeflectOn = 1;

// The transition and state the reformed pinata leaves by (retail numbers), and the transitions the message answer gives.
constexpr uint32_t kTransitionReformed = 98;
constexpr uint32_t kStateStand = 106;
constexpr uint32_t kTransitionExplode = 28;
constexpr uint32_t kTransitionExplodeAnswer = 125;
constexpr uint32_t kTransitionOtherAnswer = 127;

// effectPinataReform stages.
constexpr int32_t kStageDone = 5;

constexpr char kAnimStand1[] = "stand1";

constexpr float kTimeout = 120.0f;
constexpr float kPieceAcceleration = 22.0f;  // moveSpeed gained per second
constexpr float kPieceTopSpeed = 40.0f;

// supportAvatarExplodeInit's settings for a pinata.
constexpr float kExplodeA = 1.0f;
constexpr float kExplodeB = std::bit_cast<float>(0x3F333333u);  // 0.7
constexpr float kExplodeC = 1.0f;
constexpr float kExplodeD = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2
constexpr float kExplodeE = std::bit_cast<float>(0x3E99999Au);  // 0.3

ExplodeInst* AsExplode(obj::objInst_s* inst) {
  return reinterpret_cast<ExplodeInst*>(inst);
}

}  // namespace

// entityStatePinataExplode_meGetSize(sizeInfo): the sizes of a pinata explode state and of its parameters (512 and 464
// bytes on the guest).
void entityStatePinataExplode_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataExplodeInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataExplodeParams_s);
}
DETIP_NATIVE(sub_8241ACC0, entityStatePinataExplode_meGetSize);

// entityStatePinataExplodeClassFuncGet(): the pinata explode state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots. (The original's first call returns what the base init leaves in r3;
// natively every call returns the table.)
obj::objFunc_s* entityStatePinataExplodeClassFuncGet() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return actor::ClassFuncGet(table, [] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataExplode_meGetSize;
    funcs->obj.constructor = entityStatePinataExplode_meInstConstruct;
    funcs->obj.destructor = entityStatePinataExplode_meInstDestruct;
    funcs->obj.message = entityStatePinataExplode_meInstMessage;
    funcs->preAnim = entityStatePinataExplode_meInstPreAnim;
    funcs->postAnim = entityStatePinataExplode_meInstPostAnim;
  });
}
DETIP_NATIVE(sub_8241ACD8, entityStatePinataExplodeClassFuncGet);

// entityStatePinataExplode_meInstConstruct(state, params, fromStream): the pieces made (supportAvatarExplodeInit, with
// the reform's fields cleared and one spin bit record per piece) and their model marked exploding; a new state also
// sets the body's net sync state bits, puts the actor out of every hit and deflect test, stops the body deflecting,
// sets its anim, drops its halo, moves it by its velocity, copies the reform textures from the parameters and disables
// the body's target group. Always succeeds.
int32_t entityStatePinataExplode_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  ExplodeInst* state = AsExplode(inst);
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  support::supportPinataAvatarExplodeReform_s& explode = state->explode;
  // IDA (0x8241ADA4): pauseLifetime 0 in r9 and the five floats in f1 to f5 (stage 1 passed them in guest register order).
  support::supportAvatarExplodeInit(&explode.explode, actor->scene, actor, 0u, kExplodeA, kExplodeB, kExplodeC, kExplodeD, kExplodeE);
  explode.alpha = 1.0f;
  explode.reformMode = support::kReformModeExplode;
  explode.arrived = 0;
  explode.startMove = 0;
  explode.accumulatedRiseHeight = 0.0f;
  explode.allPiecesMoving = 0;
  const uint32_t pieces = model::modelInstGetExplodePieceCount(actor->_model.draw);
  explode.numBits = pieces;
  explode.spinBitData = static_cast<support::supportPinataAvatarExplodeSpinBitData_s*>(gl::glMemAllocCleared(pieces * static_cast<uint32_t>(sizeof(support::supportPinataAvatarExplodeSpinBitData_s))));
  avatar::avatarInst_s* const owner = explode.explode.ownerAvatar;
  owner->_draw.flags |= kModelFlagExploding;
  if (fromStream != 0) {
    return 1;
  }
  uint32_t& netSyncState = body->pinataBody.hit.ignoreMask;
  netSyncState = (netSyncState & ~kNetSyncStateCleared) | kNetSyncStateSet;
  body->pinataBody._netsync.isStateTransitionSet = 0;
  actor->_hit.hitMask = 0;
  actor->_deflect.surfaceMask = 0;
  // entityBodyPinataDeflectDisable, inlined: a deflecting body stops and takes its logical size's priority again.
  if (actorBody->_hit.deflection.mode == kDeflectOn) {
    actor::actorBodyHitSetDeflectMode(actorBody, 0);
    entityBodyPinataDeflectSetPriorityFromLogicalSize(body);
  }
  state->moveSpeed = 0.0f;
  state->timeout = kTimeout;
  actor::actorBodyAnimSetAnimSafe(actorBody, kAnimStand1);
  entityBodyPinataHaloDestruct(&body->_halo, nullptr);
  support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 1, 1, 1);
  const auto* params = reinterpret_cast<const entityStatePinataExplodeParams_s*>(objParams);
  libcmt::strncpy_s(state->reformShaftTexture, kExplodeTextureAidSize, params->reformShaftTexture, kExplodeTextureAidSize - 1);
  libcmt::strncpy_s(state->reformParticleTexture, kExplodeTextureAidSize, params->reformParticleTexture, kExplodeTextureAidSize - 1);
  BodyFlag(body, kFlagHidden) = 0;
  SetTargetGroupDisabled(body, true);
  return 1;
}
DETIP_NATIVE(sub_8241AD70, entityStatePinataExplode_meInstConstruct);

// entityStatePinataExplode_meInstDestruct(state): the body's net sync state bits cleared, the actor's hits made again,
// a body that does not deflect deflecting again, the model no longer exploding, the spin bits freed, the pieces let go,
// the effect finished and the body's target group enabled.
void entityStatePinataExplode_meInstDestruct(obj::objInst_s* inst) {
  ExplodeInst* state = AsExplode(inst);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  uint32_t& netSyncState = body->pinataBody.hit.ignoreMask;
  netSyncState &= kNetSyncStateKept;
  avatar::avatarInst_s* actor = BodyActor(body);
  actor->_hit.hitMask = 0;
  avatar::avatarHit_meInitialiseHits(actor);
  actor::actorBodyInst_s* own = ActorBodyOf(actor);
  if (own->_hit.deflection.mode != kDeflectOn) {
    actor::actorBodyHitSetDeflectMode(own, 1);
    entityBodyPinataDeflectSetPriorityFromLogicalSize(EntityPinataBodyOf(own));
  }
  avatar::avatarInst_s* const owner = state->explode.explode.ownerAvatar;
  owner->_draw.flags &= ~kModelFlagExploding;
  if (support::supportPinataAvatarExplodeSpinBitData_s* spinBits = state->explode.spinBitData; spinBits != nullptr) {
    gl::glMemFree(spinBits);
  }
  support::supportAvatarExplodeRelease(&state->explode.explode);
  if (fx::effectPinataReform* effect = state->effect; effect != nullptr) {
    fx::effectPinataReform__setStage(effect, kStageDone);
  }
  SetTargetGroupDisabled(body, false);
}
DETIP_NATIVE(sub_8241AF20, entityStatePinataExplode_meInstDestruct);

// entityStatePinataExplode_meInstPreAnim(state, pad): the clock advanced and the timeout run down, removing the actor
// when it runs out (unless it is being deleted already). Until then the pieces are told they arrived once the body says
// so, or, once they move, steered by the pad's main stick at a speed that builds up to 40; the move data's scale stays
// 0.
void entityStatePinataExplode_meInstPreAnim(actor::actorStateInst_s* base, pad::padInfo_s* pad) {
  auto* state = reinterpret_cast<ExplodeInst*>(base);
  const float time = base->time;
  avatar::avatarInst_s* actor = StateActor(base);
  actor::actorBodyInst_s* own = ActorBodyOf(actor);
  const actor::actorMindInst_s* mind = actor::ActorOf(actor)->mind;
  base->time = actor->_timer.secs + time;
  // The original tests the timeout's bits, so a negative zero still counts down.
  if (std::bit_cast<uint32_t>(state->timeout) != 0) {
    const float left = state->timeout - actor->_timer.secs;
    const float timeout = std::max(left, 0.0f);
    state->timeout = timeout;
    if (timeout == 0.0f) {
      if (actor->deleteListNode.prevPtr != nullptr) {
        return;
      }
      scene::meRecursiveRemove(actor->tickTreeNode.childPtr, actor);
      scene::meRemoveInst(actor);
      return;
    }
  }
  if (BodyFlag(EntityPinataBodyOf(own), kFlagArrived) != 0) {
    state->explode.arrived = 1;
  } else if (state->explode.startMove != 0) {
    const float step = mind->actor->_timer.secs;
    const float speed = state->moveSpeed + step * kPieceAcceleration;
    state->moveSpeed = speed;
    state->moveSpeed = std::min(kPieceTopSpeed, speed);
    const float* sticks = pad::padInfoGetCurrentFrameSticks(pad);
    ml::mlVec velocity{state->moveSpeed * sticks[0], 0.0f, state->moveSpeed * sticks[1]};
    actor::actorBodyMoveSetWantedVelocity(own, &velocity);
  }
  support::supportPinataActorMoveSetMoveDataScale(own, 0.0f);
}
DETIP_NATIVE(sub_8241B000, entityStatePinataExplode_meInstPreAnim);

// entityStatePinataExplode_meInstPostAnim(state): the reform ticked, asking for the transition out once it is done;
// the effect started when there is none, and its stage set from the reform's mode until it reports the effect finished.
void entityStatePinataExplode_meInstPostAnim(actor::actorStateInst_s* base) {
  auto* state = reinterpret_cast<ExplodeInst*>(base);
  support::supportPinataAvatarExplodeReform_s& explode = state->explode;
  if (support::supportPinataAvatarExplodeReformTick(&explode) != 0) {
    pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&PinataBody(base)->pinataBody, kTransitionReformed);
    base->wantedStateId = kStateStand;
  }
  if (state->effect == nullptr) {
    entityStatePinataExplode_meStartEffect(state);
  }
  fx::effectPinataReform* effect = state->effect;
  if (effect == nullptr) {
    return;
  }
  int32_t stage;
  switch (explode.reformMode) {
    case 1:
      stage = 2 + (explode.startMove != 0 ? 1 : 0);
      break;
    case 2:
      stage = 4;
      break;
    case 3:
      stage = 5;
      break;
    default:
      stage = explode.explode.mode != support::kExplodeBursting ? 1 : 0;
      break;
  }
  if (fx::effectPinataReform__setStage(effect, stage) != 0) {
    state->effect = nullptr;
  }
}
DETIP_NATIVE(sub_8241B158, entityStatePinataExplode_meInstPostAnim);

// entityStatePinataExplode_meInstMessage(state, msg): the state transition message answered with the transition out:
// 125 for transition 28, 127 for any other, no button. (The original leaves the state in r3; natively 0.)
uint32_t entityStatePinataExplode_meInstMessage([[maybe_unused]] obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  auto* transition = reinterpret_cast<entityMsgStateTransition_s*>(msg);
  transition->value = 0;
  transition->transition = transition->transition == kTransitionExplode ? kTransitionExplodeAnswer : kTransitionOtherAnswer;
  return 0;
}
DETIP_NATIVE(sub_8241B228, entityStatePinataExplode_meInstMessage);

// entityStatePinataExplode_meStartEffect(state): a new effectPinataReform in the actor's scene, with the state's shaft
// and particle textures (none when it cannot be allocated).
void entityStatePinataExplode_meStartEffect(entityStatePinataExplodeInst_s* state) {
  avatar::avatarInst_s* actor = StateActor(&state->state);
  void* memory = Allocate(sizeof(fx::effectPinataReform));
  if (memory == nullptr) {
    state->effect = nullptr;
    return;
  }
  state->effect = fx::effectPinataReform__effectPinataReform(static_cast<fx::effectPinataReform*>(memory), actor->scene, actor, state->reformShaftTexture, state->reformParticleTexture);
}
DETIP_NATIVE(sub_8241B258, entityStatePinataExplode_meStartEffect);

// entityStatePinataExplodeInst_Serialise(stream, state): an explode state instance (512 bytes on the guest): explode,
// moveSpeed, reformShaftTexture, reformParticleTexture, timeout; a read stream (or its stub) starts the effect again.
int32_t entityStatePinataExplodeInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataExplodeInst_s* state) {
  using namespace serialise;
  actor::SetSize<entityStatePinataExplodeInst_s>(stream);
  actor::SerialiseMember(stream, &state->explode, "explode", kNodeExplodeReform, 1, support::supportPinataAvatarExplodeReform_Serialise);
  RWFloat(stream, &state->moveSpeed, "moveSpeed");
  actor::SerialiseMember(stream, &state->reformShaftTexture, "reformShaftTexture", kNodeAssetIdText, 1, [&] { audio::assetIdText_Serialise(stream, state->reformShaftTexture); });
  actor::SerialiseMember(stream, &state->reformParticleTexture, "reformParticleTexture", kNodeAssetIdText, 1, [&] { audio::assetIdText_Serialise(stream, state->reformParticleTexture); });
  RWFloat(stream, &state->timeout, "timeout");
  const uint32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    entityStatePinataExplode_meStartEffect(state);
  }
  return 1;
}
DETIP_NATIVE(sub_8241B2C8, entityStatePinataExplodeInst_Serialise);

// The explode state's instance serialiser handed to the serialise module by its class node type (10000 and the class
// id). Native only, unmarked: the guest's table of them is constant data. Runs once before a native load.
void entityStatePinataExplodeSerialiseInstall() {
  constexpr uint32_t kClassNodeTypeBase = 10000;
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + kDefIdEntityStatePinataExplode), serialise::SerialiseFuncOf<entityStatePinataExplodeInst_s, entityStatePinataExplodeInst_Serialise>);
}

}  // namespace detip::native::entity
