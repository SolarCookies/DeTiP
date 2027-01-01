// entity_avatar_pinata_crate_donetsync, native: the crate as a digital object, version 1 of its create message (stage 1
// entity_avatar_pinata_crate/entity_avatar_pinata_crate_donetsync.cpp): its size, packing and unpacking it with the
// update of every avatar it stores, and its creation. (The linker put version 2's params size and creation here too.)

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_net.h"
#include "game/obj/obj.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_label.h"

namespace detip::native::entity {

using namespace crate;
using namespace crate::net;
using platform::online::netPackCommonDoPacks;
using platform::online::netPackCratePacks;

namespace {

// The net sync set the stored avatars' updates are packed with in version 1 (the slave create).
constexpr uint32_t kSetStoredDOV1 = 4;

// The tags whose version 2 create makes a plain crate and nothing more.
constexpr int32_t kTagPlainA = 170;
constexpr int32_t kTagPlainB = 182;

// The wildcards a version 2 crate that had any is given.
constexpr int32_t kWildcardsSent = 100;

// The pack instances version 1 uses: its create pack and the stored avatars' header (the slave's).
netPackInst_s* CreatePack() {
  return platform::online::netPackCrateGetPack(netPackCratePacks::kDOV1Create);
}

netPackInst_s* SlavePack() {
  return platform::online::netPackCommonDoGetPack(netPackCommonDoPacks::kSlave);
}

// The garden's own label, which the create messages carry.
const support::supportPinataLabelRawData_s* GardenLabel() {
  return &garden::gardenMainGetLabels(garden::gardenMainGetGarden())->own.rawData;
}

}  // namespace

// _entityAvatarPinataCrateDOV1NetSyncGetCreateSize(inst): the bits of the crate's version 1 create message: its own
// pack with three times the bits of the pack after it, its names, its create pack, and every stored avatar's header
// and update. Retail quirk: the three times are added when the garden's labels' address plus 80 is not 0, which it
// never is; the garden is still asked for.
uint32_t _entityAvatarPinataCrateDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  const avatarInst_s* crate = avatar_support::AsAvatar(inst);
  const entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  uint32_t own = PackBits(platform::online::netPackCrateGetPack(netPackCratePacks::kDOV1Size));
  garden::gardenMainGetLabels(garden::gardenMainGetGarden());
  own += PackBits(platform::online::netPackCrateGetPack(netPackCratePacks::kDOV1SizeExtra)) * 3;
  const uint32_t message = native::net::netPackCommonStringUnicodeGetSize(part->message, kCrateMessageLength);
  const uint32_t name = native::net::netPackCommonStringUnicodeGetSize(part->from, kCrateFromLength);
  uint32_t total = (message + name) + PackBits(CreatePack()) + own;
  total += StoredAvatarBits(crate, kSetStoredDOV1, PackBits(SlavePack()));
  return total;
}
DETIP_NATIVE(sub_82328140, _entityAvatarPinataCrateDOV1NetSyncGetCreateSize);

// _entityAvatarPinataCrateDOV1NetSyncPackCreate(inst, buffer, offset): its units in use, cash and what it holds, the
// garden's label, its sender's name and message, then each stored avatar: its update (net sync set 4) after room for
// its header, and the header behind it (its game id, the update's size, its class and its params asset's hash).
void _entityAvatarPinataCrateDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* crate = avatar_support::AsAvatar(inst);
  entityAvatarPinataCrateInst_s* part = CrateOf(crate);
  uint32_t stored[2] = {static_cast<uint32_t>(part->accessory.tag), static_cast<uint32_t>(part->accessory.colour)};
  netPackInst_s* pack = CreatePack();
  CompressTo(pack, buffer, &part->storage.numOfObj, 0u, *offset);
  CompressTo(pack, buffer, &part->cash, 1u, *offset);
  CompressTo(pack, buffer, &stored[0], 2u, *offset);
  CompressTo(pack, buffer, &stored[1], 3u, *offset);
  *offset += PackBits(pack);
  support::supportPinataLabelDOV1NetSyncPack(GardenLabel(), buffer, offset);
  native::net::netPackCommonStringUnicodeTo(part->from, kCrateFromLength, buffer, offset);
  native::net::netPackCommonStringUnicodeTo(part->message, kCrateMessageLength, buffer, offset);
  for (uint32_t i = 0; i < part->storage.maxObj; ++i) {
    avatarInst_s* avatar = part->storage.units[i].target;
    if (avatar == nullptr) {
      continue;
    }
    obj::objInst_s* storedObj = avatar_support::AsObj(avatar);
    netPackInst_s* header = SlavePack();
    const uint32_t start = *offset;
    *offset = start + PackBits(header);
    obj::objNetSyncCallGenericPack(kSetStoredDOV1, storedObj, storedObj->defId, buffer, offset);
    stored[1] = *offset - start;
    native::net::netPackCommonAvatarTo(buffer, &storedObj->_id.complete, start, 1u);
    CompressTo(header, buffer, &stored[1], 1u, start);
    stored[1] = storedObj->defId;
    CompressTo(header, buffer, &stored[1], 3u, start);
    CompressTo(header, buffer, storedObj->objParamsAid, 4u, start);
  }
}
DETIP_NATIVE(sub_82328268, _entityAvatarPinataCrateDOV1NetSyncPackCreate);

// _entityAvatarPinataCrateDOV1NetSyncUnpackCreate(inst, params, buffer, offset): the same read into the create params,
// the stored avatars' params after the fixed 600 bytes.
void _entityAvatarPinataCrateDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<crateDOV1CreateParams_s*>(params);
  int32_t stored[2] = {};
  netPackInst_s* pack = CreatePack();
  CompressFrom(pack, buffer, &create->count, 0u, *offset);
  CompressFrom(pack, buffer, &create->cash, 1u, *offset);
  CompressFrom(pack, buffer, &stored[0], 2u, *offset);
  CompressFrom(pack, buffer, &stored[1], 3u, *offset);
  create->accessoryTag = stored[0];
  create->accessoryColour = stored[1];
  *offset += PackBits(pack);
  support::supportPinataLabelDOV1NetSyncUnpack(&create->label, buffer, offset);
  native::net::netPackCommonStringUnicodeFrom(create->from, kCrateFromLength, buffer, offset);
  native::net::netPackCommonStringUnicodeFrom(create->message, kCrateMessageLength, buffer, offset);
  UnpackStoredParams(params, create->count, kDOV1FixedSize, obj::objNetSyncUnpackDOV1CreateSLAVEParams, buffer, offset);
}
DETIP_NATIVE(sub_82328428, _entityAvatarPinataCrateDOV1NetSyncUnpackCreate);

// _entityAvatarPinataCrateDOV1NetSyncCreateExecute(inst, params): a plain crate (tag 172) made in the active scene,
// its units, names, cash, what it holds and labels taken, and each stored avatar's params added. Returns it, or null.
obj::objInst_s* _entityAvatarPinataCrateDOV1NetSyncCreateExecute([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const crateDOV1CreateParams_s*>(params);
  avatarInst_s* made = CreateCrate(kTagCrate);
  if (made == nullptr) {
    return nullptr;
  }
  CrateOf(made)->storage.maxObj = create->count;
  TakeNamesAndCash(made, create);
  if (create->label.valid != 0) {
    support::supportPinataLabelSetOriginalOwnersLabel(made, reinterpret_cast<const support::supportPinataLabelRawData_s*>(create->label.elements));
    support::supportPinataLabelApplyPlayersLabel(made);
  }
  support::supportPinataLabelApplyOriginalOwnersLabel(made);
  AddStored(made, params, create->count, kDOV1FixedSize, [](uint32_t) {});
  return avatar_support::AsObj(made);
}
DETIP_NATIVE(sub_82328598, _entityAvatarPinataCrateDOV1NetSyncCreateExecute);

// _entityAvatarPinataCrateDOV2NetSyncCreateExecute(inst, params): a crate of the params' tag made in the active scene
// (tags 170 and 182 make a plain crate, tag 172, and nothing more); its group from the top unit's tag, its units,
// names, cash, what it holds, scene, tag, surprise, wildcards (100 when it had any) and labels taken, and each stored
// avatar's params added with the unit's paramsSize set to their size. Returns it, or null.
obj::objInst_s* _entityAvatarPinataCrateDOV2NetSyncCreateExecute([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const crateDOV2CreateParams_s*>(params);
  const int32_t tag = create->tag;
  if (tag == kTagPlainA || tag == kTagPlainB) {
    return avatar_support::AsObj(CreateCrate(kTagCrate));
  }
  avatarInst_s* made = CreateCrate(tag);
  if (made == nullptr) {
    return nullptr;
  }
  entityAvatarPinataCrateInst_s* part = CrateOf(made);
  const int32_t group = support::supportPinataAnimalGetBaseTag(create->topTag);
  const uint32_t flags = part->properties;
  part->storage.storedTag = group;
  part->properties = flags | kCratePropertyGroup;
  part->storage.maxObj = create->count;
  TakeNamesAndCash(made, create);
  part->sceneId = create->sceneId;
  part->tag = create->tag;
  part->surprise.surpriseType = create->surpriseType;
  part->numWildcards = create->hasWildcards != 0 ? kWildcardsSent : 0;
  if (create->label.valid != 0) {
    support::supportPinataLabelSetOriginalOwnersLabel(made, reinterpret_cast<const support::supportPinataLabelRawData_s*>(create->label.elements));
    support::supportPinataLabelApplyOriginalOwnersLabel(made);
  }
  support::supportPinataLabelApplyOriginalOwnersLabel(made);
  AddStored(made, params, create->count, kDOV2FixedSize, [part](uint32_t i) {
    entityAvatarPinataCrateStorageUnit_s& unit = part->storage.units[i];
    unit.paramsSize = unit.params->size;
  });
  return avatar_support::AsObj(made);
}
DETIP_NATIVE(sub_82328C10, _entityAvatarPinataCrateDOV2NetSyncCreateExecute);

// _entityAvatarPinataCrateDOV1NetSyncGetCreateParamsSize(params): 600 bytes and the stored avatars' params.
uint32_t _entityAvatarPinataCrateDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params) {
  return ParamsSize(params, kDOV1FixedSize, static_cast<int32_t>(reinterpret_cast<const crateDOV1CreateParams_s*>(params)->count));
}
DETIP_NATIVE(sub_82328220, _entityAvatarPinataCrateDOV1NetSyncGetCreateParamsSize);

// _entityAvatarPinataCrateDOV2NetSyncGetCreateParamsSize(params): 624 bytes and the stored avatars' params.
uint32_t _entityAvatarPinataCrateDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params) {
  return ParamsSize(params, kDOV2FixedSize, static_cast<int32_t>(reinterpret_cast<const crateDOV2CreateParams_s*>(params)->count));
}
DETIP_NATIVE(sub_823287A0, _entityAvatarPinataCrateDOV2NetSyncGetCreateParamsSize);

}  // namespace detip::native::entity
