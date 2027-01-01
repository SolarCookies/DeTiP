// entity_avatar_pinata_produce_donetsync, native: a produce as a digital object, version 1 of its create message: its
// mode and owner flag, and the cursor carrying it while it is carried (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_donetsync.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_net_pending.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using platform::online::netPackInst_s;

constexpr uint8_t kNoCarrier = 0xFE;

}  // namespace

// _entityAvatarPinataProduceDOV1NetSyncGetCreateSize(produce): the bits of the pack, and the carrier's session key while
// it is held.
uint32_t _entityAvatarPinataProduceDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = produce_net::PackBits(platform::online::netPackPinataGetProduceDOV1Pack());
  const auto* produce = avatar_support::EntityPartOf<entityAvatarPinataProduceInst_s>(avatar_support::AsAvatar(inst));
  if (produce->mode != kProduceModeHeld) {
    return bits;
  }
  return produce_net::EntryBits(platform::online::liveMsgsGetSessionKeyPack(), 0) + bits;
}
DETIP_NATIVE(sub_82351F20, _entityAvatarPinataProduceDOV1NetSyncGetCreateSize);

// _entityAvatarPinataProduceDOV1NetSyncPackCreate(produce, buffer, offset): the mode and owner flag entries of the pack,
// then the carrying cursor while it is held.
void _entityAvatarPinataProduceDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  entityAvatarPinataProduceInst_s* produce = ProduceOf(avatar);
  netPackInst_s* pack = platform::online::netPackPinataGetProduceDOV1Pack();
  platform::online::netPackInstCompressTo(pack, buffer, &produce->mode, 0, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &produce->prevMode, 1, *offset);
  *offset += produce_net::PackBits(pack);
  if (produce->mode == kProduceModeHeld) {
    net::netPackDOV1PinataCompressCarryingCursor(avatar, buffer, offset);
  }
}
DETIP_NATIVE(sub_82351F58, _entityAvatarPinataProduceDOV1NetSyncPackCreate);

// _entityAvatarPinataProduceDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params (no
// carrier, 0xFE, unless it is held).
void _entityAvatarPinataProduceDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataProduceCreateParams_s*>(params);
  netPackInst_s* pack = platform::online::netPackPinataGetProduceDOV1Pack();
  platform::online::netPackInstCompressFrom(pack, buffer, &create->mode, 0, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->prevMode, 1, *offset);
  *offset += produce_net::PackBits(pack);
  const int32_t mode = create->mode;
  create->carrier = kNoCarrier;
  if (mode == kProduceModeHeld) {
    *offset += net::netPackCommonCompressSessionKeyFrom(buffer, &create->carrier, *offset);
  }
}
DETIP_NATIVE(sub_82351FD8, _entityAvatarPinataProduceDOV1NetSyncUnpackCreate);

// _entityAvatarPinataProduceDOV1NetSyncCreateExecute(obj, params): the pinata avatar made from the params, made a food
// source of the active scene's garden, put in its mode with its owner flag. Returns it, or null.
obj::objInst_s* _entityAvatarPinataProduceDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const entityAvatarPinataProduceCreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* produce = avatar_support::AsAvatar(made);
  entityAvatarPinataProduceInsertFoodSource(produce, app::appSceneGetActiveScene());
  entityAvatarPinataProduceSetMode(produce, create->mode);
  ProduceOf(produce)->prevMode = create->prevMode;
  return made;
}
DETIP_NATIVE(sub_82352070, _entityAvatarPinataProduceDOV1NetSyncCreateExecute);

}  // namespace detip::native::entity
