// entity_strategy_pinata_animal_id_peststartfight, native: the pest strategy that picks a fight with a resident: a
// fight controller is spawned for the pest and its target, and both switch to the fight strategy.

#include "core/native.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/actor/actor_mind.h"
#include "game/entity/entity_strategy/entity_strategy_support_id08.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id08;

namespace {

constexpr int32_t kStrategyPestStartFight = 1169;
constexpr int32_t kStrategyFight = 1141;
constexpr int32_t kStrategyCoughUpSweet = 1066;

constexpr int32_t kStateGiveUp = 40;
constexpr int32_t kStateFindTarget = 134;

constexpr const char* kFightControllerName = "peststartfights";  // 0x82134510

// The pest start fights controller's parameters (entity_scenecontrol, class 156): a controller's, then the two
// fighters (+208 the pest, +212 its target). Its scene is the object parameters' (+140).
struct PestStartFightsParams_s {
  scene::sceneControlObjParams_s controller;
  Ptr<avatar::avatarInst_s> pest;
  Ptr<avatar::avatarInst_s> target;
};

// The fight strategy for a strategy instance: switched to at once in a scene, else just recorded as the strategy to
// take (the actor strategy's initial id).
void StartFighting(entityStrategyPinataAnimalInst_s* strategy) {
  if (Actor(strategy)->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(&strategy->_strategy, kStrategyFight);
  } else {
    strategy->_strategy.initialStrategyId = kStrategyFight;
  }
}

// entityStrategyPinataAnimalIdPestStartFight_meSetSubState(strategy, state) (stage 1 meSetSubState): looking for a
// target clears the goals and stands; giving up looks disappointed.
void meSetSubState(entityStrategyPinataAnimalInst_s* strategy, int32_t state) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = state;
  if (state == kStateGiveUp) {
    AddDisappointGoals(mind);
  } else if (state == kStateFindTarget) {
    strategy->_pestTargetItem.itemIndex = 0;
    actor::actorMindGoalListClear(mind);
    AddGoal(mind, actor::actorMindGoalId_GetStanding);
  }
}
DETIP_NATIVE(sub_8247FE00, meSetSubState);

// meCanTarget(search, avatar): a resident (body +1053) that is not sick (+1048), not a wildcard animal, and available
// for interaction.
int32_t meCanTarget(void* search, avatar::avatarInst_s* avatar) {
  if (avatar == nullptr) {
    return 0;
  }
  if (IsWildcardAnimal(avatar)) {
    return 0;
  }
  if (BodyFlag(avatar, kBodyResident) == 0 || BodyFlag(avatar, kBodySick) != 0) {
    return 0;
  }
  return support::supportPinataMsg_Send_IsAvailableForInteraction(avatar) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8247FEE0, meCanTarget);

// meBeginController(strategy): the fight controller (the "peststartfights" params, given the scene, the pest and the
// target) spawned and set on both strategies, which switch to the fight. Returns whether the fight began.
int32_t meBeginController(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* target = strategy->_pestTargetItem.selectedItem;
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalInst_s* targetStrategy = ActorStrategy(target);
  if (meCanTarget(nullptr, target) == 0) {
    return 0;
  }
  uint8_t aid[obj::kAidSize];
  game::gameAssetRefGetAid(kFightControllerName, aid);
  obj::objParams_s* params = obj::objParamsAssetOpenDuplicate(aid);
  auto* fight = reinterpret_cast<PestStartFightsParams_s*>(params);
  params->scene = actor->scene;
  fight->pest = actor;
  fight->target = target;
  obj::objInst_s* controller = obj::objFactoryNewInstX(params);
  gl::glMemFree(params);
  if (controller == nullptr) {
    return 0;
  }
  entityStrategyPinataAnimalControllerSet(strategy, reinterpret_cast<avatar::avatarInst_s*>(controller));
  entityStrategyPinataAnimalControllerSet(targetStrategy, reinterpret_cast<avatar::avatarInst_s*>(controller));
  StartFighting(strategy);
  StartFighting(targetStrategy);
  return 1;
}
DETIP_NATIVE(sub_8247FF60, meBeginController);

}  // namespace

// entityStrategyPinataAnimalIdPestStartFightIntendToDo(strategy): 1 when there is a resident to fight, else 0.
float entityStrategyPinataAnimalIdPestStartFightIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  const int32_t found = entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, kStrategyPestStartFight, 0, 0, meCanTarget, 1, 0, 1, 0, 0);
  if (found != 0 && cheats::cheatsNoFights()) {  // native only: the cheat No Fights (game/cheats)
    return 0.0f;
  }
  return found != 0 ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8247FB90, entityStrategyPinataAnimalIdPestStartFightIntendToDo);

// entityStrategyPinataAnimalIdPestStartFightInit(strategy): looking for a target: the goals cleared, stand.
void entityStrategyPinataAnimalIdPestStartFightInit(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  strategy->subState = kStateFindTarget;
  strategy->_pestTargetItem.itemIndex = 0;
  actor::actorMindGoalListClear(mind);
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
}
DETIP_NATIVE(sub_8247FC08, entityStrategyPinataAnimalIdPestStartFightInit);

// entityStrategyPinataAnimalIdPestStartFightTick(strategy): looking for a target, the pest paths to the next resident
// on its list; with a path it starts the fight (or else coughs up a sweet, 1066, or gives up). With no resident left it
// coughs up a sweet, giving up when it cannot. Giving up drops the list once the goals are done and the pest picks
// something else. The harm strategies are blocked whenever a fight or a cough starts.
void entityStrategyPinataAnimalIdPestStartFightTick(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorMindInst_s* mind = Mind(strategy);
  const int32_t state = strategy->subState;
  if (state == kStateGiveUp) {
    if (!GoalListEmpty(mind)) {
      return;
    }
    DropItemList(strategy);
    BlockHarm(strategy);
    DoSomething(strategy);
    return;
  }
  if (state != kStateFindTarget) {
    return;
  }
  uint32_t finished = 0;
  if (entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, 0, &finished) != 0) {
    BlockHarm(strategy);
    if (meBeginController(strategy) != 0 || TryToDo(strategy, kStrategyCoughUpSweet) != 0) {
      return;
    }
    meSetSubState(strategy, kStateGiveUp);
    return;
  }
  if (finished == 0) {
    return;
  }
  if (TryToDo(strategy, kStrategyCoughUpSweet) == 0) {
    meSetSubState(strategy, kStateGiveUp);
    return;
  }
  BlockHarm(strategy);
}
DETIP_NATIVE(sub_8247FC58, entityStrategyPinataAnimalIdPestStartFightTick);

}  // namespace detip::native::entity
