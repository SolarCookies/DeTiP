// entity_scenecontrol_pinata_leaderboardsread, native: the pinata leaderboards read scene controller: while one is in
// a scene the leaderboards are read.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_cursorcontrol.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_leaderboardsread.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgSceneRestart = 173;
constexpr int32_t kModeIdle = 1;
constexpr int32_t kModeBusy = 2;
constexpr uint32_t kLeaderboardReads = 2;

// entitySceneControlPinataLeaderboardsRead_meInstMessage(inst, msg): the readers in flight counted: the first of 163
// and 173 makes the leaderboards busy (2, not in just for fun mode); after the last 167 the reads are cleared when
// they were done (state 2) and the reading goes idle (1). Then the scene controller's handling.
void meInstMessage(scene::sceneControlObjInst_s* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  int32_t* const readers = support::supportPinataLeaderboardsReadGetUsers();
  if (id == kMsgSceneBegin || id == kMsgSceneRestart) {
    const int32_t count = *readers + 1;
    *readers = count;
    if (count <= 1 && player::playerInstGetJustForFunFlag() == 0) {
      support::supportPinataLeaderboardsSetReadMode(kModeBusy);
    }
  } else if (id == kMsgSceneEnd) {
    const int32_t count = *readers - 1;
    *readers = count;
    if (count <= 0) {
      int32_t* const state = support::supportPinataLeaderboardsReadGetState();
      if (*state != kModeIdle) {
        if (*state == kModeBusy) {
          for (uint32_t i = 0; i < kLeaderboardReads; ++i) {
            leaderboard::leaderboardReadClear(support::supportPinataLeaderboardsReadGetRead(i));
          }
        }
        *state = kModeIdle;
      }
    }
  }
  scene::_sceneControlObjMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_823E77E0, meInstMessage);

}  // namespace

// entitySceneControlPinataLeaderboardsReadClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own. Its getSize is the cursor control's.
obj::objFunc_s* entitySceneControlPinataLeaderboardsReadClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = entitySceneControlPinataCursorControl_meGetSize;
    funcs.__objFunc.constructor = ReturnOneConstruct;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = NullTick;
  });
}
DETIP_NATIVE(sub_823E7758, entitySceneControlPinataLeaderboardsReadClassFuncGet);

void entitySceneControlPinataLeaderboardsReadInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataLeaderboardsRead, entitySceneControlPinataLeaderboardsReadClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
