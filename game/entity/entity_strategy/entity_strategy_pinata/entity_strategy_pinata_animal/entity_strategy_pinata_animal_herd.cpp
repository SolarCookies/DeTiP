// entity_strategy_pinata_animal_herd, native: pinata animals keeping together as a herd.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

// entityStrategyPinataAnimalHerd_Serialise(stream, herd): the Herd strategy's state (8 bytes): isValid, nodeList.
int32_t entityStrategyPinataAnimalHerd_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalHerd_s* herd) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalHerd_s));
  serialise::RWBool(stream, &herd->isValid, "isValid");
  serialise::RWPointer(stream, &herd->nodeList, "nodeList");
  return 1;
}
DETIP_NATIVE(sub_8243BBE0, entityStrategyPinataAnimalHerd_Serialise);

}  // namespace detip::native::entity
