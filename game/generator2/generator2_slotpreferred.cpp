// generator2_slotpreferred, native: the preferred visitor slot, which brings the species whose own visit is due.

#include <cstdint>

#include "game/generator2/generator2.h"
#include "game/generator2/generator2_support.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::generator2 {

namespace {

namespace fpu = ml::fpu;

constexpr uint32_t kKindTutorial = 4;         // a create list block of a starting animal

// The species that always comes once the stats player has either of two stats.
constexpr int32_t kTagAlwaysComes = 65;
constexpr uint32_t kStatAlwaysComesA = 9205;
constexpr uint32_t kStatAlwaysComesB = 9221;

bool PlayerHasStat(uint32_t stat) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, StatsPlayer()) != 0;
}

}  // namespace

// generator2SlotPreferredGenerate(gardenMain, generator, slot, activeList, force): every species from a random one on,
// wrapping at the last: a usable one whose own visit is due and that may come now counts an attempt today, and is added to
// the create list (as a starting animal while any are left, which it uses up) when forced, when it wins the first
// preferred appear chance, or when it is species 65 and the player has stat 9205 or 9221. 1 when any was added.
uint32_t generator2SlotPreferredGenerate(garden::gardenMain_s* gardenMain, generator2Generator_s* generator, const generator2Slot_s* slot, generator2ActiveList_s* activeList, uint32_t force) {
  uint32_t added = 0;
  const float random = RandomUnit();
  const int32_t first = fpu::ConvertToInt32TowardZero(random * SpeciesCountFloat());
  int32_t index = first;
  do {
    generator2ActivationData_s* data = &activeList->activeData[index];
    if (data->isUsable != 0 && generator2VisitIsSpeciesDue(generator, data) != 0 && generator2SlotCanSpeciesComeNow(gardenMain, generator, data->tag, slot->minAwakeTimeLeft) != 0) {
      bool always = false;
      if (PlayerHasStat(kStatAlwaysComesA) || PlayerHasStat(kStatAlwaysComesB)) {
        always = data->tag == kTagAlwaysComes;
      }
      bool add = force != 0;
      if (!add) {
        const float roll = RandomUnit();
        add = roll < slot->preferredAppearChances[0] || always;
      }
      if (add) {
        const uint32_t kind = generator->startingAnimalsCreate > 0 ? kKindTutorial : 0u;
        if (generator2CreateListAdd(generator, gardenMain, data->tag, kind) != 0) {
          added = 1;
          const int32_t left = generator->startingAnimalsCreate;
          if (left > 0 && kind == kKindTutorial) {
            generator->startingAnimalsCreate = left - 1;
          }
        }
      }
      ++data->numFailedAttemptsToday;
    }
    ++index;
    if (index == static_cast<int32_t>(tags::SpeciesCount())) {
      index = 0;
    }
  } while (index != first);
  return added;
}
DETIP_NATIVE(sub_824EFF30, generator2SlotPreferredGenerate);

}  // namespace detip::native::generator2
