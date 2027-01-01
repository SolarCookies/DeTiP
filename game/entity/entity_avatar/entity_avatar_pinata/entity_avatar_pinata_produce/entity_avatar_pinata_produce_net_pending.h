#pragma once

// entity_avatar_pinata_produce, native: what the produce's net sync files call that has no native version yet. Declared
// only, with the guest symbol each stands for. The net sync files need no scene, so they take the pinata avatar's net
// sync sets, the live sessions and the net packs from entity_avatar_pending.h (through
// entity_avatar_pinata_produce_net.h); the produce's packs are in entity_avatar_pinata_produce_pending.h.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_net.h"
#include "game/obj/obj_types.h"

namespace detip::native::game {

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists. (As
// in entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::game

namespace detip::native::net {

// netPackDOV1PinataCompressCarryingCursor(avatar, buffer, offset) (sub_824F93D8): when a cursor carries the avatar, the
// cursor's session key written at *offset, which moves past it.
void netPackDOV1PinataCompressCarryingCursor(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);

}  // namespace detip::native::net

namespace detip::native::platform::online {

// The live messages' session key pack (the outbox buffers' list at 0x83D3C88C, +908). Read inline. (As in
// entity_avatar_pinata_home_net.h.)
netPackInst_s* liveMsgsGetSessionKeyPack();

}  // namespace detip::native::platform::online

namespace detip::native::support {

// supportPinataMsg_Send_AbilityModify(target, ability, state) (sub_82588BF8, native in support_pinata_msg.h, which
// cannot sit beside game/avatar/avatar_pending.h).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);

}  // namespace detip::native::support
