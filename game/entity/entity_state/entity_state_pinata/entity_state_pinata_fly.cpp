// entity_state_pinata_fly, native: the fly state: a flyer steered by its stick through hover, glide and flap anims
// chosen by its speed (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly.cpp).

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_pending.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_support.h"
#include "game/ml/ml_serialise.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_actor.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::entity {

using namespace statepinata;
namespace {

using FlyInst = entityStatePinataFlyInst_s;
using FlightModel = stats::statsActorMovementFlightModel_s;

// The abilities the state suspends (supportPinataMsg_Send_AbilityModify ids): select and hit by the spade.
constexpr uint32_t kAbilitySelectBySpade = 5;
constexpr uint32_t kAbilityHitBySpade = 6;

// The node type of an anim's data.
constexpr uint32_t kNodeAnimData = static_cast<uint32_t>(-24535);

// The body state a remote pinata leaves for when no transition says where (retail id).
constexpr uint32_t kStateRemoteDefault = 106;

// The anims the state names.
constexpr char kAnimFlyOutOf[] = "flyoutof";
constexpr char kAnimFly[] = "fly";

// The garden region a landing pinata is warped to a safe spot of.
constexpr uint32_t kSafeRegionGarden = 2;

// The objInst_s dirty flag a moving state sets on its actor each frame.
constexpr uint32_t kDirtyMoving = 0x2000;

// The workspace buttons the flight leaves by and the transitions they take (retail numbers).
constexpr uint32_t kButtonsLand = 16390;
constexpr uint32_t kButtonsPath = 32774;
constexpr uint32_t kButtonsPathOther = 12289;
constexpr uint32_t kTransitionQuickStand = 99;
constexpr uint32_t kTransitionStand = 98;
constexpr uint32_t kTransitionLand = 66;
constexpr uint32_t kTransitionPath = 63;
constexpr uint32_t kTransitionPathOther = 64;
constexpr uint32_t kTransitionFlyAgain = 32;
constexpr uint32_t kTransitionFlyAgainOther = 33;
constexpr uint32_t kTransitionLandOther = 67;
constexpr uint32_t kTransitionNotTaken = 125;  // the answer to a transition the state does not take
constexpr uint32_t kTransitionDefault = 127;   // any other transition: the stand transition's buttons

constexpr float kAnimRateBase = 5.0f;                                     // 0x820E6E90
constexpr float kAnimRateCapShare = std::bit_cast<float>(0x3E99999Au);   // 0.3 (0x8210AA10)
constexpr float kAnimChangeDelay = std::bit_cast<float>(0x3E99999Au);    // 0.3 (0x8210AA10)
constexpr float kHoverRise = 10.0f;                                       // 0x8210A9F4
constexpr float kHoverSpeed = 2.0f;                                       // 0x820E6F80
constexpr float kFlapPush = 1.5f;                                         // 0x820F5AA8
constexpr float kKeepsUp = std::bit_cast<float>(0x3F7D70A4u);            // 0.99
constexpr float kRisingFast = 20.0f;
constexpr float kCeiling = 160.0f;                                        // 0x821618F4: above it the flyer sinks
constexpr float kSink = -1.0f;                                            // 0x820F5ABC
constexpr float kTurnRadiusScale = 50.0f;                                 // 0x820E74EC
constexpr float kBlendRates[] = {5.0f, 16.0f, 4.0f};                      // 0x820E6E90, 0x8200843C, 0x8216118C
constexpr float kAccelerationScale = 5.0f;                                // 0x820E6E90

FlyInst* AsFly(obj::objInst_s* inst) {
  return reinterpret_cast<FlyInst*>(inst);
}

FlyInst* AsFly(actor::actorStateInst_s* state) {
  return reinterpret_cast<FlyInst*>(state);
}

// value clamped to the range of a and b, whichever is larger (the original's two branch orders, NaN passing through).
float ClampBetween(float value, float a, float b) {
  if (a > b) {
    if (value > a) {
      return a;
    }
    return std::max(value, b);
  }
  if (value < a) {
    return a;
  }
  return std::min(value, b);
}

// The anim of a variation an anim's data holds, null past the three it has room for (the original reads on into the
// fields after them).
const anim::animTableEntry_s* VariationAnim(const entityStatePinataFlyAnimData_s* animData, int32_t variation) {
  if (variation < 0 || static_cast<uint32_t>(variation) >= kFlyAnimVariations) {
    return nullptr;
  }
  return animData->anim[variation];
}

// The body's path movement cleared: no nodes, no avatars.
void ResetPathMovement(entityBodyPinataInst_s* body) {
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  movement.nextNodeIdx = -1;
  for (int32_t& node : movement.prevNodeIdx) {
    node = -1;
  }
  for (int32_t& node : movement.avoidNodeIdx) {
    node = -1;
  }
  movement.avoidAvatar = nullptr;
  movement.avatarInFront = nullptr;
}

// The paths a local pinata's body is on, popped (entityBodyPinataPathPop, inlined) for as long as the pinata is this
// box's own, until the path left on top is the list's base. The original reads an empty stack's path at guest address
// 0; natively an empty stack ends the pops.
void PopLocalPaths(entityBodyPinataInst_s* body) {
  for (;;) {
    avatar::avatarInst_s* actor = BodyActor(body);
    if (!IsLocal(actor)) {
      return;
    }
    ds::dsList2_s* list = &body->pathList;
    uint8_t* const top = list->top;
    if (top == list->base) {
      return;
    }
    auto* path = reinterpret_cast<entityBodyPinataPath_s*>(top - list->blockSize);
    uint8_t* const bottom = list->base;
    if (path->isOccupied != 0) {
      entityBodyPinataPathSetOccupied(actor, body, 0);
    }
    if (reinterpret_cast<uint8_t*>(path) != bottom) {
      ds::dsList2RemoveBlockQuick(list, path);
    } else {
      ResetPathMovement(body);
      if (BodyFlag(body, kFlagOnPathNode) != 0) {
        BodyFlag(body, kFlagOnPathNode) = 0;
        if (scene::scenePinataTriggerAvatar_s* trigger = pinataactor::PinataActorOf(actor)->triggerActivator; trigger != nullptr) {
          trigger->enabled = 1;
        }
      }
    }
    uint8_t* const newTop = list->top;
    entityBodyPinataPath_s* below = nullptr;
    if (newTop != list->base) {
      below = reinterpret_cast<entityBodyPinataPath_s*>(newTop - list->blockSize);
      if (below != nullptr && path->pathAvatar.get() != below->pathAvatar.get()) {
        ResetPathMovement(body);
      }
    }
    if (reinterpret_cast<uint8_t*>(below) == bottom) {
      return;
    }
  }
}

// An anim's data set up from its label: the label kept, its variations counted in the anim table and looked up as
// "<label><n>" (in the body's anim set first); no variation takes the label itself, a negative count the "fly" anim.
// A variation past the three the data has room for is not kept (the original writes it over the fields after them).
void SetUpAnimData(entityBodyPinataInst_s* body, entityStatePinataFlyAnimData_s* animData, const char* label) {
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  char name[kFlyAnimLabelSize];
  libcmt::strncpy_s(animData->animLabel, kFlyAnimLabelSize, label, kFlyAnimLabelSize - 1);
  animData->maxAnimVariations = avatar::avatarAnimTableGetAnimCount(actorBody->actor, label);
  animData->variationCounter = 0;
  const int32_t count = animData->maxAnimVariations;
  if (count == 0) {
    animData->anim[0] = actor::actorBodyAnimGetAnimTableEntry(actorBody, label);
    return;
  }
  if (count < 0) {
    animData->anim[0] = actor::actorBodyAnimGetAnimTableEntry(actorBody, kAnimFly);
    return;
  }
  int32_t variation = 1;
  do {
    libcmt::sprintf_s(name, kFlyAnimLabelSize, "%s%d%s", animData->animLabel, variation, "");
    const char* postfix = actorBody->_anim.animPostfixSet != 0 ? actorBody->_anim.animPostfix : nullptr;
    avatar::avatarInst_s* actor = actorBody->actor;
    const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(actor, name, postfix);
    if (entry == nullptr && postfix != nullptr) {
      entry = avatar::avatarAnimTableGetAnimTableEntry(actor, name, nullptr);
    }
    if (static_cast<uint32_t>(variation - 1) < kFlyAnimVariations) {
      animData->anim[variation - 1] = entry;
    }
    ++variation;
  } while (variation - 1 < animData->maxAnimVariations);
}

}  // namespace

// entityStatePinataFly_meGetSize(sizeInfo): the sizes of a pinata fly state and of its parameters (408 and 304 bytes on
// the guest).
void entityStatePinataFly_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataFlyInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataFlyParams_s);
}
DETIP_NATIVE(sub_8241DA00, entityStatePinataFly_meGetSize);

// entityStatePinataFlyClassFuncGet(): the pinata fly state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots. (The original's first call returns what the base init leaves in r3;
// natively every call returns the table.)
obj::objFunc_s* entityStatePinataFlyClassFuncGet() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return actor::ClassFuncGet(table, [] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataFly_meGetSize;
    funcs->obj.constructor = entityStatePinataFly_meInstConstruct;
    funcs->obj.destructor = entityStatePinataFly_meInstDestruct;
    funcs->obj.message = entityStatePinataFly_meInstMessage;
    funcs->preAnim = entityStatePinataFly_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_8241DA18, entityStatePinataFlyClassFuncGet);

// entityStatePinataFly_meSetMode(state, body, mode): the state's mode and its entry (leaving Fly clears the body's
// flying flag): Fly marks it flying and loads the current anim; FlyOutOf asks for the exit transition, levels the actor
// keeping its yaw and plays the out anim, going straight on to Done without one; Done asks for the exit transition
// again and picks the next state from it (106 for a remote pinata with none).
void entityStatePinataFly_meSetMode(entityStatePinataFlyInst_s* state, entityBodyPinataInst_s* body, uint32_t mode) {
  if (state->mode == mode) {
    return;
  }
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  for (;;) {
    if (state->mode == kFlyModeFly) {
      BodyFlag(body, kFlagFlying) = 0;
    }
    state->mode = mode;
    if (mode == kFlyModeFly) {
      BodyFlag(body, kFlagFlying) = 1;
      entityStatePinataFly_meLoadAnim(body, &state->animationData[state->currentAnim]);
      return;
    }
    if (mode == kFlyModeFlyOutOf) {
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
      avatar::avatarInst_s* actor = BodyActor(body);
      ml::mlRot_s rotation;
      avatar::avatarRotGetPYR(actor, &rotation);
      rotation.r = 0.0f;
      rotation.p = 0.0f;
      actor::actorBodyRotationSetZeroWantedRotButKeepYaw(actorBody);
      avatar::avatarRotSetPYR(actor, &rotation);
      if (actor::actorBodyInst_s* own = ActorBodyOf(actor); own != nullptr) {
        actor::actorBodyRotationClearWantedRotation(own);
      }
      if (actor::actorBodyAnimSetAnimSafe(actorBody, kAnimFlyOutOf) != 0) {
        return;
      }
      mode = kFlyModeDone;
      if (state->mode == mode) {
        return;
      }
      continue;
    }
    if (mode == kFlyModeDone) {
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
      actor::actorBodyRotationSetZeroWantedRotButKeepYaw(actorBody);
      uint32_t next = entityStatePinataFly_meGetStateFromTransition(state, state->exitStateTransition);
      if (!IsLocal(StateActor(&state->state)) && next == 0) {
        next = kStateRemoteDefault;
      }
      state->state.wantedStateId = next;
    }
    return;
  }
}
DETIP_NATIVE(sub_8241DAA0, entityStatePinataFly_meSetMode);

// entityStatePinataFly_meInstConstruct(state, params, fromStream): a new fly state pops the paths of a local pinata,
// sets up its three anims (hover, glide, flap) from the parameters, keeps the spade abilities and suspends them. Every
// state then takes its anim speeds from the stats' flight model and its transitions from the parameters, starting on
// the flap anim. A new state also sets the turn rate (the gliding one with the glide flag), pushes the body's rotation
// blends and acceleration, asks the body's top fly speed, stops affecting the A star search and starts flying. Always
// succeeds. Without stats the original reads the speeds from guest address 0 on.
int32_t entityStatePinataFly_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  FlyInst* state = AsFly(inst);
  const auto* params = reinterpret_cast<const entityStatePinataFlyParams_s*>(objParams);
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  const uint8_t glide = BodyFlag(body, kFlagGlide);
  if (fromStream == 0) {
    const uint32_t* abilities = JuiceOf(actor)->abilities;
    body->pinataBody._netsync.isStateTransitionSet = 0;
    PopLocalPaths(body);
    for (uint32_t i = 0; i < kFlyAnims; ++i) {
      SetUpAnimData(body, &state->animationData[i], params->animLabels[i]);
    }
    state->oldSelectBySpade = abilities[kAbilitySelectBySpade];
    state->oldHitBySpade = abilities[kAbilityHitBySpade];
    support::supportPinataMsg_Send_AbilityModify(actor, kAbilitySelectBySpade, 0);
    support::supportPinataMsg_Send_AbilityModify(actor, kAbilityHitBySpade, 0);
  }

  const FlightModel* flight = stats::statsActorMovementGetFlightModel(ActorStats(actor));
  entityStatePinataFlyAnimData_s& hover = state->animationData[kFlyAnimHover];
  entityStatePinataFlyAnimData_s& glideAnim = state->animationData[kFlyAnimGlide];
  entityStatePinataFlyAnimData_s& flap = state->animationData[kFlyAnimFlap];
  hover.animSpeedMin = 1.0f;
  hover.animSpeedMax = flight->hoverAnimSpeedMax;
  hover.fractionMax = flight->hoverSpeedMax;
  glideAnim.animSpeedMin = 1.0f;
  glideAnim.animSpeedMax = 1.0f;
  glideAnim.fractionMax = flight->glideSpeedMax;
  flap.animSpeedMin = flight->flyAnimSpeedMin;
  flap.animSpeedMax = flight->flyAnimSpeedMax;
  state->currentAnim = kFlyAnimFlap;
  flap.fractionMax = flight->flySpeedMax;
  state->changeAnimTimer = 0.0f;
  state->standTransition = params->standTransition;
  state->standQuickTransition = params->standQuickTransition;
  state->hasStarted = 0;
  if (fromStream != 0) {
    return 1;
  }

  const stats::statsActorCommon_s* stats = ActorStats(actor);
  const stats::statsActorMovement_s& movement = stats->movement;
  const bool glideTurn = glide != 0 && movement.db.playerControlled.useRegularWalkValues == 0;
  state->turnRate = glideTurn ? movement.db.playerControlled.fly.turnRate : movement.db.fly.turnRate;
  actor::actorBodyRotationBlend_s& blend = actorBody->_rotation.blend;
  ++blend.index;
  actor::actorBodyRotationSetBlendDefaults(actorBody);

  const float turnRadius = glideTurn ? movement.db.playerControlled.fly.acceleration : movement.db.fly.acceleration;
  // Three rotation blends from the top of the stack (every other entry): none, the turn rate, and 5, 16 and 4.
  const float radius = turnRadius * kTurnRadiusScale;
  actor::actorBodyRotationBlendValues_s* values = &blend.values[0][0];
  for (uint32_t i = 0; i < actor::kBodyRotationAxes; ++i) {
    actor::actorBodyRotationBlendValues_s& entry = values[blend.index + i * 2];
    entry.min = 0.0f;
    entry.max = state->turnRate;
    entry.scaling = kBlendRates[i];
  }

  // The acceleration pushed: the current one kept as the stacked one, the new one 5 and the turning radius.
  actor::actorBodyMoveAcceleration_s& acceleration = actorBody->_move.acceleration;
  const float currentMax = acceleration.current.accelMax;
  acceleration.current.accelMax = radius;
  const float currentScale = acceleration.current.accelScale;
  acceleration.current.accelScale = kAccelerationScale;
  acceleration.stacked.accelScale = currentScale;
  acceleration.stacked.accelMax = currentMax;
  ++acceleration.stackSize;

  state->maxSpeed = entityBodyPinataGetMaxFlySpeed(body);
  pinataobj::pinataobjAffectAStar(actor, 0);
  actorBody->_input.mainStickTranslationMode = 1;
  actorBody->_input.subStickTranslationMode = 1;
  state->mode = kFlyModeFly;
  BodyFlag(body, kFlagFlying) = 1;
  entityStatePinataFly_meLoadAnim(body, &state->animationData[state->currentAnim]);
  BodyFlag(body, kFlagHovering) = 1;
  BodyFlag(body, kFlagKnockedBack) = 1;
  BodyFlag(body, kFlagCleared5) = 0;
  BodyFlag(body, kFlagCleared67) = 0;
  BodyFlag(body, kFlagCleared56) = 0;
  body->noFlyTimer = 0.0f;
  return 1;
}
DETIP_NATIVE(sub_8241DC08, entityStatePinataFly_meInstConstruct);

// entityStatePinataFly_meInstDestruct(state): a no fly period begun, the body's rotation blend popped and its
// acceleration popped back to the stacked one, the turning circle back at its default, the actor back in path finding,
// the body no longer flying, hovering or knocked back, the actor's spade abilities back, and the body moved by its
// velocity except upwards.
void entityStatePinataFly_meInstDestruct(obj::objInst_s* inst) {
  FlyInst* state = AsFly(inst);
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  entityBodyPinataNoFlyPeriodBegin(body);
  --actorBody->_rotation.blend.index;
  actor::actorBodyMoveAcceleration_s& acceleration = actorBody->_move.acceleration;
  acceleration.current.accelScale = acceleration.stacked.accelScale;
  --acceleration.stackSize;
  acceleration.current.accelMax = acceleration.stacked.accelMax;
  entityBodyPinataSetDefaultTurningCircleRadius(body);
  pinataobj::pinataobjAffectAStar(actor, 1);
  BodyFlag(body, kFlagFlying) = 0;
  BodyFlag(body, kFlagHovering) = 0;
  BodyFlag(body, kFlagKnockedBack) = 0;
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilitySelectBySpade, state->oldSelectBySpade);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityHitBySpade, state->oldHitBySpade);
  support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 1, 1, 0);
}
DETIP_NATIVE(sub_8241E1B8, entityStatePinataFly_meInstDestruct);

// entityStatePinataFly_meProcessTransitionMsg(state, msg): the buttons that take a transition from the fly (the
// message's value): fly again (32, 33) none, and not taken (125) while flying; the path and landing queries (63, 64,
// 66, 67) the node's; the stand (98) and quick stand (99) their transitions' buttons; any other becomes 127 with the
// stand transition's buttons. Split off the message handler in retail (0x8241ED10).
void entityStatePinataFly_meProcessTransitionMsg(actor::actorStateInst_s* base, obj::objMsg_s* msg) {
  FlyInst* const state = AsFly(base);
  auto* const transition = actor::AsMsg<entityMsgStateTransition_s>(msg);
  switch (transition->transition) {
    case kTransitionFlyAgain:
    case kTransitionFlyAgainOther:
      transition->value = 0;
      if (state->mode == kFlyModeFly) {
        transition->transition = kTransitionNotTaken;
      }
      return;
    case kTransitionPath:
    case kTransitionPathOther:
    case kTransitionLand:
    case kTransitionLandOther:
      support::supportPinataActorStatePathProcessGetButtonsMsg(base, msg, 0);
      return;
    case kTransitionStand:
      transition->value = static_cast<int32_t>(state->standTransition.buttonState);
      return;
    case kTransitionQuickStand:
      transition->value = static_cast<int32_t>(state->standQuickTransition.buttonState);
      return;
    default:
      transition->transition = kTransitionDefault;
      transition->value = static_cast<int32_t>(state->standTransition.buttonState);
      return;
  }
}
DETIP_NATIVE(sub_8241ED10, entityStatePinataFly_meProcessTransitionMsg);

// entityStatePinataFly_meInstMessage(state, msg): the state transition message goes to the answering code the linker
// split off; any other message is not handled here. (The original leaves the state in r3; natively 0.)
uint32_t entityStatePinataFly_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id != kMsgStateTransition) {
    return 0;
  }
  entityStatePinataFly_meProcessTransitionMsg(&AsFly(inst)->state, msg);
  return 0;
}
DETIP_NATIVE(sub_8241E4A0, entityStatePinataFly_meInstMessage);

// entityStatePinataFly_meGetAnimationDataIndex(state, body, flightModel, currentSpeed, wantedSpeed): the anim the speeds
// call for: hover (0) below the hover anim's range, flap (2) above the glide's, at gliding pace, or when rising fast;
// else glide (1) while the current speed keeps up with the requested one (gliding or flapping), flap otherwise. A body
// with actor body flag 21 takes its current speed as the wanted one.
uint32_t entityStatePinataFly_meGetAnimationDataIndex(entityStatePinataFlyInst_s* state, entityBodyPinataInst_s* body, const stats::statsActorMovementFlightModel_s* flightModel, float currentSpeed, float wantedSpeed) {
  const float x = state->requestedVel.x;
  const float y = state->requestedVel.y;
  const float maxSpeed = state->maxSpeed;
  const float length = std::sqrt(state->requestedVel.z * state->requestedVel.z + x * x);
  if ((actor::BodyFlags(ActorBodyOf(body))[2] & 0x20) != 0) {
    wantedSpeed = currentSpeed;
  }
  const float speed = state->maxSpeed;
  const int32_t current = state->currentAnim;
  float hoverTop = state->animationData[kFlyAnimHover].fractionMax * speed;
  if (current != kFlyAnimHover) {
    hoverTop *= flightModel->hoverTolerance;
  }
  if (!(wantedSpeed >= hoverTop)) {
    return kFlyAnimHover;
  }
  const float glideTop = state->animationData[kFlyAnimGlide].fractionMax * speed;
  if (wantedSpeed >= glideTop) {
    return kFlyAnimFlap;
  }
  const float glideMin = flightModel->glideMinSpeed * maxSpeed;
  if (wantedSpeed <= glideMin) {
    return kFlyAnimFlap;
  }
  if (y >= kRisingFast) {
    return kFlyAnimFlap;
  }
  const float rising = y * 0.5f + length;
  const float requested = std::min(std::max(0.0f, rising), maxSpeed);
  if (current == kFlyAnimFlap && !(currentSpeed <= requested * kKeepsUp)) {
    return kFlyAnimGlide;
  }
  if (current == kFlyAnimGlide && flightModel->glideTolerance * requested < currentSpeed) {
    return kFlyAnimGlide;
  }
  return kFlyAnimFlap;
}
DETIP_NATIVE(sub_8241EBA8, entityStatePinataFly_meGetAnimationDataIndex);

// entityStatePinataFly_meLoadAnim(body, animData): one of the anim data's variations chosen at random (and kept), set
// when it has an anim.
void entityStatePinataFly_meLoadAnim(entityBodyPinataInst_s* body, entityStatePinataFlyAnimData_s* animData) {
  const int32_t chosen = support::supportPinataActorStateAnimRandomGetNew(animData->maxAnimVariations, &animData->variationCounter, 1);
  animData->variationIndex = chosen;
  if (const anim::animTableEntry_s* entry = VariationAnim(animData, chosen); entry != nullptr) {
    actor::actorBodyAnimSetAnimFromTableEntry(ActorBodyOf(body), entry);
  }
}
DETIP_NATIVE(sub_8241ECA8, entityStatePinataFly_meLoadAnim);

// entityStatePinataFly_meGetStateFromTransition(state, transition): the body state a transition out of flying leads to
// (retail ids): the path's own state for 63 and 64, 80 for 66 and 67, 106 for 98 and 99; none for any other on a local
// pinata, 106 on a remote one.
uint32_t entityStatePinataFly_meGetStateFromTransition(entityStatePinataFlyInst_s* state, uint32_t transition) {
  actor::actorBodyInst_s* body = ActorBody(&state->state);
  switch (transition) {
    case 63:
    case 64:
      return support::supportPinataActorStatePathGetStateId(body, transition);
    case 66:
    case 67:
      return 80;
    case 98:
    case 99:
      return 106;
    default:
      return IsLocal(body->actor) ? 0u : kStateRemoteDefault;
  }
}
DETIP_NATIVE(sub_8241EEA0, entityStatePinataFly_meGetStateFromTransition);

// entityStatePinataFly_meAdjustVelocityForPhysics(state, physics, velocity): the flight's drag on the velocity: the drag
// grows with the bank (up to full at the flight model's bank angle), a glide adds its own, and the horizontal velocity
// keeps 1 less the drag times the step (within [0, 1]). A glide keeps its horizontal speed along the velocity's heading
// and sinks by the flight model's share of the top speed per second. The body wants the velocity and its pitch and yaw,
// and the anim's rate (the turning circle's two words) follows the ground speed.
void entityStatePinataFly_meAdjustVelocityForPhysics(entityStatePinataFlyInst_s* state, const stats::statsActorMovementFlightModel_s* physics, ml::mlVec* velocity) {
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  const avatar::avatarInst_s* mover = ActorBodyOf(actor)->actor;
  const float step = actor->_timer.secs;
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(actor, &rotation);
  const float bankForFull = physics->maxRoll * ml::kDegreesToRadians;
  float drag = physics->rollSlowdown;
  if (!(bankForFull == 0.0f)) {
    // mlFloatClipRange, inlined: the bank's share of the full drag, kept between 0 and the drag.
    const float scaled = (std::fabs(rotation.r) / bankForFull) * drag;
    if (!(drag <= 0.0f)) {
      if (!(scaled > drag)) {
        drag = std::max(0.0f, scaled);
      }
    } else if (!(scaled < drag)) {
      drag = std::min(0.0f, scaled);
    }
  }
  const int32_t anim = state->currentAnim;
  if (anim == kFlyAnimGlide) {
    drag += physics->glideSlowdown;
  }
  const float kept = 1.0f - drag * step;
  const float keep = std::min(std::max(0.0f, kept), 1.0f);
  const float groundSpeed = LengthXZ(mover->velocity);
  if (anim == kFlyAnimGlide) {
    const float x = velocity->x;
    float inverse = LengthXZ(*velocity);
    if (!(inverse == 0.0f)) {
      inverse = 1.0f / inverse;
    }
    const float headingX = x * inverse;
    const float headingZ = velocity->z * inverse;
    const float sink = state->maxSpeed * physics->glideDropRate;
    const float y = velocity->y;
    const float keptX = headingX * keep;
    const float keptZ = headingZ * keep;
    *velocity = {keptX * groundSpeed, y - sink * step, keptZ * groundSpeed};
  } else {
    const float z = velocity->z;
    velocity->x *= keep;
    velocity->z = z * keep;
  }
  float pitch = 0.0f;
  float yaw = 0.0f;
  ml::mlVecGetPitchYaw(velocity, &pitch, &yaw);
  actorBody->_move.wantedDirection = {pitch, yaw, 0.0f};
  actor::actorBodyMoveSetWantedVelocity(actorBody, velocity);
  const float rate = groundSpeed / state->turnRate + kAnimRateBase;
  body->_turningCircle.currentRadius = rate;
  const float cap = rate * kAnimRateCapShare + 1.0f;
  body->_turningCircle.smallestRadius = std::min(cap, rate);
}
DETIP_NATIVE(sub_8241E798, entityStatePinataFly_meAdjustVelocityForPhysics);

// entityStatePinataFly_meInstPreAnim(state, pad): a frame of the flight. Flying (mode 1) the velocity is generated,
// the anim picked and the physics applied (the stats' flight model), the velocity added to the position. Flying out (2)
// the pinata keeps its yaw and, once the anim ends, a pinata of this box is warped to the nearest safe spot in the
// garden (unless the body says not to) and leaves with the stand transition (3). Before flying out the pad's buttons
// can end the flight: the quick stand (99), the stand (through flying out), a landing (66) or a path (63, 64). The
// body's speed is added to its travelled distances.
void entityStatePinataFly_meInstPreAnim(actor::actorStateInst_s* base, pad::padInfo_s* pad) {
  FlyInst* state = AsFly(base);
  actor::actorBodyInst_s* actorBody = ActorBody(base);
  entityBodyPinataInst_s* body = PinataBody(base);
  avatar::avatarInst_s* actor = actorBody->actor;
  const FlightModel* physics = stats::statsActorMovementGetFlightModel(ActorStats(actor));
  base->time += actor->_timer.secs;
  uint32_t& dirty = actor::AsObj(actor)->_netsync.actualDirtyFlags;
  dirty |= kDirtyMoving;
  const uint32_t mode = state->mode;
  if (mode == kFlyModeFly) {
    ml::mlVec velocity;
    support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 1, 1, 1);
    entityStatePinataFly_meGenerateVelocity(state, pad, physics, &velocity);
    entityStatePinataFly_meUpdateCurrentAnimation(state, body, physics, &velocity);
    entityStatePinataFly_meAdjustVelocityForPhysics(state, physics, &velocity);
  } else if (mode == kFlyModeFlyOutOf) {
    support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 1, 1, 0);
    actor::actorBodyRotationSetZeroWantedRotButKeepYaw(actorBody);
    if (avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
      if (IsLocal(actor)) {
        const entityBodyPinataInst_s* own = EntityPinataBodyOf(ActorBodyOf(actor));
        if (BodyFlag(own, kFlagNoSafeLanding) == 0 && BodyFlag(own, kFlagNoSafeLanding2) == 0) {
          ml::mlVec safe;
          support::supportPinataActorGetNearestSafeInRegion(actor, &safe, kSafeRegionGarden, 0, 1);
          support::supportPinataActorPosWarp(actor, &safe);
        }
      }
      state->exitStateTransition = kTransitionStand;
      entityStatePinataFly_meSetMode(state, body, kFlyModeDone);
    }
  }
  if (state->mode < kFlyModeFlyOutOf) {
    supportPinataActorStateWorkspace_s workspace;
    support::supportPinataActorStateGetWorkspace(ActorBody(base), pad, &workspace);
    const uint32_t buttons = workspace.buttons;
    uint32_t transition = 0;
    if (buttons == state->standQuickTransition.buttonState) {
      transition = kTransitionQuickStand;
    } else if (buttons == state->standTransition.buttonState) {
      state->exitStateTransition = kTransitionStand;
      entityStatePinataFly_meSetMode(state, PinataBody(base), kFlyModeFlyOutOf);
    } else if (buttons == kButtonsLand) {
      transition = kTransitionLand;
    } else if (buttons == kButtonsPath) {
      transition = kTransitionPath;
    } else if (buttons == kButtonsPathOther) {
      transition = kTransitionPathOther;
    }
    if (transition != 0) {
      state->exitStateTransition = transition;
      entityStatePinataFly_meSetMode(state, PinataBody(base), kFlyModeDone);
    }
  }
  entityBodyPinataInst_s* own = EntityPinataBodyOf(ActorBodyOf(actor));
  const ml::mlVec& delta = own->pinataBody.actorBody._move.deltaLast;
  const float speed = Length(delta);
  pinataactor::pinataactorBodyInst_s& travelled = own->pinataBody;
  travelled.distanceTravelled += speed;
  travelled.distanceTravelledSinceLastRomance += speed;
  travelled.distanceTravelledSinceLastFight += speed;
}
DETIP_NATIVE(sub_8241E268, entityStatePinataFly_meInstPreAnim);

// entityStatePinataFly_meUpdateCurrentAnimation(state, body, flightModel, velocity): the fly anim the horizontal speeds
// call for (meGetAnimationDataIndex) becomes the wanted one; once the change timer has run out (0.3 seconds after the
// last change) it is loaded, the hover flag following it. The anim then plays at a speed mapped from 0..1 into its
// range: the hover's from the rise and twice the speed over the top speed, the flap's from the push along the flap
// direction and the speed (0.3 of it), the glide at its fixed speed and any other at 1.
void entityStatePinataFly_meUpdateCurrentAnimation(entityStatePinataFlyInst_s* state, entityBodyPinataInst_s* body, const stats::statsActorMovementFlightModel_s* flightModel, ml::mlVec* velocity) {
  avatar::avatarInst_s* actor = BodyActor(body);
  const float wantedSpeed = LengthXZ(*velocity);
  const float currentSpeed = LengthXZ(actor->velocity);
  const uint32_t wanted = entityStatePinataFly_meGetAnimationDataIndex(state, body, flightModel, currentSpeed, wantedSpeed);
  state->wantedAnim = static_cast<int32_t>(wanted);
  if (state->wantedAnim != state->currentAnim) {
    const float timer = state->changeAnimTimer - actor->_timer.secs;
    state->changeAnimTimer = timer;
    if (!(timer > 0.0f)) {
      BodyActor(body)->_anim.forceKeepCycle = 1;
      entityStatePinataFly_meLoadAnim(body, &state->animationData[state->wantedAnim]);
      if (state->currentAnim == kFlyAnimHover) {
        BodyFlag(body, kFlagAnimHover) = 0;
      }
      if (state->wantedAnim == kFlyAnimHover) {
        BodyFlag(body, kFlagAnimHover) = 1;
      }
      state->changeAnimTimer = kAnimChangeDelay;
      state->currentAnim = state->wantedAnim;
    }
  }
  const int32_t current = state->currentAnim;
  float animSpeed;
  if (current == kFlyAnimGlide) {
    animSpeed = state->animationData[kFlyAnimGlide].animSpeedMin;
  } else if (static_cast<uint32_t>(current) > static_cast<uint32_t>(kFlyAnimFlap)) {
    animSpeed = 1.0f;
  } else {
    const entityStatePinataFlyAnimData_s& data = state->animationData[current];
    float amount;
    if (current == kFlyAnimHover) {
      amount = (velocity->y * kHoverRise + currentSpeed * kHoverSpeed) * (1.0f / state->maxSpeed);
    } else {
      const ml::mlVec& requested = state->requestedVel;
      const float length = Length(requested);
      float push = 1.0f;
      if (!(length == 0.0f)) {
        const ml::mlVec& direction = state->currentDir;
        const float along = Dot(direction, requested);
        push = along / length;
        push = std::max(push, 0.0f);
      }
      const float gain = ((wantedSpeed - currentSpeed) + velocity->y) * push;
      amount = (gain * kFlapPush + currentSpeed * kAnimChangeDelay) / state->maxSpeed;
    }
    animSpeed = ml::mlMap(amount, 0.0f, 1.0f, data.animSpeedMin, data.animSpeedMax);
  }
  avatar::avatarInst_s* animActor = BodyActor(body);
  const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(animActor);
  if (anim::animMixer_s* mixer = animActor->_anim.mixer; mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0, cycle / animSpeed);
  }
}
DETIP_NATIVE(sub_8241E970, entityStatePinataFly_meUpdateCurrentAnimation);

// entityStatePinataFly_meGenerateVelocity(state, pad, physics, velocity): the flyer's velocity from the main stick.
// The stick's direction and push (at the state's top speed) make the requested velocity; without a push the flyer
// stops once it has started, else keeps the avatar's velocity. The climb is the pad's second stick's y when the body's
// input is free (sinking at -1 above 160 units). The body's wanted rotation takes a pitch from the climb and a roll
// from the sideways part of the change of velocity, each clamped to the flight model's limits (degrees); the facing
// follows the yaw.
void entityStatePinataFly_meGenerateVelocity(entityStatePinataFlyInst_s* state, pad::padInfo_s* pad, const stats::statsActorMovementFlightModel_s* physics, ml::mlVec* velocity) {
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  float angle = 0.0f;
  float magnitude = 0.0f;
  support::supportActorBodyInputGetStickMainPolar(actorBody, pad, &angle, &magnitude);
  float climb = 0.0f;
  const actor::actorBodyInput_s& input = actorBody->_input;
  if (input.ignoreThisFrame == 0 && input.disableCount == 0 && input.disableTimer == 0.0f) {
    climb = pad::padInfoGetCurrentFrameSticks(pad)[3];
  }
  ml::mlRot_s rotation;
  avatar::avatarRotGetPYR(actor, &rotation);
  ml::mlVec& requested = state->requestedVel;
  const float yaw = rotation.y;
  float heading = yaw;
  if (magnitude > 0.0f) {
    const float distance = state->maxSpeed * magnitude;
    requested = {};
    heading = angle;
    ml::mlVecMeAddYawDist(&requested, heading, distance);
    state->hasStarted = 1;
  } else if (state->hasStarted != 0) {
    requested = {};
  } else {
    requested = actor->velocity;
  }

  // The change of velocity as a share of the top speed, turned into the flyer's own frame.
  ml::mlVec change = (requested - actor->velocity) / state->maxSpeed;
  ml::mlVecRotateYaw(&change, &change, -yaw);
  if (!(actor->position.y < kCeiling) && climb > 0.0f) {
    climb = kSink;
  }

  // The pitch: the climb (from -1) mapped onto the flight model's pitch range.
  const float pitchLimit = physics->maxPitch * ml::kDegreesToRadians;
  const float pitchShare = (climb - kSink) * 0.5f;
  const float pitch = ClampBetween(pitchLimit + pitchShare * (-pitchLimit - pitchLimit), -pitchLimit, pitchLimit);

  // The roll: the sideways change mapped from the flight model's range onto its roll limit; none when the range is
  // empty.
  const float range = physics->rollSpeedFactor;
  float roll = physics->maxRoll * ml::kDegreesToRadians;
  if (!(range == -range)) {
    const float rollLimit = roll;
    const float share = (-change.x - -range) / (range - -range);
    roll = ClampBetween(share * (rollLimit + rollLimit) - rollLimit, rollLimit, -rollLimit);
  }
  actorBody->_rotation.wantedRot = {pitch, heading, roll};

  // The facing, then the velocity: the requested speed along it and the climb.
  ml::mlVec& forward = state->currentDir;
  forward = {};
  ml::mlVecMeAddYawDist(&forward, yaw, 1.0f);
  const float maxSpeed = state->maxSpeed;
  const float speed = maxSpeed * magnitude;
  const float rise = maxSpeed * climb;
  velocity->x = forward.x * speed;
  velocity->y = rise;
  velocity->z = forward.z * speed;
  requested.y = rise;
}
DETIP_NATIVE(sub_8241E4B8, entityStatePinataFly_meGenerateVelocity);

// entityStatePinataFlyAnimData_Serialise(stream, animData): an anim's data (68 bytes on the guest): animLabel, anim
// (three, as a loop), variationCounter, variationIndex, maxAnimVariations, animSpeedMin, animSpeedMax, fractionMax.
int32_t entityStatePinataFlyAnimData_Serialise(serialise::serialiseStream_s* stream, entityStatePinataFlyAnimData_s* animData) {
  using namespace serialise;
  actor::SetSize<entityStatePinataFlyAnimData_s>(stream);
  RWString(stream, animData->animLabel, kFlyAnimLabelSize, "animLabel");
  stream->isSerialisingLoop = 1;
  for (Ptr<const anim::animTableEntry_s>& anim : animData->anim) {
    RWPointer(stream, &anim, "anim");
  }
  stream->isSerialisingLoop = 0;
  RWInt(stream, &animData->variationCounter, "variationCounter");
  RWInt(stream, &animData->variationIndex, "variationIndex");
  RWInt(stream, &animData->maxAnimVariations, "maxAnimVariations");
  RWFloat(stream, &animData->animSpeedMin, "animSpeedMin");
  RWFloat(stream, &animData->animSpeedMax, "animSpeedMax");
  RWFloat(stream, &animData->fractionMax, "fractionMax");
  return 1;
}
DETIP_NATIVE(sub_8241EFE0, entityStatePinataFlyAnimData_Serialise);

// entityStatePinataFlyInst_Serialise(stream, state): a pinata fly state instance (408 bytes on the guest):
// exitStateTransition, standTransition, standQuickTransition, maxSpeed, changeAnimTimer, turnRate, currentAnim,
// wantedAnim, animationData (three, as a loop), currentDir, requestedVel, mode, hasStarted, oldSelectBySpade,
// oldHitBySpade.
int32_t entityStatePinataFlyInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataFlyInst_s* state) {
  using namespace serialise;
  actor::SetSize<entityStatePinataFlyInst_s>(stream);
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  actor::SerialiseMember(stream, &state->standTransition, "standTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  actor::SerialiseMember(stream, &state->standQuickTransition, "standQuickTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  RWFloat(stream, &state->maxSpeed, "maxSpeed");
  RWFloat(stream, &state->changeAnimTimer, "changeAnimTimer");
  RWFloat(stream, &state->turnRate, "turnRate");
  RWInt(stream, &state->currentAnim, "currentAnim");
  RWInt(stream, &state->wantedAnim, "wantedAnim");
  stream->isSerialisingLoop = 1;
  for (entityStatePinataFlyAnimData_s& animData : state->animationData) {
    actor::SerialiseMember(stream, &animData, "animationData", kNodeAnimData, 1, entityStatePinataFlyAnimData_Serialise);
  }
  stream->isSerialisingLoop = 0;
  actor::SerialiseMember(stream, &state->currentDir, "currentDir", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  actor::SerialiseMember(stream, &state->requestedVel, "requestedVel", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWInt(stream, &state->mode, "mode");
  RWBool(stream, &state->hasStarted, "hasStarted");
  RWBool(stream, &state->oldSelectBySpade, "oldSelectBySpade");
  RWBool(stream, &state->oldHitBySpade, "oldHitBySpade");
  return 1;
}
DETIP_NATIVE(sub_8241F258, entityStatePinataFlyInst_Serialise);

// The fly state's instance serialiser handed to the serialise module by its class node type (10000 and the class id).
// Native only, unmarked: the guest's table of them is constant data. Runs once before a native load.
void entityStatePinataFlySerialiseInstall() {
  constexpr uint32_t kClassNodeTypeBase = 10000;
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + kDefIdEntityStatePinataFly), serialise::SerialiseFuncOf<entityStatePinataFlyInst_s, entityStatePinataFlyInst_Serialise>);
}

}  // namespace detip::native::entity
