// scene_pinata_foodsource_netsync, native: a food source's two flags packed for the network.

#include <cstdint>

#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_pending.h"
#include "core/native.h"

namespace detip::native::scene {

// scenePinataFoodSourceNetSyncCompressTo(buffer, offset, first, second): whether first and then second are set packed
// into buffer at *offset through the pinata net packs' one flag pack, *offset moving past each.
void scenePinataFoodSourceNetSyncCompressTo(uint8_t* buffer, uint32_t* offset, uint32_t first, uint32_t second) {
  const platform::online::netPackInst_s* const pack = platform::online::netPackGetFlagPack();
  uint32_t present = first != 0 ? 1u : 0u;
  platform::online::netPackInstCompressTo(pack, buffer, &present, 0, *offset);
  const uint32_t at = *offset;
  present = second != 0 ? 1u : 0u;
  *offset = platform::online::netPackInstGetEntryBits(pack, 0) + at;
  platform::online::netPackInstCompressTo(pack, buffer, &present, 0, *offset);
  *offset += platform::online::netPackInstGetEntryBits(pack, 0);
}
DETIP_NATIVE(sub_8253FF88, scenePinataFoodSourceNetSyncCompressTo);

}  // namespace detip::native::scene
