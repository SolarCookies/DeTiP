// astar_surfacetable, native: what each surface costs a path, and the surface pairs whose crossing costs extra.

#include <cstdint>
#include <cstring>

#include "game/astar/astar.h"
#include "game/ds/ds_bitarray.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::astar {

namespace {

// One bit per ordered pair of the 27 surfaces.
constexpr uint32_t kTransitionBits = 27 * 27;

}  // namespace

// aStarSurfaceTableCopy(output, input): output becomes a copy of input, keeping its own transition mask (allocated when
// input has one and output not, freed when input has none) and copying the mask's bits into it. The new mask's bytes
// are looked up before the size test, so a failed allocation is read through, as in the original.
void aStarSurfaceTableCopy(aStarSurfaceTable_s* output, const aStarSurfaceTable_s* input) {
  ds::dsBitArray_s* mask = output->transitionMask;
  if (input->transitionMask) {
    if (mask == nullptr) {
      mask = ds::dsBitArrayAlloc(kTransitionBits);
    }
  } else if (mask != nullptr) {
    gl::glMemFree(mask);
    mask = nullptr;
  }
  if (output != input) {
    std::memcpy(output, input, sizeof(aStarSurfaceTable_s));
  }
  output->transitionMask = mask;
  const ds::dsBitArray_s* from = input->transitionMask;
  if (from == nullptr) {
    return;
  }
  const uint32_t bytes = from->numberOfBytes;
  const uint8_t* from_base = from->base;
  uint8_t* to_base = mask->base;
  if (bytes != 0 && to_base != from_base) {
    std::memcpy(to_base, from_base, bytes);
  }
}
DETIP_NATIVE(sub_821D9A20, aStarSurfaceTableCopy);

// aStarSurfaceTableIsTransitionCostEnabled(table): true when there is a table and it has a transition mask.
bool aStarSurfaceTableIsTransitionCostEnabled(const aStarSurfaceTable_s* table) {
  return table != nullptr && table->transitionMask;
}
DETIP_NATIVE(sub_821D9AF8, aStarSurfaceTableIsTransitionCostEnabled);

// aStarSurfaceTable_Serialise(stream, table): the 27 costs as a loop, the transition mask and its cost. Returns 1.
int32_t aStarSurfaceTable_Serialise(serialise::serialiseStream_s* stream, aStarSurfaceTable_s* table) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarSurfaceTable_s));
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (float& cost : table->costs) {
    RWFloat(stream, &cost, "costs");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  ds::dsBitArraySerialise(stream, &table->transitionMask, "mask");
  RWFloat(stream, &table->transitionCost, "transitionCost");
  return 1;
}
DETIP_NATIVE(sub_821D9B18, aStarSurfaceTable_Serialise);

}  // namespace detip::native::astar
