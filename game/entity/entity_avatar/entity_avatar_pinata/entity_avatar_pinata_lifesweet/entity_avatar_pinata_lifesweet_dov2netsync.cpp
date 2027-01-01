// entity_avatar_pinata_lifesweet_dov2netsync, native: a life sweet as a digital object, version 2 of its create
// message: the sweet part, with an extra pack for the sweets of tags 1375 to 1378; its unpack serves the sweet too.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_lifesweet/entity_avatar_pinata_lifesweet.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_net.h"

namespace detip::native::entity {

using namespace sweet;

// _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateSize(sweet): the sweet pack, plus the extra pack for tags 1375 to
// 1378.
uint32_t _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const int32_t tag = SweetAvatarTag(&LifeSweetOf(avatar_support::AsAvatar(inst))->sweet);
  const uint32_t bits = PackBits(DOV2Pack());
  if (!HasTagPack(tag)) {
    return bits;
  }
  return PackBits(TagPack()) + bits;
}
DETIP_NATIVE(sub_8234D418, _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateSize);

// _entityAvatarPinataLifeSweetDOV2NetSyncPackCreate(sweet, buffer, offset): the sweet part's pack (a tail call).
void _entityAvatarPinataLifeSweetDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  support::supportPinataAvatarSweetDOV2NetSyncPackCreate(avatar, &LifeSweetOf(avatar)->sweet, buffer, offset);
}
DETIP_NATIVE(sub_8234D448, _entityAvatarPinataLifeSweetDOV2NetSyncPackCreate);

// _entityAvatarPinataLifeSweetDOV2NetSyncCreateExecute(obj, params): the pinata avatar made from the params and its
// sweet part set up. Returns it, or null.
obj::objInst_s* _entityAvatarPinataLifeSweetDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(made);
  support::supportPinataAvatarSweetDOV2NetSyncCreateExecute(avatar, &LifeSweetOf(avatar)->sweet, reinterpret_cast<const support::supportPinataAvatarSweetDOV2CreateParams_s*>(params));
  return made;
}
DETIP_NATIVE(sub_8234D460, _entityAvatarPinataLifeSweetDOV2NetSyncCreateExecute);

// _entityAvatarPinataLifeSweetDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the sweet part's unpack (a jump).
void _entityAvatarPinataLifeSweetDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  support::supportPinataAvatarSweetDOV2NetSyncUnpackCreate(avatar_support::AsAvatar(inst), reinterpret_cast<support::supportPinataAvatarSweetDOV2CreateParams_s*>(params), buffer, offset);
}
DETIP_NATIVE(sub_8236ECE8, _entityAvatarPinataLifeSweetDOV2NetSyncUnpackCreate);

}  // namespace detip::native::entity
