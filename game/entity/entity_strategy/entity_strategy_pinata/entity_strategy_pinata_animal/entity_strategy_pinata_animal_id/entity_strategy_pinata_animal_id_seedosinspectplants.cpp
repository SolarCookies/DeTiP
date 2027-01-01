// entity_strategy_pinata_animal_id_seedosinspectplants, native: Seedos walks round the garden inspecting its plants
// (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_seedosinspectplants.cpp).

#include <algorithm>
#include <cmath>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id10.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id10.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kStrategySeedosInspectPlants = 1204;
constexpr int32_t kStrategySeedosGoHome = 1205;
constexpr uint32_t kInterruptMask = 0x10000400;

constexpr uint32_t kStateFindPlant = 3;
constexpr uint32_t kStateStudy = 89;
constexpr uint32_t kStateFacePlant = 140;

constexpr uint32_t kMsgYoink = 160;      // +4: the avatar taken
constexpr uint32_t kMsgInspected = 527;  // +16: the plant inspected

constexpr uint32_t kBodyAwake = 1139;    // body flag byte
constexpr int32_t kPinataClassPlant = 5;  // the pinata class meFindClose matches
constexpr uint16_t kInspectedGrowBy = 16;

// The search's flags (0x820DA098): unowned, in the garden.
constexpr scene::scenePinataSearchFlags_s kFindFlags = {0x800, 4, 0};

constexpr float kCheerTime = 30.0f;        // 0x820E74F4
constexpr float kFidgetSpread = 7.0f;      // 0x82161188
constexpr float kFidgetLeast = 8.0f;       // 0x82152408
constexpr float kApproachSpread = 1.7f;    // 0x82161718
constexpr float kRandomPointNear = 64.0f;  // 0x821613F0
constexpr float kRandomPointFar = 512.0f;  // 0x821612C4

// Message 527: a plant inspected (+16).
struct MsgInspected_s {
  obj::objMsg_s header;
  uint8_t unknown_04[12];
  Ptr<avatar::avatarInst_s> plant;
};

// meCanReachPlantCallback(actor, plant): whether the actor can reach the plant's position safely.
int32_t meCanReachPlantCallback(void* actor, avatar::avatarInst_s* plant) {
  const ml::mlVec pos = AvatarPos(plant);
  return support::supportPinataAStarIsWpSafeForActorX(static_cast<avatar::avatarInst_s*>(actor), &pos, 0);
}
DETIP_NATIVE(sub_82493018, meCanReachPlantCallback);

// The current plant goes on the inspected list.
void RecordPlant(entityStrategyPinataAnimalInst_s* strategy) {
  if (strategy->_seedosInspectPlants.currentPlant != nullptr) {
    ds::dsList2InsertAndSetBlock(&strategy->_seedosInspectPlants.visitedPlantsList, &strategy->_seedosInspectPlants.currentPlant);
  }
}

// The next fidget comes 8 to 15 seconds on.
void NextFidget(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->idTimer = actor::RandomUnit() * kFidgetSpread + kFidgetLeast;
}

// The next plant: with none inspected yet, the plant nearest a random point of the garden that Seedos can reach, else
// the plant nearest Seedos that is not on the inspected list.
avatar::avatarInst_s* FindPlant(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, app::appScene_s* scene, ml::mlVec* pos) {
  ds::dsList2_s* inspected = &strategy->_seedosInspectPlants.visitedPlantsList;
  int32_t plantClass = kPinataClassPlant;
  if (static_cast<uint8_t*>(inspected->top) == static_cast<uint8_t*>(inspected->base)) {
    const float half = static_cast<float>(garden::gardenMainGetHalfSize(app::appSceneGetGarden(scene)));
    const float low = -half;
    pos->y = 0.0f;
    pos->x = low + (half - low) * actor::RandomUnit();
    pos->z = low + (half - low) * actor::RandomUnit();
    return scene::meFindClose(scene, nullptr, pos, 0, scene::meMatchPinataClass, &plantClass, &kFindFlags, 0, 0.0f, nullptr, 1, meCanReachPlantCallback, actor, nullptr);
  }
  return scene::meFindClose(scene, actor, nullptr, 0, scene::meMatchPinataClass, &plantClass, &kFindFlags, 0, 0.0f, nullptr, 1, scene::scenePinataSearchExcludeListCallback, inspected, nullptr);
}

// A walk to a safe spot near the plant (between its safe approach distance and 1.7 times that, plus Seedos's size),
// crossing boundaries. Whether it set off.
bool WalkToPlant(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, avatar::avatarInst_s* plant, ml::mlVec* pos) {
  actor::actorBodyInst_s* body = ActorBody(actor);
  const float size = body->actor->scale.z * body->radius;
  const float safe = support::supportPinataMsg_Send_BifGetSafeApproachDistance(plant);
  const ml::mlVec plantPos = AvatarPos(strategy->_seedosInspectPlants.currentPlant);
  if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, pos, &plantPos, 0, 3, 1, 1, safe + size, size + safe * kApproachSpread) == 0) {
    return false;
  }
  entityStrategyPinataAnimalMoveContext_s context;
  DefaultMoveContext(&context, strategy);
  context.urgency = 1.0f;
  context.allowClipping = 1;
  context.isWillingToCrossBoundaries = 1;
  meMoveToPosition(&context, pos);
  return true;
}

// The turn to face the plant, then a wait until standing.
void FacePlant(actor::actorMindInst_s* mind, avatar::avatarInst_s* plant) {
  const ml::mlVec pos = AvatarPos(plant);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &pos, 0);
  AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
}

}  // namespace

// entityStrategyPinataAnimalIdSeedosInspectPlantsInit(strategy): an empty list of inspected plants, the parameters'
// count of plants to inspect, boundaries crossed, then looking for a plant.
void entityStrategyPinataAnimalIdSeedosInspectPlantsInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const auto* params = reinterpret_cast<const SeedosInspectPlantsParams_s*>(entityStrategyPinataAnimalIdParamsGet(strategy, kStrategySeedosInspectPlants));
  ds::dsList2_s* inspected = &strategy->_seedosInspectPlants.visitedPlantsList;
  ds::dsList2Destruct(inspected);
  ds::dsList2ConstructX(inspected, sizeof(Ptr<avatar::avatarInst_s>), 0, 0);
  inspected->allocSize = kInspectedGrowBy;
  strategy->_seedosInspectPlants.numInspectionsLeft = params->plantsToInspect;
  strategy->idTimer = 0.0f;
  AdjustSurfaceCosts(ActorMind(actor), 1);
  entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState(strategy, kStateFindPlant);
}
DETIP_NATIVE(sub_82492638, entityStrategyPinataAnimalIdSeedosInspectPlantsInit);

// entityStrategyPinataAnimalIdSeedosInspectPlantsRelease(strategy): the inspected list destroyed.
void entityStrategyPinataAnimalIdSeedosInspectPlantsRelease(entityStrategyPinataAnimalInst_s* strategy) {
  ds::dsList2Destruct(&strategy->_seedosInspectPlants.visitedPlantsList);
}
DETIP_NATIVE(sub_824926F0, entityStrategyPinataAnimalIdSeedosInspectPlantsRelease);

// entityStrategyPinataAnimalIdSeedosInspectPlantsMessage(strategy, msg): a yoink of the plant forgets it; an inspection
// of the current plant clears the goals and, while plants are left, records it and looks for the next.
void entityStrategyPinataAnimalIdSeedosInspectPlantsMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgYoink) {
    if (reinterpret_cast<MsgAvatar_s*>(msg)->avatar == strategy->_seedosInspectPlants.currentPlant) {
      strategy->_seedosInspectPlants.currentPlant = nullptr;
    }
    return;
  }
  if (id != kMsgInspected) {
    return;
  }
  actor::actorMindGoalListClear(Mind(strategy));
  avatar::avatarInst_s* plant = strategy->_seedosInspectPlants.currentPlant;
  if (plant != reinterpret_cast<MsgInspected_s*>(msg)->plant) {
    return;
  }
  const int32_t left = strategy->_seedosInspectPlants.numInspectionsLeft - 1;
  strategy->_seedosInspectPlants.numInspectionsLeft = left;
  if (left <= 0) {
    return;
  }
  if (plant != nullptr) {
    ds::dsList2InsertAndSetBlock(&strategy->_seedosInspectPlants.visitedPlantsList, &strategy->_seedosInspectPlants.currentPlant);
  }
  entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState(strategy, kStateFindPlant);
}
DETIP_NATIVE(sub_82492A38, entityStrategyPinataAnimalIdSeedosInspectPlantsMessage);

// entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState(strategy, subState): 3 finds the next plant and walks
// to it, or wanders to a random point, or tries going home (an asleep Seedos first tries 1205); the fidget timer is
// started when it ran out. 89 studies the plant and reacts to how it does (shakes his head, claps or cheers), or
// fidgets without one; 140 turns to face the plant.
void entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  if (subState == kStateFacePlant) {
    avatar::avatarInst_s* plant = strategy->_seedosInspectPlants.currentPlant;
    if (plant == nullptr) {
      return;
    }
    FacePlant(mind, plant);
    return;
  }
  if (subState == kStateStudy) {
    avatar::avatarInst_s* plant = strategy->_seedosInspectPlants.currentPlant;
    if (plant == nullptr) {
      AddTransitionThenStand(mind, kTransitionFidget);
      return;
    }
    // The plant's catalysts (+4244) say how well it does: none badly, three or more well.
    const int32_t score = entityAvatarPinataBifPlantGetNumCatalystsAdded(plant);
    AddTransitionThenStand(mind, kTransitionStudy);
    AddTransitionThenStand(mind, score == 0 ? kTransitionShakeHead : score < 3 ? kTransitionClap : kTransitionCheer);
    return;
  }
  if (subState != kStateFindPlant) {
    return;
  }
  app::appScene_s* scene = actor->scene;
  ml::mlVec pos{};
  avatar::avatarInst_s* plant = FindPlant(strategy, actor, scene, &pos);
  strategy->_seedosInspectPlants.currentPlant = plant;
  if (plant == nullptr || !WalkToPlant(strategy, actor, plant, &pos)) {
    if (entityStrategyPinataAnimalGardenMoveToRandomPoint(strategy, kRandomPointNear, kRandomPointFar, 0, 0) == 0) {
      if (BodyFlag(ActorBody(actor), kBodyAwake) != 0 || entityStrategyPinataSelectorTryToDo(strategy, kStrategySeedosGoHome, &strategy->_selector) == 0) {
        support::supportPinataHelperTryToGoHome(strategy);
      }
    }
  }
  if (strategy->idTimer < 1.0f) {
    NextFidget(strategy);
  }
}
DETIP_NATIVE(sub_82492AE8, entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState);

// entityStrategyPinataAnimalIdSeedosInspectPlantsTick(strategy): the first tick of an interruption while looking for a
// plant makes Seedos cheer (starting the garden's 30 second watered bonus once) and look again. 3 walks to the plant:
// there he faces it (140), else the plant is recorded and he studies (89); while walking a fidget comes every 8 to 15
// seconds. 140 and 89 move on once the goals ran out: after studying, the next plant, or home once enough were seen.
void entityStrategyPinataAnimalIdSeedosInspectPlantsTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptMask) == 0) {
    strategy->beingWatered = 0;
  } else if (strategy->beingWatered == 0) {
    if (strategy->subState == static_cast<int32_t>(kStateFindPlant)) {
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionCheer);
      scenecontrol::entitySceneControlPinataSeedosInst_s* seedos = SeedosOf(pinataactor::PinataActorOf(actor)->juice.garden);
      if (seedos->runtime.beenWatered == 0) {
        seedos->runtime.beenWatered = 1;
        SeedosOf(pinataactor::PinataActorOf(actor)->juice.garden)->runtime.wateredBonusTimer = kCheerTime;
      }
      entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState(strategy, kStateFindPlant);
    }
    strategy->beingWatered = 1;
  }
  const int32_t subState = strategy->subState;
  if (subState == static_cast<int32_t>(kStateFindPlant)) {
    uint32_t reached = 0;
    if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
      if (reached == 0) {
        RecordPlant(strategy);
        strategy->_seedosInspectPlants.currentPlant = nullptr;
        entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState(strategy, kStateStudy);
        return;
      }
      actor::actorMindInst_s* facing = Mind(strategy);
      avatar::avatarInst_s* plant = strategy->_seedosInspectPlants.currentPlant;
      strategy->subState = static_cast<int32_t>(kStateFacePlant);
      if (plant == nullptr) {
        return;
      }
      FacePlant(facing, plant);
      return;
    }
    if (strategy->idTimer == 0.0f && !std::signbit(strategy->idTimer)) {
      return;
    }
    const float left = strategy->idTimer - actor->_timer.secs;
    strategy->idTimer = std::max(left, 0.0f);
    if (!(strategy->idTimer == 0.0f)) {
      return;
    }
    if ((static_cast<uint8_t*>(ActorBody(actor)->_flag.bitArray.base)[7] & 0x2) == 0) {
      // Added to the head in reverse: the fidget plays first, then the wait to stand.
      auto* wait = GoalAs<actor::actorMindGoal_WaitForFlag_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_WaitForFlag));
      CopyName(wait->extra.flag, kGoalFlagSize, kBodyFlagIsStanding);
      wait->extra.value = 1;
      CopyName(GoalAs<actor::actorMindGoal_GoToStateUsingButtons_s>(actor::actorMindGoalAddToHead(mind, actor::actorMindGoalId_GoToStateUsingButtons))->extra.transitionDb, kGoalTransitionSize, kTransitionFidget);
    }
    NextFidget(strategy);
    return;
  }
  if (subState == static_cast<int32_t>(kStateStudy)) {
    if (!GoalListEmpty(mind)) {
      return;
    }
    const int32_t left = strategy->_seedosInspectPlants.numInspectionsLeft - 1;
    strategy->_seedosInspectPlants.numInspectionsLeft = left;
    if (left <= 0) {
      support::supportPinataHelperTryToGoHome(strategy);
      return;
    }
    RecordPlant(strategy);
    entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState(strategy, kStateFindPlant);
    return;
  }
  if (subState == static_cast<int32_t>(kStateFacePlant) && GoalListEmpty(mind)) {
    entityStrategyPinataAnimalIdSeedosInspectPlants_meSetSubState(strategy, kStateStudy);
  }
}
DETIP_NATIVE(sub_824926F8, entityStrategyPinataAnimalIdSeedosInspectPlantsTick);

}  // namespace detip::native::entity
