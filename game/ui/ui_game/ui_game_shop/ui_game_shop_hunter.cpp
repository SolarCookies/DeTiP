// ui_game_shop_hunter, native: the hunter's shop service (stage 1 game/ui/ui_game/ui_game_shop/ui_game_shop_hunter.cpp):
// the animal he fetched (kept by the garden's hunter controller) and his price.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunter_types.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/ui/ui_game/ui_game_shop.h"

namespace detip::native::ui {

namespace {

using entity::scenecontrol::entitySceneControlPinataHunterInst_s;

constexpr int32_t kSceneIdGarden = 1;  // the garden's unit on the app's scene stack
constexpr uint32_t kObjDefHunter = 129;

// What he gives when he has fetched nothing: the null tag and state 2.
constexpr int32_t kNoAnimal = 1;
constexpr uint32_t kNoAnimalService = 2;

// The garden scene's hunter controller.
//
// Retail quirk: without the garden on the stack the original looks in the controllers of scene 0 (guest address 236),
// and without a controller reads and writes its fields at low guest addresses; natively there is no hunter then.
entitySceneControlPinataHunterInst_s* HunterController() {
  app::appScene_s* scene = nullptr;
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id == kSceneIdGarden) {
      scene = unit.scene;
      break;
    }
  }
  if (scene == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<entitySceneControlPinataHunterInst_s*>(scene::sceneControlFindControllerFromObjDefId(&scene->control, kObjDefHunter));
}

}  // namespace

// uiGameShopHunterClearFetchedAnimal(): the hunter forgets the animal he fetched.
void uiGameShopHunterClearFetchedAnimal() {
  entitySceneControlPinataHunterInst_s* const hunter = HunterController();
  if (hunter != nullptr) {
    hunter->fetchedAnimal = 0;
  }
}
DETIP_NATIVE(sub_825B0DB0, uiGameShopHunterClearFetchedAnimal);

// uiGameShopHunterGetCost(service, tag): the service's price for the tag's animal at its level (at most 10); its stats
// are opened and closed again (the close inlined: the unit's use count down by one).
//
// Retail quirk: a tag without stats reads its level from guest address 668 and lowers the word at guest address 8;
// natively its level is 0 then.
int32_t uiGameShopHunterGetCost(uint32_t service, int32_t tag) {
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  // The animal's level: the low half of its stats' game level word.
  const stats::statsCommon_s* const stats = unit != nullptr ? unit->common.get() : nullptr;
  int32_t level = stats != nullptr ? static_cast<int32_t>(static_cast<uint32_t>(stats->gameLevel) & 0xFFFFu) : 0;
  if (unit != nullptr) {
    --unit->refCount;
  }
  level = std::min(kShopMaxLevel, level);
  return uiGameShopHunterGetParams()->services[service].levels[level].price;
}
DETIP_NATIVE(sub_825B0E18, uiGameShopHunterGetCost);

// uiGameShopHunterHasFetchedAnimal(): whether the hunter fetched an animal (his fetched word, 0 for none).
int32_t uiGameShopHunterHasFetchedAnimal() {
  const entitySceneControlPinataHunterInst_s* const hunter = HunterController();
  return hunter != nullptr ? static_cast<int32_t>(hunter->fetchedAnimal) : 0;
}
DETIP_NATIVE(sub_825B0F48, uiGameShopHunterHasFetchedAnimal);

// uiGameShopHunterGetFetchedAnimal(animal, service): the animal the hunter fetched (its tag and the service it was
// hunted for), or tag 1 and service 2 when he has none. Returns whether the tag is a real one (not 1).
int32_t uiGameShopHunterGetFetchedAnimal(int32_t* animal, uint32_t* service) {
  const entitySceneControlPinataHunterInst_s* const hunter = HunterController();
  if (hunter != nullptr && hunter->fetchedAnimal != 0) {
    *animal = hunter->animal;
    *service = hunter->service;
  } else {
    *animal = kNoAnimal;
    *service = kNoAnimalService;
  }
  return *animal != kNoAnimal ? 1 : 0;
}
DETIP_NATIVE(sub_825B0EA0, uiGameShopHunterGetFetchedAnimal);

}  // namespace detip::native::ui
