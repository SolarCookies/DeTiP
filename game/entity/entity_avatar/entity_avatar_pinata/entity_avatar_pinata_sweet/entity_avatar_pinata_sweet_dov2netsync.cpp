// entity_avatar_pinata_sweet_dov2netsync, native: a sweet as a digital object, version 2 of its create message: the
// sweet part, with an extra pack for the sweets of tags 1375 to 1378.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_net.h"

namespace detip::native::entity {

using namespace sweet;

// _entityAvatarPinataSweetDOV2NetSyncGetCreateSize(sweet): the sweet pack, plus the extra pack for tags 1375 to 1378.
uint32_t _entityAvatarPinataSweetDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const int32_t tag = SweetAvatarTag(&SweetOf(avatar_support::AsAvatar(inst))->sweet);
  const uint32_t bits = PackBits(DOV2Pack());
  if (!HasTagPack(tag)) {
    return bits;
  }
  return PackBits(TagPack()) + bits;
}
DETIP_NATIVE(sub_8236EC98, _entityAvatarPinataSweetDOV2NetSyncGetCreateSize);

// _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateParamsSize(params): the version 2 create params of every sweet (228
// bytes, which hold no pointers).
uint32_t _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return kSweetDOV2CreateParamsSize;
}
DETIP_NATIVE(sub_8236ECC8, _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateParamsSize);

// _entityAvatarPinataSweetDOV2NetSyncPackCreate(sweet, buffer, offset): the sweet part's pack (a tail call).
void _entityAvatarPinataSweetDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  support::supportPinataAvatarSweetDOV2NetSyncPackCreate(avatar, &SweetOf(avatar)->sweet, buffer, offset);
}
DETIP_NATIVE(sub_8236ECD0, _entityAvatarPinataSweetDOV2NetSyncPackCreate);

// _entityAvatarPinataSweetDOV2NetSyncCreateExecute(obj, params): the pinata avatar made from the params and its sweet
// part set up. Returns it, or null.
obj::objInst_s* _entityAvatarPinataSweetDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(made);
  support::supportPinataAvatarSweetDOV2NetSyncCreateExecute(avatar, &SweetOf(avatar)->sweet, reinterpret_cast<const support::supportPinataAvatarSweetDOV2CreateParams_s*>(params));
  return made;
}
DETIP_NATIVE(sub_8236ECF0, _entityAvatarPinataSweetDOV2NetSyncCreateExecute);

}  // namespace detip::native::entity
