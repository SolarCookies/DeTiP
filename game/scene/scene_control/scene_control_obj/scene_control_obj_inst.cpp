// scene_control_obj_inst, native: a scene controller's instance: constructing it into its scene, destructing it, its
// tick clock, its draw in the scene pass and its serialiser.

#include "game/scene/scene_control.h"

#include "game/obj/obj.h"
#include "game/scene/scene_control_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The live session states a session has started in.
constexpr int32_t kSessionStateHosting = 2;
constexpr int32_t kSessionStateJoined = 3;
constexpr int32_t kSessionStatePlaying = 4;

// The net sync properties that keep another box's controller from being synced: by the host, and by a client.
constexpr uint32_t kSyncSkipOnHost = 0x40;
constexpr uint32_t kSyncSkipOnClient = 0x08;

// The scene pass bit of a draw's parameters.
constexpr uint32_t kDrawScenePass = 1;

// A count of holds moved by delta.
void Count(int32_t* count, int32_t delta) {
  *count += delta;
}

}  // namespace

// _sceneControlObjInstConstruct(objInstance, objParameters, isSerialising): the controller joins its scene's controllers
// to insert (a serialised one only learns its scene), takes its pause and controller test holds, its net sync and life
// timer. 0 for a controller of another box this session does not sync (the host and clients go by different
// properties).
int32_t _sceneControlObjInstConstruct(sceneControlObjInst_s* objInstance, const sceneControlObjParams_s* objParameters, int32_t isSerialising) {
  app::appScene_s* const scene = objParameters->__objParameters.scene;
  if (isSerialising == 0) {
    SceneListAppend(&scene->control.insertListSentinel, &objInstance->listNode);
  } else {
    objInstance->scene = scene;
  }
  const uint32_t disablePause = objParameters->disablePause;
  objInstance->disablePause = disablePause;
  objInstance->disableNoControllerTest = objParameters->disableNoControllerTest;
  objInstance->disableScreenSaver = objParameters->disableScreenSaver;
  if (disablePause != 0) {
    Count(app::appMainGetPauseDisable(), 1);
  }
  if (objInstance->disableNoControllerTest != 0) {
    Count(app::appMainGetNoControllerTestDisable(), 1);
  }
  objInstance->netsync = objParameters->netsync;
  obj::objNetSyncUpdateLifeTimer(&objInstance->objInstance, 1);
  const live::liveSessionInst_s* const session = live::liveSessionsGetCurrentGroup();
  if (session == nullptr) {
    return 1;
  }
  const int32_t state = live::liveSessionInstGetState(session);
  if (state != kSessionStateHosting && state != kSessionStatePlaying && state != kSessionStateJoined) {
    return 1;
  }
  const obj::gameIdComplete_s& id = objInstance->objInstance._id.complete;
  if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) != -1) {
    return 1;
  }
  const uint32_t properties = objInstance->objInstance._netsync.properties;
  uint32_t flag;
  if (state == 0 || live::liveSessionInstGetIsHost(session) != 0) {
    flag = properties & kSyncSkipOnHost;
  } else {
    flag = properties & kSyncSkipOnClient;
  }
  return flag != 0 ? 0 : 1;
}
DETIP_NATIVE(sub_8225DE40, _sceneControlObjInstConstruct);

// _sceneControlObjInstDestruct(objInstance): the controller unlinked from its scene's lists (not the dynamic one), its
// holds given back.
void _sceneControlObjInstDestruct(sceneControlObjInst_s* objInstance) {
  SceneListUnlink(&objInstance->listNode);
  SceneListUnlink(&objInstance->deleteListNode);
  SceneListUnlink(&objInstance->remoteListNode);
  if (objInstance->disablePause != 0) {
    Count(app::appMainGetPauseDisable(), -1);
  }
  if (objInstance->disableNoControllerTest != 0) {
    Count(app::appMainGetNoControllerTestDisable(), -1);
  }
}
DETIP_NATIVE(sub_8225DFA0, _sceneControlObjInstDestruct);

// _sceneControlObjInstDrawScene(objInstance, drawParams): the controller's class's draw, in the scene pass that asks for
// it (bit 0 of drawParams).
void _sceneControlObjInstDrawScene(sceneControlObjInst_s* objInstance, uint32_t drawParams) {
  if ((drawParams & kDrawScenePass) == 0) {
    return;
  }
  const sceneControlObjFunc_s* const funcs = reinterpret_cast<const sceneControlObjFunc_s*>(objInstance->objInstance.func.get());
  funcs->draw(objInstance, drawParams);
}
DETIP_NATIVE(sub_8225E088, _sceneControlObjInstDrawScene);

// sceneControlObjInst_Serialise(stream, toBeSerialised): the controller's clock. Always 1.
int32_t sceneControlObjInst_Serialise(serialise::serialiseStream_s* stream, sceneControlObjInst_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneControlObjInst_s));
  RWFloat(stream, &toBeSerialised->clock, "clock");
  return 1;
}
DETIP_NATIVE(sub_8225E0A8, sceneControlObjInst_Serialise);

// j__sceneControlObjMessageHandler(objInstance, msg): _sceneControlObjMessageHandler.
void j__sceneControlObjMessageHandler(sceneControlObjInst_s* objInstance, obj::objMsg_s* msg) {
  _sceneControlObjMessageHandler(objInstance, msg);
}
DETIP_NATIVE(sub_82415718, j__sceneControlObjMessageHandler);

// _sceneControlObjInstTick(objInstance): the controller's clock runs at its scene's time scale (stands still while the
// scene's time does), then its net sync ticks.
void _sceneControlObjInstTick(sceneControlObjInst_s* objInstance) {
  app::appScene_s* const scene = objInstance->scene;
  float step = 0.0f;
  if (!(scene->timer.pauseTimer > 0.0f)) {
    step = scene->timer.scale * app::appGetDeltaTick();
  }
  objInstance->clock += step;
  obj::objNetSyncTick(&objInstance->objInstance, scene);
}
DETIP_NATIVE(sub_82415720, _sceneControlObjInstTick);

}  // namespace detip::native::scene
