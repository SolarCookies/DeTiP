// entity_avatar_pinata_fruit_dov2netsync, native: the fruit as a digital object, version 2 of its create message: its
// packs, its size, packing and unpacking it, and its creation (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_dov2netsync.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_net.h"

namespace detip::native::entity {

namespace {

using platform::online::netPackFruitEntries;

}  // namespace

entityAvatarPinataFruitPacks_s* entityAvatarPinataFruitGetDOV2Packs() {
  static entityAvatarPinataFruitPacks_s packs{};
  return &packs;
}

// _entityAvatarPinataFruitDOV2NetSyncGetCreateSize(fruit): the bits of the fruit's version 2 create message: its pack
// and two flag bits, its tree's pack and id when it hangs on one, and a session key's bits while it is selected by the
// cursor (which the message does not send).
uint32_t _entityAvatarPinataFruitDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const avatar::avatarInst_s* fruit = avatar_support::AsAvatar(inst);
  const entityAvatarPinataFruitPacks_s* packs = entityAvatarPinataFruitGetDOV2Packs();
  const uint32_t size = fruit_net::CreateBits(&packs->create, &packs->tree, fruit);
  if (FruitOf(fruit)->mode == kFruitModeSelectedByCursor) {
    return produce_net::EntryBits(platform::online::liveMsgsGetSessionKeyPack(), 0) + size;
  }
  return size;
}
DETIP_NATIVE(sub_82340780, _entityAvatarPinataFruitDOV2NetSyncGetCreateSize);

// entityAvatarPinataFruitDOV2NetSyncInitDataTables(): the version 2 packs: the create message's, its tree part's, and
// a third of one entry.
void entityAvatarPinataFruitDOV2NetSyncInitDataTables() {
  entityAvatarPinataFruitPacks_s* packs = entityAvatarPinataFruitGetDOV2Packs();
  fruit_net::InitPack(&packs->create, platform::online::netPackGetFruitEntries(netPackFruitEntries::kDOV2Create), 8);
  fruit_net::InitPack(&packs->tree, platform::online::netPackGetFruitEntries(netPackFruitEntries::kDOV2CreateTree), 3);
  fruit_net::InitPack(&packs->third, platform::online::netPackGetFruitEntries(netPackFruitEntries::kDOV2Third), 1);
}
DETIP_NATIVE(sub_823406A8, entityAvatarPinataFruitDOV2NetSyncInitDataTables);

// _entityAvatarPinataFruitDOV2NetSyncPackCreate(fruit, buffer, offset): the eight pack entries and the tree's part,
// then its food source.
void _entityAvatarPinataFruitDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  const entityAvatarPinataFruitPacks_s* packs = entityAvatarPinataFruitGetDOV2Packs();
  avatar::avatarInst_s* fruit = avatar_support::AsAvatar(inst);
  fruit_net::PackFields(&packs->create, &packs->tree, fruit, buffer, offset);
  fruit_net::PackFoodSource(fruit, buffer, offset);
}
DETIP_NATIVE(sub_823407E0, _entityAvatarPinataFruitDOV2NetSyncPackCreate);

// _entityAvatarPinataFruitDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params.
void _entityAvatarPinataFruitDOV2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  const entityAvatarPinataFruitPacks_s* packs = entityAvatarPinataFruitGetDOV2Packs();
  auto* create = reinterpret_cast<entityAvatarPinataFruitDOV2CreateParams_s*>(params);
  fruit_net::UnpackFields(&packs->create, &packs->tree, &create->fruit, &create->food, buffer, offset);
  fruit_net::UnpackFoodSource(&create->food, buffer, offset);
}
DETIP_NATIVE(sub_823409B0, _entityAvatarPinataFruitDOV2NetSyncUnpackCreate);

// _entityAvatarPinataFruitDOV2NetSyncCreateExecute(obj, params): the pinata avatar made from the params, then its food
// source, mode, fields and tree. Returns it, or null.
obj::objInst_s* _entityAvatarPinataFruitDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
  if (made != nullptr) {
    auto* create = reinterpret_cast<entityAvatarPinataFruitDOV2CreateParams_s*>(params);
    fruit_net::DOExecute(avatar_support::AsAvatar(made), &create->fruit, &create->food);
  }
  return made;
}
DETIP_NATIVE(sub_82340B58, _entityAvatarPinataFruitDOV2NetSyncCreateExecute);

}  // namespace detip::native::entity
