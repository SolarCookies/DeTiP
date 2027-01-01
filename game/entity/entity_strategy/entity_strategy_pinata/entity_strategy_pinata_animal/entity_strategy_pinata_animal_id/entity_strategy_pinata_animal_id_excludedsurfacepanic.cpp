// entity_strategy_pinata_animal_id_excludedsurfacepanic, native: the ExcludedSurfacePanic strategy: an animal on a
// surface it cannot stand panics until it is off it (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_excludedsurfacepanic.cpp).

#include <algorithm>
#include <cmath>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id03.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id03.h"
#include "game/obj/obj.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id03;

namespace {

constexpr uint32_t kSubStateDone = 43;
constexpr uint32_t kSubStateExplode = 49;
constexpr uint32_t kSubStateReform = 102;
constexpr uint32_t kSubStatePanic = 126;
constexpr uint32_t kSubStateReformed = 151;

constexpr uint32_t kStrategyIdExplode = 1094;    // its parameters' +64 the explosion's
constexpr int32_t kStrategyIdFallback = 1187;
constexpr uint32_t kRegionGarden = 3;

// The avatar's sound channel the panic plays on, which the channel weights leave alone.
constexpr uint32_t kPanicChannel = 7;

constexpr uint32_t kMsgHappyEvent = 517;  // +4 the event, +8 its value
constexpr uint32_t kHappyEventReformed = 37;
constexpr uint32_t kHappyEventValue = 32000;

constexpr float kSafeRange = 8.0f;    // 0x82152408
constexpr float kReachPerSize = 10.0f;  // 0x8210A9EC +8

// Message 517: a happy meter event of the actor.
struct happyEventMsg_s {
  obj::objMsg_s header;
  uint32_t event;
  uint32_t value;
};

// The channel weights (all but the panic's) set to the actor's sound volume scale, by 0 while scaled, at most 1.
void SetChannelWeights(avatar::avatarInst_s* actor, bool scaled) {
  for (uint32_t channel = 0; channel < avatar::kSfxChannels; ++channel) {
    if (channel == kPanicChannel) {
      continue;
    }
    float weight = actor->_sfx.volumeScale;
    if (scaled) {
      weight *= 0.0f;
    }
    weight = std::min(1.0f, weight);
    actor->_sfx.channelData[channel].sfxUnit.runTimeVolumeScale = weight;
  }
}

// meSelectReformPositionNearLastKnownSafe(strategy, out): the body's last known safe position when it is more than 8
// away and safe, else a destination the search finds near it (within 8 plus ten sizes). 1 when there is one.
int32_t meSelectReformPositionNearLastKnownSafe(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const ml::mlVec safe = AnimalBody(actor)->pinataBody._surfaceMonitor.lastKnownSafeWp;
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  const ml::mlVec delta = pos - safe;
  if (!(Length(delta) <= kSafeRange) && support::supportPinataAStarIsWpSafeForActorX(actor, &safe, 0) != 0) {
    *out = safe;
    return 1;
  }
  const float size = ActorSize(actor);
  const float reach = size * kReachPerSize + kSafeRange;
  return support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, &safe, 1, 0, 1, 0, kSafeRange, reach);
}
DETIP_NATIVE(sub_82455850, meSelectReformPositionNearLastKnownSafe);

}  // namespace

// entityStrategyPinataAnimalIdExcludedSurfacePanicInit(strategy): the animal crosses any surface to get off and cannot
// be interacted with; the panic starts (sub state 126).
void entityStrategyPinataAnimalIdExcludedSurfacePanicInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(actor), 1);
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
  entityStrategyPinataAnimalIdExcludedSurfacePanic_meSetSubState(strategy, kSubStatePanic);
}
DETIP_NATIVE(sub_82455098, entityStrategyPinataAnimalIdExcludedSurfacePanicInit);

// entityStrategyPinataAnimalIdExcludedSurfacePanicRelease(strategy): the panic's sound released (unless the actor is
// waiting to be deleted), reluctant surfaces avoided again, and the animal available again.
void entityStrategyPinataAnimalIdExcludedSurfacePanicRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scene::sceneSfxUnit_s* sfx = &actor->_sfx.channelData[kPanicChannel].sfxUnit;
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (scene::sceneSfxUnitIsActive(app::appSceneGetSfx(actor->scene), sfx) != 0 && static_cast<ds::dsLinkedListNode_s*>(actor->deleteListNode.prevPtr) == nullptr) {
    scene::sceneSfxUnitRelease(app::appSceneGetSfx(actor->scene), sfx);
  }
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(EntityAnimalMindOf(mind), 0);
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 0);
}
DETIP_NATIVE(sub_824550F0, entityStrategyPinataAnimalIdExcludedSurfacePanicRelease);

// entityStrategyPinataAnimalIdExcludedSurfacePanicTick(strategy): panicking (126) the animal explodes once its goals
// are done (unless the player's view sees it), or does something else once its body no longer panics. Reforming (102)
// the channel weights stay at 0 until the goals are done, then come back to the volume scale (151); once reformed the
// happy meter gets event 37 (32000) and the panic is over (43), where the animal does something else.
void entityStrategyPinataAnimalIdExcludedSurfacePanicTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kSubStateDone:
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
      return;
    case kSubStatePanic:
      if (ActorBodyFlags(actor)[kFlagPanics] == 0) {
        entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
        return;
      }
      if (GoalListEmpty(mind) && (actor->_draw.visibilityFlags & 1) == 0) {
        entityStrategyPinataAnimalIdExcludedSurfacePanic_meSetSubState(strategy, kSubStateExplode);
      }
      return;
    case kSubStateReform:
      if (!GoalListEmpty(mind)) {
        SetChannelWeights(actor, true);
        return;
      }
      SetChannelWeights(actor, false);
      entityStrategyPinataAnimalIdExcludedSurfacePanic_meSetSubState(strategy, kSubStateReformed);
      return;
    case kSubStateReformed: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      happyEventMsg_s msg{};
      obj::objMsgInit(&msg.header, kMsgHappyEvent);
      msg.event = kHappyEventReformed;
      msg.value = kHappyEventValue;
      obj::objInstSendMsg(&actor->objectInstance, &msg.header);
      entityStrategyPinataAnimalIdExcludedSurfacePanic_meSetSubState(strategy, kSubStateDone);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_82455160, entityStrategyPinataAnimalIdExcludedSurfacePanicTick);

// entityStrategyPinataAnimalIdExcludedSurfacePanic_meSetSubState(strategy, subState): 126 panics (stands, plays the
// scared transition); 49 explodes, to reform near the last safe position or the nearest safe point of the garden (102
// then reforms there), or without either tries strategy 1187; 151 waits for the reform to end.
void entityStrategyPinataAnimalIdExcludedSurfacePanic_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kSubStateExplode) {
    ml::mlVec* pos = &strategy->_excludedSurfacePanic.reformWp;
    if (meSelectReformPositionNearLastKnownSafe(strategy, pos) == 0 && support::supportPinataActorGetNearestSafeInRegion(Actor(strategy), pos, kRegionGarden, 0, 1) == 0) {
      entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdFallback, &strategy->_selector);
      return;
    }
    const auto* params = reinterpret_cast<const explodeParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategyIdExplode));
    support::supportPinataActorExplodeBegin(actor, reinterpret_cast<const char*>(params->explosion), 1);
    actor = Actor(strategy);
    mind = ActorMind(actor);
    strategy->subState = static_cast<int32_t>(kSubStateReform);
    subState = kSubStateReform;
  }
  switch (subState) {
    case kSubStateReform:
      support::supportPinataActorMindGoalAdd_ReformAtPositionX(mind, &strategy->_excludedSurfacePanic.reformWp);
      return;
    case kSubStatePanic:
      AddGoal(mind, actor::actorMindGoalId_GetStanding);
      AddTransitionThenStand(mind, kTransitionScared);
      return;
    case kSubStateReformed:
      support::supportPinataActorExplodeReformWaitForEnd(actor);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82455558, entityStrategyPinataAnimalIdExcludedSurfacePanic_meSetSubState);

}  // namespace detip::native::entity
