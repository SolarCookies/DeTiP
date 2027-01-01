// entity_scenecontrol_pinata_cursorcontrol, native: the pinata cursor control scene controller: its construction makes
// this box's cursor in its scene, and its first tick removes the controller again.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_cursorcontrol.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr int32_t kSessionEnding = 5;
constexpr int32_t kSessionEnded = 6;
constexpr int32_t kSessionGone = 7;

// Whether a cursor without an owner is held back: the running session (key 0) is a multiplayer one and plays on (not ending, ended or gone) and the
// session of its key exists and does not let a cursor in yet.
bool SessionHoldsCursor() {
  live::liveSessionInst_s* const session = live::liveSessionsGetInstance(0);
  if (session == nullptr || live::liveSessionInstGetMultiplayer(session) == 0) {
    return false;
  }
  const int32_t state = live::liveSessionInstGetState(session);
  if (state == kSessionEnding || state == kSessionGone || state == kSessionEnded) {
    return false;
  }
  const uint32_t key = live::liveSessionInstGetKey(session) & 0xFFu;
  live::liveSessionInst_s* const owner = live::liveSessionsGetInstance(key);
  return owner == nullptr || live::liveSessionInstGetCursorsAllowed(owner) == 0;
}

// meInstConstruct(inst, params): the controller's cursor made: inserted into the scene as a controller of the cursor
// tag's stats asset (as loaded once a garden save runs), owned by this box's user, synced unless its scene is a
// garden, and its parts set up. While a couch player joins it has no owner; a cursor without an owner while the session
// holds cursors back is not made (0).
int32_t meInstConstruct([[maybe_unused]] scene::sceneControlObjInst_s* inst, const entitySceneControlPinataCursorControlParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  uint32_t owner = 0xFFFFFFFFu;
  if (ui::uiTutorialGetFrozen() == 0) {
    owner = LocalSessionKey();
    if (SessionHoldsCursor() && static_cast<int8_t>(owner) == -1) {
      return 0;
    }
  }
  app::appScene_s* const scene = params->base.__objParameters.scene;
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(params->cursorTag, aid);
  const int32_t loading = serialise::serialiseManagerGetStage() < 2 ? 0 : 1;
  scene::sceneControlObjInst_s* const control = scene::sceneControlInsertController(aid, scene, nullptr, loading);
  cursor::cursorInst_s* const cursor = reinterpret_cast<cursor::cursorInst_s*>(control);
  cursor::cursorInstSetOwnerKey(cursor, static_cast<uint8_t>(owner));
  cursor::cursorInstSetOwner(cursor, scene, owner);
  if (!IsGardenScene(scene)) {
    obj::objInst_s* const object = &control->objInstance;
    object->_netsync.properties |= 1;
    object->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(object);
  }
  cursor::cursorInstInitParts(cursor, scene);
  return 1;
}
DETIP_NATIVE(sub_823BF3A0, meInstConstruct);

}  // namespace

// meGetSize(sizeInfo): an instance (the scene controller's own) and its parameters (160 and 336 bytes on the guest).
void entitySceneControlPinataCursorControl_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<scene::sceneControlObjInst_s, entitySceneControlPinataCursorControlParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823BF2F0, entitySceneControlPinataCursorControl_meGetSize);

// entitySceneControlPinataCursorControlClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own; its tick removes it (j_sceneControlRemoveInst).
obj::objFunc_s* entitySceneControlPinataCursorControlClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = entitySceneControlPinataCursorControl_meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = SceneControlMessageSlot;
    funcs.tick = scene::sceneControlRemoveInst;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_823BF308, entitySceneControlPinataCursorControlClassFuncGet);

void entitySceneControlPinataCursorControlInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataCursorControl, entitySceneControlPinataCursorControlClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
