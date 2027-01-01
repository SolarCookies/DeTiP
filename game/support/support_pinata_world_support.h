#pragma once

// support pinata world, native: what the world support files share: the A* nodes by index, the parts of an actor
// (its body, mind and strategy as the pinata and entity objects they are), the juice and its stats, the scene's pinata
// workspace and garden, and the page list free and message sends the original inlines. Inside
// detip::native::support::world so no other support group's helpers collide with them.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_types.h"
#include "game/astar/astar_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_world_pending.h"

namespace detip::native::support::world {

// Where the actor's own part starts in an actor instance (guest +0x960): the avatar's instance size rounded up to the
// part's alignment (actor_support.h's ActorPartOffset, which this group cannot include beside the scene's types while
// actor_pending.h forward declares scene names the scene module now aliases).
inline uint32_t ActorPartOffset() {
  static const uint32_t offset = [] {
    obj::objSizeInfo_s info{};
    avatar::avatar_meGetSize(&info);
    constexpr uint32_t align = static_cast<uint32_t>(alignof(actor::actorInst_s));
    return (info.instance + align - 1) & ~(align - 1);
  }();
  return offset;
}

// The actor's own part of an actor, and the actor a part belongs to.
inline actor::actorInst_s* ActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + ActorPartOffset());
}

inline avatar::avatarInst_s* AvatarOf(actor::actorInst_s* part) {
  return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(part) - ActorPartOffset());
}

using avatar::AsObj;

// The A* node data of a node index (the node stride times the index past the first node, as the original computes it
// for any index).
inline astar::aStarNodeData_s* NodeOf(const astar::aStarData_s* data, int32_t node) {
  return reinterpret_cast<astar::aStarNodeData_s*>(data->nodes.get() + static_cast<std::ptrdiff_t>(data->nodeStride) * node);
}

// The occupancy count bits of a node's flags (bits 11 up): nonzero when an avatar occupies it.
inline constexpr uint16_t kNodeOccupants = 0xF800;

inline bool IsOccupied(const astar::aStarNodeData_s* node) {
  return (node->flags & kNodeOccupants) != 0;
}

// A node too small for an avatar of `size` (a size of 0, or an unknown free space, never is).
inline bool IsTooSmall(const astar::aStarNodeData_s* node, float size) {
  if (size == 0.0f) {
    return false;
  }
  const float space = node->freeSpaceRadius;
  if (space == 0.0f) {
    return false;
  }
  return size > space;
}

// A node list's node of entry `index` (each a half word holding the node shifted up by one).
inline int32_t ListNode(const astar::aStarNodeList_s* list, int32_t index) {
  const uint8_t* entry = list->nodeList.base.get() + static_cast<std::ptrdiff_t>(list->nodeList.blockSize) * index;
  uint16_t unit = 0;
  std::memcpy(&unit, entry, sizeof(unit));
  return static_cast<int32_t>(unit >> astar::kNodeListUnitNodeShift);
}

// A node list entry written: the node shifted up by one, the partial flag clear.
inline void SetListUnit(void* slot, int32_t node) {
  const uint16_t unit = static_cast<uint16_t>((static_cast<uint32_t>(node) << astar::kNodeListUnitNodeShift) & 0xFFFEu);
  std::memcpy(slot, &unit, sizeof(unit));
}

// The parts of an actor.
inline actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* actor) {
  return ActorOf(actor)->body;
}

inline actor::actorMindInst_s* MindOf(avatar::avatarInst_s* actor) {
  return ActorOf(actor)->mind;
}

inline actor::actorStrategyInst_s* StrategyOf(avatar::avatarInst_s* actor) {
  return ActorOf(actor)->strategy;
}

// A body as the pinata body it is, and a mind as the animal mind it is.
inline pinataactor::pinataactorBodyInst_s* PinataBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body);
}

inline entity::entityBodyPinataInst_s* EntityBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(body);
}

inline entity::entityMindPinataAnimalInst_s* AnimalMindOf(actor::actorMindInst_s* mind) {
  return reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(mind);
}

// A pinata body flag byte (the flag's id is its offset from +1040 of the body).
inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t flag) {
  return PinataBodyOf(body)->flags[flag];
}

using pinatajuice::JuiceOf;

// The stats data of a unit, null without a unit.
inline stats::statsCommon_s* UnitStats(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

// The stats unit let go (the use count the original lowers inline, without a null check).
inline void StatsClose(stats::statsManagerUnit_s* unit) {
  --unit->refCount;
}

// The scene's pinata workspace and its garden.
inline scene::sceneMainPinataWorkspace_s* PinataOf(const app::appScene_s* scene) {
  return scene->game.get();
}

inline garden::gardenMain_s* GardenOf(const app::appScene_s* scene) {
  return scene->game->garden.get();
}

// dsPageListRemove, inlined: the block counted free, its in use word cleared and its queue node pushed on the free
// queue.
inline void FreePageListBlock(ds::dsPageList_s* list, void* block) {
  ++list->numFreeBlocks;
  const uint32_t notInUse = 0;
  std::memcpy(block, &notInUse, sizeof(notInUse));
  ds::dsLinkedQueueNode_s* const node = ds::PageListFreeNode(block);
  if (list->freeListSentinel.last == nullptr) {
    list->freeListSentinel.last = node;
  }
  node->next = list->freeListSentinel.first;
  list->freeListSentinel.first = node;
}

// A message set up with objMsgInit (its body cleared to the id's size).
template <typename Msg>
inline void MsgInit(Msg& msg, uint32_t id) {
  obj::objMsgInit(reinterpret_cast<obj::objMsg_s*>(&msg), id);
}

// A message sent through an object's class (its handler's answer).
template <typename Msg>
inline uint32_t SendMsg(avatar::avatarInst_s* avatar, Msg& msg) {
  obj::objInst_s* inst = AsObj(avatar);
  return inst->func->message(inst, reinterpret_cast<obj::objMsg_s*>(&msg));
}

using avatar::IsLocal;

}  // namespace detip::native::support::world
