// entity_avatar_pinata_lifesweet_donetsync, native: a life sweet as a digital object, version 1 of its create message:
// the sweet part every sweet shares, which also carries a session key while the sweet is in mode 4.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_lifesweet/entity_avatar_pinata_lifesweet.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_net.h"

namespace detip::native::entity {

using namespace sweet;

namespace {

constexpr int32_t kModeHeld = 4;  // a sweet in this mode sends a session key too

}  // namespace

// _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateSize(sweet): the sweet pack, and the session key in mode 4.
uint32_t _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = PackBits(DOV1Pack());
  if (LifeSweetOf(avatar_support::AsAvatar(inst))->sweet.mode != kModeHeld) {
    return bits;
  }
  return FirstEntryBits(platform::online::liveMsgsGetSessionKeyPack()) + bits;
}
DETIP_NATIVE(sub_8234D378, _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateSize);

// _entityAvatarPinataLifeSweetDOV1NetSyncPackCreate(sweet, buffer, offset): the sweet part's pack (a tail call).
void _entityAvatarPinataLifeSweetDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  support::supportPinataAvatarSweetDOV1NetSyncPackCreate(avatar, &LifeSweetOf(avatar)->sweet, buffer, offset);
}
DETIP_NATIVE(sub_8234D3A8, _entityAvatarPinataLifeSweetDOV1NetSyncPackCreate);

// _entityAvatarPinataLifeSweetDOV1NetSyncCreateExecute(obj, params): the pinata avatar made from the params and its
// sweet part set up. Returns it, or null.
obj::objInst_s* _entityAvatarPinataLifeSweetDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(made);
  support::supportPinataAvatarSweetDOV1NetSyncCreateExecute(avatar, &LifeSweetOf(avatar)->sweet, reinterpret_cast<const support::supportPinataAvatarSweetDOV1CreateParams_s*>(params));
  return made;
}
DETIP_NATIVE(sub_8234D3C8, _entityAvatarPinataLifeSweetDOV1NetSyncCreateExecute);

}  // namespace detip::native::entity
