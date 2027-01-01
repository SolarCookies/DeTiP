// entity_scenecontrol_pinata_live, native: the pinata live scene controller: the live status scene and the session
// sync started once a multiplayer session is up, and the garden's join state cleared when it stops taking joiners.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_live.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/game_live/game_live_types.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgSessionStarted = 700;    // the live session is up
constexpr uint32_t kMsgGardenJoinClosed = 167;  // the garden no longer takes joiners: the session sync ends
constexpr uint32_t kSessionAny = 0;
constexpr uint32_t kSessionCurrent = 101;
constexpr uint32_t kSceneLiveStatus = 26;       // the live status scene the controller opens
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// meGetSize(sizeInfo): an instance and its parameters, the scene controller's own (160 and 208 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<scene::sceneControlObjInst_s, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823E7A28, meGetSize);

// entitySceneControlPinataLive_meInstMessage(inst, msg): once a multiplayer session is up the live status scene opens
// (when the xui system shows none), the current session's sync timer (+504) and state (+496) are reset to 0.0 and 1
// and, hosting, the session sync begins. Message 167 clears the co-op session sync's state. Then the scene controller's own
// handler.
void entitySceneControlPinataLive_meInstMessage(scene::sceneControlObjInst_s* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgGardenJoinClosed) {
    game::gameLiveSessionSync_s* const sync = game::gameLiveSessionSyncGetWorkspace();
    if (sync->state != 0) {
      sync->state = 0;
    }
  } else if (id == kMsgSessionStarted) {
    if (live::liveSessionInstIsMultiplayerGame(kSessionAny) != 0) {
      ui::uiXuiSystem_s* const system = ui::uiSystemInstGetXuiSystem();
      if (system != nullptr && ui::uiXuiSystemHasNoScene(system) != 0) {
        ui::uiXuiSystemOpenScene(system, kSceneLiveStatus, nullptr, ui::uiSystemInstGetUserIndex(), inst, 0, kNoHandle, 0, 0, 0, 0);
      }
    }
    if (live::liveSessionInstIsMultiplayerGame(kSessionCurrent) != 0) {
      live::liveSessionInst_s* const session = live::liveSessionsGetInstance(kSessionCurrent);
      *live::liveSessionInstGetSyncTimer(session) = 0.0f;
      *live::liveSessionInstGetSyncState(session) = 1;
    }
    if (live::liveSessionInstIsHosting(kSessionCurrent) != 0) {
      game::gameLiveSessionSyncBegin();
    }
  }
  scene::_sceneControlObjMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_823E7AD8, entitySceneControlPinataLive_meInstMessage);

}  // namespace

// entitySceneControlPinataLiveClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataLiveClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ReturnOneConstruct;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataLive_meInstMessage>;
    funcs.tick = kSceneControlTick;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_823E7A40, entitySceneControlPinataLiveClassFuncGet);

void entitySceneControlPinataLiveInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataLive, entitySceneControlPinataLiveClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
