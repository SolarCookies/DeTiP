// entity_avatar_pinata_crate_dov2netsync, native: the crate as a digital object, version 2 of its create message (stage
// 1 entity_avatar_pinata_crate/entity_avatar_pinata_crate_dov2netsync.cpp): its size, and packing and unpacking it:
// what it holds, the garden's label, its names and the update of every avatar it stores.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_net.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_label.h"

namespace detip::native::entity {

using namespace crate;
using namespace crate::net;
using platform::online::netPackCommonDoPacks;
using platform::online::netPackCratePacks;

namespace {

// The net sync set the stored avatars' updates are packed with in version 2.
constexpr uint32_t kSetStoredDOV2 = 5;

// The pack instances version 2 uses: its own pack and the stored avatars' header (the master's).
netPackInst_s* Pack() {
  return platform::online::netPackCrateGetPack(netPackCratePacks::kDOV2Create);
}

netPackInst_s* MasterPack() {
  return platform::online::netPackCommonDoGetPack(netPackCommonDoPacks::kMaster);
}

}  // namespace

// _entityAvatarPinataCrateDOV2NetSyncGetCreateSize(inst): the bits of the crate's version 2 create message: its names,
// the players' label, its own pack and every stored avatar's header and update.
uint32_t _entityAvatarPinataCrateDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const avatarInst_s* crate = avatar_support::AsAvatar(inst);
  const entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  const uint32_t message = native::net::netPackCommonStringUnicodeGetSize(part->message, kCrateMessageLength);
  const uint32_t name = native::net::netPackCommonStringUnicodeGetSize(part->from, kCrateFromLength);
  const uint32_t names = message + name;
  const uint32_t label = support::supportPinataLabelNetSyncGetSizePlayersLabel();
  uint32_t total = (names + label) + PackBits(Pack());
  total += StoredAvatarBits(crate, kSetStoredDOV2, PackBits(MasterPack()));
  return total;
}
DETIP_NATIVE(sub_823286E0, _entityAvatarPinataCrateDOV2NetSyncGetCreateSize);

// _entityAvatarPinataCrateDOV2NetSyncPackCreate(inst, buffer, offset): its ten pack entries (units in use, cash, what
// it holds, its scene and tag, whether it has wildcards, its surprise, the player workspace's flag at +52 and its
// group), the garden's label, its sender's name and message, then each stored avatar's update (net sync set 5) after
// room for its header, and the header.
void _entityAvatarPinataCrateDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* crate = avatar_support::AsAvatar(inst);
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  netPackInst_s* pack = Pack();
  uint32_t local[4] = {};
  local[1] = static_cast<uint32_t>(part->accessory.tag);
  local[2] = static_cast<uint32_t>(part->accessory.colour);
  local[0] = part->numWildcards > 0 ? 1u : 0u;
  local[3] = static_cast<uint32_t>(player::playerInstGetJustForFunFlag());
  CompressTo(pack, buffer, &part->storage.numOfObj, 0u, *offset);
  CompressTo(pack, buffer, &part->cash, 1u, *offset);
  CompressTo(pack, buffer, &local[1], 2u, *offset);
  CompressTo(pack, buffer, &local[2], 3u, *offset);
  CompressTo(pack, buffer, &part->sceneId, 4u, *offset);
  CompressTo(pack, buffer, &part->tag, 5u, *offset);
  CompressTo(pack, buffer, &local[0], 6u, *offset);
  CompressTo(pack, buffer, &part->surprise.surpriseType, 7u, *offset);
  CompressTo(pack, buffer, &local[3], 8u, *offset);
  CompressTo(pack, buffer, &part->storage.storedTag, 9u, *offset);
  *offset += PackBits(pack);
  support::supportPinataLabelNetSyncPack(&garden::gardenMainGetLabels(garden::gardenMainGetGarden())->own.rawData, buffer, offset);
  native::net::netPackCommonStringUnicodeTo(part->from, kCrateFromLength, buffer, offset);
  native::net::netPackCommonStringUnicodeTo(part->message, kCrateMessageLength, buffer, offset);
  for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
    avatarInst_s* avatar = part->storage.units[i].target;
    if (avatar == nullptr) {
      continue;
    }
    obj::objInst_s* storedObj = avatar_support::AsObj(avatar);
    const uint32_t start = *offset;
    *offset = start + PackBits(MasterPack());
    obj::objNetSyncCallGenericPack(kSetStoredDOV2, storedObj, storedObj->defId, buffer, offset);
    platform::online::netPackCommonDoWithSizeAndObjDefIdAndParamsAidMASTERTo(buffer, storedObj, *offset - start, start, 1u);
  }
}
DETIP_NATIVE(sub_823287E8, _entityAvatarPinataCrateDOV2NetSyncPackCreate);

// _entityAvatarPinataCrateDOV2NetSyncUnpackCreate(inst, params, buffer, offset): the same read into the create params,
// the stored avatars' params after the fixed 624 bytes.
void _entityAvatarPinataCrateDOV2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<crateDOV2CreateParams_s*>(params);
  netPackInst_s* pack = Pack();
  int32_t local[2] = {};
  CompressFrom(pack, buffer, &create->count, 0u, *offset);
  CompressFrom(pack, buffer, &create->cash, 1u, *offset);
  CompressFrom(pack, buffer, &local[1], 2u, *offset);
  CompressFrom(pack, buffer, &local[0], 3u, *offset);
  CompressFrom(pack, buffer, &create->sceneId, 4u, *offset);
  CompressFrom(pack, buffer, &create->tag, 5u, *offset);
  CompressFrom(pack, buffer, &create->hasWildcards, 6u, *offset);
  CompressFrom(pack, buffer, &create->surpriseType, 7u, *offset);
  CompressFrom(pack, buffer, &create->host, 8u, *offset);
  CompressFrom(pack, buffer, &create->topTag, 9u, *offset);
  create->accessoryColour = local[0];
  create->accessoryTag = local[1];
  *offset += PackBits(pack);
  support::supportPinataLabelNetSyncUnpack(&create->label, buffer, offset);
  native::net::netPackCommonStringUnicodeFrom(create->from, kCrateFromLength, buffer, offset);
  native::net::netPackCommonStringUnicodeFrom(create->message, kCrateMessageLength, buffer, offset);
  UnpackStoredParams(params, create->count, kDOV2FixedSize, obj::objNetSyncUnpackDOV2CreateParams, buffer, offset);
}
DETIP_NATIVE(sub_82328A10, _entityAvatarPinataCrateDOV2NetSyncUnpackCreate);

}  // namespace detip::native::entity
