// entity_strategy_pinata_animal_id_pointtopoint, native: the strategy that runs one of the animal's point to point
// strategies, picked by its own selector.

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr uint32_t kNodeSelector = static_cast<uint32_t>(-22489);       // entityStrategyPinataSelector_s
constexpr uint32_t kNodeSelectorEntry = static_cast<uint32_t>(-22490);  // entityStrategyPinataSelectorEntryInst_s
constexpr uint32_t kRuntimeEntries = 4;

}  // namespace

// entityStrategyPinataAnimalIdPointToPointCanDo(strategy): 1 when any point to point strategy can be done, else 0.
float entityStrategyPinataAnimalIdPointToPointCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return SubSelectorCanDo(strategy, &strategy->_pointToPoint);
}
DETIP_NATIVE(sub_824856A0, entityStrategyPinataAnimalIdPointToPointCanDo);

// entityStrategyPinataAnimalIdPointToPointIntendToDo(strategy): 1 when the selector picked one (it is recorded), else 0.
float entityStrategyPinataAnimalIdPointToPointIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  return SubSelectorIntendToDo(strategy, &strategy->_pointToPoint);
}
DETIP_NATIVE(sub_824856F8, entityStrategyPinataAnimalIdPointToPointIntendToDo);

// entityStrategyPinataAnimalIdPointToPointInit(strategy): the picked strategy starts.
void entityStrategyPinataAnimalIdPointToPointInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorStrategyInstSetStrategyId(&strategy->_strategy, static_cast<uint32_t>(strategy->_pointToPoint.selectedStrategyId));
}
DETIP_NATIVE(sub_82485768, entityStrategyPinataAnimalIdPointToPointInit);

// entityStrategyPinataAnimalIdPointToPointRelease(strategy): nothing picked.
void entityStrategyPinataAnimalIdPointToPointRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_pointToPoint.selectedStrategyId = kStrategyIdNone;
}
DETIP_NATIVE(sub_82485770, entityStrategyPinataAnimalIdPointToPointRelease);

// entityStrategyPinataAnimalPointToPoint_Serialise(stream, pointToPoint): the point to point selector's state (72
// bytes): _selector, selectedStrategyId and the four entries of its runtimeTable.
int32_t entityStrategyPinataAnimalPointToPoint_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataSubSelector_s<4>* pointToPoint) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataSubSelector_s<4>)));
  serialise::RWStructure(stream, &pointToPoint->_selector, "_selector", kNodeSelector, 1, entityStrategyPinataSelectorInst_Serialise);
  serialise::RWIntLeaveSuccess(stream, &pointToPoint->selectedStrategyId, "selectedStrategyId");
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint32_t i = 0; i < kRuntimeEntries; ++i) {
    serialise::RWStructure(stream, &pointToPoint->runtimeTable[i], "runtimeTable", kNodeSelectorEntry, 1, entityStrategyPinataSelectorEntryInst_Serialise);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_82485780, entityStrategyPinataAnimalPointToPoint_Serialise);

}  // namespace detip::native::entity
