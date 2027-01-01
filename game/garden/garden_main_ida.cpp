// garden_main_ida, native: the garden's scene. Retail 0x824E1120, never decompiled in stage 1
// game/garden/garden_main.cpp, so converted straight from the IDB.

#include "game/garden/garden_main_ida.h"

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"

namespace detip::native::garden {

// gardenMainGetGardenScene(): the scene of the first garden scene unit on the app scene stack, or null.
app::appScene_s* gardenMainGetGardenScene() {
  for (app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id == app::kAppSceneIdGarden) {
      return unit.scene;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_824E1120, gardenMainGetGardenScene);

}  // namespace detip::native::garden
