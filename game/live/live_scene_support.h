#pragma once

// live, native: the scene message the session instances inline (stage 1 live_session_inst*.cpp): an objMsg sent to
// the active scene's objects, then to its scene controllers (each through its class's message handler, the next read
// before the handler runs), then to the ui.

#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/live/live_types.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_system.h"

namespace detip::native::live {

// An objMsg with the session instance it is about.
struct liveSessionInstMsg_s {
  obj::objMsg_s header;
  Ptr<liveSessionInst_s> inst;
};

// The active scene, null when there is none.
inline app::appScene_s* ActiveScene() {
  const app::appSceneUnit_s* active = app::appSceneGetWorkspace()->activeScene;
  return active == nullptr ? nullptr : active->scene.get();
}

// msg to the active scene's objects, its controllers and the ui. Retail reads the controllers of no scene at address
// 240; natively a missing scene has none.
inline void SendToActiveScene(liveSessionInstMsg_s* msg) {
  app::appScene_s* scene = ActiveScene();
  scene::sceneObjMsgSendToAllInScene(scene, &msg->header);
  if (scene != nullptr) {
    ds::dsLinkedListNode_s* node = scene->control.sentinel.nextPtr;
    while (node != nullptr) {
      auto* const controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
      node = node->nextPtr;
      obj::objInstSendMsg(&controller->objInstance, &msg->header);
    }
  }
  ui::uiSystemMessageHandler(msg);
}

}  // namespace detip::native::live
