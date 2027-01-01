// entity_scenecontrol_pinata_leaderboardswrite, native: the pinata leaderboards write scene controller: while one is
// in a scene the leaderboards are written.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_leaderboardswrite.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_play.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/support/support_pinata_label.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgSceneRestart = 173;
constexpr int32_t kModeIdle = 1;
constexpr int32_t kModeBusy = 2;

// entitySceneControlPinataLeaderboardsWrite_meInstMessage(inst, msg): the writers in flight counted: the first of 163
// and 173 makes the leaderboards busy (2, not in just for fun mode), the last 167 idle (1). Then the scene
// controller's handling.
void meInstMessage(scene::sceneControlObjInst_s* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  int32_t* const writers = support::supportPinataLeaderboardsWriteGetUsers();
  if (id == kMsgSceneBegin || id == kMsgSceneRestart) {
    const int32_t count = *writers + 1;
    *writers = count;
    if (count <= 1 && player::playerInstGetJustForFunFlag() == 0) {
      support::supportPinataLeaderboardsSetWriteMode(kModeBusy);
    }
  } else if (id == kMsgSceneEnd) {
    const int32_t count = *writers - 1;
    *writers = count;
    if (count <= 0) {
      support::supportPinataLeaderboardsSetWriteMode(kModeIdle);
    }
  }
  scene::_sceneControlObjMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_823E7948, meInstMessage);

}  // namespace

// entitySceneControlPinataLeaderboardsWriteClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own. Its getSize is the play controller's.
obj::objFunc_s* entitySceneControlPinataLeaderboardsWriteClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = entitySceneControlPinataPlay_meGetSize;
    funcs.__objFunc.constructor = ReturnOneConstruct;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = NullTick;
  });
}
DETIP_NATIVE(sub_823E78C0, entitySceneControlPinataLeaderboardsWriteClassFuncGet);

void entitySceneControlPinataLeaderboardsWriteInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataLeaderboardsWrite, entitySceneControlPinataLeaderboardsWriteClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
