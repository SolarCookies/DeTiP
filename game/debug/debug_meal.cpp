// debug meal, native only (debug_meal.h).

#include "game/debug/debug_meal.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <vector>

#include "core/number_text.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/bif/bif_pending.h"
#include "game/debug/debug_number.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fruit/entity_avatar_pinata_fruit.h"
#include "game/entity/entity_strategy/entity_strategy_decl_interrupt.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/garden/garden.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_msg.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

constexpr int32_t kStrategyIdGetFood = 1105;
constexpr uint32_t kClassFruit = 17;
constexpr int32_t kFed = 1;      // a strategy's `when` for what the player asked for
constexpr float kBeside = 10.0f;  // how far from the animal the food is put down: one that stands on its food often gives up on it

struct Meal {
  double second = 0.0;
  int32_t animal = 0;
  int32_t food = 0;
  avatar::avatarInst_s* served = nullptr;  // the food once it is put down
};

struct Schedule {
  std::vector<Meal> meals;                 // still to be eaten
  std::vector<avatar::avatarInst_s*> fed;  // the animals that went for one, once for each
  platform::Ticks start = 0;               // the game clock as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

bool ReadEntry(std::string_view entry, Meal& meal) {
  const size_t first = entry.find(':');
  const size_t second = first != std::string_view::npos ? entry.find(':', first + 1) : std::string_view::npos;
  return second != std::string_view::npos && ReadNumber(entry.substr(0, first), meal.second) && ReadNumber(entry.substr(first + 1, second - first - 1), meal.animal) && ReadNumber(entry.substr(second + 1), meal.food);
}

// The first avatar of the scene that passes, null for none.
template <typename Passes>
avatar::avatarInst_s* FindAvatar(app::appScene_s* scene, Passes passes) {
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->deleteListNode.prevPtr == nullptr && passes(avatar)) {
      return avatar;
    }
  }
  return nullptr;
}

bool IsGrownResident(avatar::avatarInst_s* avatar) {
  return avatar->_pinata.tagClass == 0 && avatar->_pinata.isMature != 0 && support::pinata_animal::BodyFlag(support::pinata_animal::Body(avatar), pinataactor::kFlagResident) != 0;
}

// The animal a meal is for: the first of those that had the fewest of the list yet. Null for none.
avatar::avatarInst_s* AnimalFor(app::appScene_s* scene, const Meal& meal, const std::vector<avatar::avatarInst_s*>& fed) {
  avatar::avatarInst_s* hungriest = nullptr;
  FindAvatar(scene, [&](avatar::avatarInst_s* avatar) {
    if (avatar->_pinata.tag == meal.animal && IsGrownResident(avatar) && (hungriest == nullptr || std::ranges::count(fed, avatar) < std::ranges::count(fed, hungriest))) {
      hungriest = avatar;
    }
    return false;
  });
  return hungriest;
}

// Serves the meal, and asks the animal to eat it. Whether the meal is over: the animal went for it, or it cannot be served.
bool Serve(app::appScene_s* scene, Meal& meal, std::vector<avatar::avatarInst_s*>& fed) {
  avatar::avatarInst_s* const animal = AnimalFor(scene, meal, fed);
  if (animal == nullptr) {
    return false;
  }
  if (meal.served == nullptr) {
    ml::mlVec position{};
    avatar::avatarPosGet(animal, &position);
    position.x += kBeside;
    const ml::mlRot_s upright{};
    meal.served = spawn::spawn_supportPinataCreateGeneral(scene, &position, &upright, 1.0f, meal.food, 1.0f, 0u);
    // A fruit is food only once it lies ripe on the ground, as what a crate or a tree drops does.
    if (meal.served != nullptr && meal.served->_pinata.tagClass == kClassFruit) {
      entity::entityAvatarPinataFruit_meRestOnFloor(meal.served, nullptr, 0, 1, scene);
    }
    platform::LogInfo("debug: --meal: {} {} before a {}", support::supportPinataTagName(meal.food), meal.served != nullptr ? "is put down" : "cannot be made", support::supportPinataTagName(meal.animal));
    return meal.served == nullptr;
  }
  avatar::avatarInst_s* const food = FindAvatar(scene, [&](const avatar::avatarInst_s* avatar) { return avatar == meal.served; });
  if (food == nullptr) {
    platform::LogInfo("debug: --meal: the food is gone before the {} went for it", support::supportPinataTagName(meal.animal));
    return true;
  }
  // Fed, as at the end of a walk the player sent it on: some food it eats only so.
  entity::entityStrategyPinataAnimalInst_s* const strategy = entity::strategy::ActorStrategy(animal);
  const auto unfed = strategy->_now.when;
  strategy->_now.when = kFed;
  if (entity::meEndOfPathEatTarget(strategy, animal, food, kStrategyIdGetFood) == 0) {
    strategy->_now.when = unfed;
    return false;
  }
  fed.push_back(animal);
  platform::LogInfo("debug: --meal: the {} goes for it", support::supportPinataTagName(meal.animal));
  return true;
}

}  // namespace

bool debugMealConfigure(std::string_view list) {
  std::vector<Meal> read;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Meal meal;
    if (!ReadEntry(list.substr(at, end - at), meal)) {
      return false;
    }
    read.push_back(meal);
    at = end + 1;
  }
  Wanted() = {.meals = std::move(read), .fed = {}, .start = platform::GameNow()};
  return true;
}

void debugMealTick() {
  Schedule& wanted = Wanted();
  if (wanted.meals.empty()) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --romance's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  std::erase_if(wanted.meals, [&wanted, scene, elapsed](Meal& meal) { return elapsed >= static_cast<platform::Ticks>(meal.second * static_cast<double>(platform::kTicksPerSecond)) && Serve(scene, meal, wanted.fed); });
}

}  // namespace detip::native::debug
