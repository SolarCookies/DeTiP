// entity_avatar_pinata_fruit_donetsync, native: the fruit as a digital object, version 1 of its create message: its
// size, packing and unpacking it, and its creation (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_donetsync.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit_net.h"

namespace detip::native::entity {

namespace {

constexpr uint8_t kNoCarrier = 0xFE;

}  // namespace

// _entityAvatarPinataFruitDOV1NetSyncGetCreateSize(fruit): the bits of the fruit's version 1 create message: its pack
// and two flag bits, its tree's pack and id when it hangs on one, and a session key while it is selected by the cursor.
uint32_t _entityAvatarPinataFruitDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const avatar::avatarInst_s* fruit = avatar_support::AsAvatar(inst);
  const uint32_t size = fruit_net::CreateBits(platform::online::netPackPinataGetFruitDOV1Pack(), platform::online::netPackPinataGetFruitDOV1TreePack(), fruit);
  if (FruitOf(fruit)->mode == kFruitModeSelectedByCursor) {
    return produce_net::EntryBits(platform::online::liveMsgsGetSessionKeyPack(), 0) + size;
  }
  return size;
}
DETIP_NATIVE(sub_823400A8, _entityAvatarPinataFruitDOV1NetSyncGetCreateSize);

// _entityAvatarPinataFruitDOV1NetSyncGetCreateParamsSize(params): the version 1 create params' size (336 bytes on the
// guest; the home's version 2 create shares it).
uint32_t _entityAvatarPinataFruitDOV1NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataFruitDOV1CreateParams_s));
}
DETIP_NATIVE(sub_82340100, _entityAvatarPinataFruitDOV1NetSyncGetCreateParamsSize);

// _entityAvatarPinataFruitDOV1NetSyncPackCreate(fruit, buffer, offset): the eight pack entries and the tree's part,
// whether it has a food source and whether that can be eaten, and the cursor carrying it while it is selected.
void _entityAvatarPinataFruitDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* fruit = avatar_support::AsAvatar(inst);
  fruit_net::PackFields(platform::online::netPackPinataGetFruitDOV1Pack(), platform::online::netPackPinataGetFruitDOV1TreePack(), fruit, buffer, offset);
  uint32_t has = 0;
  uint32_t enabled = 0;
  entityAvatarPinataFruitGetFoodSourceState(fruit, &has, &enabled);
  *offset += platform::online::netPackDOV1PinataCompressBoolTo(buffer, has, *offset);
  *offset += platform::online::netPackDOV1PinataCompressBoolTo(buffer, enabled, *offset);
  if (FruitOf(fruit)->mode == kFruitModeSelectedByCursor) {
    net::netPackDOV1PinataCompressCarryingCursor(fruit, buffer, offset);
  }
}
DETIP_NATIVE(sub_82340108, _entityAvatarPinataFruitDOV1NetSyncPackCreate);

// _entityAvatarPinataFruitDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params, the
// carrying cursor's session key read while it is selected (none, 0xFE, otherwise).
void _entityAvatarPinataFruitDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataFruitDOV1CreateParams_s*>(params);
  create->carrier = kNoCarrier;
  fruit_net::UnpackFields(platform::online::netPackPinataGetFruitDOV1Pack(), platform::online::netPackPinataGetFruitDOV1TreePack(), &create->fruit, &create->food, buffer, offset);
  *offset += net::netPackDOV1PinataCompressBoolFrom(buffer, &create->food.hasFood, *offset);
  *offset += net::netPackDOV1PinataCompressBoolFrom(buffer, &create->food.foodOn, *offset);
  const int32_t mode = create->fruit.mode;
  create->carrier = kNoCarrier;
  if (mode == kFruitModeSelectedByCursor) {
    *offset += net::netPackCommonCompressSessionKeyFrom(buffer, &create->carrier, *offset);
  }
}
DETIP_NATIVE(sub_82340318, _entityAvatarPinataFruitDOV1NetSyncUnpackCreate);

// _entityAvatarPinataFruitDOV1NetSyncCreateExecute(obj, params): the pinata avatar made from the params, then its food
// source, mode, fields and tree. Returns it, or null.
obj::objInst_s* _entityAvatarPinataFruitDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  if (made != nullptr) {
    auto* create = reinterpret_cast<entityAvatarPinataFruitDOV1CreateParams_s*>(params);
    fruit_net::DOExecute(avatar_support::AsAvatar(made), &create->fruit, &create->food);
  }
  return made;
}
DETIP_NATIVE(sub_82340500, _entityAvatarPinataFruitDOV1NetSyncCreateExecute);

}  // namespace detip::native::entity
