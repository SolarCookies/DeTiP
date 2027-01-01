// entity_strategy_pinata_animal_id_pestselectbehaviour, native: how a sour pest picks its next bad behaviour: the
// garden's totem head can send it away, else its preferred and secondary specialised strategies come first, then its
// own selector.

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStrategyLeave = 1096;
constexpr int32_t kGardenRegionGarden = 3;
constexpr float kLeaveTime = 120.0f;  // 821613FC

// The node types of the selector and its entries.
constexpr uint32_t kNodeSelector = static_cast<uint32_t>(-22489);       // entityStrategyPinataSelector_s
constexpr uint32_t kNodeSelectorEntry = static_cast<uint32_t>(-22490);  // entityStrategyPinataSelectorEntryInst_s
constexpr uint32_t kRuntimeEntries = 7;

}  // namespace

// entityStrategyPinataAnimalIdPestSelectBehaviourCanDo(strategy): 1 for a sour pest in the garden that is not leaving
// and below all three harm limits (its leave timer then restarts at 120 seconds), else 0.
float entityStrategyPinataAnimalIdPestSelectBehaviourCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataMsg_Send_IsPestSour(actor) != 0 && entityStrategyPinataAnimalIdPestExitGardenIfNeeded(strategy, 0) == 0) {
    stats::statsCommon_s* params = ActorParams(Actor(strategy));
    const entityStrategyPinataAnimalPestSelectBehaviour_s& pest = strategy->_pestSelectBehaviour;
    const bool belowLimits = pest.numTimesBadBehaviourDone < *stats::statsActorAnimalGetPestMaxBadBehaviours(params) && pest.numTimesCoughDone < *stats::statsActorAnimalGetPestMaxCoughs(params) && pest.numTimesSecondaryBehavioursDone < *stats::statsActorAnimalGetPestMaxSecondaryBehaviours(params);
    if (belowLimits) {
      strategy->_pestSelectBehaviour.leaveTimer = kLeaveTime;
      if (support::supportPinataAvatarGetGardenRegionAtPosition(actor) == kGardenRegionGarden) {
        return 1.0f;
      }
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8247F208, entityStrategyPinataAnimalIdPestSelectBehaviourCanDo);

// entityStrategyPinataAnimalIdPestSelectBehaviourInit(strategy): a pest whose totem head is turned on leaves (marked
// leaving, the harm strategies blocked, strategy 1096 tried). Otherwise it tries its preferred specialised strategy
// (unless the delay runs), then its secondary one, then lets its own selector pick.
void entityStrategyPinataAnimalIdPestSelectBehaviourInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  stats::statsCommon_s* stats = AvatarStats(actor);
  garden::gardenMain_s* totemPole = app::appSceneGetGarden(actor->scene);
  avatar::avatarInst_s* head = garden::gardenTotemPoleGetHeadFromTag(totemPole, stats::statsCommonGetTotemPoleTag(stats));
  if (head != nullptr && support::supportPinataMsg_Send_GetTurnedOn(head) != 0) {
    BodyFlag(actor, kBodyLeaving) = 1;
    BlockHarm(strategy);
    TryToDo(strategy, kStrategyLeave);
    return;
  }
  entityStrategyPinataAnimalPestSelectBehaviour_s* pest = &strategy->_pestSelectBehaviour;
  if (!(pest->badBehaviourDelayTime > 0.0f)) {
    const int32_t preferred = meGetPreferredSpecialisedPestStrategyId(strategy);
    if (TryToDo(strategy, preferred) != 0) {
      return;
    }
  }
  const int32_t secondary = meGetSecondarySpecialisedPestStrategyId(strategy);
  if (secondary != kStrategyIdNone && TryToDo(strategy, secondary) != 0) {
    return;
  }
  entityStrategyPinataSelector_s* selector = &pest->_selector;
  if (meBuildCanDoTable(strategy, Actor(strategy), selector, selector->runtime, &selector->totalWeight) == 0) {
    return;
  }
  if (entityStrategyPinataSelectorSelect(selector, strategy, &pest->selectedStrategyId) == 0) {
    return;
  }
  strategy->dontSwapTargetHandles = 1;
  actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(pest->selectedStrategyId));
}
DETIP_NATIVE(sub_8247F2E0, entityStrategyPinataAnimalIdPestSelectBehaviourInit);

// entityStrategyPinataAnimalIdPestSelectBehaviourRelease(strategy): nothing selected.
void entityStrategyPinataAnimalIdPestSelectBehaviourRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_pestSelectBehaviour.selectedStrategyId = kStrategyIdNone;
}
DETIP_NATIVE(sub_8247F448, entityStrategyPinataAnimalIdPestSelectBehaviourRelease);

// entityStrategyPinataAnimalIdPestSelectBehaviourTick(strategy): nothing was picked: the harm strategies blocked, and
// the animal picks something else to do.
void entityStrategyPinataAnimalIdPestSelectBehaviourTick(entityStrategyPinataAnimalInst_s* strategy) {
  BlockHarm(strategy);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8247F458, entityStrategyPinataAnimalIdPestSelectBehaviourTick);

// meGetPreferredSpecialisedPestStrategyId(strategy): the harm a pest species prefers, by its tag (none, 1000, for
// the rest): 64 1152, 102 1171, 107 1162, 110 1170, 127 1163, 146 1160, 147 1157, 148 1149, 150 1154, 155 1167, 156
// 1169, 160 1159.
int32_t meGetPreferredSpecialisedPestStrategyId(entityStrategyPinataAnimalInst_s* strategy) {
  switch (Actor(strategy)->_pinata.tag) {
    case 64:
      return 1152;
    case 102:
      return 1171;
    case 107:
      return 1162;
    case 110:
      return 1170;
    case 127:
      return 1163;
    case 146:
      return 1160;
    case 147:
      return 1157;
    case 148:
      return 1149;
    case 150:
      return 1154;
    case 155:
      return 1167;
    case 156:
      return 1169;
    case 160:
      return 1159;
    default:
      return kStrategyIdNone;
  }
}
DETIP_NATIVE(sub_8247F4A8, meGetPreferredSpecialisedPestStrategyId);

// meGetSecondarySpecialisedPestStrategyId(strategy): the second harm of a pest species: 147 1158, 160 1150, none for
// the rest.
int32_t meGetSecondarySpecialisedPestStrategyId(entityStrategyPinataAnimalInst_s* strategy) {
  switch (Actor(strategy)->_pinata.tag) {
    case 147:
      return 1158;
    case 160:
      return 1150;
    default:
      return kStrategyIdNone;
  }
}
DETIP_NATIVE(sub_8247F6C0, meGetSecondarySpecialisedPestStrategyId);

// entityStrategyPinataAnimalPestSelectBehaviour_Serialise(stream, pest): the pest's common state (116 bytes):
// numTimesCoughDone, numTimesBadBehaviourDone, numTimesSecondaryBehavioursDone, leaveTimer, _selector,
// selectedStrategyId, badBehaviourDelayTime and the selector's runtimeTable of 7 entries.
int32_t entityStrategyPinataAnimalPestSelectBehaviour_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalPestSelectBehaviour_s* pest) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalPestSelectBehaviour_s)));
  serialise::RWInt(stream, &pest->numTimesCoughDone, "numTimesCoughDone");
  serialise::RWInt(stream, &pest->numTimesBadBehaviourDone, "numTimesBadBehaviourDone");
  serialise::RWInt(stream, &pest->numTimesSecondaryBehavioursDone, "numTimesSecondaryBehavioursDone");
  serialise::RWFloat(stream, &pest->leaveTimer, "leaveTimer");
  serialise::RWStructure(stream, &pest->_selector, "_selector", kNodeSelector, 1, entityStrategyPinataSelectorInst_Serialise);
  serialise::RWIntLeaveSuccess(stream, &pest->selectedStrategyId, "selectedStrategyId");
  serialise::RWFloat(stream, &pest->badBehaviourDelayTime, "badBehaviourDelayTime");
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint32_t i = 0; i < kRuntimeEntries; ++i) {
    serialise::RWStructure(stream, &pest->runtimeTable[i], "runtimeTable", kNodeSelectorEntry, 1, entityStrategyPinataSelectorEntryInst_Serialise);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_8247F890, entityStrategyPinataAnimalPestSelectBehaviour_Serialise);

}  // namespace detip::native::entity
