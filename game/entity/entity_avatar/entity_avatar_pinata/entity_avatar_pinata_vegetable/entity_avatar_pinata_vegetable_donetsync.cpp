// entity_avatar_pinata_vegetable_donetsync, native: a vegetable as a digital object, version 1 of its create message:
// its nine fields, its lifespan and, while picked up, the cursor carrying it (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_donetsync.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_net.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kVersion1 = 1;
constexpr uint8_t kNoCarrier = 0xFE;

}  // namespace

// _entityAvatarPinataVegetableDOV1NetSyncGetCreateSize(vegetable): the pinata avatar's and the vegetable's packs, and
// the carrier's session key while it is picked up.
uint32_t _entityAvatarPinataVegetableDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = produce_net::PackBits(platform::online::netPackPinataAvatarGetCreatePack(kVersion1)) + produce_net::PackBits(platform::online::netPackPinataGetVegetablePack(kVersion1));
  if (VegetableOf(avatar_support::AsAvatar(inst))->mode != kVegetableModePickedUp) {
    return bits;
  }
  return produce_net::EntryBits(platform::online::liveMsgsGetSessionKeyPack(), 0) + bits;
}
DETIP_NATIVE(sub_82377A40, _entityAvatarPinataVegetableDOV1NetSyncGetCreateSize);

// _entityAvatarPinataVegetableDOV1NetSyncPackCreate(vegetable, buffer, offset): the fields, the lifespan, then the
// carrying cursor while it is picked up.
void _entityAvatarPinataVegetableDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* veg = avatar_support::AsAvatar(inst);
  vegetable_net::PackCreate(platform::online::netPackPinataGetVegetablePack(kVersion1), bif::bifLifespanDOV1NetSyncCompressTo, veg, buffer, offset);
  if (VegetableOf(veg)->mode == kVegetableModePickedUp) {
    net::netPackDOV1PinataCompressCarryingCursor(veg, buffer, offset);
  }
}
DETIP_NATIVE(sub_82377A80, _entityAvatarPinataVegetableDOV1NetSyncPackCreate);

// _entityAvatarPinataVegetableDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params (no
// carrier, 0xFE, unless it is picked up).
void _entityAvatarPinataVegetableDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataVegetableDOCreatePart_s& create = reinterpret_cast<entityAvatarPinataVegetableDOV1CreateParams_s*>(params)->vegetable;
  vegetable_net::UnpackCreate(platform::online::netPackPinataGetVegetablePack(kVersion1), bif::bifLifespanDOV1NetSyncCompressFrom, &create.part, &create.big, &create.maturity, &create.size, buffer, offset);
  create.carrier = kNoCarrier;
  if (create.part.mode == kVegetableModePickedUp) {
    *offset += net::netPackCommonCompressSessionKeyFrom(buffer, &create.carrier, *offset);
  }
}
DETIP_NATIVE(sub_82377BE0, _entityAvatarPinataVegetableDOV1NetSyncUnpackCreate);

// _entityAvatarPinataVegetableDOV1NetSyncCreateExecute(obj, params): the pinata avatar made from the params and set up
// as a vegetable in the active scene. Returns it, or null.
obj::objInst_s* _entityAvatarPinataVegetableDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  vegetable_net::CreateExecuteFields(avatar_support::AsAvatar(made), &reinterpret_cast<const entityAvatarPinataVegetableDOV1CreateParams_s*>(params)->vegetable, app::appSceneGetActiveScene());
  return made;
}
DETIP_NATIVE(sub_82377D38, _entityAvatarPinataVegetableDOV1NetSyncCreateExecute);

}  // namespace detip::native::entity
