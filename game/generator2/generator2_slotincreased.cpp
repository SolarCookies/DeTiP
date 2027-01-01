// generator2_slotincreased, native: the increased visitor slot, which brings species already active in the garden
// again.

#include <cstdint>

#include "game/generator2/generator2.h"
#include "game/generator2/generator2_support.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::generator2 {

namespace {

namespace fpu = ml::fpu;

constexpr uint32_t kKindTutorial = 4;         // a create list block of a starting animal

}  // namespace

// generator2SlotIncreasedGenerate(gardenMain, generator, slot, activeList): every species from a random one on,
// wrapping at the last: an activated one with no penalty running that is not due a visit of its own, that may come now
// and wins the increased appear chance, is added to the create list (as a starting animal while any are left, which
// it uses up). 1 when any was added.
uint32_t generator2SlotIncreasedGenerate(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, const generator2Slot_s* slot, generator2ActiveList_s* activeList) {
  uint32_t added = 0;
  const float random = RandomUnit();
  const int32_t first = fpu::ConvertToInt32TowardZero(random * SpeciesCountFloat());
  int32_t index = first;
  do {
    const generator2ActivationData_s* data = &activeList->activeData[index];
    if (data->isUsable != 0 && data->isActivated != 0 && !(data->diedPenaltyTimer > 0.0f) && !(data->soldPenaltyTimer > 0.0f)) {
      if (generator2VisitIsSpeciesDue(generator, data) == 0 && generator2SlotCanSpeciesComeNow(gardenMain, generator, data->tag, slot->minAwakeTimeLeft) != 0) {
        const float roll = RandomUnit();
        if (roll < slot->increasedAppearChance) {
          const uint32_t kind = generator->startingAnimalsCreate > 0 ? kKindTutorial : 0u;
          if (generator2CreateListAdd(generator, gardenMain, data->tag, kind) != 0) {
            added = 1;
            const int32_t left = generator->startingAnimalsCreate;
            if (left > 0 && kind == kKindTutorial) {
              generator->startingAnimalsCreate = left - 1;
            }
          }
        }
      }
    }
    ++index;
    if (index == static_cast<int32_t>(tags::SpeciesCount())) {
      index = 0;
    }
  } while (index != first);
  return added;
}
DETIP_NATIVE(sub_824EFD68, generator2SlotIncreasedGenerate);

}  // namespace detip::native::generator2
