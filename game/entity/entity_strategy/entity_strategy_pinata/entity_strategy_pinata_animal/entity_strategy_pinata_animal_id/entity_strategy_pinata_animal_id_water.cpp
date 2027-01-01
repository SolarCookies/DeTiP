// entity_strategy_pinata_animal_id_water, native: the gardener waters the driest plants of the garden.

#include <cstddef>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_params_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id12.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/serialise/serialise.h"
#include "lib/crt/crt.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id12;

namespace {

constexpr int32_t kTagGardener = 386;
constexpr int32_t kStrategyWater = 1236;
constexpr int32_t kStrategyAfterWatering = 1191;

// The body's flags (by their guest offset in the body).
constexpr uint32_t kBodyAwake = 1139;
constexpr uint32_t kBodySleepy = 1078;
constexpr uint32_t kBodyWaterCalled = 1161;  // the gardener was called to water

// The messages the Water strategy answers.
constexpr uint32_t kMsgGoalDone = 11;        // +12: the goal's action, its kind the goal id
constexpr uint32_t kMsgAvatarRemoved = 160;  // +4: the avatar
constexpr uint32_t kMsgYoinkA = 316;         // +4: an avatar taken away
constexpr uint32_t kMsgYoinkB = 317;
constexpr uint16_t kGoalIdWatered = 81;
constexpr uint16_t kGoalIdMissed = 82;
constexpr uint32_t kWaterKindWatered = 0;
constexpr uint32_t kWaterKindMissed = 3;
constexpr uint32_t kEventWatered = 21;       // requirementsMemoryRememberEvent ids
constexpr uint32_t kEventTriedToWater = 22;
constexpr uint32_t kStatWatered = 9278;

// The plant types a gardener waters (tag classes 5 and 6), and a type 5's stats flag that keeps it from him.
constexpr uint32_t kTypePlant = 5;
constexpr uint32_t kTypeTree = 6;
constexpr uint32_t kPlantStatsNoWater = 0x8;

// The classes meFindClose looks among: plants.
constexpr uint32_t kClassPlants = 2048;
constexpr int32_t kTagClassNone = 46;

constexpr uint32_t kStateGoToPlant = 3;
constexpr uint32_t kStateDone = 43;
constexpr uint32_t kStateWander = 55;
constexpr uint32_t kStateStart = 91;
constexpr uint32_t kStateFindPlants = 100;
constexpr uint32_t kStateRest = 151;
constexpr uint32_t kStateWatering = 167;

constexpr float kRestMost = 3.0f;  // 0x8212B3DC

static_assert(offsetof(WaterParams_s, rounds) == 72);

// A message about an avatar (160, 316, 317): the avatar at +4.
struct MsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

// meEntityStrategyPinataAnimalIdWaterYoinkAvatar(strategy, avatar): an avatar taken away is forgotten: as the plant
// being watered, and from the list of plants to water (the blocks after it moved down).
void meEntityStrategyPinataAnimalIdWaterYoinkAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar) {
  if (avatar == strategy->_water.plantToWater) {
    strategy->_water.plantToWater = nullptr;
  }
  ds::dsList2_s* list = &strategy->_water.plantList;
  uint8_t* block = list->base;
  if (!(block < static_cast<uint8_t*>(list->top))) {
    return;
  }
  while (reinterpret_cast<entityStrategyPinataAnimalIdWaterPlantRef_s*>(block)->plant != avatar) {
    block += list->blockSize;
    if (!(block < static_cast<uint8_t*>(list->top))) {
      return;
    }
  }
  const uint32_t size = list->blockSize;
  uint8_t* last = static_cast<uint8_t*>(list->top) - size;
  if (block < last) {
    std::memmove(block, block + size, static_cast<size_t>(last - block));
  }
  list->listSize = static_cast<uint16_t>(list->listSize + 0xFFFF);
  list->top = static_cast<uint8_t*>(list->top) - list->blockSize;
}
DETIP_NATIVE(sub_824A42D0, meEntityStrategyPinataAnimalIdWaterYoinkAvatar);

// meCustomSearchCanBeWatered(search, plant): 1 for a plant or tree (tag class 5 or 6) other than the searcher, a class
// 5 one only when its stats do not keep it from the gardener, whose age is not 1, with less water than halfway between
// its meter's third and fourth levels; else 0.
int32_t meCustomSearchCanBeWatered(void* search, avatar::avatarInst_s* plant) {
  const uint32_t type = plant->_pinata.tagClass;
  if (type < kTypePlant || type > kTypeTree || plant == search) {
    return 0;
  }
  if (type == kTypePlant) {
    // Retail quirk: a plant without stats has its flags read at guest address 944.
    if ((*stats::statsCommonGetBifPlantFlags(entityAvatarPinataGetStats(plant)) & kPlantStatsNoWater) != 0) {
      return 0;
    }
  }
  const bif::bifWatermeter_s* meter = support::supportPinataMsg_Send_GetWaterMeter(plant);
  const float age = static_cast<float>(support::supportPinataMsg_Send_GetAge(plant));
  if (age == 1.0f) {
    return 0;
  }
  const float low = meter->spec.levels[2];
  const float high = meter->spec.levels[3];
  return meter->level < (high - low) * 0.5f + low ? 1 : 0;
}
DETIP_NATIVE(sub_824A4168, meCustomSearchCanBeWatered);

// meCustomSortDriestClosestPlant(a, b): the qsort order of two plant entries: the drier plant first (a NaN water
// level counts as drier), then the closer.
int32_t meCustomSortDriestClosestPlant(const void* a, const void* b) {
  const auto* plantA = static_cast<const entityStrategyPinataAnimalIdWaterPlantRef_s*>(a);
  const auto* plantB = static_cast<const entityStrategyPinataAnimalIdWaterPlantRef_s*>(b);
  const float waterA = support::supportPinataMsg_Send_GetWaterMeter(plantA->plant)->level;
  const float waterB = support::supportPinataMsg_Send_GetWaterMeter(plantB->plant)->level;
  if (!(waterA <= waterB)) {
    return -1;
  }
  if (!(waterA >= waterB)) {
    return 1;
  }
  const float distanceA = plantA->distSqrd;
  const float distanceB = plantB->distSqrd;
  if (distanceA > distanceB) {
    return -1;
  }
  if (distanceA < distanceB) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_824A4238, meCustomSortDriestClosestPlant);

// The search flags meFindClose takes: plants only.
scene::scenePinataSearchFlags_s ClassesPlants() {
  scene::scenePinataSearchFlags_s classes{};
  classes.attributes = kClassPlants;
  classes.locations = 0;
  classes.ignore = 0;
  return classes;
}

// Sub state 100: every plant within the owner's search radius that can be watered (the current one passed to the
// filter) goes on the list with its squared distance from the gardener, sorted driest and closest first. An empty list
// counts a round.
void FindPlants(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  // Retail quirk: without an owner the radius is read at guest address 1296.
  const float radius = *stats::statsActorCommonGetSearchRadius(JuiceStats(actor));
  scene::scenePinataSearchFlags_s classes = ClassesPlants();
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  // The original picks its match from a tag class it has just set to none (46) and a tag of 1, so it passes no match.
  avatar::avatarInst_s* current = strategy->_water.plantToWater;
  ds::dsList2_s found;
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  scene::meFindClose(actor->scene, actor, nullptr, 0, nullptr, nullptr, &classes, 0, radius, nullptr, 1, meCustomSearchCanBeWatered, current, &found);
  ds::dsList2_s* list = &strategy->_water.plantList;
  ds::dsList2Destruct(list);
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(entityStrategyPinataAnimalIdWaterPlantRef_s)), found.listSize, 0);
  uint8_t* const end = found.top;
  uint8_t* entry = found.base;
  if (entry < end) {
    const ml::mlVec place = pos;
    for (; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
      avatar::avatarInst_s* plant = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry);
      avatar::avatarPosGet(plant, &pos);
      auto* block = static_cast<entityStrategyPinataAnimalIdWaterPlantRef_s*>(ds::dsList2Insert(list));
      const ml::mlVec delta = place - pos;
      block->plant = plant;
      block->distSqrd = LengthSq(delta);
    }
  }
  ds::dsList2Destruct(&found);
  if (list->top == list->base) {
    strategy->_water.numEmptySearches += 1;
    return;
  }
  strategy->_water.numEmptySearches = 0;
  uint8_t* first = list->base;
  if (static_cast<uint8_t*>(list->top) > first) {
    crt::qsort(first, list->listSize, list->blockSize, meCustomSortDriestClosestPlant);
  }
}

// Sub state 55: with rounds to spare the gardener wanders to a point near him (within the parameters' radius bounds);
// after that he looks for any plant that can be watered: an awake gardener is directed to it as a job and is done, a
// sleeping one tries 1191. Without either he says he is out of work and is done (43).
void Wander(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, const WaterParams_s* params) {
  ds::dsList2Destruct(&strategy->_water.plantList);
  if (strategy->_water.numEmptySearches < params->rounds) {
    ml::mlVec pos;
    ml::mlVec spot;
    avatar::avatarPosGet(actor, &pos);
    if (support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &spot, &pos, 1, 0, 0, 0, params->wanderNear, params->wanderFar) != 0) {
      entityStrategyPinataAnimalMoveContext_s move;
      DefaultMoveContext(&move, strategy);
      move.urgency = 1.0f;
      meMoveToPosition(&move, &spot);
      return;
    }
  } else {
    scene::scenePinataSearchFlags_s classes = ClassesPlants();
    const int32_t tagClass = kTagClassNone;
    avatar::avatarInst_s* plant = scene::meFindClose(actor->scene, actor, nullptr, 0, scene::meMatchPinataClass, &tagClass, &classes, 0, 0.0f, nullptr, 1, meCustomSearchCanBeWatered, nullptr, nullptr);
    strategy->_water.plantToWater = plant;
    if (plant != nullptr) {
      if (ActorBodyFlag(actor, kBodyAwake) != 0) {
        strategy->_water.numEmptySearches = 0;
        const uint32_t user = live::liveGetLocalUser();
        const uint32_t key = live::liveUserIsInSession(user) != 0 ? live::liveUserGroupGetSessionKey(user, 0) : 0xFFFFFFFFu;
        support::supportPinataMsg_Send_DirectedTowardsAvatar(actor, plant, key);
        entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateDone);
        return;
      }
      TryToDo(strategy, kStrategyAfterWatering);
    }
  }
  support::supportPinataHelperSendOutOfWorkAlert(actor, strategy);
  entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateDone);
}

}  // namespace

// entityStrategyPinataAnimalIdWaterMessage(strategy, msg): an avatar removed or taken away (160, 316, 317) is
// forgotten. When a watering goal ends the plant is told at its position: watered (81, remembered as watered and
// tried, and the player's watering stat set) or missed (82, remembered as tried), credited to the player.
void entityStrategyPinataAnimalIdWaterMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const uint32_t id = msg->id;
  if (id == kMsgAvatarRemoved || id == kMsgYoinkA || id == kMsgYoinkB) {
    meEntityStrategyPinataAnimalIdWaterYoinkAvatar(strategy, reinterpret_cast<MsgAvatar_s*>(msg)->avatar);
    return;
  }
  if (id != kMsgGoalDone || strategy->_water.plantToWater == nullptr) {
    return;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(strategy->_water.plantToWater, &pos);
  support::supportPinataMsg_Send_GetWaterMeter(strategy->_water.plantToWater);
  const uint16_t goal = reinterpret_cast<actor::actorStrategyMsgAction_s*>(msg)->action->kind;
  if (goal == kGoalIdMissed) {
    requirements::requirementsMemoryRememberEvent(kEventTriedToWater, actor, actor, 1);
    support::supportPinataMsg_Send_Water(strategy->_water.plantToWater, &pos, 0, kWaterKindMissed, player::playerInstGetCurrentPlayer());
    return;
  }
  if (goal != kGoalIdWatered) {
    return;
  }
  support::supportPinataMsg_Send_Water(strategy->_water.plantToWater, &pos, 0, kWaterKindWatered, player::playerInstGetCurrentPlayer());
  requirements::requirementsMemoryRememberEvent(kEventWatered, actor, actor, 1);
  requirements::requirementsMemoryRememberEvent(kEventTriedToWater, actor, actor, 1);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatWatered);
}
DETIP_NATIVE(sub_824A36E0, entityStrategyPinataAnimalIdWaterMessage);

// entityStrategyPinataAnimalIdWaterPlantRef_Serialise(stream, ref): a plant to water (8 bytes on the guest): plant,
// distSqrd.
int32_t entityStrategyPinataAnimalIdWaterPlantRef_Serialise(serialise::serialiseStream_s* stream, entityStrategyPinataAnimalIdWaterPlantRef_s* ref) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityStrategyPinataAnimalIdWaterPlantRef_s)));
  RWPointer(stream, &ref->plant, "plant");
  RWFloat(stream, &ref->distSqrd, "distSqrd");
  return 1;
}
DETIP_NATIVE(sub_824A4398, entityStrategyPinataAnimalIdWaterPlantRef_Serialise);

// entityStrategyPinataAnimalIdWaterCanDo(strategy): 1 for an awake gardener that is not sleepy or was called, else 0.
float entityStrategyPinataAnimalIdWaterCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  if (actor->_pinata.tag != kTagGardener || BodyFlag(body, kBodyAwake) == 0) {
    return 0.0f;
  }
  if (BodyFlag(body, kBodySleepy) != 0 && BodyFlag(body, kBodyWaterCalled) == 0) {
    return 0.0f;
  }
  return 1.0f;
}
DETIP_NATIVE(sub_824A3170, entityStrategyPinataAnimalIdWaterCanDo);

// entityStrategyPinataAnimalIdWaterIntendToDo(strategy): a noticed plant that can be watered is taken (1); without one,
// 1 unless the gardener was called (the call is then taken back, 0).
float entityStrategyPinataAnimalIdWaterIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  actor::actorBodyInst_s* body = Body(strategy);
  avatar::avatarInst_s* noticed = strategy->_selectorTryToDoTargets.avatar;
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  strategy->_water.plantToWater = nullptr;
  if (noticed != nullptr) {
    if (meCustomSearchCanBeWatered(nullptr, noticed) != 0) {
      strategy->_water.plantToWater = noticed;
      return 1.0f;
    }
    return 0.0f;
  }
  if (BodyFlag(body, kBodyWaterCalled) == 0) {
    return 1.0f;
  }
  BodyFlag(body, kBodyWaterCalled) = 0;
  return 0.0f;
}
DETIP_NATIVE(sub_824A31C0, entityStrategyPinataAnimalIdWaterIntendToDo);

// entityStrategyPinataAnimalIdWaterInit(strategy): the actor's step scale back to 1, then the start state.
void entityStrategyPinataAnimalIdWaterInit(entityStrategyPinataAnimalInst_s* strategy) {
  Actor(strategy)->_timer.scalar = 1.0f;
  entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateStart);
}
DETIP_NATIVE(sub_824A3268, entityStrategyPinataAnimalIdWaterInit);

// entityStrategyPinataAnimalIdWaterRelease(strategy): the plant list destroyed, sub state cleared.
void entityStrategyPinataAnimalIdWaterRelease(entityStrategyPinataAnimalInst_s* strategy) {
  ds::dsList2Destruct(&strategy->_water.plantList);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_824A3280, entityStrategyPinataAnimalIdWaterRelease);

// entityStrategyPinataAnimalIdWater_meSetSubState(strategy, subState): 3 takes the next plant off the list (none left:
// the water call is answered) and walks in front of it; 55 wanders or looks further afield; 91 starts counting rounds;
// 100 finds the plants to water; 151 rests 1 to 3 seconds (a round); 167 waters.
void entityStrategyPinataAnimalIdWater_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const WaterParams_s* params = ParamsGet<WaterParams_s>(strategy, kStrategyWater);
  strategy->subState = static_cast<int32_t>(subState);
  switch (subState) {
    case kStateGoToPlant: {
      if (strategy->_water.plantToWater == nullptr) {
        ds::dsList2_s* list = &strategy->_water.plantList;
        if (list->top == list->base) {
          BodyFlag(body, kBodyWaterCalled) = 0;
        } else {
          // dsList2 pop, inlined: the last block taken.
          uint8_t* last = static_cast<uint8_t*>(list->top) - list->blockSize;
          strategy->_water.plantToWater = reinterpret_cast<entityStrategyPinataAnimalIdWaterPlantRef_s*>(last)->plant;
          list->listSize = static_cast<uint16_t>(list->listSize + 0xFFFF);
          list->top = last;
        }
      }
      avatar::avatarInst_s* plant = strategy->_water.plantToWater;
      if (plant == nullptr) {
        return;
      }
      support::supportPinataActorStrategyMoveToFrontOfTarget(strategy, plant, 1, 1, 1, nullptr);
      return;
    }
    case kStateWander:
      Wander(strategy, actor, params);
      return;
    case kStateStart:
      strategy->_water.numEmptySearches = 0;
      return;
    case kStateFindPlants:
      FindPlants(strategy, actor);
      return;
    case kStateRest:
      AddWaitGoal(mind, 1.0f, kRestMost);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      strategy->_water.numEmptySearches += 1;
      return;
    case kStateWatering:
      AddTransitionThenStand(mind, kTransitionWater);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824A3858, entityStrategyPinataAnimalIdWater_meSetSubState);

// entityStrategyPinataAnimalIdWaterTick(strategy): 3 walks to the plant and waters it (167), or with no plant waits
// for the list (none: wanders, 55); 167 goes on to the next plant once watered or the plant is gone; 55 wanders and
// finds plants on arrival (100), rests when the walk failed (151); 100 goes to the plants, 151 wanders again once
// rested, 91 finds plants and 43 picks something else to do.
void entityStrategyPinataAnimalIdWaterTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  uint32_t reached = 0;
  switch (static_cast<uint32_t>(strategy->subState)) {
    case kStateGoToPlant:
      if (strategy->_water.plantToWater == nullptr) {
        entityStrategyPinataAnimalIdWater_meSetSubState(strategy, strategy->_water.plantList.top != strategy->_water.plantList.base ? kStateGoToPlant : kStateWander);
        return;
      }
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached != 0) {
        entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateWatering);
        return;
      }
      strategy->_water.plantToWater = nullptr;
      entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateGoToPlant);
      return;
    case kStateDone:
      DoSomething(strategy);
      return;
    case kStateWander:
      if (entityStrategyPinataAnimalMoveTickX(strategy, &reached) == 0) {
        return;
      }
      if (reached == 0) {
        entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateRest);
        return;
      }
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateFindPlants);
      }
      return;
    case kStateStart:
      entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateFindPlants);
      return;
    case kStateFindPlants:
      entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateGoToPlant);
      return;
    case kStateRest:
      if (GoalListEmpty(mind)) {
        entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateWander);
      }
      return;
    case kStateWatering:
      if (!GoalListEmpty(mind) && strategy->_water.plantToWater != nullptr) {
        return;
      }
      strategy->_water.plantToWater = nullptr;
      entityStrategyPinataAnimalIdWater_meSetSubState(strategy, kStateGoToPlant);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824A32B8, entityStrategyPinataAnimalIdWaterTick);

}  // namespace detip::native::entity
