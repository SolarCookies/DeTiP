// entity_avatar_pinata_biftree_dov2netsync, native: the tree as a digital object, version 2 of its create message:
// version 1's fields and five of the tree's cheat flag bits.

#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_create.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr uint32_t kVersion2 = 2;
constexpr int32_t kStageReady = 4;  // a tree of this maturity or more has its meter display closed

plant::CreateVersion Version() {
  return {entityAvatarPinataBifTreeGetDOV2Pack(), net::netSyncDOV2BifPack, net::netSyncDOV2BifUnpack, platform::online::netPackPinataGetLevelPack(kVersion2), bif::bifLifespanDOV2NetSyncCompressTo, bif::bifLifespanDOV2NetSyncCompressFrom};
}

}  // namespace

// _entityAvatarPinataBifTreeDOV2NetSyncPackCreate(inst, buffer, offset): the tree's part of the create message: version
// 1's, then five of its cheat flag bits at entry 14.
void _entityAvatarPinataBifTreeDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatarInst_s* avatar = avatar_support::AsAvatar(inst);
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(avatar);
  plant::PackCreate(Version(), avatar, tree, buffer, offset, [tree](auto& to, uint32_t& scratch) {
    to(&tree->value, 13);
    scratch = tree::PackFlags(tree->cheatFlags);
    to(&scratch, 14);
  });
}
DETIP_NATIVE(sub_82313E20, _entityAvatarPinataBifTreeDOV2NetSyncPackCreate);

// _entityAvatarPinataBifTreeDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the tree's part read into params.
void _entityAvatarPinataBifTreeDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataBifTreeDOV2CreateParams_s*>(params);
  tree::UnpackCreate(Version(), inst, &create->part, &create->bif, buffer, offset, [create](auto& from) { from(&create->cheatFlags, 14); });
}
DETIP_NATIVE(sub_82314060, _entityAvatarPinataBifTreeDOV2NetSyncUnpackCreate);

// _entityAvatarPinataBifTreeDOV2NetSyncExecuteCreate(obj, params): the pinata avatar made, then (in the top garden
// scene) the tree's fields and cheat flags, water level, lifespan, colour display and bif parts applied; a tree of
// maturity 4 or more has its juice's meter display closed. Returns the tree, or null.
obj::objInst_s* _entityAvatarPinataBifTreeDOV2NetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  auto* create = reinterpret_cast<entityAvatarPinataBifTreeDOV2CreateParams_s*>(params);
  obj::objInst_s* made = pinataavatar::_pinataavatarDOV2NetSyncCreateExecute(inst, params);
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr || made == nullptr) {
    return nullptr;
  }
  avatarInst_s* avatar = avatar_support::AsAvatar(made);
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(avatar);
  tree::ExecuteFields(avatar, &create->part);
  const int32_t stage = tree->maturity;
  tree->cheatFlags = tree::UnpackFlags(tree->cheatFlags, create->cheatFlags);
  if (stage >= kStageReady) {
    JuiceOf(avatar)->display.showMeter = 0;
  }
  tree::ExecuteLevelAndLifespan(avatar, &create->part);
  tree::ResetColour(tree);
  net::netSyncDOV2BifExecute(avatar, &create->bif, scene, tree::BifExecuteFlag(create->pinataavatar));
  return made;
}
DETIP_NATIVE(sub_82314258, _entityAvatarPinataBifTreeDOV2NetSyncExecuteCreate);

// _entityAvatarPinataBifTreeDOV2NetSyncGetSizeInBitsCreate(inst): the bits of the tree's create message: the pinata
// avatar's, the tree's, its bif parts' and the water level's. (The original counts the level only when the water
// meter's address is not 0, which it never is.)
uint32_t _entityAvatarPinataBifTreeDOV2NetSyncGetSizeInBitsCreate(const obj::objInst_s* inst) {
  const uint32_t own = plant::PackBits(entityAvatarPinataBifTreeGetDOV2Pack());
  const uint32_t bif = net::netSyncDOV2BifGetSizeInBits(avatar_support::AsAvatar(inst)) + own;
  return plant::PackBits(platform::online::netPackPinataAvatarGetCreatePack(kVersion2)) + (plant::PackBits(platform::online::netPackPinataGetLevelPack(kVersion2)) + bif);
}
DETIP_NATIVE(sub_82314460, _entityAvatarPinataBifTreeDOV2NetSyncGetSizeInBitsCreate);

// _entityAvatarPinataBifTreeDOV2NetSyncGetParamsSizeCreate(params): the create params' size with the bif part's.
uint32_t _entityAvatarPinataBifTreeDOV2NetSyncGetParamsSizeCreate(const obj::objNetSyncCreateParams_s* params) {
  const auto* create = reinterpret_cast<const entityAvatarPinataBifTreeDOV2CreateParams_s*>(params);
  return plant::CreateParamsSize(&create->bif, static_cast<uint32_t>(offsetof(entityAvatarPinataBifTreeDOV2CreateParams_s, bif)));
}
DETIP_NATIVE(sub_823144D0, _entityAvatarPinataBifTreeDOV2NetSyncGetParamsSizeCreate);

}  // namespace detip::native::entity
