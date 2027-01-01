// scene_main_load_scenecontrol, native: the scene controllers a scene asks for while it loads, gathered by their params
// aid.

#include <cstring>

#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_types.h"
#include "core/native.h"

namespace detip::native::scene {

// sceneMainLoadSceneController(scene, paramsAid): paramsAid added to the controllers the scene makes (the list made on
// the first). Always 1; the list's 48 places are not checked.
int32_t sceneMainLoadSceneController(app::appScene_s* scene, const uint8_t* paramsAid) {
  if (scene->loadscenecontrol == nullptr) {
    scene->loadscenecontrol = static_cast<sceneMainLoadSceneControlWorkspace_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(sceneMainLoadSceneControlWorkspace_s))));
  }
  sceneMainLoadSceneControlWorkspace_s* list = scene->loadscenecontrol;
  uint8_t* aid = list->controllerAids[list->numControllers];
  if (aid != paramsAid) {
    std::memcpy(aid, paramsAid, kSceneAidSize);
  }
  ++list->numControllers;
  return 1;
}
DETIP_NATIVE(sub_82262658, sceneMainLoadSceneController);

}  // namespace detip::native::scene
