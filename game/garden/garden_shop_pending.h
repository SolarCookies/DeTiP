#pragma once

// garden, native: what the garden's mate, name, paving, shop and totem pole code call that garden_pending.h and
// garden_geometry_pending.h do not declare. Declared only, with the guest symbol each stands for; each is word for word
// the declaration its own module or another pending header already has (their headers clash with the garden's pending
// header, so they are repeated here).

#include <cstdint>

#include "game/garden/garden_pending.h"

namespace detip::native::cursor {

// cursorMainGetCursorCarryingAvatar(avatar) (sub_822CC720) and cursorMainIsAvatarInIgnoreList(cursors, avatar,
// second) (sub_822CC500). Native, in cursor.h, which declares cursorInstOpenToolEx with another return type than
// garden_pending.h; repeated here word for word.
cursorInst_s* cursorMainGetCursorCarryingAvatar(avatar::avatarInst_s* avatar);
uint32_t cursorMainIsAvatarInIgnoreList(cursorMain_s* cursors, avatar::avatarInst_s* avatar, uint32_t second);

}  // namespace detip::native::cursor

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataAmbientTuneSetEvent(event) (sub_823A3F60). Native, in
// entity_scenecontrol_pinata_ambienttune.h, whose types bring in scene_sfx_unit_types.h, which clashes with the
// avatar types the garden's headers include; repeated here word for word.
void entitySceneControlPinataAmbientTuneSetEvent(uint32_t event);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in cursor_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support
