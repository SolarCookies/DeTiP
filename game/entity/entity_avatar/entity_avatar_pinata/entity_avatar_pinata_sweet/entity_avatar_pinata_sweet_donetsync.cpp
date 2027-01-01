// entity_avatar_pinata_sweet_donetsync, native: a sweet as a digital object, version 1 of its create message (the sweet
// part), with the life sweet's version 1 unpack and the jump to the pinata avatar's tick the linker placed here.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_net.h"

namespace detip::native::entity {

using namespace sweet;

namespace {

constexpr int32_t kModeHeld = 4;  // a sweet in this mode sends a session key too

}  // namespace

// _entityAvatarPinataLifeSweetDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the sweet part's unpack (a jump),
// for life sweets and sweets alike.
void _entityAvatarPinataLifeSweetDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  support::supportPinataAvatarSweetDOV1NetSyncUnpackCreate(avatar_support::AsAvatar(inst), reinterpret_cast<support::supportPinataAvatarSweetDOV1CreateParams_s*>(params), buffer, offset);
}
DETIP_NATIVE(sub_8234D3C0, _entityAvatarPinataLifeSweetDOV1NetSyncUnpackCreate);

// j_pinataavatarInstTick(avatar): a jump to pinataavatarInstTick.
void j_pinataavatarInstTick(avatar::avatarInst_s* avatar) {
  pinataavatar::pinataavatarInstTick(avatar);
}
DETIP_NATIVE(sub_8236EBF0, j_pinataavatarInstTick);

// _entityAvatarPinataSweetDOV1NetSyncGetCreateSize(sweet): the sweet pack, and the session key in mode 4.
uint32_t _entityAvatarPinataSweetDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = PackBits(DOV1Pack());
  if (SweetOf(avatar_support::AsAvatar(inst))->sweet.mode != kModeHeld) {
    return bits;
  }
  return FirstEntryBits(platform::online::liveMsgsGetSessionKeyPack()) + bits;
}
DETIP_NATIVE(sub_8236EBF8, _entityAvatarPinataSweetDOV1NetSyncGetCreateSize);

// _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateParamsSize(params): the version 1 create params of every sweet (300
// bytes, which hold no pointers).
uint32_t _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return kSweetDOV1CreateParamsSize;
}
DETIP_NATIVE(sub_8236EC28, _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateParamsSize);

// _entityAvatarPinataSweetDOV1NetSyncPackCreate(sweet, buffer, offset): the sweet part's pack (a tail call).
void _entityAvatarPinataSweetDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  support::supportPinataAvatarSweetDOV1NetSyncPackCreate(avatar, &SweetOf(avatar)->sweet, buffer, offset);
}
DETIP_NATIVE(sub_8236EC30, _entityAvatarPinataSweetDOV1NetSyncPackCreate);

// _entityAvatarPinataSweetDOV1NetSyncCreateExecute(obj, params): the pinata avatar made from the params and its sweet
// part set up. Returns it, or null.
obj::objInst_s* _entityAvatarPinataSweetDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(made);
  support::supportPinataAvatarSweetDOV1NetSyncCreateExecute(avatar, &SweetOf(avatar)->sweet, reinterpret_cast<const support::supportPinataAvatarSweetDOV1CreateParams_s*>(params));
  return made;
}
DETIP_NATIVE(sub_8236EC48, _entityAvatarPinataSweetDOV1NetSyncCreateExecute);

}  // namespace detip::native::entity
