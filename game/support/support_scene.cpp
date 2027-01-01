// support_scene, native: which kind of scene a scene is, by its unit on the app's scene stack: the front end's garden,
// the main garden, a sub garden, or any of them.

#include <cstdint>

#include "core/native.h"
#include "game/app/app_trap_areas.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/support/support_core_support.h"

namespace detip::native::support {

namespace {

constexpr int32_t kSceneIdGarden = 1;  // the main garden's appSceneId_e

// The scene type of the unit holding the scene, or 0 with found cleared when the scene is not on the stack.
int32_t UnitTypeOf(const app::appScene_s* scene, bool& found) {
  const uint32_t unit = core::SceneUnitOf(scene);
  found = unit != app::kAppSceneUnits;
  return found ? app::appSceneWorkspaceGetUnitType(unit) : 0;
}

}  // namespace

// supportSceneIsThisAGardenScene(scene): whether the scene is the front end's garden, the main garden or a sub garden.
int32_t supportSceneIsThisAGardenScene(const app::appScene_s* scene) {
  if (supportSceneIsThisTheFrontEndGardenScene(scene) != 0) {
    return 1;
  }
  if (supportSceneIsThisTheMainGardenScene(scene) != 0) {
    return 1;
  }
  return supportSceneIsThisASubGardenScene(scene) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8228CFD8, supportSceneIsThisAGardenScene);

// supportSceneIsThisTheFrontEndGardenScene(scene): whether the scene is the garden scene while the front end runs it
// (the word at 0x83DC25EC set).
int32_t supportSceneIsThisTheFrontEndGardenScene(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return 0;
  }
  bool found = false;
  if (UnitTypeOf(scene, found) != kSceneIdGarden || !found) {
    return 0;
  }
  return ui::uiTutorialGetFrozen() != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8228D030, supportSceneIsThisTheFrontEndGardenScene);

// supportSceneIsThisTheMainGardenScene(scene): whether the scene is the garden scene outside the front end.
int32_t supportSceneIsThisTheMainGardenScene(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return 0;
  }
  bool found = false;
  if (UnitTypeOf(scene, found) != kSceneIdGarden || !found) {
    return 0;
  }
  return ui::uiTutorialGetFrozen() == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8228D090, supportSceneIsThisTheMainGardenScene);

// supportSceneIsThisASubGardenScene(scene): whether the scene is one of the two sub garden scenes (ids 33 and 34), or
// natively one a mod added.
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return 0;
  }
  bool found = false;
  const int32_t id = UnitTypeOf(scene, found);
  if (!found) {
    return 0;
  }
  return app::IsTrapArea(id) ? 1 : 0;
}
DETIP_NATIVE(sub_8228D0F0, supportSceneIsThisASubGardenScene);

}  // namespace detip::native::support
