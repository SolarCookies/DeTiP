// db_model_textureunit, native: the textures of a model, its own or shared ones opened as assets.

#include "game/db/db.h"

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/db/db_pending.h"

namespace detip::native::db {

namespace {

// The loading screen kept alive around opening a shared texture.
void LoadingStep() {
  video::videoMainUpdateUILoadingScreen();
  app::appSceneKeepGardenTicking(app::appSceneGetActiveScene());
}

// Whether texture `i` is a shared one: the unit has asset ids and the texture's is set.
bool IsShared(const scenegraph::dbModelTextureUnit_s* unit, uint32_t i) {
  const Ptr<uint8_t>* aids = unit->textureAssetId;
  return aids != nullptr && aids[i] != nullptr;
}

}  // namespace

// dbModelTextureUnitInit(unit, model): every texture of the unit initialised: a shared one (it has an aid string)
// opened as an asset and marked shared, an own one initialised in place.
void dbModelTextureUnitInit(scenegraph::dbModelTextureUnit_s* unit, [[maybe_unused]] const dbModel_s* model) {
  for (uint32_t i = 0; i < unit->numTextures; ++i) {
    if (!IsShared(unit, i)) {
      dbTextureInitTexture(unit->textureHeaders[i]);
      continue;
    }
    LoadingStep();
    void* texture = asset::assetManOpen(reinterpret_cast<const char*>(unit->textureAssetId[i].get()));
    unit->textureHeaders[i] = static_cast<dbTexture_s*>(texture);
    LoadingStep();
    unit->textureHeaders[i]->userDefined = 1;
  }
}
DETIP_NATIVE(sub_821FB2A0, dbModelTextureUnitInit);

// dbModelTextureUnitRelease(unit): every shared texture of the unit closed as an asset and forgotten.
void dbModelTextureUnitRelease(scenegraph::dbModelTextureUnit_s* unit) {
  for (uint32_t i = 0; i < unit->numTextures; ++i) {
    if (!IsShared(unit, i)) {
      continue;
    }
    asset::assetManCloseUnitX(asset::meFindUnitByData(unit->textureHeaders[i]));
    unit->textureHeaders[i] = nullptr;
  }
}
DETIP_NATIVE(sub_821FB348, dbModelTextureUnitRelease);

}  // namespace detip::native::db
