// entity_strategy_pinata_animal_id_imapgetfood, native: the IMapGetFood strategy: an animal that eats in a feeding
// ground walks to food it may eat there and eats it.

#include <bit>
#include <limits>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_partition_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr uint32_t kMsgFeeding = 495;
constexpr float kFeedingRangeSquared = 2500.0f;  // 0x82161700

constexpr int32_t kSubStateWalkToFood = 3;
constexpr int32_t kSubStateFailed = 40;
constexpr int32_t kSubStateEat = 46;
constexpr int32_t kSubStateGiveUp = 105;
constexpr int32_t kSubStateWalk = 115;    // reached the food: walk to it

constexpr uint32_t kMsgCanBeEaten = 343;      // answered at +4: nonzero while the food can still be eaten
constexpr uint32_t kMsgAteSpecialFood = 510;  // +4 0
constexpr uint32_t kMsgIsPoisonous = 623;     // +4 answered nonzero when the food makes the eater ill
constexpr uint32_t kEventAte = 9;             // requirementsMemoryRememberEvent: the animal ate the food
constexpr int32_t kTagSpecialFood = 681;      // a food whose eating the actor is told about (message 510)
constexpr uint32_t kFlagNotFed = 72;          // +1112
constexpr uint32_t kNoMap = 0xFFFFFFFFu;

constexpr uint32_t kPartitionFoodSources = 64;       // the partition list mask of the food sources
constexpr uint32_t kSearchAnyType = 0xFFFFFFFFu;
constexpr float kNoRange = std::numeric_limits<float>::max();  // 0x82161304: FLT_MAX
constexpr float kMeanderSpeedRange = std::bit_cast<float>(0x3E999998u);  // 0x82161A50: about 0.3
constexpr float kReachSizes = 2.0f;         // 0x820E6F80
constexpr float kPoisonedHealth = 0.25f;    // 0x8212F904

// What meIsFoodSourceAcceptable is given (the search's callback data): the feeding ground's cells and map, and the
// eater's position.
struct FeedingGround {
  ds::dsList2_s* cells;
  Ptr<imap::imapInst_s>* map;
  mlVec pos;
};

// The radius of the strategy's actor's body, scaled, times two: how far from the food it stands.
float FoodReach(entityStrategyPinataAnimalInst_s* strategy) {
  return BodySize(Body(strategy)) * kReachSizes;
}

// The source's position (its partition cylinder's base).
const mlVec* SourcePos(scene::scenePinataFoodSource_s* source) {
  return &source->partition.cylinder.base;
}

void FailAndDoSomething(entityStrategyPinataAnimalInst_s* strategy);

}  // namespace

// meIsWpWithinFeedingGround(map, cells, wp): whether the way point's influence map coordinates (of the map at map) are
// one of the feeding ground's cells (a dsList2_s of coordinate pairs).
static int32_t meIsWpWithinFeedingGround(Ptr<imap::imapInst_s>* map, const ds::dsList2_s* cells, const mlVec* wp) {
  imap::imapCoord_s coords;
  if (imap::imapDataCellGetIMapCoordsFromWp(static_cast<imap::imapInst_s*>(*map)->data, wp, &coords) == 0) {
    return 0;
  }
  const uint32_t count = cells->listSize;
  const uint32_t size = cells->blockSize;
  const uint8_t* cell = cells->base;
  for (uint32_t i = 0; i < count; ++i, cell += size) {
    const auto* coord = reinterpret_cast<const imap::imapCoord_s*>(cell);
    if (coord->x == coords.x && coord->z == coords.z) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8246E248, meIsWpWithinFeedingGround);

// meDestroyIMapAndCellList(map, cells): the cell list destroyed when it holds anything, the influence map destroyed and
// its reference cleared.
static void meDestroyIMapAndCellList(Ptr<imap::imapInst_s>* map, ds::dsList2_s* cells) {
  if (cells->blockSize != 0 && reinterpret_cast<uintptr_t>(static_cast<uint8_t*>(cells->base)) != static_cast<uintptr_t>(-1)) {
    ds::dsList2Destruct(cells);
  }
  if (*map != nullptr) {
    imap::imapInstDestroy(*map);
    *map = nullptr;
  }
}
DETIP_NATIVE(sub_8246E2E0, meDestroyIMapAndCellList);

// meIsFoodSourceAcceptable(food, ground): a food source within 50 of the eater and inside its feeding ground.
static int32_t meIsFoodSourceAcceptable(scene::scenePinataFoodSource_s* food, void* data) {
  auto* ground = static_cast<FeedingGround*>(data);
  const mlVec* pos = SourcePos(food);
  const float distanceSquared = DistanceSq(ground->pos, *pos);
  if (distanceSquared > kFeedingRangeSquared) {
    return 0;
  }
  return meIsWpWithinFeedingGround(ground->map, ground->cells, SourcePos(food));
}
DETIP_NATIVE(sub_8246E1E8, meIsFoodSourceAcceptable);

// meFindSomethingToEatInFeedingGround(strategy, actor, cells, map): the closest food source the actor's diet allows
// that meIsFoodSourceAcceptable finds in the feeding ground, or null (also without a diet).
static scene::scenePinataFoodSource_s* meFindSomethingToEatInFeedingGround(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, ds::dsList2_s* cells, Ptr<imap::imapInst_s>* map) {
  const requirements::reqAnimal_Structure_s* diet = Diet(actor);
  if (diet == nullptr) {
    return nullptr;
  }
  FeedingGround ground;
  ground.cells = cells;
  ground.map = map;
  avatar::avatarPosGet(actor, &ground.pos);
  // The search data meCustomCallback reads: the eater, its diet, the filter, any type, held sources only, the food
  // filter and its data. The original leaves the region test's words (+0x20 on) as its stack holds them; they are
  // cleared here.
  scene::scenePinataFoodSourceSearch_s search{};
  search.eater = actor;
  search.type = static_cast<int32_t>(kSearchAnyType);
  search.requirements = diet;
  search.skipInvalid = 1;
  search.callback = meIsFoodSourceAcceptable;
  search.callbackData = &ground;
  search.attachedTo = nullptr;
  search.requirementsData = static_cast<uint32_t>(strategy->_now.when);
  mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  scene::scenePartitionInst_s* found = scene::scenePartitionFindClosest(scene::appSceneGetPartition(actor->scene), &pos, 0, kPartitionFoodSources, scene::meCustomCallback, &search, kNoRange);
  return found != nullptr ? static_cast<scene::scenePinataFoodSource_s*>(static_cast<void*>(found->object)) : nullptr;
}
DETIP_NATIVE(sub_8246D748, meFindSomethingToEatInFeedingGround);

// meBeginMeanderToDestination(strategy, actor, dest): the astar avoidance back to default, then a meander to dest at a
// random speed of 0.85 to about 1.15, within the wander radius (16 at least), walking, running or flying by the body.
static uint32_t meBeginMeanderToDestination(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, const mlVec* dest) {
  support::supportPinataAnimalIMapSetAstarAvoidanceRegionsDefault(ActorMind(actor));
  const float unit = actor::RandomUnit();
  const float radius = WanderRadius(Actor(strategy));
  const uint32_t moveMask = GroundMoveMask(Body(strategy));
  const float speed = unit * kMeanderSpeedRange + kMeanderSpeedBase;
  return entityStrategyPinataAnimalMoveMeanderToDestinationEx(strategy, dest, speed, 0.0f, radius, 0, moveMask, 0);
}
DETIP_NATIVE(sub_8246DEA8, meBeginMeanderToDestination);

// entityStrategyPinataAnimalIdIMapGetFoodCanDo(strategy): 1 for an animal that eats in a feeding ground (its juice's
// flag) and has an influence map, else 0.
float entityStrategyPinataAnimalIdIMapGetFoodCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if ((JuiceFlags(actor) & kJuiceFeedingGround) == 0 || AnimalMind(actor)->_imap.mapHandle == kNoMap) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_8246D258, entityStrategyPinataAnimalIdIMapGetFoodCanDo);

// entityStrategyPinataAnimalIdIMapGetFoodInit(strategy): the body's feeding flag set and the actor told it is feeding
// (message 495); the search starts (sub state 3).
void entityStrategyPinataAnimalIdIMapGetFoodInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  BodyFlags(body)[kFlagFeeding] = 1;
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgFeeding);
  actor::SendMsg(actor, &msg);
  entityStrategyPinataAnimalIdIMapGetFood_meSetSubState(strategy, actor, body, kSubStateWalkToFood);
}
DETIP_NATIVE(sub_8246D388, entityStrategyPinataAnimalIdIMapGetFoodInit);

// entityStrategyPinataAnimalIdIMapGetFoodRelease(strategy): the sub state and the body's feeding flag cleared.
void entityStrategyPinataAnimalIdIMapGetFoodRelease(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = Body(strategy);
  strategy->subState = 0;
  BodyFlags(body)[kFlagFeeding] = 0;
}
DETIP_NATIVE(sub_8246D3E8, entityStrategyPinataAnimalIdIMapGetFoodRelease);

// entityStrategyPinataAnimalIdIMapGetFoodExitInterrupted(strategy): the search fails, the animal does something else
// (sub state 48).
void entityStrategyPinataAnimalIdIMapGetFoodExitInterrupted(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdIMapGetFood_meFail(strategy);
  DoSomething(strategy);
  strategy->subState = kSubStateInterrupted;
}
DETIP_NATIVE(sub_8246D708, entityStrategyPinataAnimalIdIMapGetFoodExitInterrupted);

// entityStrategyPinataAnimalIdIMapGetFoodIntendToDo(strategy): 1 when the animal stands in a feeding ground with food
// it may eat in it, which it then means to eat (the source's references raised twice), else 0.
float entityStrategyPinataAnimalIdIMapGetFoodIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  Ptr<imap::imapInst_s> map = nullptr;
  ds::dsList2_s cells{};
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataAnimalIMapBuildFeedingGround(ActorMind(actor), actor, &map, &cells) == 0) {
    meDestroyIMapAndCellList(&map, &cells);
    return 0.0f;
  }
  mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  if (meIsWpWithinFeedingGround(&map, &cells, &pos) == 0) {
    meDestroyIMapAndCellList(&map, &cells);
    return 0.0f;
  }
  scene::scenePinataFoodSource_s* food = meFindSomethingToEatInFeedingGround(strategy, actor, &cells, &map);
  meDestroyIMapAndCellList(&map, &cells);
  if (food == nullptr) {
    return 0.0f;
  }
  FoodSourceAddReference(food);
  strategy->_eat.intendedFoodSource = food;
  FoodSourceAddReference(food);
  strategy->_eat.hasOpenedIntendedFoodSourceRef = 1;
  return 1.0f;
}
DETIP_NATIVE(sub_8246D298, entityStrategyPinataAnimalIdIMapGetFoodIntendToDo);

// entityStrategyPinataAnimalIdIMapGetFood_meFail(strategy): the food source claimed is let go when this animal holds it
// (a prey unmarked, the food told by 286), and its reference closed. Retail quirk: the original keeps what closing the
// reference returns as the claimed source (with one more reference when it is not 0); it is always 0.
void entityStrategyPinataAnimalIdIMapGetFood_meFail(entityStrategyPinataAnimalInst_s* strategy) {
  scene::scenePinataFoodSource_s* source = strategy->_eat.foodSource;
  if (source == nullptr) {
    return;
  }
  if (FoodSourceUsable(source) && static_cast<avatar::avatarInst_s*>(source->claimedBy) == Actor(strategy)) {
    ClaimFood(source, nullptr);
  }
  scene::scenePinataFoodSourceCloseRef(strategy->_eat.foodSource);
  strategy->_eat.foodSource = nullptr;
}
DETIP_NATIVE(sub_8246DFD0, entityStrategyPinataAnimalIdIMapGetFood_meFail);

// meReachedFood(strategy, actor, mind, body, reached): on reaching the food the animal claims it when it is still
// held, edible, unclaimed and allowed by its diet (a prey marked, the food told, 286), and walks to it (115);
// otherwise, or when it did not reach it, it fails (40).
static void meReachedFood(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, uint32_t reached) {
  int32_t next = kSubStateFailed;
  if (reached != 0) {
    const requirements::reqAnimal_Structure_s* diet = Diet(actor);
    scene::scenePinataFoodSource_s* source = strategy->_eat.foodSource;
    const uint32_t filter = static_cast<uint32_t>(strategy->_now.when);
    if (source != nullptr) {
      if (FoodSourceUsable(source) && static_cast<avatar::avatarInst_s*>(source->claimedBy) == nullptr && diet != nullptr && requirements::requirementsMet(JuiceOf(actor)->garden, diet, source->avatar, filter, actor, nullptr) != 0) {
        ClaimFood(source, actor);
        next = kSubStateWalk;
      }
    }
  }
  entityStrategyPinataAnimalIdIMapGetFood_meSetSubState(strategy, actor, body, static_cast<uint32_t>(next));
}
DETIP_NATIVE(sub_8246E0A8, meReachedFood);

namespace {

// The search failed: the food let go, and the animal picks something else.
void FailAndDoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdIMapGetFood_meFail(strategy);
  DoSomething(strategy);
}

}  // namespace

// entityStrategyPinataAnimalIdIMapGetFoodTick(strategy): 3 walks to the food and tries to claim it on arriving (the
// walk failing gives up); 46 eats it once standing (the eat transition) while it can still be eaten, else marks it
// eaten and gives up; 40, 115 and 105 give up.
void entityStrategyPinataAnimalIdIMapGetFoodTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  switch (strategy->subState) {
    case kSubStateWalkToFood: {
      uint32_t reached = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) != 0) {
        meReachedFood(strategy, actor, mind, Body(strategy), reached);
        return;
      }
      if (reached == 0) {
        FailAndDoSomething(strategy);
      }
      return;
    }
    case kSubStateFailed:
    case kSubStateWalk:
      if (GoalListEmpty(mind)) {
        FailAndDoSomething(strategy);
      }
      return;
    case kSubStateEat: {
      if (!GoalListEmpty(mind)) {
        return;
      }
      avatar::avatarInst_s* food = strategy->_eat.foodSource->avatar;
      entityStrategyMsgWord_s msg;
      obj::objMsgInit(&msg.header, kMsgCanBeEaten);
      msg.value = 0;
      actor::SendMsg(food, &msg.header);
      if (msg.value != 0) {
        pinataactor::PinataBodyOf(ActorBody(actor))->targetAvatar = food;
        AddTransitionGoal(mind, kTransitionEat);
        return;
      }
      scene::scenePinataFoodSourceSetEaten(strategy->_eat.foodSource, Actor(strategy));
      FailAndDoSomething(strategy);
      return;
    }
    case kSubStateGiveUp:
      FailAndDoSomething(strategy);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8246D400, entityStrategyPinataAnimalIdIMapGetFoodTick);

// entityStrategyPinataAnimalIdIMapGetFood_meSetSubState(strategy, actor, body, subState): 3 heads for a safe spot in
// front of the food (giving up, 105, when there is none): already close enough it just turns to the food; otherwise
// it goes to an approach point (straight at a random urgency of 0.85 to 1.15 when its juice's flag 2, the can fly
// flag, is set, else meandering) and meanders on to the food's front, turning to it. 40 looks disappointed; 46 starts eating, remembers it (event 9),
// tells a baby actor about the special food 681 and loses health to 0.25 when the food is poisonous (623); 105 stands
// up quickly; 115 turns to the food (the mind's destination) and eats it.
void entityStrategyPinataAnimalIdIMapGetFood_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t subState) {
  actor::actorMindInst_s* mind = ActorMind(actor);
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateWalkToFood: {
      avatar::avatarInst_s* food = strategy->_eat.foodSource->avatar;
      actor::actorMindGoalListClear(mind);
      mlVec front;
      float nearDistance = 0.0f;
      if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &front, &nearDistance, food, 1, 0, 0.0f, FoodReach(strategy)) == 0) {
        entityStrategyPinataAnimalIdIMapGetFood_meSetSubState(strategy, actor, body, kSubStateGiveUp);
        return;
      }
      const float distance = avatar::avatarPosGetDistanceToPoint(actor, &front);
      if (!(distance < nearDistance)) {
        mlVec approach;
        // The approach writes its "closer" flag where the distance was (the original's same stack word).
        uint32_t closer = std::bit_cast<uint32_t>(nearDistance);
        if (support::supportPinataActorStrategyDestinationGetSafeFrontApproachPosition(strategy, &approach, food, 1, 0, &closer, FoodReach(strategy)) != 0 && closer == 0) {
          if ((JuiceFlags(actor) & kJuiceCanFly) != 0) {
            // The move: mask 1, not decelerating, clipping allowed, the rest as the default context; at a random
            // urgency of 0.85 to 1.15.
            entityStrategyPinataAnimalMoveContext_s context;
            DefaultMoveContext(&context, strategy);
            context.decel = 0;
            context.allowClipping = 1;
            context.urgency = actor::RandomUnit() * kMeanderSpeedRange + kMeanderSpeedBase;
            meMoveToPosition(&context, &approach);
          } else {
            meBeginMeanderToDestination(strategy, actor, &approach);
          }
        }
        meBeginMeanderToDestination(strategy, actor, &front);
      }
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, SourcePos(strategy->_eat.foodSource), 0);
      return;
    }
    case kSubStateFailed:
      actor::actorMindGoalListClear(mind);
      AddTransitionThenStand(mind, kTransitionDisappoint);
      return;
    case kSubStateEat: {
      scene::scenePinataFoodSource_s* source = strategy->_eat.foodSource;
      avatar::avatarInst_s* eater = Actor(strategy);
      avatar::avatarInst_s* food = source->avatar;
      scene::scenePinataFoodSourceStartEating(source, eater);
      if (food == nullptr) {
        return;
      }
      requirements::requirementsMemoryRememberEvent(kEventAte, actor, food, 1);
      if (food->_pinata.tag == kTagSpecialFood && actor->_pinata.isMature == 0 && BodyFlags(body)[kFlagNotFed] == 0) {
        entityStrategyMsgWord_s special;
        obj::objMsgInit(&special.header, kMsgAteSpecialFood);
        special.value = 0;
        actor::SendMsg(actor, &special.header);
      }
      entityStrategyMsgWord_s poison;
      obj::objMsgInit(&poison.header, kMsgIsPoisonous);
      poison.value = 0;
      actor::SendMsg(food, &poison.header);
      if (poison.value != 0) {
        support::supportPinataMsg_Send_SetHealth(actor, kPoisonedHealth, 2, 0);
      }
      return;
    }
    case kSubStateGiveUp:
      support::supportPinataActorStrategyStandQuick(strategy);
      return;
    case kSubStateWalk: {
      actor::actorMindInst_s* eaterMind = Mind(strategy);
      scene::scenePinataFoodSource_s* source = strategy->_eat.foodSource;
      avatar::avatarInst_s* food = source->avatar;
      actor::actorMindGoalListClear(mind);
      eaterMind->destinationPositionStack[eaterMind->destinationPositionIndex] = *SourcePos(strategy->_eat.foodSource);
      support::supportActorMindGoalAdd_TurnToFaceDestination(mind);
      pinataactor::PinataBodyOf(body)->targetAvatar = food;
      AddTransitionThenStand(mind, kTransitionEat);
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_8246D860, entityStrategyPinataAnimalIdIMapGetFood_meSetSubState);

}  // namespace detip::native::entity
