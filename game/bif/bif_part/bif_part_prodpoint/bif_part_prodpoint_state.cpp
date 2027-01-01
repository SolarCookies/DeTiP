// bif_part_prodpoint_state, native: a produce point's state block: the part's growth, its mode and timer, and its
// producer's own state after them.

#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"

namespace detip::native::bif {

namespace {

// The block's size: 10 bytes an item of the producer and ten more.
constexpr uint32_t kBytesPerItem = 10;
constexpr uint32_t kExtraItems = 10;

}  // namespace

// _bifPartProdPointInstStateRestore(part, state): the mode, the timer, the producer and the part's growth.
void _bifPartProdPointInstStateRestore(bifPartInst_s* inst, const bifPartState_s* common) {
  bifPartProdPointInst_s* part = AsPart<bifPartProdPointInst_s>(inst);
  const bifPartProdPointState_s* state = reinterpret_cast<const bifPartProdPointState_s*>(common);
  part->mode = state->mode;
  part->immaturityTimer = state->immaturityTimer;
  support::supportPinataAvatarProducePointStateRestore(part->producer, reinterpret_cast<const support::supportPinataAvatarProducePointState_s*>(state->producer));
  RestoreCommonState(inst, common);
}
DETIP_NATIVE(sub_822BB2A8, _bifPartProdPointInstStateRestore);

// _bifPartProdPointInstStateDump(part): a new state block of the part, 10 bytes an item and ten more.
bifPartState_s* _bifPartProdPointInstStateDump(bifPartInst_s* inst) {
  bifPartProdPointInst_s* part = AsPart<bifPartProdPointInst_s>(inst);
  const uint32_t size = (static_cast<uint32_t>(part->producer->activeCount) + kExtraItems) * kBytesPerItem;
  bifPartProdPointState_s* state = NewStateBlock<bifPartProdPointState_s>(size);
  state->mode = part->mode;
  state->immaturityTimer = part->immaturityTimer;
  support::supportPinataAvatarProducePointStateDump(reinterpret_cast<support::supportPinataAvatarProducePointState_s*>(state->producer), part->producer);
  DumpCommonState(inst, &state->common, size);
  return &state->common;
}
DETIP_NATIVE(sub_822BB310, _bifPartProdPointInstStateDump);

}  // namespace detip::native::bif
