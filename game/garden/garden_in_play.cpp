// garden_in_play, native only. See garden_in_play.h.

#include "game/garden/garden_in_play.h"

#include "game/app/app_scene_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"

namespace detip::native::garden {

app::appScene_s* gardenMainGetSceneInPlay() {
  app::appScene_s* const scene = gardenMainGetTopMostGardenScene();
  if (scene == nullptr || support::supportSceneIsThisTheMainGardenScene(scene) == 0 || scene->mode != app::kSceneModePlay) {
    return nullptr;
  }
  const gardenMain_s* const garden = gardenMainGetGarden();
  return garden != nullptr && gardenMainGetLabels(garden) != nullptr ? scene : nullptr;
}

}  // namespace detip::native::garden
