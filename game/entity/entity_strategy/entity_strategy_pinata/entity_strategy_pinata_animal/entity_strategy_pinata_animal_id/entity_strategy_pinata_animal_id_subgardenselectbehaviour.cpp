// entity_strategy_pinata_animal_id_subgardenselectbehaviour, native: how an animal in a sub garden picks what to do,
// by its own selector.

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_strategy/entity_strategy_support_id11.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kGardenRegionGarden = 3;

// The sub garden selector's serialise node types.
constexpr uint32_t kNodeSelector = static_cast<uint32_t>(-22489);       // entityStrategyPinataSelector_s
constexpr uint32_t kNodeSelectorEntry = static_cast<uint32_t>(-22490);  // entityStrategyPinataSelectorEntryInst_s

// The selector's can do table built for the actor: nonzero when any sub garden strategy can be done.
int32_t BuildCanDoTable(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataSelector_s* selector = &strategy->_subGardenSelectBehaviour._selector;
  return meBuildCanDoTable(strategy, Actor(strategy), selector, selector->runtime, &selector->totalWeight);
}

}  // namespace

// entityStrategyPinataAnimalIdSubGardenSelectBehaviourCanDo(strategy): 1 in the garden region of a sub garden scene
// when any sub garden strategy can be done, else 0.
float entityStrategyPinataAnimalIdSubGardenSelectBehaviourCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataAvatarGetGardenRegionAtPosition(actor) == kGardenRegionGarden && support::supportSceneIsThisASubGardenScene(AvatarScene(actor)) != 0) {
    if (BuildCanDoTable(strategy) != 0) {
      return 1.0f;
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82499560, entityStrategyPinataAnimalIdSubGardenSelectBehaviourCanDo);

// entityStrategyPinataAnimalIdSubGardenSelectBehaviourInit(strategy): the selector picks a sub garden strategy, which
// starts.
void entityStrategyPinataAnimalIdSubGardenSelectBehaviourInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataSubSelector_s<2>* behaviour = &strategy->_subGardenSelectBehaviour;
  if (BuildCanDoTable(strategy) == 0) {
    return;
  }
  if (entityStrategyPinataSelectorSelect(&behaviour->_selector, strategy, &behaviour->selectedStrategyId) == 0) {
    return;
  }
  strategy->dontSwapTargetHandles = 1;
  actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(behaviour->selectedStrategyId));
}
DETIP_NATIVE(sub_824995E8, entityStrategyPinataAnimalIdSubGardenSelectBehaviourInit);

// entityStrategyPinataAnimalIdSubGardenSelectBehaviourRelease(strategy): nothing picked.
void entityStrategyPinataAnimalIdSubGardenSelectBehaviourRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_subGardenSelectBehaviour.selectedStrategyId = kStrategyIdNone;
}
DETIP_NATIVE(sub_82499650, entityStrategyPinataAnimalIdSubGardenSelectBehaviourRelease);

// entityStrategyPinataAnimalIdSubGardenSelectBehaviourTick(strategy): nothing was picked: pick something else.
void entityStrategyPinataAnimalIdSubGardenSelectBehaviourTick(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_82499660, entityStrategyPinataAnimalIdSubGardenSelectBehaviourTick);

// entityStrategyPinataAnimalSubGardenSelectBehaviour_Serialise(stream, behaviour): the sub garden selector's state
// (56 bytes on the guest): _selector, selectedStrategyId and the two entries of its runtimeTable.
int32_t entityStrategyPinataAnimalSubGardenSelectBehaviour_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataSubSelector_s<2>* behaviour) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*behaviour)));
  serialise::RWStructure(stream, &behaviour->_selector, "_selector", kNodeSelector, 1, entityStrategyPinataSelectorInst_Serialise);
  serialise::RWIntLeaveSuccess(stream, &behaviour->selectedStrategyId, "selectedStrategyId");
  stream->isSerialisingLoop = 1;
  for (entityStrategyPinataSelectorEntryInst_s& entry : behaviour->runtimeTable) {
    serialise::RWStructure(stream, &entry, "runtimeTable", kNodeSelectorEntry, 1, entityStrategyPinataSelectorEntryInst_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_82499668, entityStrategyPinataAnimalSubGardenSelectBehaviour_Serialise);

}  // namespace detip::native::entity
