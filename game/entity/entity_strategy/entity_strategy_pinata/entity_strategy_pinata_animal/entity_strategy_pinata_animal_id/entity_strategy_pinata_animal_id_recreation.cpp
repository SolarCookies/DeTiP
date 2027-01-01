// entity_strategy_pinata_animal_id_recreation, native: the strategy that runs one of the recreation strategies, picked
// by its own selector (stage 1 game/entity/entity_strategy/entity_strategy_pinata/entity_strategy_pinata_animal/entity_strategy_pinata_animal_id/entity_strategy_pinata_animal_id_recreation.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id09.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

// The recreation selector's serialise node types.
constexpr uint32_t kNodeSelector = static_cast<uint32_t>(-22489);       // entityStrategyPinataSelector_s
constexpr uint32_t kNodeSelectorEntry = static_cast<uint32_t>(-22490);  // entityStrategyPinataSelectorEntryInst_s

}  // namespace

// entityStrategyPinataAnimalIdRecreationCanDo(strategy): 1 when any recreation strategy can be done (the selector's can
// do table built), else 0.
float entityStrategyPinataAnimalIdRecreationCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataSelector_s* selector = &strategy->_recreation._selector;
  const int32_t any = meBuildCanDoTable(strategy, Actor(strategy), selector, selector->runtime, &selector->totalWeight);
  return any != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8248AA70, entityStrategyPinataAnimalIdRecreationCanDo);

// entityStrategyPinataAnimalIdRecreationIntendToDo(strategy): 1 when the selector picked a recreation strategy (kept
// as the selected one, and marked picked by a sub selector), else 0.
float entityStrategyPinataAnimalIdRecreationIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  if (entityStrategyPinataSelectorSelect(&strategy->_recreation._selector, strategy, &strategy->_recreation.selectedStrategyId) != 0) {
    strategy->dontSwapTargetHandles = 1;
    return 1.0f;
  }
  return 0.0f;
}
DETIP_NATIVE(sub_8248AAC8, entityStrategyPinataAnimalIdRecreationIntendToDo);

// entityStrategyPinataAnimalIdRecreationInit(strategy): the picked strategy starts.
void entityStrategyPinataAnimalIdRecreationInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(strategy->_recreation.selectedStrategyId));
}
DETIP_NATIVE(sub_8248AB38, entityStrategyPinataAnimalIdRecreationInit);

// entityStrategyPinataAnimalIdRecreationRelease(strategy): nothing picked.
void entityStrategyPinataAnimalIdRecreationRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_recreation.selectedStrategyId = kStrategyIdNone;
}
DETIP_NATIVE(sub_8248AB40, entityStrategyPinataAnimalIdRecreationRelease);

// entityStrategyPinataAnimalRecreation_Serialise(stream, recreation): the recreation selector's state (120 bytes on
// the guest): _selector, selectedStrategyId and the ten entries of its runtimeTable.
int32_t entityStrategyPinataAnimalRecreation_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataSubSelector_s<10>* recreation) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(*recreation)));
  serialise::RWStructure(stream, &recreation->_selector, "_selector", kNodeSelector, 1, entityStrategyPinataSelectorInst_Serialise);
  serialise::RWIntLeaveSuccess(stream, &recreation->selectedStrategyId, "selectedStrategyId");
  stream->isSerialisingLoop = 1;
  for (entityStrategyPinataSelectorEntryInst_s& entry : recreation->runtimeTable) {
    serialise::RWStructure(stream, &entry, "runtimeTable", kNodeSelectorEntry, 1, entityStrategyPinataSelectorEntryInst_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_8248AB50, entityStrategyPinataAnimalRecreation_Serialise);

}  // namespace detip::native::entity
