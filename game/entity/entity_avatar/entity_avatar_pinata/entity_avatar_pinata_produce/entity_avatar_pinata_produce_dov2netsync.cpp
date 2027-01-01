// entity_avatar_pinata_produce_dov2netsync, native: a produce as a digital object, version 2 of its create message: its
// mode and owner flag (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_dov2netsync.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce/entity_avatar_pinata_produce_net_pending.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using platform::online::netPackInst_s;

}  // namespace

// _entityAvatarPinataProduceDOV2NetSyncGetCreateSize(produce): the bits of the pack, and a session key's bits while it
// is held (which the pack itself does not send).
uint32_t _entityAvatarPinataProduceDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const uint32_t bits = produce_net::PackBits(platform::online::netPackPinataGetProduceDOV2Pack());
  const auto* produce = avatar_support::EntityPartOf<entityAvatarPinataProduceInst_s>(avatar_support::AsAvatar(inst));
  if (produce->mode != kProduceModeHeld) {
    return bits;
  }
  return produce_net::EntryBits(platform::online::liveMsgsGetSessionKeyPack(), 0) + bits;
}
DETIP_NATIVE(sub_82352120, _entityAvatarPinataProduceDOV2NetSyncGetCreateSize);

// _entityAvatarPinataProduceDOV2NetSyncPackCreate(produce, buffer, offset): the mode and owner flag entries of the pack.
void _entityAvatarPinataProduceDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  entityAvatarPinataProduceInst_s* produce = ProduceOf(avatar_support::AsAvatar(inst));
  netPackInst_s* pack = platform::online::netPackPinataGetProduceDOV2Pack();
  platform::online::netPackInstCompressTo(pack, buffer, &produce->mode, 0, *offset);
  platform::online::netPackInstCompressTo(pack, buffer, &produce->prevMode, 1, *offset);
  *offset += produce_net::PackBits(pack);
}
DETIP_NATIVE(sub_82352158, _entityAvatarPinataProduceDOV2NetSyncPackCreate);

// _entityAvatarPinataProduceDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the same into the create params.
void _entityAvatarPinataProduceDOV2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataProduceCreateParams_s*>(params);
  netPackInst_s* pack = platform::online::netPackPinataGetProduceDOV2Pack();
  platform::online::netPackInstCompressFrom(pack, buffer, &create->mode, 0, *offset);
  platform::online::netPackInstCompressFrom(pack, buffer, &create->prevMode, 1, *offset);
  *offset += produce_net::PackBits(pack);
}
DETIP_NATIVE(sub_823521C0, _entityAvatarPinataProduceDOV2NetSyncUnpackCreate);

// _entityAvatarPinataProduceDOV2NetSyncCreateExecute(obj, params): the pinata avatar made from the params, made a food
// source of the active scene's garden, put in its mode with its owner flag. Returns it, or null.
obj::objInst_s* _entityAvatarPinataProduceDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const entityAvatarPinataProduceCreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  avatarInst_s* produce = avatar_support::AsAvatar(made);
  entityAvatarPinataProduceInsertFoodSource(produce, app::appSceneGetActiveScene());
  entityAvatarPinataProduceSetMode(produce, create->mode);
  ProduceOf(produce)->prevMode = create->prevMode;
  return made;
}
DETIP_NATIVE(sub_82352228, _entityAvatarPinataProduceDOV2NetSyncCreateExecute);

}  // namespace detip::native::entity
