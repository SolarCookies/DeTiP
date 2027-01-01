#pragma once

// entity_avatar_pinata_slotmachine_crateicons, native only: the reel icon of a crate on the post office's Received
// Crates list that the player packed themselves (docs/native_shops.md, "Received crate icons"). The original shows every
// received crate as the same crate picture; natively an own crate's picture also shows what it holds: the item's icon
// big in its middle, laid over the crate, and the item's count in its bottom right corner over both. A mystery crate
// (one from someone else) keeps the plain picture.
//
// A crate is the player's own when its digital object's header (the crate table's +0x28) has either flag the player's
// own sends leave there: 0x2, a gift the service rolled back and gave back to its sender (the original's "returned"
// crates, the third pass of meDisplayReceivedCrates, sub_82366758), or 0x10, a crate sent to its sender
// (entityAvatarPinataCrateInstSend, sub_8232D018, every crate sent while not signed in to Live). What it holds is the
// table's storage group (+0x2A8, the base tag every unit of a plain crate shares) and its unit count (+0x80).
//
// The picture is drawn into a render texture of the icon's own with the XUI runtime: the crate picture, the item's
// icon (uiGameGetImageFromTag, the icon the reels show for the item itself) and the count as XUI elements, rendered
// offscreen as a render to texture scene is (uiSceneRenderToTexture). The reel's override is then given that texture
// in place of the crate picture.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_support.h"

namespace detip::native::entity::slotmachine {

// The item a reel slot (0 to 19, the icons' order) shows now, null for none: an own received crate's slot is given its
// badge; any other item takes it away. Called for every slot as the reels' icons are drawn from the list.
void CrateIconsShowItem(avatarInst_s* machine, uint32_t slot, const Item* item);

// The texture a front icon shows: its own texture (the crate picture once loaded), or the badged picture of an own
// crate's slot, drawn when the slot's crate, its contents or the picture changed.
void* CrateIconsTexture(avatarInst_s* machine, const Icon* icon, void* texture);

// Every badge's texture and the XUI elements they are drawn with let go, as the machine's textures and overrides go.
void CrateIconsRelease(avatarInst_s* machine);

}  // namespace detip::native::entity::slotmachine
