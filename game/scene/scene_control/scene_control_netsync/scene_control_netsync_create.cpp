// scene_control_netsync_create, native: the net sync message that creates a scene controller on the other box, naming
// the scene it belongs to by its app scene id.

#include "game/scene/scene_control.h"

#include "game/scene/scene_control_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The app's scene units, and the app scene id of none.
constexpr uint32_t kAppSceneUnits = 5;
constexpr int32_t kAppSceneIdNone = 29;

}  // namespace

// _sceneControlNetSyncCreatePack(obj, buffer, offset): the app scene id of the controller's scene (29 when it has none
// or the scene is not on the stack) packed at *offset, which moves on by the pack's size.
void _sceneControlNetSyncCreatePack(obj::objInst_s* obj, uint8_t* buffer, uint32_t* offset) {
  const app::appScene_s* const scene = reinterpret_cast<sceneControlObjInst_s*>(obj)->scene;
  int32_t sceneId = kAppSceneIdNone;
  if (scene != nullptr) {
    for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
      if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
        sceneId = app::appSceneWorkspaceGetUnitType(unit);
        break;
      }
    }
  }
  net::netPackInst_s* const pack = net::netMainGetSceneControlCreatePack();
  net::netPackInstCompressTo(pack, buffer, &sceneId, 0, *offset);
  *offset += net::netPackInstGetSizeInBits(pack);
}
DETIP_NATIVE(sub_8225DA10, _sceneControlNetSyncCreatePack);

// _sceneControlNetSyncCreateUnpack(obj, params, buffer, offset): the scene id unpacked from *offset into params.
void _sceneControlNetSyncCreateUnpack([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  net::netPackInst_s* const pack = net::netMainGetSceneControlCreatePack();
  int32_t sceneId = 0;
  net::netPackInstCompressFrom(pack, buffer, &sceneId, 0, *offset);
  reinterpret_cast<sceneControlNetSyncCreateParams_s*>(params)->sceneId = sceneId;
  *offset += net::netPackInstGetSizeInBits(pack);
}
DETIP_NATIVE(sub_8225DAB0, _sceneControlNetSyncCreateUnpack);

// _sceneControlNetSyncCreateExecute(obj, params): the controller made in the scene with params' app scene id, from the
// parameters asset params names and with its game id; null when that scene is not on the stack.
obj::objInst_s* _sceneControlNetSyncCreateExecute([[maybe_unused]] obj::objInst_s* obj, obj::objNetSyncCreateParams_s* params) {
  sceneControlNetSyncCreateParams_s* const createParams = reinterpret_cast<sceneControlNetSyncCreateParams_s*>(params);
  const int32_t sceneId = createParams->sceneId;
  for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) != sceneId) {
      continue;
    }
    app::appScene_s* const scene = app::appSceneWorkspaceGetUnitScene(unit);
    if (scene == nullptr) {
      return nullptr;
    }
    const int32_t loading = serialise::serialiseManagerGetStage() >= 2 ? 1 : 0;
    return reinterpret_cast<obj::objInst_s*>(sceneControlInsertController(createParams->objParamsAid, scene, &createParams->generic.gameId, loading));
  }
  return nullptr;
}
DETIP_NATIVE(sub_8225DB08, _sceneControlNetSyncCreateExecute);

// _sceneControlNetSyncCreateGetInitialSizeInBits(obj): the bits of the scene id.
uint32_t _sceneControlNetSyncCreateGetInitialSizeInBits([[maybe_unused]] const obj::objInst_s* obj) {
  return net::netPackInstGetSizeInBits(net::netMainGetSceneControlCreatePack());
}
DETIP_NATIVE(sub_8225DB70, _sceneControlNetSyncCreateGetInitialSizeInBits);

// _sceneControlNetSyncCreateGetParamsSize(params): the size of the create message's parameters (48 bytes on the guest).
uint32_t _sceneControlNetSyncCreateGetParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(sceneControlNetSyncCreateParams_s));
}
DETIP_NATIVE(sub_8225DB80, _sceneControlNetSyncCreateGetParamsSize);

}  // namespace detip::native::scene
