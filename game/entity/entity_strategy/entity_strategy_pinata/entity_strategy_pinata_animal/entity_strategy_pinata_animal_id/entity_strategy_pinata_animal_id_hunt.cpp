// entity_strategy_pinata_animal_id_hunt, native: the Hunt strategy: a predator hunts its prey. HumanRocket's Release
// and the ExitInterrupted most strategies share sit here too, as in stage 1.

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kSubStateBegin = 23;
constexpr uint32_t kStrategyIdHunted = 1141;  // what hunter and prey both run while the hunt's controller drives them
constexpr int32_t kSourceSearchAnimals = 2;   // the food source search's source type
constexpr int32_t kRegionGarden = 3;
constexpr int32_t kTagMaturityHunter = 29;    // a tag that hunts only once mature (maturity 2)
constexpr uint32_t kMaturityGrown = 2;
constexpr float kSickHealth = 1.0f;           // 0x8215C734

// The messages that take an avatar away: 159 (the avatar at +8), 160, 316 and 317 (at +4), and 322, a food source
// eaten (at +4).
struct MsgAvatarAt8 {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> replaced;
  Ptr<avatar::avatarInst_s> avatar;
};

struct MsgFoodSourceEaten {
  obj::objMsg_s header;
  Ptr<scene::scenePinataFoodSource_s> source;
};

int32_t IsAvailableForInteraction(avatar::avatarInst_s* avatar) {
  return support::supportPinataMsg_Send_IsAvailableForInteraction(avatar);
}

// The strategy runs the hunted strategy: through the strategy id setter while its actor is in a scene, else stored as
// its initial strategy.
void SetHunted(entityStrategyPinataAnimalInst_s* strategy) {
  if (static_cast<app::appScene_s*>(Actor(strategy)->scene) != nullptr) {
    actor::actorStrategyInstSetStrategyId(&strategy->_strategy, kStrategyIdHunted);
  } else {
    strategy->_strategy.initialStrategyId = kStrategyIdHunted;
  }
}

// The prey's body is busy (an animal's wildcard flag; guest body +2936).
bool PreyBusy(avatar::avatarInst_s* prey) {
  return AnimalBody(prey)->isWildcard != 0;
}

}  // namespace

static scene::scenePinataFoodSource_s* meFindSomethingToHunt(entityStrategyPinataAnimalInst_s* strategy);

// entityStrategyPinataAnimalIdHumanRocketRelease(strategy): the animal available for interaction again.
void entityStrategyPinataAnimalIdHumanRocketRelease(entityStrategyPinataAnimalInst_s* strategy) {
  support::supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(Actor(strategy), 0);
}
DETIP_NATIVE(sub_8246BE10, entityStrategyPinataAnimalIdHumanRocketRelease);

// entityStrategyPinataAnimalIdHuntInit(strategy): the eat's mode cleared; the hunt begins (sub state 23).
void entityStrategyPinataAnimalIdHuntInit(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_eat.mode = 0;
  strategy->subState = kSubStateBegin;
}
DETIP_NATIVE(sub_8246C080, entityStrategyPinataAnimalIdHuntInit);

// entityStrategyPinataAnimalIdHuntRelease(strategy): the sub state cleared and the hunt tidied up.
void entityStrategyPinataAnimalIdHuntRelease(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->subState = 0;
  entityStrategyPinataAnimalIdHunt_meTidyUp(strategy);
}
DETIP_NATIVE(sub_8246C098, entityStrategyPinataAnimalIdHuntRelease);

// meBeginHunt(strategy): 1 when the prey (usable, available for interaction) gets a hunt controller, which both hunter
// and prey then run under strategy 1141; 0 otherwise.
static int32_t meBeginHunt(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* source = strategy->_hunt.preyAnimalFoodSource;
  if (source == nullptr) {
    return 0;
  }
  if ((source->flags & scene::kFoodSourceExists) == 0 || !FoodSourceUsable(source)) {
    return 0;
  }
  avatar::avatarInst_s* prey = source->avatar;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (prey == nullptr || IsAvailableForInteraction(prey) == 0) {
    return 0;
  }
  entityStrategyPinataAnimalInst_s* preyStrategy = ActorStrategy(prey);
  avatar::avatarInst_s* controller = support::supportPinataHuntCreateController(actor, prey);
  if (controller == nullptr) {
    return 0;
  }
  entityStrategyPinataAnimalControllerSet(strategy, controller);
  entityStrategyPinataAnimalControllerSet(preyStrategy, controller);
  SetHunted(strategy);
  SetHunted(preyStrategy);
  return 1;
}
DETIP_NATIVE(sub_8246C4A0, meBeginHunt);

// entityStrategyPinataAnimalIdHuntTick(strategy): a hunt that cannot begin is tidied up and the animal does something
// else.
void entityStrategyPinataAnimalIdHuntTick(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->subState != kSubStateBegin) {
    return;
  }
  if (meBeginHunt(strategy) != 0) {
    return;
  }
  entityStrategyPinataAnimalIdHunt_meTidyUp(strategy);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8246C0A8, entityStrategyPinataAnimalIdHuntTick);

// entityStrategyPinataAnimalIdHunt_meYoinkAvatar(strategy, avatar): when the prey (a food source that exists and is
// valid) is avatar, which was taken away, the hunt is tidied up and the animal does something else.
void entityStrategyPinataAnimalIdHunt_meYoinkAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  scene::scenePinataFoodSource_s* prey = strategy->_hunt.preyAnimalFoodSource;
  if (prey == nullptr) {
    return;
  }
  const uint32_t flags = prey->flags;
  if ((flags & scene::kFoodSourceExists) == 0 || (flags & scene::kFoodSourceValid) == 0 || static_cast<avatar::avatarInst_s*>(prey->avatar) != avatar) {
    return;
  }
  entityStrategyPinataAnimalIdHunt_meTidyUp(strategy);
  DoSomething(strategy);
}
DETIP_NATIVE(sub_8246C100, entityStrategyPinataAnimalIdHunt_meYoinkAvatar);

// entityStrategyPinataAnimalIdHuntMessage(strategy, msg): an avatar going away (159 with it at +8; 160, 316, 317) or
// the prey's food source eaten (322) may take the prey away.
void entityStrategyPinataAnimalIdHuntMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  switch (msg->id) {
    case 159:
      entityStrategyPinataAnimalIdHunt_meYoinkAvatar(strategy, reinterpret_cast<MsgAvatarAt8*>(msg)->avatar);
      return;
    case 160:
    case 316:
    case 317:
      entityStrategyPinataAnimalIdHunt_meYoinkAvatar(strategy, MsgAvatar(msg));
      return;
    case 322: {
      scene::scenePinataFoodSource_s* source = reinterpret_cast<MsgFoodSourceEaten*>(msg)->source;
      if (source == strategy->_hunt.preyAnimalFoodSource) {
        entityStrategyPinataAnimalIdHunt_meYoinkAvatar(strategy, source->avatar);
      }
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8246C170, entityStrategyPinataAnimalIdHuntMessage);

// entityStrategyPinataAnimalIdStandAndEnd(strategy) (name proposed; the ExitInterrupted of BecomeResident,
// BeingDirectedTo, Cheered, Disappointed, Evolve, FlirtAlone, Gather, Groom, Hover, Hunt, LeaveHome, Nap,
// ProduceReady and Rest): the animal stands quickly; the strategy ends (sub state 48).
void entityStrategyPinataAnimalIdStandAndEnd(entityStrategyPinataAnimalInst_s* strategy) {
  support::supportPinataActorStrategyStandQuick(strategy);
  strategy->subState = kSubStateInterrupted;
}
DETIP_NATIVE(sub_8246C468, entityStrategyPinataAnimalIdStandAndEnd);

// entityStrategyPinataAnimalIdHuntCanDo(strategy): 1 for a hunter (its juice's hunt flag) available for interaction,
// unless the script says nothing happens.
float entityStrategyPinataAnimalIdHuntCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  float result = 0.0f;
  if (IsAvailableForInteraction(actor) != 0 && (JuiceFlags(actor) & kJuiceHunts) != 0 && support::supportPinataScriptGetNothingHappens() == 0) {
    result = 1.0f;
  }
  return result;
}
DETIP_NATIVE(sub_8246BE20, entityStrategyPinataAnimalIdHuntCanDo);

// meFoodSourceHuntable(source): its avatar is available for interaction, its sickness not prevented by the tutorial,
// and something can chase it (its strategy's actor's mind's trapped test is on).
static int32_t meFoodSourceHuntable(scene::scenePinataFoodSource_s* source) {
  avatar::avatarInst_s* prey = source->avatar;
  entityMindPinataAnimalInst_s* mind = AnimalMind(ActorStrategy(prey));
  if (IsAvailableForInteraction(prey) == 0) {
    return 0;
  }
  if (support::supportPinataScriptTutorialPreventsSickness(prey->_pinata.tag, prey->scene) != 0) {
    return 0;
  }
  return mind->_trapped.enabledRefCount > 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8246C988, meFoodSourceHuntable);

// entityStrategyPinataAnimalIdHuntIntendToDo(strategy): 1 when the animal has prey: the offered food source when it is
// huntable, free, of the hunter's diet (a tag 29 hunter only when mature), claimed here; else the closest prey found.
// Nothing in the just for fun mode while the body's +1053 flag is clear.
float entityStrategyPinataAnimalIdHuntIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* food = strategy->_selectorTryToDoTargets.foodSource;
  strategy->_selectorTryToDoTargets.foodSource = nullptr;
  if (player::playerWorkspaceGetJustForFun() != 0 && ActorBodyFlags(Actor(strategy))[kFlagResident] == 0) {
    return 0.0f;
  }
  if (food == nullptr) {
    return meFindSomethingToHunt(strategy) != nullptr ? 1.0f : 0.0f;
  }
  if (meFoodSourceHuntable(food) == 0) {
    return 0.0f;
  }
  avatar::avatarInst_s* actor = Actor(strategy);
  const requirements::reqAnimal_Structure_s* diet = Diet(actor);
  if (actor->_pinata.tag == kTagMaturityHunter && support::supportPinataObjGetMaturity(actor) != kMaturityGrown) {
    return 0.0f;
  }
  FoodSourceAddReference(food);
  strategy->_hunt.preyAnimalFoodSource = food;
  const uint32_t data = static_cast<uint32_t>(strategy->_now.when);
  if (FoodSourceUsable(food) && static_cast<avatar::avatarInst_s*>(food->claimedBy) == nullptr && diet != nullptr && requirements::requirementsMet(JuiceOf(actor)->garden, diet, food->avatar, data, actor, nullptr) != 0) {
    ClaimFood(food, actor);
    return 1.0f;
  }
  scene::scenePinataFoodSourceCloseRef(food);
  strategy->_hunt.preyAnimalFoodSource = nullptr;
  return 0.0f;
}
DETIP_NATIVE(sub_8246BEA0, entityStrategyPinataAnimalIdHuntIntendToDo);

// entityStrategyPinataAnimalIdHunt_meIsAvailable(source, data): a food source search's filter: a type 0 animal
// available for interaction, in the garden, not busy, that can be hunted (its juice's hunt flag) and whose sickness the
// tutorial does not prevent.
int32_t entityStrategyPinataAnimalIdHunt_meIsAvailable(scene::scenePinataFoodSource_s* source, void* data) {
  avatar::avatarInst_s* prey = source->avatar;
  if (prey->_pinata.tagClass != kTagClassAnimal || IsAvailableForInteraction(prey) == 0) {
    return 0;
  }
  if (support::supportPinataAvatarGetGardenRegionAtPosition(prey) != kRegionGarden) {
    return 0;
  }
  if (prey->_pinata.tagClass == kTagClassAnimal && PreyBusy(prey)) {
    return 0;
  }
  if ((JuiceFlags(prey) & kJuiceHunts) == 0) {
    return 0;
  }
  return support::supportPinataScriptTutorialPreventsSickness(prey->_pinata.tag, prey->scene) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8246C8D8, entityStrategyPinataAnimalIdHunt_meIsAvailable);

// meIsAvailableOnlySick(source, data): an available prey (meIsAvailable) whose health is exactly 1.0 and which, as type
// 0, is not busy.
static int32_t meIsAvailableOnlySick(scene::scenePinataFoodSource_s* source, void* data) {
  avatar::avatarInst_s* prey = source->avatar;
  if (entityStrategyPinataAnimalIdHunt_meIsAvailable(source, data) == 0) {
    return 0;
  }
  if (!(JuiceOf(prey)->health == kSickHealth)) {
    return 0;
  }
  if (prey->_pinata.tagClass != kTagClassAnimal) {
    return 1;
  }
  return PreyBusy(prey) ? 0 : 1;
}
DETIP_NATIVE(sub_8246C850, meIsAvailableOnlySick);

// meFindSomethingToHunt(strategy): the closest animal of the hunter's diet, a sick one first, claimed and held with a
// reference as the prey; null for none.
static scene::scenePinataFoodSource_s* meFindSomethingToHunt(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const requirements::reqAnimal_Structure_s* diet = Diet(actor);
  if (diet == nullptr) {
    return nullptr;
  }
  float distance;
  scene::scenePinataFoodSource_s* found = scene::scenePinataFoodSourceSearchFindClosestCustom(actor, nullptr, &distance, 0.0f, diet, static_cast<uint32_t>(strategy->_next.when), kSourceSearchAnimals, nullptr, 1, meIsAvailableOnlySick, actor);
  if (found == nullptr) {
    found = scene::scenePinataFoodSourceSearchFindClosestCustom(actor, nullptr, &distance, 0.0f, diet, static_cast<uint32_t>(strategy->_next.when), kSourceSearchAnimals, nullptr, 1, entityStrategyPinataAnimalIdHunt_meIsAvailable, actor);
    if (found == nullptr) {
      return nullptr;
    }
  }
  if (meFoodSourceHuntable(found) == 0) {
    return nullptr;
  }
  const uint32_t data = static_cast<uint32_t>(strategy->_next.when);
  if (!FoodSourceUsable(found) || static_cast<avatar::avatarInst_s*>(found->claimedBy) != nullptr) {
    return nullptr;
  }
  if (requirements::requirementsMet(JuiceOf(actor)->garden, diet, found->avatar, data, actor, nullptr) == 0) {
    return nullptr;
  }
  ClaimFood(found, actor);
  FoodSourceAddReference(found);
  strategy->_hunt.preyAnimalFoodSource = found;
  return found;
}
DETIP_NATIVE(sub_8246C5A8, meFindSomethingToHunt);

// entityStrategyPinataAnimalIdHunt_meTidyUp(strategy): a prey this hunter claimed is let go (unmarked, its eater
// cleared, told by 286); the prey's reference is closed. Retail quirk: the prey slot keeps CloseRef's result, always 0.
void entityStrategyPinataAnimalIdHunt_meTidyUp(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* source = strategy->_hunt.preyAnimalFoodSource;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (source == nullptr) {
    return;
  }
  if (static_cast<avatar::avatarInst_s*>(source->claimedBy) == actor && FoodSourceUsable(source)) {
    ClaimFood(source, nullptr);
  }
  scene::scenePinataFoodSourceCloseRef(strategy->_hunt.preyAnimalFoodSource);
  strategy->_hunt.preyAnimalFoodSource = nullptr;
}
DETIP_NATIVE(sub_8246C798, entityStrategyPinataAnimalIdHunt_meTidyUp);

}  // namespace detip::native::entity
