// scene_control_obj_message, native: what a scene controller does with the messages it is sent.

#include "game/scene/scene_control.h"

#include "game/scene/scene_control_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

// _sceneControlObjMessageHandler(objInst, msg): the controller answers its scene, has the ui forget a removed
// controller (and forgets its scene when it is the one removed), queues itself for deletion once when the scene ends
// for it, takes the scene it is inserted into, and has the ui's stack demote it or promote it (focusing the controller
// the message names).
void _sceneControlObjMessageHandler(sceneControlObjInst_s* objInst, obj::objMsg_s* msg) {
  obj::objInst_s* const self = &objInst->objInstance;
  switch (msg->id) {
    case kMsgGeneralGetScene:
      reinterpret_cast<sceneMsgScene_s*>(msg)->scene = objInst->scene;
      break;
    case kMsgSceneControllerRemoved: {
      sceneControlObjInst_s* const removed = reinterpret_cast<sceneMsgController_s*>(msg)->controller;
      ui::uiHandleManagerDestroyScenesOf(ui::uiSceneGetHandleManager(ui::uiSystemGetScene()), reinterpret_cast<obj::objInst_s*>(removed));
      if (removed == objInst) {
        objInst->scene = nullptr;
      }
      break;
    }
    case kMsgSceneEnd: {
      if (objInst->deleteListNode.prevPtr != nullptr) {
        break;
      }
      app::appScene_s* const scene = objInst->scene;
      SceneListAppend(&scene->control.deleteListSentinel, &objInst->deleteListNode);
      break;
    }
    case kMsgSceneStackDemotion:
      ui::uiHandleManagerStackDemote(ui::uiSceneGetHandleManager(ui::uiSystemGetScene()), self);
      break;
    case kMsgSceneStackPromotion: {
      obj::objInst_s* const focus = reinterpret_cast<obj::objInst_s*>(reinterpret_cast<sceneMsgController_s*>(msg)->controller.get());
      ui::uiScene_s* uiScene = ui::uiSystemGetScene();
      if (ui::uiSystemGetFocusController() != focus) {
        ui::uiSystemSetFocusController(focus);
        if (uiScene != nullptr) {
          ui::uiSceneSetFocusController(uiScene, focus);
          uiScene = ui::uiSystemGetScene();
        }
      }
      ui::uiHandleManagerStackPromote(ui::uiSceneGetHandleManager(uiScene), self);
      break;
    }
    case kMsgSceneControlSceneInsert:
      objInst->scene = reinterpret_cast<sceneMsgScene_s*>(msg)->scene;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8225E140, _sceneControlObjMessageHandler);

}  // namespace detip::native::scene
