// support_pinata_actor_path, native: a pinata walking a vertex path avatar (fences, bridges, perches): finding the path
// node nearest a point, the next node towards a target, whether a node is free of other pinatas, avoiding an avatar on
// the path and the perch a path leads to.
//
// A path avatar keeps its vertex path data (the nodes and their links), its branches (the actors on each and its
// direction) and its perches. A body keeps the paths it walks on its path list, the top block the current one
// (entityBodyPinataPath_s), and how it moves along it in its path movement.

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_path.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_stuck.h"
#include "game/entity/entity_mind_types.h"
#include "game/hit/hit_types.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj_types.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr float kFloatMax = std::bit_cast<float>(0x7F7FFFFFu);  // 0x82161304

// A branch direction any number of actors may walk together on, and the highest direction a branch keeps to one way.
constexpr int32_t kBranchDirectionOpen = 2;
constexpr int32_t kBranchDirectionLast = 4;

constexpr int32_t kSearchDepth = 8;
constexpr int32_t kNextNodeDepth = 10;

// The stuck states of the animal mind the proximity check reads: 2 already handled, 3 waiting for an avatar to move.
constexpr int32_t kStuckHandled = 2;
constexpr int32_t kStuckWaiting = 3;

// The class every animal derives from, the surfaces the proximity test hits, and the body flag that says the stick
// is pushed (bit 0x80 of the flag bits' second byte).
constexpr int32_t kDefIdAnimal = 5;
constexpr uint32_t kProximityMask = 4;
constexpr uint32_t kStickFlagByte = 1;
constexpr uint8_t kStickFlagBit = 0x80;

// The walk on mode that heads for a target node, and the modes that walk down the levels of the nodes.
constexpr int32_t kModeToTarget = 6;
constexpr int32_t kModeFirstFree = 2;

// The vertex path data's node types whose crossing is their first distance, and those whose crossing is their second.
constexpr uint32_t kNodeTypesFirst[] = {1, 3, 8, 11};
constexpr uint32_t kNodeTypesSecond[] = {2, 4, 12, 13};

using db::dbVertexPath_s;
using db::dbVertexPathNode_s;

// The body's current path (the top block of its path list), null when the list is empty.
entity::entityBodyPinataPath_s* CurrentPathEntry(entity::entityBodyPinataInst_s* body) {
  ds::dsList2_s& list = body->pathList;
  if (list.top == list.base) {
    return nullptr;
  }
  return reinterpret_cast<entity::entityBodyPinataPath_s*>(list.top.get() - list.blockSize);
}

entity::entityBodyPinataPath_s* CurrentPathEntry(avatar::avatarInst_s* actor) {
  return CurrentPathEntry(PinataBody(actor));
}

// A path avatar's vertex path data, and the node of an index.
const dbVertexPath_s* VertexPathOf(const avatar::avatarInst_s* path) {
  return path->_vertexPath.vertexPath;
}

const dbVertexPathNode_s* NodeAt(const dbVertexPath_s* data, int32_t index) {
  return data->vertexNodeList.get() + index;
}

int32_t IndexOf(const dbVertexPath_s* data, const dbVertexPathNode_s* node) {
  return static_cast<int32_t>(node - data->vertexNodeList.get());
}

// The node a link of node points to: the tier transition for index -1, else the index'th connected node.
const dbVertexPathNode_s* NodeLink(const dbVertexPathNode_s* node, int32_t index) {
  if (index == -1) {
    return node->tierTransitionNodePtr;
  }
  return node->connectedNodePtrList.get()[index];
}

int32_t LinkCount(const dbVertexPathNode_s* node) {
  return node->connectedNodePtrListSize;
}

// The branch of the path avatar a node is on. Retail quirk: node -1 takes the branch at guest address 0, whose
// direction and actor list read as 0; natively that is no branch.
avatar::avatarVertexPathBranch_s* BranchOfNode(const avatar::avatarInst_s* path, int32_t node) {
  if (node == -1) {
    return nullptr;
  }
  return path->_vertexPath.branch.get() + NodeAt(VertexPathOf(path), node)->pathId;
}

int32_t BranchDirection(const avatar::avatarVertexPathBranch_s* branch) {
  return branch != nullptr ? branch->currentDirection : 0;
}

// Whether a branch keeps to one way (directions 0 to 4 but the open one), which makes the path's occupants matter.
bool IsOneWay(int32_t direction) {
  return static_cast<uint32_t>(direction) <= static_cast<uint32_t>(kBranchDirectionLast) && direction != kBranchDirectionOpen;
}

// A random start among count entries: the calling thread's random float times the count, toward zero.
int32_t RandomStart(int32_t count) {
  const float range = static_cast<float>(count);
  return ml::fpu::ConvertToInt32TowardZero(static_cast<double>(RandomUnit() * range));
}

// meFindNextNodeRecursive(path, node, previous, target, depth, next): whether target lies within depth links of node
// (not back through previous); the link of node that leads there goes to *next.
uint32_t meFindNextNodeRecursive(const dbVertexPath_s* path, const dbVertexPathNode_s* node, const dbVertexPathNode_s* previous, const dbVertexPathNode_s* target, int32_t depth, const dbVertexPathNode_s** next) {
  const int32_t count = LinkCount(node);
  for (int32_t i = -1; i < count; ++i) {
    const dbVertexPathNode_s* link = NodeLink(node, i);
    if (link == nullptr && i == -1) {
      continue;
    }
    if (link == previous) {
      continue;
    }
    if (target == link || (depth > 0 && meFindNextNodeRecursive(path, link, node, target, depth - 1, next) != 0)) {
      *next = link;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82551DF8, meFindNextNodeRecursive);

// meFindNodeFromPosRecursive(path, nodes, node, from, pos, farthest, best, distance, depth, visited): every node within
// depth links of node (not from, not yet visited) measured against pos; a better one goes to *best and its squared
// distance to *distance. Better is nearer with farthest set and farther without it (the flag's name is the original's;
// its meaning is the other way round). The indices on the way are pushed on the visited list while their links are
// searched. The link count is read again after each link, as the original does.
void meFindNodeFromPosRecursive(avatar::avatarInst_s* path, const dbVertexPath_s* nodes, const dbVertexPathNode_s* node, const dbVertexPathNode_s* from, const ml::mlVec* pos, uint32_t farthest, const dbVertexPathNode_s** best, float* distance, int32_t depth, ds::dsList2_s* visited) {
  for (int32_t i = -1; i < LinkCount(node); ++i) {
    const dbVertexPathNode_s* link = NodeLink(node, i);
    if (i == -1 && link == nullptr) {
      continue;
    }
    const int32_t index = IndexOf(nodes, link);
    if (from == link) {
      continue;
    }
    if (visited->listSize != 0) {
      bool seen = false;
      const uint32_t stride = visited->blockSize;
      const uint8_t* block = visited->base;
      for (uint32_t left = visited->listSize; left != 0; --left) {
        if (*reinterpret_cast<const int32_t*>(block) == index) {
          seen = true;
        }
        block += stride;
      }
      if (seen) {
        continue;
      }
    }
    const ml::mlVec& point = avatar::avatarVertexPathGetNodePosPtr(path, index)->position;
    const float current = *distance;
    const float squared = DistanceSq(point, *pos);
    const bool better = farthest != 0 ? squared < current : squared > current;
    if (better) {
      *distance = squared;
      *best = link;
    }
    if (depth <= 0) {
      continue;
    }
    *static_cast<int32_t*>(ds::dsList2Insert(visited)) = index;
    meFindNodeFromPosRecursive(path, nodes, link, from, pos, farthest, best, distance, depth - 1, visited);
    visited->listSize = static_cast<uint16_t>(visited->listSize - 1);
    visited->top = visited->top.get() - visited->blockSize;
  }
}
DETIP_NATIVE(sub_82551EB8, meFindNodeFromPosRecursive);

// meIsCollisionAvatarOnSamePath(actor, avatar): nonzero when avatar (of tag class 0 or 2) is on the branch the actor
// walks. Retail quirk: an actor on no branch reads the branch's actor list at guest address 28; natively that is none.
uint32_t meIsCollisionAvatarOnSamePath(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar) {
  const int32_t kind = supportPinataTagClassify(avatar->_pinata.tag);
  if (kind != 2 && kind != 0) {
    return 0;
  }
  const avatar::avatarVertexPathBranch_s* branch = avatar::avatarVertexPathGetCurrentBranchForActor(actor);
  const ds::dsList_s* actors = branch != nullptr ? branch->occupiedList.get() : nullptr;
  if (actors == nullptr) {
    return 0;
  }
  const auto* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(actors->top.get());
  for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(actors->base.get()); entry < end; ++entry) {
    if (avatar == entry->get()) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82552090, meIsCollisionAvatarOnSamePath);

// meIsAvatarOnBranchAheadOfActor(actor, other, ahead): nonzero when other walks its path the same way as the actor
// (direction 1), both heading for a node and both on nodes. *ahead is set when the actor's node is further along (its
// first distance) than other's; on the same step the one nearer to other's next node is ahead: nonzero unless the
// actor is nearer. Retail quirk: the actor's path avatar is read before its path list is known not to be empty; an
// empty list reads it at guest address 0, natively that is no node.
uint32_t meIsAvatarOnBranchAheadOfActor(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t* ahead) {
  entity::entityBodyPinataInst_s* body = PinataBody(actor);
  *ahead = 0;
  const entity::entityBodyPinataPath_s* entry = CurrentPathEntry(body);
  entity::entityBodyPinataInst_s* otherBody = PinataBody(other);
  const entity::entityBodyPinataPath_s* otherEntry = CurrentPathEntry(otherBody);
  const int32_t otherKind = otherBody->_pathMovement.wantedDirection;
  const int32_t kind = body->_pathMovement.wantedDirection;
  if (kind != otherKind || body->_pathMovement.nextNodeIdx == -1 || otherBody->_pathMovement.nextNodeIdx == -1) {
    return 0;
  }
  if (entry == nullptr || otherEntry == nullptr) {
    return 0;
  }
  const int32_t index = entry->currentNodeIdx;
  if (index == -1) {
    return 0;
  }
  const int32_t otherIndex = otherEntry->currentNodeIdx;
  if (otherIndex == -1 || kind != 1) {
    return 0;
  }
  const dbVertexPath_s* nodes = VertexPathOf(entry->pathAvatar);
  const int32_t step = NodeAt(nodes, index)->distanceToDest[0];
  const int32_t otherStep = NodeAt(nodes, otherIndex)->distanceToDest[0];
  if (step > otherStep) {
    *ahead = 1;
    return 1;
  }
  if (step < otherStep) {
    *ahead = 0;
    return 1;
  }
  ml::mlVec actorPos;
  ml::mlVec otherPos;
  avatar::avatarPosGet(actor, &actorPos);
  avatar::avatarPosGet(other, &otherPos);
  const ml::mlVec& target = avatar::avatarVertexPathGetNodePosPtr(otherEntry->pathAvatar, otherBody->_pathMovement.nextNodeIdx)->position;
  const float actorDistance = DistanceSq(actorPos, target);
  const float otherDistance = DistanceSq(otherPos, target);
  return actorDistance < otherDistance ? 0u : 1u;
}
DETIP_NATIVE(sub_82552120, meIsAvatarOnBranchAheadOfActor);

}  // namespace

// supportPinataActorPathCheckProximity(mind, body, cache, force, moved): the pinatas in the way of a body walking a
// path. A mind already handling it (stuck state 2) has something in the way; one waiting for an avatar (state 3)
// avoids it now and starts again. A body neither forced nor pushed by the stick has nothing in the way. Otherwise the
// avatars within the body's personal space (plus its model's reach) are found (animals only when its flag says so):
// when one is off the path on a one way branch the body stops on the spot; then, from a random one, the first on the
// path: one ahead on the branch becomes (or stays, when nearer) the avatar in front, one behind clears the result,
// and any other is asked to move off the destination (and avoided when the mind starts waiting). *moved tells whether
// the body has to move aside. Nonzero when it has something in the way. Retail quirk: a body with no current path
// reads its path at guest address 0; natively the caller must have one.
uint32_t supportPinataActorPathCheckProximity(actor::actorMindInst_s* mind, actor::actorBodyInst_s* body, int32_t* cache, uint32_t force, uint32_t* moved) {
  entity::entityBodyPinataInst_s* pinataBody = PinataBody(body);
  entity::entityMindPinataAnimalInst_s* animalMind = AnimalMind(mind);
  entity::entityMindPinataAnimalStuckInst_s& stuck = animalMind->_stuck;
  entity::entityBodyPinataPath_s* entry = CurrentPathEntry(pinataBody);
  avatar::avatarInst_s* actor = body->actor;
  entity::entityBodyPinataPathMovement_s* avoid = &pinataBody->_pathMovement;
  float reach = 0.0f;
  const db::dbModel_s* model = actor->_model.model;
  if (model != nullptr) {
    const db::dbExtent_s* volume = model->runtime->unit5;
    if (volume != nullptr) {
      reach = std::fabs(volume->boundingCylinderRadius * actor->_model.scale.z * actor->scale.z);
    }
  }
  const uint8_t animalsOnly = Flag(pinataBody, kFlagClimbing);
  *moved = 0;
  *cache = -1;
  const float bodyReach = avoid->personalSpaceRadius;
  const int32_t state = stuck.mode;
  uint32_t result = 0;
  bool anyOff = true;
  if (state == kStuckHandled) {
    *moved = 0;
    return 1;
  }
  if (state == kStuckWaiting) {
    ml::mlVec avoidPos;
    avatar::avatarPosGet(stuck.waitingForAvatar, &avoidPos);
    supportPinataActorPathAvoidAvatar(body, entry, avoid, stuck.waitingForAvatar, &avoidPos, cache);
    stuck.failTimer = 0.0f;
    stuck.mode = 0;
    stuck.waitingForAvatar = nullptr;
    uint8_t* restart = stuck.persistentContacts.base;
    *moved = 1;
    stuck.persistentContacts.listSize = 0;
    stuck.persistentContacts.top = restart;
    entity::entityMindPinataAnimalStuckTick(animalMind);
    return 1;
  }
  if (force == 0 && (body->_flag.bitArray.base.get()[kStickFlagByte] & kStickFlagBit) == 0) {
    Flag(pinataBody, kFlagPathBlocked) = 0;
    return 0;
  }
  ml::mlVec actorPos;
  avatar::avatarPosGet(actor, &actorPos);
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(app::appSceneGetObjHits(actor->scene));
  Ptr<ds::dsList_s>* ignore = &hit->ignoreList;
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(ignore)) = actor;
  avatar::avatarInst_s* pathAvatar = entry->pathAvatar;
  auto* ignorePath = static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(ignore));
  reach += bodyReach;
  *ignorePath = pathAvatar;
  const int32_t hits = scene::sceneObjHitTestStaticSphereVol(hit, &actorPos, reach, kProximityMask);
  avatar::avatarInst_s* nearAvatars[scene::kSceneObjHitContacts];
  const ml::mlVec* nearPoints[scene::kSceneObjHitContacts];
  int32_t count = 0;
  for (int32_t i = 0; i < hits; ++i) {
    const scene::sceneObjHitContact_s& contact = hit->contacts[i];
    avatar::avatarInst_s* avatar = contact.avatar;
    if (animalsOnly == 0 || obj::objInstIsDerivedFrom(AsObj(avatar), kDefIdAnimal) != 0) {
      nearAvatars[count] = avatar;
      nearPoints[count] = &reinterpret_cast<const hit::HitResult_s*>(contact.hitResultList->base.get())->point;
      ++count;
    }
  }
  scene::sceneObjHitUnlock(hit);
  const avatar::avatarVertexPathBranch_s* branch = BranchOfNode(entry->pathAvatar, entry->currentNodeIdx);
  if (IsOneWay(BranchDirection(branch))) {
    anyOff = false;
    for (int32_t i = 0; i < count; ++i) {
      if (meIsCollisionAvatarOnSamePath(actor, nearAvatars[i]) == 0) {
        anyOff = true;
      }
    }
  }
  if (count == 0) {
    Flag(pinataBody, kFlagPathBlocked) = 0;
  } else {
    if (anyOff) {
      pinataBody->_pathMovement.prevNodeIdx[0] = -1;
      result = 1;
      pinataBody->_pathMovement.prevNodeIdx[1] = -1;
      *moved = 1;
      Flag(pinataBody, kFlagPathBlocked) = 1;
    }
    entity::entityMindPinataAnimalStuckTick(animalMind);
  }
  const int32_t first = RandomStart(count);
  for (int32_t i = 0; i < count; ++i) {
    const int32_t slot = (i + first) % count;
    avatar::avatarInst_s* avatar = nearAvatars[slot];
    uint32_t ahead = 0;
    if (meIsCollisionAvatarOnSamePath(actor, avatar) != 0 && meIsAvatarOnBranchAheadOfActor(actor, avatar, &ahead) != 0) {
      if (ahead == 0) {
        result = 0;
        continue;
      }
      if (avoid->avatarInFront == nullptr) {
        avoid->avatarInFront = avatar;
      } else {
        ml::mlVec otherPos;
        ml::mlVec avoidPos;
        ml::mlVec ownPos;
        avatar::avatarPosGet(avatar, &otherPos);
        avatar::avatarPosGet(avoid->avatarInFront, &avoidPos);
        avatar::avatarPosGet(body->actor, &ownPos);
        const float followedDistance = DistanceSq(avoidPos, ownPos);
        const float avatarDistance = DistanceSq(otherPos, ownPos);
        if (avatarDistance < followedDistance) {
          avoid->avatarInFront = avatar;
        }
      }
      *moved = 0;
      result = 1;
      continue;
    }
    if (avoid->avatarInFront.get() == avatar) {
      *moved = 0;
      result = 1;
      continue;
    }
    const ml::mlVec* destination = &avatar::avatarVertexPathGetNodePosPtr(entry->pathAvatar, entry->currentNodeIdx)->position;
    const uint32_t asked = entity::entityMindPinataAnimalStuckSendMoveOutOfMyWay(animalMind, avatar, destination, reach);
    if (stuck.mode == kStuckWaiting) {
      const ml::mlVec* other = nearPoints[slot];
      supportPinataActorPathAvoidAvatar(body, entry, avoid, avatar, other, cache);
      *moved = 1;
    } else {
      *moved = 0;
    }
    return asked;
  }
  return result;
}
DETIP_NATIVE(sub_82551220, supportPinataActorPathCheckProximity);

// supportPinataActorPathAvoidAvatar(body, path, avoid, avatar, pos, cache): the body avoids the node of its path nearest
// pos. The avoid data remembers the avatar; the node farthest beyond it is looked for again when the cache (-1 for none)
// is empty or the avatar changed.
void supportPinataActorPathAvoidAvatar(actor::actorBodyInst_s* body, const entity::entityBodyPinataPath_s* path, entity::entityBodyPinataPathMovement_s* avoid, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t* cache) {
  if (avoid->avoidAvatar == nullptr) {
    avoid->avoidAvatar = avatar;
  }
  const int32_t node = supportPinataActorPathFindNodeFromPos(path->pathAvatar, path->currentNodeIdx, -1, pos, 1, kSearchDepth);
  if (*cache == -1 || avoid->avoidAvatar.get() != avatar) {
    *cache = supportPinataActorPathFindNodeFromPos(path->pathAvatar, path->currentNodeIdx, node, pos, 0, kSearchDepth);
  }
  entity::entityBodyPinataPathMovementAddAvoidNode(PinataBody(body), node);
}
DETIP_NATIVE(sub_82551790, supportPinataActorPathAvoidAvatar);

// supportPinataActorPathFindNodeFromPos(path, node, from, pos, farthest, depth): the index of the node within depth
// links of node (not back through from, -1 for none) that is nearest pos (with farthest set) or farthest from it. Node
// itself counts unless it is from. Retail quirk: when no node is found the original answers minus the node array's
// address over 60; natively -1.
int32_t supportPinataActorPathFindNodeFromPos(avatar::avatarInst_s* path, int32_t node, int32_t from, const ml::mlVec* pos, uint32_t farthest, int32_t depth) {
  float distance = 0.0f;
  const dbVertexPathNode_s* best = nullptr;
  ds::dsList2_s visited{};
  const dbVertexPath_s* nodes = VertexPathOf(path);
  ds::dsList2ConstructX(&visited, sizeof(int32_t), 8, 0);
  const dbVertexPathNode_s* fromNode = nullptr;
  if (from != -1) {
    fromNode = NodeAt(nodes, from);
  }
  const ml::mlVec& point = avatar::avatarVertexPathGetNodePosPtr(path, node)->position;
  const dbVertexPathNode_s* start = NodeAt(nodes, node);
  if (fromNode == start) {
    best = nullptr;
    distance = farthest != 0 ? kFloatMax : 0.0f;
  } else {
    best = start;
    distance = DistanceSq(point, *pos);
  }
  meFindNodeFromPosRecursive(path, nodes, start, fromNode, pos, farthest, &best, &distance, depth, &visited);
  ds::dsList2Destruct(&visited);
  return best != nullptr ? IndexOf(nodes, best) : -1;
}
DETIP_NATIVE(sub_82551830, supportPinataActorPathFindNodeFromPos);

// supportPinataActorPathFindAndSetNextNode(actor, next, path, mode, target): the node the actor walks to next from its
// current path node, into next (with the two nodes it came from). Mode 6 heads for target through the links (10 deep);
// the other modes pick among the available linked nodes from a start (random, or link 1 for mode 3 and 2 for mode 4):
// mode 2 the first one that is not where it came from, modes 0, 3 and 4 the first one below the current node's second
// distance (the first for mode 1) that is not where it came from, any other mode the first available one. Nonzero when
// the next node changed to a new one. Retail quirk: modes 3 and 4 trap on a node without links (the original's divide
// by zero check); natively the start is the link offset.
uint32_t supportPinataActorPathFindAndSetNextNode(avatar::avatarInst_s* actor, entity::entityBodyPinataPathMovement_s* next, entity::entityBodyPinataPath_s* path, int32_t mode, int32_t target) {
  const int32_t node = path->currentNodeIdx;
  if (node == -1) {
    return 0;
  }
  const dbVertexPath_s* vertexPath = gl::glModelGetDbVertexPath(path->pathAvatar->_model.draw);
  const dbVertexPathNode_s* current = NodeAt(vertexPath, node);
  if (mode == kModeToTarget) {
    const dbVertexPathNode_s* found = nullptr;
    int32_t chosen = target;
    if (node != target) {
      meFindNextNodeRecursive(vertexPath, NodeAt(vertexPath, node), nullptr, NodeAt(vertexPath, target), kNextNodeDepth, &found);
      chosen = found != nullptr ? IndexOf(vertexPath, found) : -1;
    }
    if (chosen == next->nextNodeIdx) {
      return 0;
    }
    next->nextNodeIdx = chosen;
    return chosen != -1 ? 1u : 0u;
  }
  const int32_t links = LinkCount(current);
  int32_t start = RandomStart(links);
  int32_t level = 0x7FFFFFFF;
  int32_t pick = -1;
  int32_t lower = -1;
  if (mode == 3 || mode == 4) {
    const int32_t offset = mode == 3 ? 1 : 2;
    level = current->distanceToDest[1];
    start = links != 0 ? offset % links : offset;
    pick = path->currentNodeIdx;
  } else if (mode == 0) {
    level = current->distanceToDest[1];
    pick = path->currentNodeIdx;
  } else if (mode == 1) {
    level = current->distanceToDest[0];
    pick = path->currentNodeIdx;
  }
  if (links > 0) {
    int32_t at = start - 1;
    for (int32_t tried = 0; tried < links; ++tried) {
      ++at;
      if (!(at < links)) {
        at = 0;
      }
      const dbVertexPathNode_s* linkNode = current->connectedNodePtrList.get()[at];
      const int32_t index = IndexOf(vertexPath, linkNode);
      if (supportPinataActorPathIsNodeAvailable(actor, index, path, next, 0) == 0) {
        continue;
      }
      if (mode == kModeFirstFree) {
        pick = index;
        if (index == next->prevNodeIdx[0]) {
          continue;
        }
        if (index != next->prevNodeIdx[1]) {
          break;
        }
        continue;
      }
      int32_t nodeLevel = 0;
      if (mode == 0 || mode == 3 || mode == 4) {
        nodeLevel = linkNode->distanceToDest[1];
      } else if (mode == 1) {
        nodeLevel = linkNode->distanceToDest[0];
      } else {
        pick = index;
        break;
      }
      lower = index;
      if (!(nodeLevel < level)) {
        continue;
      }
      if (index == next->prevNodeIdx[0]) {
        continue;
      }
      if (index != next->prevNodeIdx[1]) {
        pick = index;
        break;
      }
    }
  }
  if (pick == -1) {
    next->nextNodeIdx = -1;
    return 0;
  }
  if (pick != path->currentNodeIdx) {
    next->nextNodeIdx = pick;
    return 1;
  }
  if (lower != -1) {
    next->nextNodeIdx = lower;
    return 1;
  }
  next->nextNodeIdx = pick;
  return 0;
}
DETIP_NATIVE(sub_82551970, supportPinataActorPathFindAndSetNextNode);

// supportPinataActorPathIsNodeAvailable(actor, node, path, excluded, sharing): nonzero when node is free for the actor:
// not one of the six excluded (avoid) nodes, and no other actor on its branch stands on it (with sharing, or on a
// branch that is not one way, one that has a perch to go to does not count). Retail quirk: an actor on the branch
// without a current path reads it at guest address 0; natively it stands on no node.
uint32_t supportPinataActorPathIsNodeAvailable(avatar::avatarInst_s* actor, int32_t node, entity::entityBodyPinataPath_s* path, entity::entityBodyPinataPathMovement_s* excluded, uint32_t sharing) {
  for (int32_t avoided : excluded->avoidNodeIdx) {
    if (node == avoided) {
      return 0;
    }
  }
  const avatar::avatarInst_s* avatar = path->pathAvatar;
  bool strict = false;
  const avatar::avatarVertexPathBranch_s* branch = BranchOfNode(avatar, node);
  if (IsOneWay(BranchDirection(branch)) && sharing == 0) {
    strict = true;
  }
  const ds::dsList_s* actors = branch != nullptr ? branch->occupiedList.get() : nullptr;
  const Ptr<avatar::avatarInst_s>* array = nullptr;
  int32_t count = 0;
  if (actors != nullptr) {
    array = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(actors->base.get());
    count = static_cast<int32_t>(actors->listSize);
  }
  for (int32_t i = 0; i < count; ++i) {
    avatar::avatarInst_s* other = array[i];
    if (other == actor) {
      continue;
    }
    const entity::entityBodyPinataPath_s* entry = CurrentPathEntry(other);
    if (entry == nullptr || entry->isOccupied == 0 || entry->currentNodeIdx != node) {
      continue;
    }
    if (!strict || entry->perchIdx != -1) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82551CA0, supportPinataActorPathIsNodeAvailable);

// meIsCurrentPathNodeClear(actor): nonzero when the actor is on no node, or its node's crossing (the first distance for
// node types 1, 3, 8 and 11, the second for 2, 4, 12 and 13) is free; 0 for other node types. Retail quirk: an empty
// path list reads its path at guest address 0; natively that is no node.
uint32_t meIsCurrentPathNodeClear(avatar::avatarInst_s* actor) {
  const entity::entityBodyPinataPath_s* entry = CurrentPathEntry(actor);
  const int32_t index = entry != nullptr ? entry->currentNodeIdx : -1;
  if (index == -1) {
    return 1;
  }
  const dbVertexPathNode_s* node = NodeAt(VertexPathOf(entry->pathAvatar), index);
  for (uint32_t type : kNodeTypesFirst) {
    if (node->pathType == type) {
      return node->distanceToDest[0] == 0 ? 1u : 0u;
    }
  }
  for (uint32_t type : kNodeTypesSecond) {
    if (node->pathType == type) {
      return node->distanceToDest[1] == 0 ? 1u : 0u;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825522B8, meIsCurrentPathNodeClear);

// supportPinataActorPathGetTargetPerchPosRot(body, pos, pyr): the position and rotation of the perch the body's current
// path leads to (its perch's locator on the path avatar). Nonzero when there is one.
int32_t supportPinataActorPathGetTargetPerchPosRot(actor::actorBodyInst_s* body, ml::mlVec* pos, ml::mlRot_s* pyr) {
  const entity::entityBodyPinataPath_s* entry = CurrentPathEntry(PinataBody(body));
  if (entry == nullptr) {
    return 0;
  }
  const int32_t next = entry->perchIdx;
  if (next == -1) {
    return 0;
  }
  avatar::avatarInst_s* path = entry->pathAvatar;
  if (path == nullptr) {
    return 0;
  }
  const ds::dsList_s* perches = path->_vertexPath.perchList;
  if (perches == nullptr) {
    return 0;
  }
  const auto* perch = reinterpret_cast<const avatar::avatarVertexPathPerch_s*>(perches->base.get() + perches->blockSize * static_cast<uint32_t>(next));
  if (perch == nullptr) {
    return 0;
  }
  avatar::avatarModelLocatorGetRotation(path, perch->locator, pyr);
  avatar::avatarModelLocatorGetPosition(entry->pathAvatar, perch->locator, pos);
  return 1;
}
DETIP_NATIVE(sub_82552388, supportPinataActorPathGetTargetPerchPosRot);

}  // namespace detip::native::support
