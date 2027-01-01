#pragma once

// entity_avatar_pinata_flowerhead, native: what the flower head's net sync file calls that has no native version yet.
// Declared only, with the guest symbol each stands for. The net sync file needs no scene, so it takes the pinata
// avatar's net sync sets, the live sessions and the net packs from entity_avatar_pending.h (through
// entity_avatar_pinata_produce_net.h) instead of the scene side's entity_avatar_pinata_produce_common.h.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_net.h"
#include "game/obj/obj_types.h"

namespace detip::native::game {

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists. (As
// in entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::platform::online {

// The flower head's create pack instances (0x83DBD830 + 16, its three values through one entry, and + 32, its colour
// displacement's two reasons), set up by the pinata net code. Read inline.
netPackInst_s* netPackPinataGetFlowerHeadValuePack();
netPackInst_s* netPackPinataGetFlowerHeadSpinPack();

}  // namespace detip::native::platform::online
