// entity_strategy_pinata_animal_response, native: an animal's responses to being attacked
// (entityStrategyPinataAnimalResponse_s, ten rows of five weights): their save.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kNodeResponseRow = 0xFFFFA81Du;  // the row's serialise tree node type (-22499)

}  // namespace

// entityStrategyPinataAnimalResponseRow_Serialise(stream, row): the weights of the responses of one row (20 bytes):
// injury, special, rampage, gems, leave.
int32_t entityStrategyPinataAnimalResponseRow_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalResponseRow_s* row) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalResponseRow_s));
  serialise::RWFloat(stream, &row->injury, "injury");
  serialise::RWFloat(stream, &row->special, "special");
  serialise::RWFloat(stream, &row->rampage, "rampage");
  serialise::RWFloat(stream, &row->gems, "gems");
  serialise::RWFloat(stream, &row->leave, "leave");
  return 1;
}
DETIP_NATIVE(sub_824AFEA0, entityStrategyPinataAnimalResponseRow_Serialise);

// entityStrategyPinataAnimalResponse_Serialise(stream, response): the ten rows (200 bytes), serialised as a loop.
int32_t entityStrategyPinataAnimalResponse_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalResponse_s* response) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entityStrategyPinataAnimalResponse_s));
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kResponseRows; ++i) {
    serialise::RWStructure(stream, &response->rows[i], "rows", kNodeResponseRow, 1, entityStrategyPinataAnimalResponseRow_Serialise);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824B0078, entityStrategyPinataAnimalResponse_Serialise);

}  // namespace detip::native::entity
