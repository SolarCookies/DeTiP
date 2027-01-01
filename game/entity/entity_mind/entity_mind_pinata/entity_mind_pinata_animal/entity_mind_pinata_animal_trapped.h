#pragma once

// entity mind pinata animal trapped, native: whether an animal is trapped or overcrowded: the A* nodes it can still
// reach.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_mind_types.h"

namespace detip::native::entity {

// The context entityMindPinataAnimalTrappedCountNodesCB counts reached nodes in (name proposed): the count, the limit
// it stops the fill at, and the node list the nodes are noted in (through a pointer to it), or null.
struct entityMindPinataAnimalTrappedCountContext_s {
  uint32_t count;
  uint32_t limit;
  Ptr<Ptr<astar::aStarNodeList_s>> list;
};

uint32_t entityMindPinataAnimalTrappedForceCalculateIsTrapped(entityMindPinataAnimalInst_s* mind);
float entityMindPinataAnimalTrappedGetTightnessFraction(entityMindPinataAnimalInst_s* mind);
int32_t entityMindPinataAnimalTrappedCountNodesCB(int32_t node, int32_t previous, uint32_t depth, void* context);
void entityMindPinataAnimalTrappedTick(entityMindPinataAnimalInst_s* mind);

// The animal mind's fields others read and write in place: the trapped test's enabled count (_trapped.enabledRefCount,
// +0x1C0, zero while the test is off) and the home the mind remembers (memoryHome, +0x1C8).
int32_t* entityMindPinataAnimalGetTrappedEnabledCount(actor::actorMindInst_s* mind);
avatar::avatarInst_s* entityMindPinataAnimalGetMemoryHome(const actor::actorMindInst_s* mind);

// The flood fill callback a save may point to given its guest address (native only); has to run once before a save
// holding it is written or read.
void entityMindPinataAnimalTrappedFunctionAddressInstall();

}  // namespace detip::native::entity
