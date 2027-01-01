// avatar_vertexpath_branch, native: the branches of an avatar's vertex path (the ways along a perch or path object): who
// occupies them, in which direction, and which occupant is ahead.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_vertexpath_support.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_serialise.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

// The actor mind states that walk a branch one way or the other.
constexpr int32_t kStateWalkForward = 145;
constexpr int32_t kStateWalkForwardB = 28;
constexpr int32_t kStateWalkBackward = 144;
constexpr int32_t kStateWalkBackwardB = 27;

constexpr float kNoneYet = -1.0f;  // 0x820F5ABC

constexpr const char* kNameIsDisabled = "isDisabled";                // 0x82115D44
constexpr const char* kNameAllowNewOccupants = "allowNewOccupants";  // 0x82115D50
constexpr const char* kNameMaxFreeCount = "maxFreeCount";            // 0x82115D64
constexpr const char* kNameFreeCount = "freeCount";                  // 0x82115D74
constexpr const char* kNameOccupiedList = "occupiedList";            // 0x82115D80
constexpr const char* kNameListItem = "listItem";                    // 0x82115D90
constexpr const char* kNameCurrentDirection = "currentDirection";    // 0x82115D9C

int32_t NormaliseDirection(int32_t direction) {
  return direction == kVertexPathDirectionForwardA || direction == kVertexPathDirectionForwardB ? kVertexPathDirectionForward : direction;
}

// The occupant in a block of a branch's occupied list.
Ptr<avatarInst_s>* Occupant(uint8_t* block) {
  return reinterpret_cast<Ptr<avatarInst_s>*>(block);
}

}  // namespace

// avatarVertexPathGetCurrentBranchForActor(actor): the runtime branch of the asset node of the actor's current visit,
// or null. (Without any visit the original reads the visit at address 0; natively that is null.)
avatarVertexPathBranch_s* avatarVertexPathGetCurrentBranchForActor(avatarInst_s* actor) {
  const avatarVertexPathVisit_s* visit = CurrentVisit(actor::actorInstGetBody(actor));
  if (visit == nullptr) {
    return nullptr;
  }
  const int32_t node = visit->node;
  avatarInst_s* avatar = visit->avatar;
  if (node == -1) {
    return nullptr;
  }
  const db::dbVertexPath_s* data = avatar->_vertexPath.vertexPath;
  const uint32_t id = data->vertexNodeList[node].pathId;
  return &avatar->_vertexPath.branch[id];
}
DETIP_NATIVE(sub_821ED250, avatarVertexPathGetCurrentBranchForActor);

// avatarVertexPathBranchIsAvailable(branch, direction): whether the branch takes another occupant going direction.
int32_t avatarVertexPathBranchIsAvailable(const avatarVertexPathBranch_s* branch, int32_t direction) {
  if (branch->isDisabled != 0 || branch->maxFreeCount <= 0 || branch->allowNewOccupants == 0) {
    return 0;
  }
  const int32_t wanted = NormaliseDirection(direction);
  if (branch->freeCount <= 0) {
    return 0;
  }
  const int32_t current = branch->currentDirection;
  return current == kVertexPathDirectionAny || wanted == kVertexPathDirectionAny || current == wanted ? 1 : 0;
}
DETIP_NATIVE(sub_821ED2B8, avatarVertexPathBranchIsAvailable);

// avatarVertexPathBranchIncreaseMaxOccupancy(branch, max): the branch's maximum occupancy set (its free slots moved by
// the change), its occupied list made when it first takes any.
void avatarVertexPathBranchIncreaseMaxOccupancy(avatarVertexPathBranch_s* branch, int32_t max) {
  const int32_t old = branch->maxFreeCount;
  const int32_t free = branch->freeCount;
  branch->maxFreeCount = max;
  branch->freeCount = max - old + free;
  if (max > 0 && branch->occupiedList == nullptr) {
    branch->occupiedList = ds::dsListAllocX(static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), max);
  }
}
DETIP_NATIVE(sub_821ED328, avatarVertexPathBranchIncreaseMaxOccupancy);

// avatarVertexPathBranchOccupy(branch, actor, direction): the actor takes a slot of the branch going direction; going one
// of the two ways it looks for the occupant in front of it.
void avatarVertexPathBranchOccupy(avatarVertexPathBranch_s* branch, avatarInst_s* actor, int32_t direction) {
  --branch->freeCount;
  *Occupant(static_cast<uint8_t*>(ds::dsListInsert(&branch->occupiedList))) = actor;
  const int32_t going = NormaliseDirection(direction);
  branch->currentDirection = going;
  if (going == kVertexPathDirectionForward || going == kVertexPathDirectionBackward) {
    avatarVertexPathFindAndStoreInFrontAvatar(actor);
  }
}
DETIP_NATIVE(sub_821ED388, avatarVertexPathBranchOccupy);

// avatarVertexPathBranchUnOccupy(branch, actor): every entry of actor taken off the branch (one slot freed when any
// was); for an actor of this box the branch's direction is worked out again. 1 when the actor was on it.
int32_t avatarVertexPathBranchUnOccupy(avatarVertexPathBranch_s* branch, avatarInst_s* actor) {
  const ds::dsList_s* occupants = branch->occupiedList;
  uint32_t count = occupants != nullptr ? occupants->listSize : 0u;
  int32_t found = 0;
  for (uint32_t i = 0; i < count; ++i) {
    ds::dsList_s* list = branch->occupiedList;
    uint8_t* entry = list->base + static_cast<uint32_t>(list->blockSize) * i;
    if (Occupant(entry)->get() == actor) {
      ds::dsListRemoveBlockQuick(list, entry);
      --count;
      found = 1;
      --i;
    }
  }
  if (found != 0) {
    ++branch->freeCount;
  }
  const obj::gameIdComplete_s& id = actor->objectInstance._id.complete;
  if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1) {
    avatarVertexPathBranchUpdateDirection(branch);
  }
  return found;
}
DETIP_NATIVE(sub_821ED3F0, avatarVertexPathBranchUnOccupy);

// avatarVertexPathBranchIsOccupantAheadOfActor(branch, actor, occupant): whether occupant is further along the branch
// than actor in its direction (forward: further; backward: less far). 0 for a branch without a direction.
int32_t avatarVertexPathBranchIsOccupantAheadOfActor(avatarVertexPathBranch_s* branch, avatarInst_s* actor, avatarInst_s* occupant) {
  const int32_t direction = branch->currentDirection;
  if (direction != kVertexPathDirectionForward && direction != kVertexPathDirectionBackward) {
    return 0;
  }
  const float own = avatarVertexPathBranchGetDistanceAlongPath(branch, actor);
  const float other = avatarVertexPathBranchGetDistanceAlongPath(branch, occupant);
  if (direction == kVertexPathDirectionForward) {
    return other > own ? 1 : 0;
  }
  return other < own ? 1 : 0;
}
DETIP_NATIVE(sub_821ED7B0, avatarVertexPathBranchIsOccupantAheadOfActor);

// avatarVertexPathBranch_Serialise(stream, branch): its flags and counts, its occupied list and its direction. Retail
// quirk: the direction's result is not kept in the stream's success.
int32_t avatarVertexPathBranch_Serialise(serialiseStream_s* stream, avatarVertexPathBranch_s* branch) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(avatarVertexPathBranch_s)));
  serialise::RWBool(stream, &branch->isDisabled, kNameIsDisabled);
  serialise::RWBool(stream, &branch->allowNewOccupants, kNameAllowNewOccupants);
  serialise::RWInt(stream, &branch->maxFreeCount, kNameMaxFreeCount);
  serialise::RWInt(stream, &branch->freeCount, kNameFreeCount);
  for (uint8_t* item = ds::dsListSerialiseInitX(stream, &branch->occupiedList, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), kNameOccupiedList, 0); item != nullptr; item = ds::dsListSerialiseLoopX(stream, branch->occupiedList, item)) {
    serialise::RWPointer(stream, Occupant(item), kNameListItem);
  }
  serialise::RWIntLeaveSuccess(stream, &branch->currentDirection, kNameCurrentDirection);
  return 1;
}
DETIP_NATIVE(sub_821ED920, avatarVertexPathBranch_Serialise);

// avatarVertexPathBranchUpdateDirection(branch): an empty branch takes any direction and new occupants; a branch going
// one way turns to forward when every occupant walks forward, or to backward when every one walks backward (and is
// open to new occupants either way).
void avatarVertexPathBranchUpdateDirection(avatarVertexPathBranch_s* branch) {
  ds::dsList_s* occupants = branch->occupiedList;
  const int32_t direction = branch->currentDirection;
  const uint32_t count = occupants != nullptr ? occupants->listSize : 0u;
  if (count == 0) {
    branch->currentDirection = kVertexPathDirectionAny;
    branch->allowNewOccupants = 1;
    return;
  }
  if (direction != kVertexPathDirectionForward && direction != kVertexPathDirectionBackward) {
    return;
  }
  uint32_t forward = 0;
  uint32_t backward = 0;
  const uint32_t blockSize = occupants->blockSize;
  uint8_t* first = occupants->base;
  for (uint32_t i = 0; i < count; ++i) {
    avatarInst_s* actor = *Occupant(first + blockSize * i);
    const int32_t state = entity::entityStrategyPinataAnimalGetSubState(actor);
    if (state == kStateWalkForward || state == kStateWalkForwardB) {
      ++forward;
    } else if (state == kStateWalkBackward || state == kStateWalkBackwardB) {
      ++backward;
    }
  }
  if (forward == count) {
    branch->allowNewOccupants = 1;
    branch->currentDirection = kVertexPathDirectionForward;
    return;
  }
  if (backward == count) {
    branch->allowNewOccupants = 1;
    branch->currentDirection = kVertexPathDirectionBackward;
  }
}
DETIP_NATIVE(sub_821ED848, avatarVertexPathBranchUpdateDirection);

// avatarVertexPathBranchGetDistanceAlongPath(branch, actor): how far along the path the actor is: the distance of the
// node it is at, plus, when it came from another node, the share of the node gap the game works out from the actor's
// squared distances to the two nodes. 0 without a current visit.
float avatarVertexPathBranchGetDistanceAlongPath(avatarVertexPathBranch_s* branch, avatarInst_s* actor) {
  actor::actorBodyInst_s* body = actor::actorInstGetBody(actor);
  const avatarVertexPathVisit_s* visit = CurrentVisit(body);
  mlVec pos;
  avatarPosGet(actor, &pos);
  if (visit == nullptr) {
    return 0.0f;
  }
  const int32_t index = visit->node;
  if (index == -1) {
    return 0.0f;
  }
  const db::dbVertexPathNode_s* nodes = visit->avatar->_vertexPath.vertexPath->vertexNodeList;
  const db::dbVertexPathNode_s& node = nodes[index];
  const int32_t previous = actor::actorBodyGetVertexPathPreviousNode(body);
  const float distance = static_cast<float>(node.distanceToDest[db::kVertexPathDestEntry]);
  if (previous == -1) {
    return distance;
  }
  const db::dbVertexPathNode_s& other = nodes[previous];
  const float toNode = DistanceSq(pos, node.pos);
  const float toOther = DistanceSq(pos, other.pos);
  const float gap = DistanceSq(node.pos, other.pos);
  const float share = gap / (toOther + toNode);
  return (share * toNode) / gap + distance;
}
DETIP_NATIVE(sub_821ED4A8, avatarVertexPathBranchGetDistanceAlongPath);

// avatarVertexPathFindAndStoreInFrontAvatar(actor): the nearest occupant of the actor's current branch that is ahead of
// it stored as the one in front (cleared when the branch has none, or when the stored one is no longer ahead).
void avatarVertexPathFindAndStoreInFrontAvatar(avatarInst_s* actor) {
  actor::actorBodyInst_s* body = actor::actorInstGetBody(actor);
  const avatarVertexPathVisit_s* visit = CurrentVisit(body);
  if (visit == nullptr || visit->avatar == nullptr) {
    return;
  }
  avatarVertexPathBranch_s* branch = avatarVertexPathGetCurrentBranchForActor(actor);
  if (branch == nullptr) {
    return;
  }
  const int32_t direction = branch->currentDirection;
  if (direction != kVertexPathDirectionForward && direction != kVertexPathDirectionBackward) {
    return;
  }
  const ds::dsList_s* occupants = branch->occupiedList;
  if (occupants == nullptr || occupants->listSize == 0) {
    actor::actorBodySetInFront(body, nullptr);
    return;
  }
  const ds::dsList_s* list = branch->occupiedList;
  const int32_t count = static_cast<int32_t>(list->listSize);
  uint8_t* entry = list->base;
  float best = kNoneYet;
  avatarInst_s* nearest = nullptr;
  if (count > 0) {
    for (int32_t left = count; left != 0; --left, entry += sizeof(Ptr<avatarInst_s>)) {
      avatarInst_s* occupant = *Occupant(entry);
      if (occupant == actor) {
        continue;
      }
      if (avatarVertexPathBranchIsOccupantAheadOfActor(branch, actor, occupant) == 0) {
        if (actor::actorBodyGetInFront(body) == Occupant(entry)->get()) {
          actor::actorBodySetInFront(body, nullptr);
        }
        continue;
      }
      mlVec own;
      mlVec theirs;
      avatarPosGet(actor, &own);
      avatarPosGet(*Occupant(entry), &theirs);
      const float distanceSqr = DistanceSq(own, theirs);
      if (distanceSqr < best || best == kNoneYet) {
        nearest = *Occupant(entry);
        best = distanceSqr;
      }
    }
    if (best != kNoneYet) {
      actor::actorBodySetInFront(body, nearest);
    }
  }
}
DETIP_NATIVE(sub_821ED610, avatarVertexPathFindAndStoreInFrontAvatar);

}  // namespace detip::native::avatar
