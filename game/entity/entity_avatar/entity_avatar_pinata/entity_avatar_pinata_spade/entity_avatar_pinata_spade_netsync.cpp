// entity_avatar_pinata_spade_netsync, native: the spade's update net sync: its mode packed, unpacked into the update
// data and set on the other boxes.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_pending.h"

namespace detip::native::entity {

namespace {

using platform::online::netPackInst_s;

// The bits a pack instance takes.
uint32_t PackBits(const netPackInst_s* pack) {
  return pack->sizeInBits;
}

}  // namespace

// _entityAvatarPinataSpadeNetSyncPackUpdate(spade, buffer, offset): its mode, the offset moved past it.
void _entityAvatarPinataSpadeNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  const netPackInst_s* pack = platform::online::netPackPinataGetSpadeUpdatePack();
  platform::online::netPackInstCompressTo(pack, buffer, &SpadeOf(avatar_support::AsAvatar(inst))->mode, 0u, *offset);
  *offset += PackBits(pack);
}
DETIP_NATIVE(sub_8236D3C0, _entityAvatarPinataSpadeNetSyncPackUpdate);

// _entityAvatarPinataSpadeNetSyncUnpackUpdate(obj, data, buffer, offset): the mode into the update data (+12), the
// offset moved past it.
void _entityAvatarPinataSpadeNetSyncUnpackUpdate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* data = reinterpret_cast<entityAvatarPinataSpadeUpdateData_s*>(params);
  const netPackInst_s* pack = platform::online::netPackPinataGetSpadeUpdatePack();
  platform::online::netPackInstCompressFrom(pack, buffer, &data->mode, 0u, *offset);
  *offset += PackBits(pack);
}
DETIP_NATIVE(sub_8236D420, _entityAvatarPinataSpadeNetSyncUnpackUpdate);

// _entityAvatarPinataSpadeNetSyncGetSizeInBitsUpdate(spade): the update pack's bits.
uint32_t _entityAvatarPinataSpadeNetSyncGetSizeInBitsUpdate([[maybe_unused]] const obj::objInst_s* inst) {
  return PackBits(platform::online::netPackPinataGetSpadeUpdatePack());
}
DETIP_NATIVE(sub_8236D488, _entityAvatarPinataSpadeNetSyncGetSizeInBitsUpdate);

// _entityAvatarPinataSpadeNetSyncGetUpdateDataSize(data) (name proposed): the update data's size (16 bytes). The avatar
// class shares it for its destroy params.
uint32_t _entityAvatarPinataSpadeNetSyncGetUpdateDataSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataSpadeUpdateData_s));
}
DETIP_NATIVE(sub_8236D498, _entityAvatarPinataSpadeNetSyncGetUpdateDataSize);

// _entityAvatarPinataSpadeNetSyncUpdateExecute(spade, data): the spade put in the mode it is sent. Returns it.
obj::objInst_s* _entityAvatarPinataSpadeNetSyncUpdateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const auto* data = reinterpret_cast<const entityAvatarPinataSpadeUpdateData_s*>(params);
  entityAvatarPinataSpade_meSetMode(avatar_support::AsAvatar(inst), static_cast<uint32_t>(data->mode));
  return inst;
}
DETIP_NATIVE(sub_8236D4A0, _entityAvatarPinataSpadeNetSyncUpdateExecute);

}  // namespace detip::native::entity
