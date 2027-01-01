// scene_main_load_background, native: the scene's background object: made from its params asset (or the default
// background params), or, for a game loaded from a save, read back from the load stream.

#include <cstring>

#include "game/asset/asset_aid.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_main_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The serialise manager's stage from which a save is being loaded: the background is read back instead of made.
constexpr int32_t kLoadStageFromSave = 2;

// The load stream's name of the background object (the string at 0x821163F8).
constexpr char kNameBackground[] = "background";

// The kind of the scene the app is in (the app scene id of the active unit's scene), 29 (none) when there is none.
int32_t CurrentSceneKind() {
  return app::appSceneGetId(app::appSceneGetActiveScene());
}

// The index of the first unit of the scene stack of kind, 0 when none has it.
uint32_t SceneKindIndex(int32_t kind) {
  for (uint32_t unit = 0; unit < app::kAppSceneUnitCount; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == kind) {
      return unit;
    }
  }
  return 0;
}

// An aid copied into the params when it is not the same field.
void CopyAidIfSet(uint8_t* destination, const uint8_t* aid) {
  if (destination != aid) {
    std::memcpy(destination, aid, kSceneAidSize);
  }
}

}  // namespace

// meCreate(unused): the background object read back from the load stream (the save file's or the other); when there is
// one, it joins the serialise manager's list of loaded objects for the kind of the current scene.
void meCreate([[maybe_unused]] uint32_t unused) {
  obj::objInst_s* object = nullptr;
  serialise::serialiseStream_s* stream = serialise::serialiseManagerGetLoadStream();
  serialise::serialiseStreamRW_ObjectX(stream, &object, kNameBackground, nullptr);
  video::videoMainUpdateUILoadingScreen();
  if (object == nullptr) {
    return;
  }
  const uint32_t index = SceneKindIndex(CurrentSceneKind());
  ds::dsList2_s* list = serialise::serialiseManagerGetLoadedObjects(index);
  *static_cast<Ptr<obj::objInst_s>*>(ds::dsList2Insert(list)) = object;
}
DETIP_NATIVE(sub_8227EEA8, meCreate);

// sceneMainLoadBackgroundCreateBackground(background, paramsAid, modelAid, animAid, animEventsAid): the scene's
// background object made from the workspace's params asset (the default background params when it does not open) for
// its scene, with the model aid and, when set, the animation and its events. Retail ignores paramsAid and reads the
// field. A game loaded from a save reads the object back instead.
void sceneMainLoadBackgroundCreateBackground(sceneMainLoadBackgroundWorkspace_s* background, [[maybe_unused]] const uint8_t* paramsAid, const uint8_t* modelAid, const uint8_t* animAid, const uint8_t* animEventsAid) {
  if (!(serialise::serialiseManagerGetStage() < kLoadStageFromSave)) {
    meCreate(0);
    return;
  }
  obj::objParams_s* duplicate = obj::objParamsAssetOpenDuplicate(background->paramsAid);
  avatar::avatarParams_s defaults;
  avatar::avatarParams_s* params = reinterpret_cast<avatar::avatarParams_s*>(duplicate);
  if (duplicate == nullptr) {
    background::backgroundInitParams(&defaults);
    params = &defaults;
  }
  params->objParams.scene = background->scene;
  params->scale = 1.0f;
  if (asset::AidIsSet(modelAid)) {
    avatar::avatarParamsSetModelAid(params, modelAid);
  }
  if (animAid != nullptr && asset::AidIsSet(animAid)) {
    CopyAidIfSet(params->animAid, animAid);
    if (animEventsAid != nullptr && asset::AidIsSet(animEventsAid)) {
      CopyAidIfSet(params->animName, animEventsAid);
    }
  }
  obj::objFactoryNewInstX(&params->objParams);
  if (duplicate != nullptr) {
    gl::glMemFree(duplicate);
  }
}
DETIP_NATIVE(sub_822624E0, sceneMainLoadBackgroundCreateBackground);

}  // namespace detip::native::scene
