// entity_avatar_pinata_vegetable_dov2netsync, native: a vegetable as a digital object, version 2 of its create message:
// its nine fields and its lifespan (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_dov2netsync.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_net.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kVersion2 = 2;

}  // namespace

// _entityAvatarPinataVegetableDOV2NetSyncGetCreateSize(vegetable): the pinata avatar's and the vegetable's packs, and a
// session key's bits while it is picked up (which the message does not send).
uint32_t _entityAvatarPinataVegetableDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = produce_net::PackBits(platform::online::netPackPinataAvatarGetCreatePack(kVersion2)) + produce_net::PackBits(platform::online::netPackPinataGetVegetablePack(kVersion2));
  if (VegetableOf(avatar_support::AsAvatar(inst))->mode != kVegetableModePickedUp) {
    return bits;
  }
  return produce_net::EntryBits(platform::online::liveMsgsGetSessionKeyPack(), 0) + bits;
}
DETIP_NATIVE(sub_82377F38, _entityAvatarPinataVegetableDOV2NetSyncGetCreateSize);

// _entityAvatarPinataVegetableDOV2NetSyncGetCreateParamsSize(params): the version 2 create params' size (264 bytes on
// the guest, 4 short of what its unpack writes; the native struct holds all of it).
uint32_t _entityAvatarPinataVegetableDOV2NetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataVegetableDOV2CreateParams_s));
}
DETIP_NATIVE(sub_82377F70, _entityAvatarPinataVegetableDOV2NetSyncGetCreateParamsSize);

// _entityAvatarPinataVegetableDOV2NetSyncPackCreate(vegetable, buffer, offset): the fields and the lifespan.
void _entityAvatarPinataVegetableDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  vegetable_net::PackCreate(platform::online::netPackPinataGetVegetablePack(kVersion2), bif::bifLifespanDOV2NetSyncCompressTo, avatar_support::AsAvatar(inst), buffer, offset);
}
DETIP_NATIVE(sub_82377F78, _entityAvatarPinataVegetableDOV2NetSyncPackCreate);

// _entityAvatarPinataVegetableDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params.
void _entityAvatarPinataVegetableDOV2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataVegetableDOCreatePart_s& create = reinterpret_cast<entityAvatarPinataVegetableDOV2CreateParams_s*>(params)->vegetable;
  vegetable_net::UnpackCreate(platform::online::netPackPinataGetVegetablePack(kVersion2), bif::bifLifespanDOV2NetSyncCompressFrom, &create.part, &create.big, &create.maturity, &create.size, buffer, offset);
}
DETIP_NATIVE(sub_823780B8, _entityAvatarPinataVegetableDOV2NetSyncUnpackCreate);

// _entityAvatarPinataVegetableDOV2NetSyncCreateExecute(obj, params): the pinata avatar made from the params and set up
// as a vegetable in the active scene. Returns it, or null.
obj::objInst_s* _entityAvatarPinataVegetableDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  vegetable_net::CreateExecuteFields(avatar_support::AsAvatar(made), &reinterpret_cast<const entityAvatarPinataVegetableDOV2CreateParams_s*>(params)->vegetable, app::appSceneGetActiveScene());
  return made;
}
DETIP_NATIVE(sub_823781E0, _entityAvatarPinataVegetableDOV2NetSyncCreateExecute);

}  // namespace detip::native::entity
