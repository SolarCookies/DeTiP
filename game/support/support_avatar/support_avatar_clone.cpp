// support_avatar_clone, native: an avatar made a copy of another: placement, scale, model (a copy of the source's, or of
// another model given), callout, and the model's textures and colour displacement settings.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/avatar/avatar.h"
#include "game/gl/gl_model.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_avatar/support_avatar_pending.h"

namespace detip::native::support {

namespace {

// The empty asset id (0x8210A230, eight zero bytes) the clone's model is set to before the copy.
constexpr uint8_t kEmptyAid[avatar::kAidSize] = {};

bool HasAid(const uint8_t* aid) {
  return aid != nullptr && std::memcmp(aid, kEmptyAid, sizeof(kEmptyAid)) != 0;
}

// The clone's texture table given the source's current textures where they differ; each texture the clone takes up
// holds one more reference on its asset (the count above bit 0 of the unit's count word). Then the source's colour
// displacement blends and grey scale remapping.
void CopyTextures(model::modelInst_s* dstModel, model::modelInst_s* srcModel) {
  scenegraph::scenegraphInst_s* dst = gl::glModelGetScenegraphInst(dstModel);
  const scenegraph::scenegraphInst_s* src = gl::glModelGetScenegraphInst(srcModel);
  for (int32_t i = 0, count = dst->textureTableSize; count != 0; ++i, --count) {
    db::dbTexture_s* texture = src->textureTable[i].currentTexture;
    if (texture == dst->textureTable[i].currentTexture.get()) {
      continue;
    }
    dst->textureTable[i].currentTexture = texture;
    if (asset::meFindUnitByData(dst->textureTable[i].currentTexture.get()) != nullptr) {
      asset::assetManUnit_s* unit = asset::meFindUnitByData(dst->textureTable[i].currentTexture.get());
      const uint32_t references = unit->refCount;
      unit->refCount = static_cast<uint16_t>((((references & ~1u) + 2) & ~1u) | (references & 1u));
    }
  }
  for (int32_t i = 0; i < src->colourDisplacementTableSize; ++i) {
    dst->colourDisplacementTable[i].blend = src->colourDisplacementTable[i].blend;
  }
  dst->grayscaleRemappingValue = src->grayscaleRemappingValue;
}

}  // namespace

// supportAvatarCloneAll(dst, src, modelAid): dst made a copy of src: position, rotation, scale and model scale (dirtied
// when it differs), a copy of the source's model (or of the model modelAid names, when one is given), the model dirty
// flag, the colour's alpha and the extent's sizes, the callout, and (for a copy of the source's own model) its textures
// and colour displacement settings.
void supportAvatarCloneAll(avatar::avatarInst_s* dst, avatar::avatarInst_s* src, const uint8_t* modelAid) {
  ml::mlVec vec;
  avatar::avatarPosGet(src, &vec);
  avatar::avatarPosSet(dst, &vec);
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(src, &rot);
  avatar::avatarRotSetPYR(dst, &rot);
  vec = src->scale;
  avatar::avatarScaleSetVec(dst, &vec);
  const float scale = src->_model.scale.z;
  ml::mlVec& modelScale = dst->_model.scale;
  if (!(scale == modelScale.x) || !(scale == modelScale.y) || !(scale == modelScale.z)) {
    modelScale = {scale, scale, scale};
    const uint32_t flags = dst->objectInstance._netsync.actualDirtyFlags;
    dst->_mtx.isValid = 0;
    dst->objectInstance._netsync.actualDirtyFlags = flags | avatar::kDirtyModelScale;
  }
  avatar::avatarModelSetDbModel(dst, kEmptyAid);
  if (HasAid(modelAid)) {
    dst->_model.draw = gl::glModelMakeCopyDifferentModel(src->_model.draw, modelAid);
  } else if (src->_model.draw != nullptr) {
    dst->_model.draw = gl::glModelMakeCopy(src->_model.draw);
  } else {
    dst->_model.draw = nullptr;
  }
  model::modelInst_s* model = dst->_model.draw;
  if (model != nullptr) {
    const db::dbModel_s* dbModel = gl::glModelGetDbModel(model);
    dst->_model.model = dbModel;
    dst->_model.locators = db::dbModelGetLocators(dbModel);
  } else {
    dst->_model.model = nullptr;
    dst->_model.locators = nullptr;
  }
  dst->objectInstance._netsync.actualDirtyFlags |= avatar::kDirtyModel;
  dst->_draw.colour.a = src->_draw.colour.a;
  dst->_extent.animatedCylinder.above = src->_extent.animatedCylinder.above;
  dst->_extent.animatedCylinder.below = src->_extent.animatedCylinder.below;
  dst->_extent.animatedCylinder.radius = src->_extent.animatedCylinder.radius;
  dst->_extent.animatedCylinder.boundingSphereRadius = src->_extent.animatedCylinder.boundingSphereRadius;
  dst->_extent.proximitySphereScaler = src->_extent.proximitySphereScaler;
  uint8_t calloutAid[avatar::kAidSize];
  std::memcpy(calloutAid, src->_callout.aid, sizeof(calloutAid));
  if (HasAid(calloutAid)) {
    avatar::avatarCalloutInstSetCallout(&dst->_callout, calloutAid);
  }
  if (HasAid(modelAid)) {
    return;
  }
  CopyTextures(dst->_model.draw, src->_model.draw);
}
DETIP_NATIVE(sub_82287FC0, supportAvatarCloneAll);

}  // namespace detip::native::support
