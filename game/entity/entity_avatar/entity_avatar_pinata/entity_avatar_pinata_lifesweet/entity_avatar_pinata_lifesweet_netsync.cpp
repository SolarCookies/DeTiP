// entity_avatar_pinata_lifesweet_netsync, native: a life sweet over the network: its create message (the sweet part and
// the juice's basic value) and its creation, which for mode 9 goes to the scene the params name instead.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_lifesweet/entity_avatar_pinata_lifesweet.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_net.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"

namespace detip::native::entity {

using namespace sweet;

namespace {

constexpr uint32_t kModeInScene = 9;

}  // namespace

// _entityAvatarPinataLifeSweetNetSyncGetCreateSize(sweet): the sweet and value packs, plus the extra pack for tags 1375
// to 1378.
uint32_t _entityAvatarPinataLifeSweetNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const int32_t tag = SweetAvatarTag(&LifeSweetOf(avatar_support::AsAvatar(inst))->sweet);
  const uint32_t bits = PackBits(CreatePack());
  if (!HasTagPack(tag)) {
    return PackBits(ValuePack()) + bits;
  }
  return PackBits(ValuePack()) + (PackBits(TagPack()) + bits);
}
DETIP_NATIVE(sub_8234D4B0, _entityAvatarPinataLifeSweetNetSyncGetCreateSize);

// _entityAvatarPinataLifeSweetNetSyncPackCreate(sweet, buffer, offset): the sweet part, then the juice's value.
void _entityAvatarPinataLifeSweetNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  support::supportPinataAvatarSweetNetSyncPackCreate(avatar, &LifeSweetOf(avatar)->sweet, buffer, offset);
  const int32_t value = pinatajuice::pinatajuiceGetValue(pinatajuice::JuiceOf(avatar));
  PackAt(ValuePack(), buffer, &value, offset);
}
DETIP_NATIVE(sub_8234D4F8, _entityAvatarPinataLifeSweetNetSyncPackCreate);

// _entityAvatarPinataLifeSweetNetSyncCreateExecute(obj, params): mode 9 hands the create to the scene the params name
// (and returns null); otherwise the pinata avatar is made, its sweet part set up and its juice given the basic value.
// Returns it, or null.
obj::objInst_s* _entityAvatarPinataLifeSweetNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const entityAvatarPinataSweetCreateParams_s*>(params);
  if (create->mode == kModeInScene) {
    HandToScene(params);
    return nullptr;
  }
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* avatar = avatar_support::AsAvatar(made);
  support::supportPinataAvatarSweetNetSyncCreateExecute(avatar, &LifeSweetOf(avatar)->sweet, reinterpret_cast<const support::supportPinataAvatarSweetCreateParams_s*>(params));
  pinatajuice::pinatajuiceSetBasicValue(pinatajuice::JuiceOf(avatar), create->lifeValue);
  return made;
}
DETIP_NATIVE(sub_8234D5C0, _entityAvatarPinataLifeSweetNetSyncCreateExecute);

}  // namespace detip::native::entity
