#include "game/app/app_trap_areas.h"

#include <vector>

#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"

namespace detip::native::app {

namespace {

std::vector<int32_t> gLikes;  // by id, from kFirstModTrapArea

}  // namespace

void AddTrapAreas(std::span<const int32_t> likes) {
  gLikes.assign(likes.begin(), likes.end());
}

bool IsModTrapArea(int32_t sceneId) {
  return sceneId >= kFirstModTrapArea && sceneId - kFirstModTrapArea < static_cast<int32_t>(gLikes.size());
}

bool IsTrapArea(int32_t sceneId) {
  return sceneId == kAppSceneIdPinarctic || sceneId == kAppSceneIdDessertDesert || IsModTrapArea(sceneId);
}

int32_t TrapAreaLike(int32_t sceneId) {
  return IsModTrapArea(sceneId) ? gLikes[static_cast<size_t>(sceneId - kFirstModTrapArea)] : sceneId;
}

int32_t OpenTrapArea(int32_t gameArea) {
  for (const appSceneUnit_s& unit : appSceneGetWorkspace()->scenes) {
    if (unit.scene != nullptr && IsModTrapArea(unit.id) && TrapAreaLike(unit.id) == gameArea) {
      return unit.id;
    }
  }
  return gameArea;
}

}  // namespace detip::native::app
