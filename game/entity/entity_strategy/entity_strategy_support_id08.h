#pragma once

// entity strategy, native: helpers the id08 part's strategy files share besides entity_strategy_support.h (stage 1
// entity_strategy_support2.h; gathered into the support header when the module is done): the pinata body's flag bytes,
// the actor's juice and stats, what every pest harm ends with (the item list dropped, the harm strategies blocked, the
// harm counted, cheering or disappointment), a food source claimed, the play message and the sub selector a strategy
// keeps for a group of strategies.

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_choose.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id08.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity::strategy::id08 {

// The pinata body's flag bytes start at body +1040 (pinataactorBodyInst_s flags); stage 1 names each by its offset.
inline constexpr uint32_t kBodyFlagsOffset = 1040;
inline constexpr uint32_t kBodySick = 1048;
inline constexpr uint32_t kBodyResident = 1053;
inline constexpr uint32_t kBodyHungry = 1060;
inline constexpr uint32_t kBodyTamed = 1118;
inline constexpr uint32_t kBodyRested = 1120;   // clear: a normal or hungry animal is rested
inline constexpr uint32_t kBodyLeaving = 1133;
inline constexpr uint32_t kBodyInGarden = 1139;

inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t offset) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[offset - kBodyFlagsOffset];
}

inline uint8_t& BodyFlag(avatar::avatarInst_s* actor, uint32_t offset) {
  return BodyFlag(ActorBody(actor), offset);
}

// An avatar of tag class 0 (an animal; avatar +136, which stage 1 calls its type) whose animal body is a wildcard (body
// +2936) is left alone by the pests' filters.
inline bool IsWildcardAnimal(avatar::avatarInst_s* avatar) {
  return avatar->_pinata.tagClass == 0 && AnimalBody(avatar)->isWildcard != 0;
}

// The pinata attack timer counted down by the actor's step, down to 0 (fsel on its negation): what is left.
inline float CountDown(float* timer, const avatar::avatarInst_s* actor) {
  const float left = *timer - actor->_timer.secs;
  const float next = -left >= 0.0f ? 0.0f : left;
  *timer = next;
  return next;
}

// A float field tested as the word it is (nonzero bits, so -0 counts as set), as the original tests the timers.
inline bool WordSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

using pinatajuice::JuiceOf;

inline stats::statsCommon_s* AvatarStats(avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return juice->statsUnit->common;
}

// The pinata actor's own part of an actor (guest +0xAA0), after its actor part (as pinataactor_support.h finds it,
// which this part does not include: its pending header clashes with this module's declarations for now).
inline pinataactor::pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + PartOffset<pinataactor::pinataactorInst_s>(actor::ActorInstanceSize()));
}

// The actor's parameters as the pests read them (actor +0xAD0, the pinata actor's juice's stats unit, its +0), or null.
inline stats::statsCommon_s* ActorParams(avatar::avatarInst_s* actor) {
  stats::statsManagerUnit_s* unit = PinataActorOf(actor)->juice.statsUnit;
  return unit != nullptr ? static_cast<stats::statsCommon_s*>(unit->common) : nullptr;
}

// The pest harm strategies (1168 is the id they block) stay blocked for the parameters' delay once one ran. The
// original reads the delay through a null record at guest address 0 when the actor has none.
inline constexpr int32_t kStrategyPestHarm = 1168;

inline void BlockHarm(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalSelectorBlockStrategyForTime(strategy, kStrategyPestHarm, *stats::statsActorAnimalGetPestHarmDelay(ActorParams(Actor(strategy))));
}

// The item list dropped (its owner reset first).
inline void DropItemList(entityStrategyPinataAnimalInst_s* strategy) {
  strategy->_pestTargetItem.owningStrategy = kStrategyIdNone;
  ds::dsList2Destruct(&strategy->_pestTargetItem.itemList);
}

// A pest harm done: the harm strategies blocked, the harm's counter counted, and unless the pest now leaves the garden
// it picks something else to do.
inline void PestHarmDone(entityStrategyPinataAnimalInst_s* strategy, int32_t* counter) {
  BlockHarm(strategy);
  ++*counter;
  if (entityStrategyPinataAnimalIdPestExitGardenIfNeeded(strategy, 1) == 0) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
  }
}

// An item taken out of the item list, as the pests inline it: found by its pointer (the list's blocks are avatar
// pointers), the blocks after it moved down, and the next index kept on the same candidate.
inline void RemoveListedItem(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* item) {
  ds::dsList2_s* list = &strategy->_pestTargetItem.itemList;
  uint8_t* end = list->top;
  int32_t index = 0;
  uint8_t* block = list->base;
  while (block < end && *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block) != item) {
    block += sizeof(Ptr<avatar::avatarInst_s>);
    ++index;
  }
  if (block >= end) {
    return;
  }
  const uint32_t size = list->blockSize;
  uint8_t* removed = static_cast<uint8_t*>(list->base) + size * static_cast<uint32_t>(index);
  uint8_t* last = static_cast<uint8_t*>(list->top) - size;
  if (removed < last) {
    std::memmove(removed, removed + size, static_cast<size_t>(last - removed));
  }
  list->listSize = static_cast<uint16_t>(list->listSize - 1);
  list->top = static_cast<uint8_t*>(list->top) - list->blockSize;
  if (index < strategy->_pestTargetItem.itemIndex) {
    --strategy->_pestTargetItem.itemIndex;
  }
}

// The goals of a pest that did its harm: stand, wait 0.75 to 1.5 seconds, cheer.
inline void AddCheerGoals(actor::actorMindInst_s* mind) {
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddWaitGoal(mind, 0.75f, 1.5f);
  AddTransitionThenStand(mind, kTransitionCheer);
}

// The goals of a pest that failed: stand, look disappointed.
inline void AddDisappointGoals(actor::actorMindInst_s* mind) {
  AddGoal(mind, actor::actorMindGoalId_GetStanding);
  AddTransitionThenStand(mind, kTransitionDisappoint);
}

using entity::DoSomething;
using entity::TryToDo;

// A food source held, edible and in the partition, claimed: its use count (5 bits at 0x0F800000 of its flags) counted
// up. False when it cannot be claimed.
inline constexpr uint32_t kSourceInPartition = 0x00040000;
inline constexpr uint32_t kSourceHeld = 0x00400000;
inline constexpr uint32_t kSourceEdible = 0x00200000;
inline constexpr uint32_t kSourceUses = 0x0F800000;

inline bool FoodSourceClaimable(const scene::scenePinataFoodSource_s* source) {
  const uint32_t flags = source->flags;
  return (flags & kSourceInPartition) != 0 && (flags & kSourceHeld) != 0 && (flags & kSourceEdible) != 0;
}

inline void FoodSourceAddUse(scene::scenePinataFoodSource_s* source) {
  const uint32_t flags = source->flags;
  source->flags = (flags & ~kSourceUses) | (((flags & 0xFF800000u) + 0x00800000u) & kSourceUses);
}

// The food source the eat strategy eats, claimed by it (the eat's foodSource and hasOpenedFoodSourceRef).
inline void EatClaim(entityStrategyPinataAnimalInst_s* strategy, scene::scenePinataFoodSource_s* source) {
  strategy->_eat.foodSource = source;
  strategy->_eat.hasOpenedFoodSourceRef = 1;
}

// A message with words after its id, as most of the strategies' messages are.
struct MsgWords_s {
  obj::objMsg_s header;
  uint32_t arg[4];
};

// A message with an avatar after its id.
struct MsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

// A message sent to an avatar through its class's message slot.
inline void SendToAvatar(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  actor::SendMsg(avatar, msg);
}

// The play message (586) sent to the leader: the sender, what happens (4: joined) and a value.
inline constexpr uint32_t kMsgPlay = 586;

struct MsgPlay_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> sender;
  uint32_t event;
  uint32_t value;
};

inline void SendPlayMessage(avatar::avatarInst_s* leader, avatar::avatarInst_s* actor, uint32_t event, uint32_t value) {
  MsgPlay_s msg;
  obj::objMsgInit(&msg.header, kMsgPlay);
  msg.sender = actor;
  msg.event = event;
  msg.value = value;
  SendToAvatar(leader, &msg.header);
}

// 1 when any strategy of a sub selector's group can be done (the selector's can do table built), else 0.
template <uint32_t Count>
float SubSelectorCanDo(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSubSelector_s<Count>* sub) {
  entityStrategyPinataSelector_s* selector = &sub->_selector;
  const int32_t any = meBuildCanDoTable(strategy, Actor(strategy), selector, selector->runtime, &selector->totalWeight);
  return any != 0 ? 1.0f : 0.0f;
}

// 1 when the sub selector picked a strategy of its group (kept as its selected strategy), else 0.
template <uint32_t Count>
float SubSelectorIntendToDo(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSubSelector_s<Count>* sub) {
  if (entityStrategyPinataSelectorSelect(&sub->_selector, strategy, &sub->selectedStrategyId) != 0) {
    strategy->dontSwapTargetHandles = 1;
    return 1.0f;
  }
  return 0.0f;
}

}  // namespace detip::native::entity::strategy::id08
