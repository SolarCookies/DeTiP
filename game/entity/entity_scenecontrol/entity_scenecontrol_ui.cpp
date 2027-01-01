// entity_scenecontrol_ui, native: the ui scene controller: the ui scenes its asset names cached or opened, its own
// camera when it uses one, and a hold on pausing.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_ui.h"
#include "game/serialise/serialise.h"
#include "game/ui/ui_xui/ui_xui_loadlist_types.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgStackDemotion = 181;
constexpr uint32_t kMsgStackPromotion = 182;
constexpr int32_t kPackageScenes = 127;  // the package scenes; 127 is the cache's slot for one not in the table
constexpr uint32_t kCamera4x3 = 0;       // camVirt_Aspect_e

// meGetSize(sizeInfo): an instance and its parameters (296 and 344 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlUIInst_s, entitySceneControlUIParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_8220EDD8, meGetSize);

// meLoadAssets(inst, data, owner): each entry of the controller's load list (the xuiloadlist asset's native record,
// ui::uiXuiLoadList_s) in order: a package (CacheFile) is cached for the controller under its index in the package
// scene name table, and a scene is created and navigated to for the signed in user (every user when the owner's
// useDefaultControl is clear). The console walked a chain of entries by their next offsets to the Null entry; the
// record holds the entries without it. The init block's first word is never written, as in the original.
void meLoadAssets(entitySceneControlUIInst_s* inst, const void* data, const entitySceneControlUIInst_s* owner) {
  ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
  if (data == nullptr) {
    return;
  }
  ui::uiXuiSceneCreateInit_s init;
  uint32_t created;
  for (const ui::uiXuiLoadListEntry_s& entry : static_cast<const ui::uiXuiLoadList_s*>(data)->entries) {
    if (entry.type == ui::uiXuiLoadListEntry_e::CacheFile) {
      int32_t index = 0;
      while (index < kPackageScenes && gl::glStringCompare(ui::uiXuiPackageManagerGetSceneName(index), entry.name.c_str()) != 0) {
        ++index;
      }
      ui::uiXuiPackageManagerCache(static_cast<uint32_t>(index), inst);
    } else if (entry.type == ui::uiXuiLoadListEntry_e::Scene) {
      const uint8_t user = owner->useDefaultControl != 0 ? static_cast<uint8_t>(ui::uiSystemInstGetUserIndex()) : uint8_t{255};
      init.owner = const_cast<obj::objInst_s*>(&owner->base.objInstance);
      init.parent = 0xFFFFFFFFu;
      init.user = user;
      init.data = nullptr;
      init.rendersToTexture = 0;
      created = 0;
      const int32_t scene = ui::uiXuiSceneDbGetScene(entry.name.c_str());
      ui::uiXuiSystemCreateScene(system, static_cast<uint32_t>(scene), &created, &init, 0, 0);
      ui::uiXuiSceneNavigateFirst(ui::uiXuiSystemGetRootHandle(system), created, init.user);
    }
  }
}
DETIP_NATIVE(sub_8220EF68, meLoadAssets);

// meInstConstruct(inst, params): the pause disable (counted in the app's pause disable), the camera flag and default
// control; a controller with a camera initialises "UI Cam", connects it and makes it the view. Then the controller's
// asset is loaded.
int32_t meInstConstruct(entitySceneControlUIInst_s* inst, const entitySceneControlUIParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  const uint32_t disablePause = params->base.disablePause;
  inst->disablePause = disablePause;
  inst->useCamera = params->useCamera;
  inst->useDefaultControl = params->useDefaultControl;
  if (disablePause != 0) {
    *app::appMainGetPauseDisable() = *app::appMainGetPauseDisable() + 1;
  }
  if (inst->useCamera != 0) {
    cam::camVirtInit(&inst->camera, "UI Cam", 8);
    if (video::videoMainIsWideScreen() == 0) {
      inst->camera.aspectType = kCamera4x3;
    }
    cam::camManConnect(0, &inst->camera);
    cam::camManSetCameraViewX(0, "UI Cam");
    inst->cameraConnected = 1;
  }
  void* const data = asset::assetManOpen(params->uiAid);
  meLoadAssets(inst, data, inst);
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  return 1;
}
DETIP_NATIVE(sub_8220EE88, meInstConstruct);

// meInstDestruct(inst): the ui package manager told that each of the 127 scenes of the controller is gone, its pause
// disable given back and its camera disconnected when it has one connected.
void meInstDestruct(entitySceneControlUIInst_s* inst) {
  for (int32_t scene = 0; scene < kPackageScenes; ++scene) {
    ui::uiXuiPackageManagerHandleSceneRemoved(static_cast<uint32_t>(scene), inst, 0xFFFFFFFFu);
  }
  if (inst->disablePause != 0) {
    *app::appMainGetPauseDisable() = *app::appMainGetPauseDisable() - 1;
  }
  if (inst->useCamera != 0 && inst->cameraConnected != 0) {
    cam::camManDisconnect(&inst->camera);
    inst->cameraConnected = 0;
  }
}
DETIP_NATIVE(sub_8220F0B8, meInstDestruct);

// meInstMessage(inst, msg): a controller with a camera disconnects it when its scene is demoted (181) and connects it
// when promoted (182); then the scene controller's handling.
void meInstMessage(entitySceneControlUIInst_s* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgStackDemotion) {
    if (inst->useCamera != 0 && inst->cameraConnected != 0) {
      cam::camManDisconnect(&inst->camera);
      inst->cameraConnected = 0;
    }
  } else if (id == kMsgStackPromotion) {
    if (inst->useCamera != 0 && inst->cameraConnected == 0) {
      cam::camManConnect(0, &inst->camera);
      inst->cameraConnected = 1;
    }
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_8220F140, meInstMessage);

// meInstTick(inst): the loading screen's ui updated, then the controller's clock and net sync.
void meInstTick(entitySceneControlUIInst_s* inst) {
  video::videoMainUpdateUILoadingScreen();
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_8220F1E8, meInstTick);

}  // namespace

// entitySceneControlUIClassFuncGet(): the class table, filled on the first call: the scene controller's functions,
// then the class's own.
obj::objFunc_s* entitySceneControlUIClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_8220EDF0, entitySceneControlUIClassFuncGet);

// entitySceneControlUIInst_Serialise(stream, inst): the inst (296 bytes on the guest): camera, cameraConnected,
// disablePause, useCamera, useDefaultControl.
int32_t entitySceneControlUIInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlUIInst_s* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeCamera = 9027;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlUIInst_s));
  RWStructure(stream, &inst->camera, "camera", kNodeCamera, 1, cam::camVirt_Serialise);
  RWBool(stream, &inst->cameraConnected, "cameraConnected");
  RWBool(stream, &inst->disablePause, "disablePause");
  RWBool(stream, &inst->useCamera, "useCamera");
  RWBool(stream, &inst->useDefaultControl, "useDefaultControl");
  return 1;
}
DETIP_NATIVE(sub_8220F258, entitySceneControlUIInst_Serialise);

void entitySceneControlUIInstall() {
  obj::objDefSetClassFuncGet(kDefIdUI, entitySceneControlUIClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdUI), serialise::SerialiseFuncOf<entitySceneControlUIInst_s, entitySceneControlUIInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
