// entity_avatar_pinata_biftree_donetsync, native: the tree as a digital object, version 1 of its create message: the
// pinata avatar's, the tree's own fields, its bif parts, water level and lifespan.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_create.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr uint32_t kVersion1 = 1;

// What version 1 packs the tree with: the tree's pack, the net module's version 1 bif part packers, the water level's
// pack and the lifespan's version 1 packers.
plant::CreateVersion Version() {
  return {entityAvatarPinataBifTreeGetDOV1Pack(), net::netSyncDOV1BifPack, net::netSyncDOV1BifUnpack, platform::online::netPackPinataGetLevelPack(kVersion1), bif::bifLifespanDOV1NetSyncCompressTo, bif::bifLifespanDOV1NetSyncCompressFrom};
}

}  // namespace

// _entityAvatarPinataBifTreeDOV1NetSyncPackCreate(inst, buffer, offset): the tree's part of the create message (the
// plant's fields, then its value at entry 13).
void _entityAvatarPinataBifTreeDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(avatar);
  plant::PackCreate(Version(), avatar, tree, buffer, offset, [tree](auto& to, uint32_t&) { to(&tree->value, 13); });
}
DETIP_NATIVE(sub_823137E8, _entityAvatarPinataBifTreeDOV1NetSyncPackCreate);

// _entityAvatarPinataBifTreeDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the tree's part read into params.
void _entityAvatarPinataBifTreeDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataBifTreeDOV1CreateParams_s*>(params);
  tree::UnpackCreate(Version(), inst, &create->part, &create->bif, buffer, offset, [](auto&) {});
}
DETIP_NATIVE(sub_823139D8, _entityAvatarPinataBifTreeDOV1NetSyncUnpackCreate);

// _entityAvatarPinataBifTreeDOV1NetSyncExecuteCreate(obj, params): the pinata avatar made, then (in the scene the
// params name) the tree's fields, water level, lifespan, colour display and bif parts applied. Returns the tree, or
// null.
obj::objInst_s* _entityAvatarPinataBifTreeDOV1NetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<entityAvatarPinataBifTreeDOV1CreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV1NetSyncCreateExecute(inst, params);
  app::appScene_s* scene = appSceneGetSceneInState(tree::PinataAvatarParamsWord(create->pinataavatar, plant::kPinataAvatarSceneStateOffset));
  if (scene == nullptr || made == nullptr) {
    return nullptr;
  }
  avatarInst_s* avatar = avatar_support::AsAvatar(made);
  tree::ExecuteFields(avatar, &create->part);
  tree::ExecuteLevelAndLifespan(avatar, &create->part);
  tree::ResetColour(BifTreeOf(avatar));
  net::netSyncDOV1BifExecute(avatar, &create->bif, scene, tree::BifExecuteFlag(create->pinataavatar));
  return made;
}
DETIP_NATIVE(sub_82313BB8, _entityAvatarPinataBifTreeDOV1NetSyncExecuteCreate);

// _entityAvatarPinataBifTreeDOV1NetSyncGetSizeInBitsCreate(inst): the bits of the tree's create message: the pinata
// avatar's, the tree's, its bif parts' and the water level's.
uint32_t _entityAvatarPinataBifTreeDOV1NetSyncGetSizeInBitsCreate(const obj::objInst_s* inst) {
  const uint32_t own = plant::PackBits(entityAvatarPinataBifTreeGetDOV1Pack());
  const uint32_t bif = net::netSyncDOV1BifGetSizeInBits(avatar_support::AsAvatar(inst)) + own;
  return plant::PackBits(platform::online::netPackPinataAvatarGetCreatePack(kVersion1)) + plant::PackBits(platform::online::netPackPinataGetLevelPack(kVersion1)) + bif;
}
DETIP_NATIVE(sub_82313D98, _entityAvatarPinataBifTreeDOV1NetSyncGetSizeInBitsCreate);

// _entityAvatarPinataBifTreeDOV1NetSyncGetParamsSizeCreate(params): the create params' size with the bif part's.
uint32_t _entityAvatarPinataBifTreeDOV1NetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const entityAvatarPinataBifTreeDOV1CreateParams_s*>(params);
  return plant::CreateParamsSize(&create->bif, static_cast<uint32_t>(offsetof(entityAvatarPinataBifTreeDOV1CreateParams_s, bif)));
}
DETIP_NATIVE(sub_82313DE8, _entityAvatarPinataBifTreeDOV1NetSyncGetParamsSizeCreate);

}  // namespace detip::native::entity
