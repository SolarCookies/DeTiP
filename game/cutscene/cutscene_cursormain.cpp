// cutscene_cursormain, native: the scene's cursor workspace (stage 1 game/cutscene/cutscene_inst.cpp).

#include "game/cutscene/cutscene_cursormain.h"

#include "core/native.h"
#include "game/scene/scene_types.h"

namespace detip::native::cursor {

// cursorMainGetWorkspace(scene): the scene's cursors (the pinata workspace's ui game block, +0x8E8), null without a
// scene.
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene) {
  if (scene == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<cursorMain_s*>(&scene->game->cursorTargets);
}
DETIP_NATIVE(sub_821F6840, cursorMainGetWorkspace);

cursorMain_s* appSceneGetCursorMain(const app::appScene_s* scene) {
  return cursorMainGetWorkspace(const_cast<app::appScene_s*>(scene));
}

cursorMain_s* sceneGetCursorMain(app::appScene_s* scene) {
  return cursorMainGetWorkspace(scene);
}

// The cursor shown, null without a scene or its pinata workspace (as the garden's shops test it).
cursorInst_s* sceneGetCursor(const app::appScene_s* scene) {
  if (scene == nullptr || scene->game == nullptr) {
    return nullptr;
  }
  return scene->game->cursorTargets.cursorShown;
}

}  // namespace detip::native::cursor
