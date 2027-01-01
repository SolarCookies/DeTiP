// db_cutscene, native: cutscene assets: their animations, each relocated, initialised and released through the
// callbacks of asset type 2.

#include "game/db/db.h"

#include "core/native.h"
#include "game/asset/asset.h"

namespace detip::native::db {

namespace {

constexpr int32_t kAnimationAssetType = 2;

const asset::assetType_s* AnimationType() {
  return asset::assetTypeGet(kAnimationAssetType);
}

int32_t NumberOfAnimations(const dbCutscene_s* cutscene) {
  return cutscene->numAnimations;
}

// The asset of animation `index`; the original indexes with the sign extended byte of the count.
void* AnimationAsset(const dbCutscene_s* cutscene, int32_t index) {
  return cutscene->animations[static_cast<int8_t>(index)].asset;
}

}  // namespace

// dbCutsceneRelocataCallback(cutscene): every animation relocated (called with the asset as both the asset and the
// offset, and 0, as the original does).
void dbCutsceneRelocataCallback(dbCutscene_s* cutscene) {
  for (int32_t i = 0; i < NumberOfAnimations(cutscene); ++i) {
    const asset::assetTypeRelocateFunc relocate = AnimationType()->relocateFunc;
    if (relocate != nullptr) {
      void* data = AnimationAsset(cutscene, i);
      relocate(data, data, nullptr);
    }
  }
}
DETIP_NATIVE(sub_821FAAE0, dbCutsceneRelocataCallback);

// dbCutsceneInitCallback(cutscene): every animation initialised; the results ANDed together (1 for a type without an
// init callback).
uint32_t dbCutsceneInitCallback(dbCutscene_s* cutscene) {
  uint32_t result = 1;
  for (int32_t i = 0; i < NumberOfAnimations(cutscene); ++i) {
    void* data = AnimationAsset(cutscene, i);
    uint32_t initialised = 1;
    if (AnimationType()->initFunc != nullptr) {
      initialised = static_cast<uint32_t>(AnimationType()->initFunc(data));
    }
    result &= initialised;
  }
  return result;
}
DETIP_NATIVE(sub_821FAB60, dbCutsceneInitCallback);

// dbCutsceneReleaseCallback(cutscene): every animation released.
void dbCutsceneReleaseCallback(dbCutscene_s* cutscene) {
  for (int32_t i = 0; i < NumberOfAnimations(cutscene); ++i) {
    const asset::assetTypeReleaseFunc release = AnimationType()->releaseFunc;
    if (release != nullptr) {
      release(AnimationAsset(cutscene, i));
    }
  }
}
DETIP_NATIVE(sub_821FABE8, dbCutsceneReleaseCallback);

}  // namespace detip::native::db
