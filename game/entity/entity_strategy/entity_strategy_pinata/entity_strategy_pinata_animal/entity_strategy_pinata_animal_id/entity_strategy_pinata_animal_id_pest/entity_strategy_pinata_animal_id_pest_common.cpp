// entity_strategy_pinata_animal_id_pest_common, native: what the pest strategies share: the list of items a pest goes
// after (built from a search around it and sorted), the path to the next of them, and leaving the garden once the pest
// did enough harm.

#include "core/native.h"
#include "game/entity/entity_strategy/entity_strategy_support_id07.h"
#include "game/scene/scene_pinata_foodsource.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id07;

namespace {

constexpr float kFrontDistanceScale = 2.0f;  // 820E6F80
constexpr uint32_t kBodyLeaving = 1133;      // body flag: the pest leaves the garden
constexpr uint32_t kBodyResident = 1053;     // body flag
constexpr int32_t kStrategyIdSourExit = 1096;
constexpr uint32_t kSearchIgnoreFlagged = 0x800;

// The search context meSortFoodCallback reads (a file static, IDA: unk_83A58F84): the pest's position, then how to
// order the candidates.
struct SortContext_s {
  ml::mlVec position;  // +0
  int32_t mode;        // +12: 1 nearest last, 2 nearest first, else no distance order
  int32_t byStats;     // +16: order by the stats' rank word (+668)
  int32_t byValue;     // +20: order by supportPinataMsg_Send_CalculateValue
  int32_t byResident;  // +24: residents first
};

SortContext_s g_sortContext;

// A candidate's stats rank (the low half of the stats word at +668); none without stats.
uint32_t StatsRank(const avatar::avatarInst_s* avatar) {
  const stats::statsCommon_s* stats = AvatarStats(avatar);
  return stats != nullptr ? statsCommonGetSortRank(stats) & 0xFFFFu : 0u;
}

// meSortFoodCallback(a, b): the qsort order of two candidate avatars (the list's blocks hold pointers to them) by the
// sort context: below 0 puts a first. Each enabled key decides when it differs: value, then stats, then residents,
// then distance. Retail reads a candidate's stats through a null pointer when it has none; natively its rank is 0.
int32_t meSortFoodCallback(const void* a, const void* b) {
  avatar::avatarInst_s* first = *static_cast<const Ptr<avatar::avatarInst_s>*>(a);
  avatar::avatarInst_s* second = *static_cast<const Ptr<avatar::avatarInst_s>*>(b);
  if (g_sortContext.byValue != 0) {
    const uint32_t firstValue = static_cast<uint32_t>(support::supportPinataMsg_Send_CalculateValue(first, 1, 0));
    const uint32_t secondValue = static_cast<uint32_t>(support::supportPinataMsg_Send_CalculateValue(second, 1, 0));
    if (firstValue > secondValue) {
      return -1;
    }
    if (firstValue < secondValue) {
      return 1;
    }
  }
  if (g_sortContext.byStats != 0) {
    const uint32_t firstRank = StatsRank(first);
    const uint32_t secondRank = StatsRank(second);
    if (firstRank > secondRank) {
      return -1;
    }
    if (firstRank < secondRank) {
      return 1;
    }
  }
  if (g_sortContext.byResident != 0) {
    const uint8_t firstResident = BodyFlag(ActorBody(first), kBodyResident);
    const uint8_t secondResident = BodyFlag(ActorBody(second), kBodyResident);
    if (firstResident != 0 && secondResident == 0) {
      return -1;
    }
    if (firstResident == 0 && secondResident != 0) {
      return 1;
    }
  }
  const int32_t mode = g_sortContext.mode;
  if (mode == 1) {
    const float firstDistance = avatar::avatarPosGetDistanceToPointSqr(first, &g_sortContext.position);
    const float secondDistance = avatar::avatarPosGetDistanceToPointSqr(second, &g_sortContext.position);
    if (firstDistance < secondDistance) {
      return -1;
    }
    if (firstDistance > secondDistance) {
      return 1;
    }
    return 0;
  }
  if (mode != 2) {
    return 0;
  }
  const float firstDistance = avatar::avatarPosGetDistanceToPointSqr(first, &g_sortContext.position);
  const float secondDistance = avatar::avatarPosGetDistanceToPointSqr(second, &g_sortContext.position);
  if (firstDistance > secondDistance) {
    return -1;
  }
  if (!(firstDistance < secondDistance)) {
    return 0;  // equal or NaN
  }
  return 1;
}
DETIP_NATIVE(sub_824753D8, meSortFoodCallback);

}  // namespace

// entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(strategy, skipValidFood, outFinished): tries the next
// candidate of the item list. Returns 1 when the list is empty or a path to the candidate was found (it becomes the
// strategy's selected item), else 0; outFinished is set once every candidate failed.
int32_t entityStrategyPinataAnimalIdPestCommonTryPathToNextItem(entityStrategyPinataAnimalInst_s* strategy, uint32_t skipValidFood, uint32_t* outFinished) {
  *outFinished = 0;
  avatar::avatarInst_s* actor = Actor(strategy);
  if (support::supportPinataAStarHasPathingFailedLots(actor) != 0) {
    return 0;
  }
  entityStrategyPinataAnimalPestTargetItem_s& items = strategy->_pestTargetItem;
  ds::dsList2_s& list = items.itemList;
  if (static_cast<uint8_t*>(list.top) == static_cast<uint8_t*>(list.base)) {
    return 1;
  }
  const uint32_t index = static_cast<uint32_t>(items.itemIndex);
  if (index >= list.listSize) {
    *outFinished = 1;
    return 0;
  }
  avatar::avatarInst_s* item = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(static_cast<uint8_t*>(list.base) + list.blockSize * index);
  bool found = false;
  if (support::supportPinataMsg_Send_IsAvailableForInteraction(item) != 0) {
    if (skipValidFood == 0 || scene::scenePinataFoodSourceGetValid(support::supportPinataMsg_Send_GetFoodSource(item)) == 0) {
      ml::mlVec pos;
      avatar::avatarPosGet(item, &pos);
      avatar::avatarInst_s* owner = Actor(strategy);
      actor::actorBodyInst_s* body = ActorBody(owner);
      avatar::avatarInst_s* bodyOwner = body->actor;
      const float radius = bodyOwner->scale.z * body->radius;
      if (support::supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, &pos, nullptr, item, 1, 0, 0.0f, radius * kFrontDistanceScale) != 0) {
        ml::mlVec actorPos;
        avatar::avatarPosGet(actor, &actorPos);
        ds::dsList_s* path = nullptr;
        found = support::supportPinataAStarReachCanPathFromActorToPosition(&path, actor, &actorPos, &pos, 0) != 0;
      }
    }
  }
  if (found) {
    items.selectedItem = item;
    return 1;
  }
  const uint32_t next = static_cast<uint32_t>(items.itemIndex) + 1;
  items.itemIndex = static_cast<int32_t>(next);
  if (next >= list.listSize) {
    *outFinished = 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82475080, entityStrategyPinataAnimalIdPestCommonTryPathToNextItem);

// entityStrategyPinataAnimalIdPestCommonBuildItemList(strategy, ownerId, tagClass, classType, callback, sortMode,
// sortByStats, sortByValue, includeFlagged, sortByResident): fills the strategy's item list with the avatars around
// the actor the callback accepts (given the actor as its context), sorted by meSortFoodCallback. Returns the number
// found; an empty list is destroyed.
int32_t entityStrategyPinataAnimalIdPestCommonBuildItemList(entityStrategyPinataAnimalInst_s* strategy, int32_t ownerId, int32_t tagClass, uint32_t classType, scene::scenePinataSearchExtraFunc callback, int32_t sortMode, int32_t sortByStats, int32_t sortByValue, uint32_t includeFlagged, int32_t sortByResident) {
  avatar::avatarInst_s* actor = Actor(strategy);
  ds::dsList2_s* list = &strategy->_pestTargetItem.itemList;
  // The search's two parameter blocks on the original's stack: the callback's context (the actor first) and the
  // flags (the third word the original leaves as its stack had it; here clear).
  entityStrategyPinataAnimalIdPestSearchContext_s context{actor, 0};
  scene::scenePinataSearchFlags_s flags{includeFlagged == 0 ? kSearchIgnoreFlagged : 0u, 4, 0};
  const int32_t found = scene::_scenePinataSearchFindAllInRangeCustom(actor->scene, actor, nullptr, 1, tagClass, classType, 0, nullptr, 0.0f, &flags, callback, &context, list, 0);
  if (found == 0) {
    ds::dsList2Destruct(list);
    return found;
  }
  avatar::avatarPosGet(actor, &g_sortContext.position);
  g_sortContext.mode = sortMode;
  g_sortContext.byStats = sortByStats;
  g_sortContext.byValue = sortByValue;
  g_sortContext.byResident = sortByResident;
  if (static_cast<uint8_t*>(list->top) > static_cast<uint8_t*>(list->base)) {
    crt::qsort(list->base, list->listSize, list->blockSize, meSortFoodCallback);
  }
  strategy->_pestTargetItem.owningStrategy = ownerId;
  return found;
}
DETIP_NATIVE(sub_824751E8, entityStrategyPinataAnimalIdPestCommonBuildItemList);

// entityStrategyPinataAnimalIdPestExitGardenIfNeeded(strategy, chooseNext): once one of the pest's three harm counters
// reached its stats' limit and its leave timer ran out it is marked to leave and, with chooseNext, picks what to do
// next (a sour pest tries strategy 1096 first). Returns whether it leaves.
int32_t entityStrategyPinataAnimalIdPestExitGardenIfNeeded(entityStrategyPinataAnimalInst_s* strategy, uint32_t chooseNext) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const stats::statsActorAnimal_s* stats = AnimalStats(actor);
  const entityStrategyPinataAnimalPestSelectBehaviour_s& pest = strategy->_pestSelectBehaviour;
  const bool belowLimits = pest.numTimesBadBehaviourDone < statsActorAnimalGetPestMaxBadBehaviours(stats) && pest.numTimesCoughDone < statsActorAnimalGetPestMaxCoughs(stats) && pest.numTimesSecondaryBehavioursDone < statsActorAnimalGetPestMaxSecondaryBehaviours(stats);
  if (belowLimits) {
    return 0;
  }
  if (pest.leaveTimer > 0.0f) {
    return 0;
  }
  BodyFlag(ActorBody(actor), kBodyLeaving) = 1;
  if (chooseNext != 0) {
    if (support::supportPinataMsg_Send_IsPestSour(actor) == 0 || entityStrategyPinataSelectorTryToDo(strategy, kStrategyIdSourExit, &strategy->_selector) == 0) {
      entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_824752F0, entityStrategyPinataAnimalIdPestExitGardenIfNeeded);

}  // namespace detip::native::entity
