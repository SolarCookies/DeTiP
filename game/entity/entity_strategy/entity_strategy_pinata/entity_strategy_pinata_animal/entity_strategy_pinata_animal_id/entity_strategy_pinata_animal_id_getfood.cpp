// entity_strategy_pinata_animal_id_getfood, native: the GetFood strategy: a hungry animal goes for food. The eat itself
// is the Eat sub strategy's (entity_strategy_pinata_animal_eat.cpp); GetFood picks the food and runs the eat (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_getfood.cpp).

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id04.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategyIdGetFood = 1105;

// The modes (the strategy's sub state).
constexpr int32_t kModeEnd = 40;
constexpr int32_t kModeDone = 43;
constexpr int32_t kModeEating = 46;
constexpr int32_t kModeExit = 48;
constexpr int32_t kModeStart = 135;
constexpr uint32_t kEatModeBegin = 2;

constexpr int32_t kPathsFailing = 1;  // the strategy's _next.when while the animal's paths keep failing
constexpr uint32_t kHasFlagsEat = 0x4;
constexpr uint32_t kBodyEatsAnywhere = 1079;
constexpr float kBlockTime = 0.5f;    // 0x820CC70C

// A food source's flags: the type in the top four bits, 0x40000 in the partition, 0x400000 held, 0x200000 edible, a
// reference count in bits 23 to 27.
constexpr uint32_t kSourceTypeMask = 0xF0000000;
constexpr uint32_t kSourceTypeAnimal = 0x20000000;
constexpr uint32_t kSourceInPartition = 0x00040000;
constexpr uint32_t kSourceHeld = 0x00400000;
constexpr uint32_t kSourceEdible = 0x00200000;
constexpr uint32_t kSourceUsable = kSourceInPartition | kSourceHeld | kSourceEdible;
constexpr uint32_t kSourceRefMask = 0x0F800000;
constexpr uint32_t kSourceRefOne = 0x00800000;

// Avatars by tag class: life sweets (21) and sweets (35) are eaten wherever they are; a sweet is not eaten while it is
// hidden from the ai (its timer above 0) except by tag 63.
constexpr uint32_t kClassLifeSweet = 21;
constexpr uint32_t kClassSweet = 35;
constexpr int32_t kTagEatsHiddenSweets = 63;

// Whether a sweet is still hidden from the ai.
bool SweetHidden(const avatar::avatarInst_s* sweet) {
  return SweetOf(sweet)->sweet.hiddenFromAiTimer > 0.0f;
}

// The tags whose own Eat requirement holds before they are grown.
constexpr int32_t kTagOwnDietA = 32;
constexpr int32_t kTagOwnDietB = 29;
constexpr uint32_t kRequirementEat = 2;  // the Eat requirement of the tag's requirements unit (+8)

// A source with a reference to it taken (the count in bits 23 to 27 raised by one).
void AddReference(scene::scenePinataFoodSource_s* source) {
  const uint32_t bits = source->flags;
  source->flags = (bits & ~kSourceRefMask) | (((bits & 0xFF800000u) + kSourceRefOne) & kSourceRefMask);
}

// meEatSomething(strategy, actor, food): the food source the animal eats by its diet (its own for a grown animal or
// tags 32 and 29, else the default one): the offered food when the diet accepts its avatar, else the closest valid one;
// null without a diet, a source, or when the source's valid test answers nonzero.
scene::scenePinataFoodSource_s* meEatSomething(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, scene::scenePinataFoodSource_s* food) {
  pinatajuice::pinatajuiceInst_s* juice = Juice(actor);
  const requirements::requirementsManagerUnit_s* unit = juice->requirementsUnit;
  bool own = static_cast<avatar::avatarInst_s*>(juice->avatar)->_pinata.isMature != 0;
  if (!own && unit != nullptr) {
    own = unit->tag == kTagOwnDietA || unit->tag == kTagOwnDietB;
  }
  const requirements::reqAnimal_Structure_s* diet;
  if (own) {
    diet = unit != nullptr ? static_cast<const requirements::reqAnimal_Structure_s*>(unit->requirements[kRequirementEat]) : nullptr;
  } else {
    diet = requirements::requirementsGetWorkspace()->defaultRequirement;
  }
  if (diet == nullptr) {
    return nullptr;
  }
  const uint32_t pathMode = static_cast<uint32_t>(strategy->_next.when);
  scene::scenePinataFoodSource_s* source = food;
  if (food == nullptr) {
    float distance = 0.0f;
    source = scene::scenePinataFoodSourceSearchFindClosestCustom(actor, nullptr, &distance, 0.0f, diet, pathMode, -1, nullptr, 1, entityStrategyPinataAnimalIdGetFood_meIsFoodSourceValid, actor);
  } else if (requirements::requirementsMet(juice->garden, diet, food->avatar, pathMode, actor, nullptr) == 0) {
    return nullptr;
  }
  if (source == nullptr) {
    return nullptr;
  }
  return scene::scenePinataFoodSourceGetValid(source) != 0 ? nullptr : source;
}
DETIP_NATIVE(sub_8245DB90, meEatSomething);

}  // namespace

// entityStrategyPinataAnimalIdGetFoodCanDo(strategy): 1 for an animal that eats (its kind's flag 0x4), else 0.
float entityStrategyPinataAnimalIdGetFoodCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return (JuiceOf(Actor(strategy))->runtime.hasFlagsTo & kHasFlagsEat) != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8245D840, entityStrategyPinataAnimalIdGetFoodCanDo);

// entityStrategyPinataAnimalIdGetFoodIntendToDo(strategy): 1 when the animal has something to eat (the offered food or
// the closest of its diet): an animal whose paths keep failing only eats offered food, a sweet hidden from the ai is
// not eaten, and unless its body's +1079 is set it only eats classes 21 and 35. The source is kept with a reference.
float entityStrategyPinataAnimalIdGetFoodIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* food = strategy->_selectorTryToDoTargets.foodSource;
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->_selectorTryToDoTargets.foodSource = nullptr;
  const bool offered = food != nullptr && strategy->_next.when == kPathsFailing;
  if (!offered && support::supportPinataAStarHasPathingFailedLots(Actor(strategy)) != 0) {
    return 0.0f;
  }
  if (food != nullptr && strategy->_next.when != kPathsFailing) {
    const avatar::avatarInst_s* avatar = food->avatar;
    if (avatar->_pinata.tagClass == kClassSweet && SweetHidden(avatar)) {
      return 0.0f;
    }
  }
  scene::scenePinataFoodSource_s* source = meEatSomething(strategy, actor, food);
  if (source == nullptr) {
    return 0.0f;
  }
  if (BodyFlagAt(ActorBody(actor), kBodyEatsAnywhere) == 0) {
    const uint32_t type = static_cast<avatar::avatarInst_s*>(source->avatar)->_pinata.tagClass;
    if (type != kClassLifeSweet && type != kClassSweet) {
      return 0.0f;
    }
  }
  strategy->_eat.intendedFoodSource = source;
  AddReference(source);
  strategy->_eat.hasOpenedIntendedFoodSourceRef = 1;
  return 1.0f;
}
DETIP_NATIVE(sub_8245D870, entityStrategyPinataAnimalIdGetFoodIntendToDo);

// entityStrategyPinataAnimalIdGetFood_meSetMode(strategy, mode): mode 135 begins the eat (mode 46), or when it cannot
// the food is let go and GetFood blocked for half a second (mode 43).
void entityStrategyPinataAnimalIdGetFood_meSetMode(entityStrategyPinataAnimalInst_s* strategy, uint32_t mode) {
  strategy->subState = static_cast<int32_t>(mode);
  if (static_cast<int32_t>(mode) != kModeStart) {
    return;
  }
  actor::actorMindGoalListClear(Mind(strategy));
  int32_t next = kModeEating;
  if (entityStrategyPinataAnimalEatBegin(strategy, kEatModeBegin) == 0) {
    entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
    BlockForTime(strategy, kStrategyIdGetFood, kBlockTime);
    next = kModeDone;
  }
  strategy->subState = next;
}
DETIP_NATIVE(sub_8245D998, entityStrategyPinataAnimalIdGetFood_meSetMode);

// entityStrategyPinataAnimalIdGetFoodExitInterrupted(strategy): the eat interrupted and its food let go; the animal
// stands quickly (goal 36) and the strategy ends (mode 48).
void entityStrategyPinataAnimalIdGetFoodExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  entityStrategyPinataAnimalEatExitInterrupted(strategy);
  if (strategy->_eat.foodSource != nullptr) {
    entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
  }
  actorMindGoalAdd(mind, actor::actorMindGoalId_GetStandingQuick);
  strategy->subState = kModeExit;
}
DETIP_NATIVE(sub_8245DA30, entityStrategyPinataAnimalIdGetFoodExitInterrupted);

// entityStrategyPinataAnimalIdGetFoodTick(strategy): the eat ticks (mode 46) until done, then mode 43 unless it was
// abandoned; once the goals of mode 43 (GetFood blocked for half a second) or 40 (the food let go) are done, or an
// abandoned eat is over, the animal picks something else.
void entityStrategyPinataAnimalIdGetFoodTick(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  switch (strategy->subState) {
    case kModeEating: {
      uint32_t reached = 0;
      uint32_t abandoned = 0;
      if (entityStrategyPinataAnimalEatTick(strategy, &reached, &abandoned) == 0) {
        return;
      }
      if (abandoned == 0) {
        strategy->subState = kModeDone;
        return;
      }
      break;
    }
    case kModeDone:
      if (!GoalListEmpty(mind)) {
        return;
      }
      BlockForTime(strategy, kStrategyIdGetFood, kBlockTime);
      break;
    case kModeEnd:
      if (!GoalListEmpty(mind)) {
        return;
      }
      if (strategy->_eat.foodSource != nullptr) {
        entityStrategyPinataAnimalEat_meCleanupFoodSource(strategy);
      }
      break;
    default:
      return;
  }
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8245DAB8, entityStrategyPinataAnimalIdGetFoodTick);

// entityStrategyPinataAnimalIdGetFood_meIsFoodSourceValid(source, actor): whether the animal may go for source: not an
// animal, in the partition, held and edible, not among the eat's recent targets (those no longer usable are dropped on
// the way), not a sweet hidden from the ai (unless the animal is tag 63), and of class 21 or 35 unless just for fun runs (the
// word at 0x83DBED80, which stage 1 calls "any food allowed", is the player workspace's just for fun flag: there any
// other class is refused).
int32_t entityStrategyPinataAnimalIdGetFood_meIsFoodSourceValid(scene::scenePinataFoodSource_s* source, void* data) {
  avatar::avatarInst_s* actor = static_cast<avatar::avatarInst_s*>(data);
  const uint32_t flags = source->flags;
  if ((flags & kSourceTypeMask) == kSourceTypeAnimal || (flags & kSourceInPartition) == 0 || (flags & kSourceHeld) == 0 || (flags & kSourceEdible) == 0) {
    return 0;
  }
  ds::dsList2_s* claims = &ActorStrategy(actor)->_eat.recentTargetsList;
  const uint32_t size = claims->blockSize;
  uint8_t* end = claims->top;
  for (uint8_t* block = claims->base; block < end; block += size) {
    scene::scenePinataFoodSource_s* claimed = reinterpret_cast<entityStrategyPinataAnimalEatRecentTargets_s*>(block)->foodSource;
    if (claimed == nullptr || (claimed->flags & kSourceUsable) != kSourceUsable) {
      ds::dsList2RemoveBlock(claims, block);
      block -= size;
      end -= size;
      continue;
    }
    if (source == claimed) {
      return 0;
    }
  }
  const avatar::avatarInst_s* avatar = source->avatar;
  if (avatar == nullptr) {
    return 1;
  }
  const uint32_t type = avatar->_pinata.tagClass;
  if (type == kClassSweet && SweetHidden(avatar) && actor->_pinata.tag != kTagEatsHiddenSweets) {
    return 0;
  }
  if (type == kClassLifeSweet || type == kClassSweet) {
    return 1;
  }
  return player::playerInstGetJustForFunFlag() != 0 ? 0 : 1;
}
DETIP_NATIVE(sub_8245DCC0, entityStrategyPinataAnimalIdGetFood_meIsFoodSourceValid);

// entityStrategyPinataAnimalIdGetFoodInit(strategy): the eat's mode cleared; the search starts (mode 135).
void entityStrategyPinataAnimalIdGetFoodInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_eat.mode = 0;
  entityStrategyPinataAnimalIdGetFood_meSetMode(strategy, kModeStart);
}
DETIP_NATIVE(sub_8245D988, entityStrategyPinataAnimalIdGetFoodInit);

}  // namespace detip::native::entity
