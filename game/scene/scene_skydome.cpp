// scene_skydome, native: the scene's sky dome, four layers of a model with up to two texture overrides each: its tick,
// its serialisers, its reset and its draw.

#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_angle.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_sfx_pending.h"
#include "game/scene/scene_types.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"
#include "core/profile.h"

namespace detip::native::scene {

namespace {

constexpr float kSkyFar = 3500.0f;                                         // 0x82161BEC, the far plane the sky is drawn with

// The structure type id the workspace saves each layer under.
constexpr uint32_t kTypeIdLayer = 11024;

// The two passes the layers are drawn in.
constexpr uint32_t kFirstPass = 1;
constexpr uint32_t kSecondPass = 2;

// mlVecConstOrigin (0x820EB760): where a layer clamped to the origin is drawn.
constexpr ml::mlVec kOrigin{0.0f, 0.0f, 0.0f};

// The main camera's planes set, and its projection marked for remaking, unless they already are these (a near plane
// that is NaN always counts as changed).
void SetCameraPlanes(float nearPlane, float farPlane) {
  cam::camMainWorkspace_s* ws = cam::camMainGetWorkspace();
  cam::camVirt_s* camera = ws->virtCam;
  if (nearPlane == camera->nearDist && farPlane == camera->farDist) {
    return;
  }
  camera->nearDist = nearPlane;
  ws->virtCam->farDist = farPlane;
  ws->projIsDirty = 1;
}

// Every layer with a model shown from the camera and drawn in `pass`, at the origin when clamped to it, else at the
// camera.
void DrawLayers(sceneSkyDomeWorkspace_s* skyDome, const ml::mlVec* cameraPos, uint32_t pass) {
  for (sceneSkyDomeLayer_s& layer : skyDome->layers) {
    model::modelInst_s* model = layer.draw;
    if (model == nullptr) {
      continue;
    }
    const ml::mlVec* view = cam::camMainGetPosPtr();
    gl::glModelSetAllVisible(model, nullptr, 0, view);
    const ml::mlVec* at = layer.clampToOrigin != 0 ? &kOrigin : cameraPos;
    gl::glModelDrawPYR(layer.draw, at, &layer.pyr, layer.drawScale, pass, 0);
  }
}

}  // namespace

// sceneSkyDomeWorkspace_Serialise(stream, skyDome): the four layers, each cleared when a read of it fails. Always 1.
int32_t sceneSkyDomeWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneSkyDomeWorkspace_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneSkyDomeWorkspace_s));
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (sceneSkyDomeLayer_s& layer : toBeSerialised->layers) {
    RWStructure(stream, &layer, "layer", kTypeIdLayer, 1, sceneSkyDomeLayer_Serialise);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_8226DB28, sceneSkyDomeWorkspace_Serialise);

// sceneSkyDomeReset(skyDome): every layer's texture overrides closed, their mappings given back to the model and
// freed, and its model killed.
void sceneSkyDomeReset(sceneSkyDomeWorkspace_s* skyDome) {
  for (sceneSkyDomeLayer_s& layer : skyDome->layers) {
    if (layer.draw == nullptr) {
      continue;
    }
    for (Ptr<gl::glModelTexOverride_s>& slot : layer.overrides) {
      if (slot == nullptr) {
        continue;
      }
      void* asset = slot->texture;
      if (asset != nullptr) {
        asset::assetManCloseUnitX(asset::meFindUnitByData(asset));
      }
      gl::glModelTexOverride_s* texOverride = slot;
      texOverride->clock = 0.0f;
      texOverride->texture = nullptr;
      texOverride->animMode = 0;
      if (texOverride->index == -1) {
        texOverride->index = scenegraph::scenegraphInstGetTextureMappingIndex(gl::glModelGetScenegraphInst(texOverride->draw), texOverride->name);
      }
      scenegraph::scenegraphInstTextureTable_s* mapping = &gl::glModelGetScenegraphInst(texOverride->draw)->textureTable[texOverride->index];
      mapping->currentTexture = mapping->originalTexture;
      gl::glMemFree(texOverride);
      slot = nullptr;
    }
    gl::glModelKill(layer.draw);
    layer.draw = nullptr;
  }
}
DETIP_NATIVE(sub_8226DBF8, sceneSkyDomeReset);

// sceneSkyDomeTick(skyDome): with a sky dome, each layer's texture overrides stepped by the scene's time step (none
// while time stands still), and a rotating layer's angles moved on by their rates and wrapped to a turn about 0.
void sceneSkyDomeTick(sceneSkyDomeWorkspace_s* skyDome) {
  DETIP_ZONE("sceneSkyDomeTick");
  if (skyDome->layers[0].draw == nullptr) {
    return;
  }
  const app::appScene_s* scene = skyDome->scene;
  float step = 0.0f;
  if (!(scene->timer.pauseTimer > 0.0f)) {
    step = scene->timer.scale * app::appGetDeltaTick();
  }
  for (sceneSkyDomeLayer_s& layer : skyDome->layers) {
    for (gl::glModelTexOverride_s* texOverride : layer.overrides) {
      if (texOverride != nullptr) {
        gl::glModelTexOverrideUpdate(texOverride, step);
      }
    }
    if (layer.rotating == 0) {
      continue;
    }
    const float pitch = layer.pyr.p + layer.pyrRate.p * step;
    const float yaw = layer.pyr.y + layer.pyrRate.y * step;
    const float roll = layer.pyr.r + layer.pyrRate.r * step;
    layer.pyr = {pitch, yaw, roll};
    const float wrappedPitch = ml::angle::ModPI(pitch);
    const float wrappedYaw = ml::angle::ModPI(yaw);
    const float wrappedRoll = ml::angle::ModPI(roll);
    layer.pyr = {wrappedPitch, wrappedYaw, wrappedRoll};
  }
}
DETIP_NATIVE(sub_8226DCE8, sceneSkyDomeTick);

// sceneSkyDomeLayer_Serialise(stream, layer): a layer: draw, drawScale, pyr, pyrRate, rotating, clampToOrigin,
// noAmbientLighting. The model is saved as a pointer. Always 1.
int32_t sceneSkyDomeLayer_Serialise(serialise::serialiseStream_s* stream, sceneSkyDomeLayer_s* layer) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneSkyDomeLayer_s));
  RWPointer(stream, &layer->draw, "draw");
  RWFloat(stream, &layer->drawScale, "drawScale");
  RWStructure(stream, &layer->pyr, "pyr", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWStructure(stream, &layer->pyrRate, "pyrRate", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  RWBool(stream, &layer->rotating, "rotating");
  RWBool(stream, &layer->clampToOrigin, "clampToOrigin");
  RWBool(stream, &layer->noAmbientLighting, "noAmbientLighting");
  return 1;
}
DETIP_NATIVE(sub_8226DFC0, sceneSkyDomeLayer_Serialise);

// sceneSkyDomeDraw(skyDome): with a dome, the camera's far plane pushed out to 3500 while its layers are drawn in two
// passes, then its planes put back.
void sceneSkyDomeDraw(sceneSkyDomeWorkspace_s* skyDome) {
  if (skyDome->layers[0].draw == nullptr) {
    return;
  }
  ml::mlVec cameraPos;
  cam::camMainGetPos(&cameraPos);
  const cam::camVirt_s* camera = cam::camMainGetWorkspace()->virtCam;
  const float nearPlane = camera->nearDist;
  const float farPlane = camera->farDist;
  SetCameraPlanes(nearPlane, kSkyFar);
  cam::camMainUpdate(render::renderGetDevice());
  DrawLayers(skyDome, &cameraPos, kFirstPass);
  DrawLayers(skyDome, &cameraPos, kSecondPass);
  SetCameraPlanes(nearPlane, farPlane);
  cam::camMainUpdate(render::renderGetDevice());
}
DETIP_NATIVE(sub_8226DE28, sceneSkyDomeDraw);

}  // namespace detip::native::scene
