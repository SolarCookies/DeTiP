// entity_body_pinata_path, native: the pinata body's paths: the path stack it walks or perches along, its path
// movement, its scale on a path, and the position monitor that keeps its garden region and paving.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/avatar/avatar.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_path.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_surfacemonitor.h"
#include "game/entity/entity_body/entity_body_pinata_support.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_astar_types.h"
#include "game/scene/scene_types.h"

namespace detip::native::entity {

using namespace bodypinata;

namespace {

// The body flags the path code uses (the flag's number from +0x410).
constexpr uint32_t kFlagOnPath = 52;             // +0x444: the pinata occupies its path (also "busy")
constexpr uint32_t kFlagKeepSize = 62;           // +0x44E
constexpr uint32_t kFlagKeepSizeToo = 137;       // +0x499
constexpr uint32_t kFlagInRegion3 = 99;          // +0x473: in garden region 3 (home)
constexpr uint32_t kFlagInRegion2 = 100;         // +0x474: in garden region 2

constexpr int32_t kNoNode = -1;
constexpr int32_t kJuiceOwnerMateMiniGame = 14;  // the juice's owner while the mate mini game has it
constexpr float kMinimumScale = 0.01f;           // 820E62A4 (0x3C23D70A)
constexpr float kScaleRate = 0.5f;               // 820CC70C: the path scale eases back at half the time step
constexpr uint32_t kDirtyScale = 256;            // the object's dirty flag for its scale
constexpr float kEscapeTimeoutRange = 5.0f;      // 820E6E90
constexpr float kEscapeTimeoutMin = 1.0f;        // 8215C734

constexpr uint32_t kMsgGardenRegion = 481;
constexpr uint32_t kStuckTicksToRemove = 40;

// The body states in which a visitor outside the garden is not counted.
bool IsStuckExempt(uint32_t state) {
  switch (state) {
    case 26:
    case 50:
    case 51:
    case 53:
    case 59:
    case 66:
    case 91:
    case 125:
    case 144:
      return true;
    default:
      return false;
  }
}

// entityBodyPinataPathMovementClear(body, 1, 1, 1, 1, 1), inlined: no next, previous or avoided nodes, no avoided
// avatar and none in front.
void ClearMovement(entityBodyPinataInst_s* body) {
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  movement.nextNodeIdx = kNoNode;
  movement.prevNodeIdx[0] = kNoNode;
  movement.prevNodeIdx[1] = kNoNode;
  for (uint32_t slot = 0; slot < kPathAvoidNodes; ++slot) {
    movement.avoidNodeIdx[slot] = kNoNode;
  }
  movement.avoidAvatar = nullptr;
  movement.avatarInFront = nullptr;
}

// The branch a path avatar's node lies on (the node's path id indexes the avatar's branches).
avatar::avatarVertexPathBranch_s* NodeBranch(avatar::avatarInst_s* pathAvatar, int32_t node) {
  const db::dbVertexPathNode_s& data = pathAvatar->_vertexPath.vertexPath->vertexNodeList[node];
  return &pathAvatar->_vertexPath.branch[data.pathId];
}

// A path avatar's perch (dsListGetBlock, inlined), null without a perch list.
avatar::avatarVertexPathPerch_s* PerchEntry(avatar::avatarInst_s* pathAvatar, int32_t perch) {
  ds::dsList_s* perches = pathAvatar->_vertexPath.perchList;
  if (perches == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<avatar::avatarVertexPathPerch_s*>(perches->base.get() + static_cast<uint32_t>(perches->blockSize) * static_cast<uint32_t>(perch));
}

// The pinata's avatar trigger (pinataactorInst_s +0xE60, an avatar trigger the native pinata actor keeps as a
// trigger): enabled while the pinata is off its path, so a perched pinata sets no trigger off.
void SetTriggerEnabled(avatar::avatarInst_s* actor, int32_t enabled) {
  auto* trigger = reinterpret_cast<scene::scenePinataTriggerAvatar_s*>(PinataActorPartOf(actor)->triggerActivator.get());
  if (trigger != nullptr) {
    trigger->enabled = enabled;
  }
}

// The newest path entry dropped as entityBodyPinataPathPop does (inlined in the exchange): unoccupied, removed (or, the
// only one left, the movement cleared and the on path flag cleared), and the movement cleared again when the entry
// before it is on another path avatar. The comparison reads the removed entry after its removal, as the original does.
void DropLastPath(entityBodyPinataInst_s* body, avatar::avatarInst_s* actor) {
  ds::dsList2_s* paths = &body->pathList;
  entityBodyPinataPath_s* last = LastPath(body);
  uint8_t* first = paths->base;
  if (last->isOccupied != 0) {
    entityBodyPinataPathSetOccupied(actor, body, 0u);
  }
  if (reinterpret_cast<uint8_t*>(last) != first) {
    ds::dsList2RemoveBlockQuick(paths, last);
  } else {
    ClearMovement(body);
    if (Flag(body, kFlagOnPath) != 0) {
      Flag(body, kFlagOnPath) = 0;
      SetTriggerEnabled(actor, 1);
    }
  }
  entityBodyPinataPath_s* now = LastPath(body);
  if (now != nullptr && last->pathAvatar != now->pathAvatar) {
    ClearMovement(body);
  }
}

// The vertex path of an avatar's model, null without a model.
const db::dbVertexPath_s* VertexPath(avatar::avatarInst_s* avatar) {
  model::modelInst_s* model = avatar->_model.draw;
  return model != nullptr ? gl::glModelGetDbVertexPath(model) : nullptr;
}

}  // namespace

// entityBodyPinataPathPushHardcore(body, pathAvatar, currentNode, perch, allowRemote): the pinata starts along
// pathAvatar's path (on the box that owns it, unless remote pushing is allowed): the path scale back to 1, the newest
// path entry reused when it is not occupied (else a new one), and the path movement cleared, only its next node when the
// path is the one it was already on. The entry, or null.
entityBodyPinataPath_s* entityBodyPinataPathPushHardcore(entityBodyPinataInst_s* body, avatar::avatarInst_s* pathAvatar, int32_t currentNode, int32_t perch, uint32_t allowRemote) {
  if (allowRemote == 0 && !IsLocal(ActorOf(body))) {
    return nullptr;
  }
  body->_pathMovement.pathScale = 1.0f;
  entityBodyPinataPath_s* last = LastPath(body);
  entityBodyPinataPath_s* entry = last;
  if (last == nullptr || last->isOccupied != 0) {
    // The guest takes the block with dsList2Insert, as the heap left it, and nothing ever sets startingNodeIdx (+0x08),
    // which only the save reads and writes, so garden saves kept a heap leftover there. Natively the block starts clear.
    entry = static_cast<entityBodyPinataPath_s*>(ds::dsList2InsertAndClear(&body->pathList));
  }
  entry->pathAvatar = pathAvatar;
  entry->currentNodeIdx = currentNode;
  entry->isOccupied = 0;
  entry->perchIdx = perch;
  if (last != nullptr && last->pathAvatar == pathAvatar) {
    body->_pathMovement.nextNodeIdx = kNoNode;
    return entry;
  }
  ClearMovement(body);
  return entry;
}
DETIP_NATIVE(sub_823889A0, entityBodyPinataPathPushHardcore);

// entityBodyPinataPathPop(body, allowRemote): the pinata leaves its newest path (on the box that owns it, unless remote
// popping is allowed): its occupancy given up, the entry removed, or for the first entry the movement cleared and the
// on path flag cleared (its avatar trigger enabled again); a different path left underneath clears the movement too.
// Nonzero while a path remains. The comparison reads the removed entry again after its removal, as the original does.
uint32_t entityBodyPinataPathPop(entityBodyPinataInst_s* body, uint32_t allowRemote) {
  avatar::avatarInst_s* actor = ActorOf(body);
  if (allowRemote == 0 && !IsLocal(actor)) {
    return 0;
  }
  ds::dsList2_s* paths = &body->pathList;
  entityBodyPinataPath_s* last = LastPath(body);
  uint8_t* first = paths->base;
  if (last->isOccupied != 0) {
    entityBodyPinataPathSetOccupied(actor, body, 0u);
  }
  if (reinterpret_cast<uint8_t*>(last) != first) {
    ds::dsList2RemoveBlockQuick(paths, last);
  } else {
    ClearMovement(body);
    if (Flag(body, kFlagOnPath) != 0) {
      Flag(body, kFlagOnPath) = 0;
      SetTriggerEnabled(actor, 1);
    }
  }
  entityBodyPinataPath_s* remaining = LastPath(body);
  if (remaining != nullptr && last->pathAvatar != remaining->pathAvatar) {
    ClearMovement(body);
  }
  return reinterpret_cast<uint8_t*>(remaining) != first ? 1u : 0u;
}
DETIP_NATIVE(sub_82388AA8, entityBodyPinataPathPop);

// entityBodyPinataPathIsUseable(actor, body): whether the pinata's current path can still be used: always on a box that
// does not own it or while it occupies the path; on a perch, while the perch is free or its own; on a node, while the
// node's branch is open in the wanted direction. 0 without a path.
uint32_t entityBodyPinataPathIsUseable(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body) {
  entityBodyPinataPath_s* last = LastPath(body);
  if (!IsLocal(actor)) {
    return 1;
  }
  if (last == nullptr) {
    return 0;
  }
  avatar::avatarInst_s* pathAvatar = last->pathAvatar;
  if (pathAvatar == nullptr) {
    return 0;
  }
  if (last->isOccupied != 0) {
    return 1;
  }
  const int32_t perch = last->perchIdx;
  if (perch != -1) {
    const avatar::avatarInst_s* occupant = PerchEntry(pathAvatar, perch)->occupiedBy;
    return (occupant == nullptr || occupant == actor) ? 1u : 0u;
  }
  const int32_t node = last->currentNodeIdx;
  if (node == kNoNode) {
    return 0;
  }
  return avatar::avatarVertexPathBranchIsAvailable(NodeBranch(pathAvatar, node), body->_pathMovement.wantedDirection) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82388C20, entityBodyPinataPathIsUseable);

// entityBodyPinataPathSetOccupied(actor, body, occupied): the pinata takes up or gives up its place on its current path
// (on the box that owns it; elsewhere 1): on a node, the node's branch in the wanted direction and the on path flag (its
// avatar trigger disabled while set); on a perch, the perch, which another pinata holding it refuses (0). While on the
// path it is ignored by the path avatar's deflection and takes its A* effect away. 0 without a path, else 1.
uint32_t entityBodyPinataPathSetOccupied(avatar::avatarInst_s* actor, entityBodyPinataInst_s* body, uint32_t occupied) {
  entityBodyPinataPath_s* last = LastPath(body);
  if (!IsLocal(actor)) {
    return 1;
  }
  if (last == nullptr) {
    return 0;
  }
  avatar::avatarInst_s* pathAvatar = last->pathAvatar;
  if (pathAvatar != nullptr && last->isOccupied == 0 && occupied != 0) {
    const int32_t perch = last->perchIdx;
    if (perch == -1) {
      const int32_t node = last->currentNodeIdx;
      if (node != kNoNode) {
        avatar::avatarVertexPathBranchOccupy(NodeBranch(pathAvatar, node), actor, body->_pathMovement.wantedDirection);
        if (Flag(body, kFlagOnPath) == 0) {
          Flag(body, kFlagOnPath) = 1;
          SetTriggerEnabled(actor, 0);
        }
      }
    } else {
      avatar::avatarVertexPathPerch_s* entry = PerchEntry(pathAvatar, perch);
      const avatar::avatarInst_s* occupant = entry->occupiedBy;
      if (occupant != nullptr && occupant != actor) {
        return 0;
      }
      entry->occupiedBy = actor;
    }
    avatar::avatarDeflectAddIgnoreAvatar(actor, last->pathAvatar);
    pinataobj::pinataobjAffectAStar(actor, 0u);
    last->isOccupied = occupied;
    return 1;
  }
  if (last->isOccupied != 0 && occupied == 0) {
    if (pathAvatar != nullptr) {
      const int32_t perch = last->perchIdx;
      if (perch == -1) {
        const int32_t node = last->currentNodeIdx;
        if (node != kNoNode) {
          avatar::avatarVertexPathBranchUnOccupy(NodeBranch(pathAvatar, node), actor);
          if (Flag(body, kFlagOnPath) != 0) {
            Flag(body, kFlagOnPath) = 0;
            SetTriggerEnabled(actor, 1);
          }
        }
      } else {
        avatar::avatarVertexPathPerch_s* entry = PerchEntry(pathAvatar, perch);
        const avatar::avatarInst_s* occupant = entry->occupiedBy;
        if (occupant != nullptr && occupant == actor) {
          entry->occupiedBy = nullptr;
        }
      }
      avatar::avatarDeflectRemoveIgnoreAvatar(actor, last->pathAvatar);
    }
    pinataobj::pinataobjAffectAStar(actor, 1u);
  }
  last->isOccupied = occupied;
  return 1;
}
DETIP_NATIVE(sub_82388D60, entityBodyPinataPathSetOccupied);

// entityBodyPinataPathMovementAddAvoidNode(body, node): the node goes in the first free (-1) avoid slot, or the one that
// holds it already, or over the first when all six are taken; the escape timeout is drawn again, from 1 to 6 seconds.
void entityBodyPinataPathMovementAddAvoidNode(entityBodyPinataInst_s* body, int32_t node) {
  entityBodyPinataPathMovement_s& movement = body->_pathMovement;
  movement.escapeCollisionTimeout = RandomUnit() * kEscapeTimeoutRange + kEscapeTimeoutMin;
  for (uint32_t slot = 0; slot < kPathAvoidNodes; ++slot) {
    const int32_t avoid = movement.avoidNodeIdx[slot];
    if (avoid == kNoNode || avoid == node) {
      movement.avoidNodeIdx[slot] = node;
      return;
    }
  }
  movement.avoidNodeIdx[0] = node;
}
DETIP_NATIVE(sub_82388FB0, entityBodyPinataPathMovementAddAvoidNode);

// entityBodyPinataPathUpdateSize(body): the pinata's scale on its path (unless body flag 62 or 137 is set or its juice
// is with the mate mini game): the path scale, at least 0.01, eases toward 1 by at most half the frame's time step (not
// while the pinata is on its path); the actor's scale becomes it times the juice's and the stats' scales, marked dirty
// when it changed, and its matrix is built again. A pinata without stats reads its stats scale from low guest memory
// in the original; natively it has none to read.
void entityBodyPinataPathUpdateSize(entityBodyPinataInst_s* body) {
  avatar::avatarInst_s* actor = ActorOf(body);
  if (Flag(body, kFlagKeepSize) != 0) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (Flag(body, kFlagKeepSizeToo) != 0 || juice->owner == kJuiceOwnerMateMiniGame) {
    return;
  }
  const stats::statsActorCommon_s* stats = ActorStats(actor);
  const float statsScale = stats::statsCommonGetScale(&stats->common);
  const float scale = std::max(kMinimumScale, body->_pathMovement.pathScale);
  body->_pathMovement.pathScale = scale;
  if (Flag(body, kFlagOnPath) == 0) {
    const float step = TimeStep(actor) * kScaleRate;
    const float wanted = 1.0f - scale;
    const float back = -step;
    const float atMost = std::min(std::max(back, wanted), step);
    body->_pathMovement.pathScale = atMost + scale;
  }
  const float juiceScale = juice->gameScale;
  const float size = body->_pathMovement.pathScale * juiceScale * statsScale;
  if (!(actor->scale.x == size) || !(actor->scale.y == size) || !(actor->scale.z == size)) {
    const uint32_t flags = AsObj(actor)->_netsync.actualDirtyFlags;
    actor->scale = {size, size, size};
    actor->_mtx.isValid = 0;
    AsObj(actor)->_netsync.actualDirtyFlags = flags | kDirtyScale;
  }
  avatar::avatarMtxBuild(actor);
}
DETIP_NATIVE(sub_823893A0, entityBodyPinataPathUpdateSize);

// entityBodyPinataPath_Serialise(stream, path): the path (20 bytes): pathAvatar, _currentNodeIdx, startingNodeIdx,
// perchIdx, _isOccupied. Returns 1.
int32_t entityBodyPinataPath_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataPath_s* path) {
  using namespace serialise;
  SetSize<entityBodyPinataPath_s>(stream);
  RWPointer(stream, &path->pathAvatar, "pathAvatar");
  RWInt(stream, &path->currentNodeIdx, "_currentNodeIdx");
  RWInt(stream, &path->startingNodeIdx, "startingNodeIdx");
  RWInt(stream, &path->perchIdx, "perchIdx");
  RWBool(stream, &path->isOccupied, "_isOccupied");
  return 1;
}
DETIP_NATIVE(sub_823894B0, entityBodyPinataPath_Serialise);

// entityBodyPinataPathMovement_Serialise(stream, movement): the path movement (92 bytes): the next node, the two
// previous nodes, the six nodes to avoid, the avatars to avoid and in front, the personal space, the wanted direction,
// the path scale and the escape collision timeout. The original sets the stream's loop flag again for the second array
// without clearing it after the first. Returns 1.
int32_t entityBodyPinataPathMovement_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataPathMovement_s* movement) {
  using namespace serialise;
  SetSize<entityBodyPinataPathMovement_s>(stream);
  RWInt(stream, &movement->nextNodeIdx, "nextNodeIdx");
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kPathPrevNodes; ++i) {
    RWInt(stream, &movement->prevNodeIdx[i], "prevNodeIdx");
  }
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kPathAvoidNodes; ++i) {
    RWInt(stream, &movement->avoidNodeIdx[i], "avoidNodeIdx");
  }
  stream->isSerialisingLoop = 0;
  RWPointer(stream, &movement->avoidAvatar, "avoidAvatar");
  RWPointer(stream, &movement->avatarInFront, "avatarInFront");
  RWFloat(stream, &movement->personalSpaceRadius, "personalSpaceRadius");
  RWIntLeaveSuccess(stream, &movement->wantedDirection, "wantedDirection");
  RWFloat(stream, &movement->pathScale, "pathScale");
  RWFloat(stream, &movement->escapeCollisionTimeout, "escapeCollisionTimeout");
  return 1;
}
DETIP_NATIVE(sub_82389658, entityBodyPinataPathMovement_Serialise);

// entityBodyPinataPathExchangeAvatar(body, from, to): every path entry on `from` (newest first) let go of it: when `to`
// takes over a path of another shape (or there is no `to`), the owning box drops the newest entry as
// entityBodyPinataPathPop does; the entry's avatar is cleared (and, without `to`, its current node unset).
void entityBodyPinataPathExchangeAvatar(entityBodyPinataInst_s* body, avatar::avatarInst_s* from, avatar::avatarInst_s* to) {
  const db::dbVertexPath_s* fromPath = VertexPath(from);
  const db::dbVertexPath_s* toPath = to != nullptr ? VertexPath(to) : nullptr;
  ds::dsList2_s* paths = &body->pathList;
  for (int32_t i = static_cast<int32_t>(paths->listSize) - 1; i >= 0; --i) {
    auto* entry = reinterpret_cast<entityBodyPinataPath_s*>(paths->base.get() + static_cast<uint32_t>(paths->blockSize) * static_cast<uint32_t>(i));
    if (entry->pathAvatar != from) {
      continue;
    }
    if (to != nullptr) {
      const bool samePath = fromPath != nullptr && toPath != nullptr && fromPath->vertexNodeListSize == toPath->vertexNodeListSize;
      if (!samePath) {
        avatar::avatarInst_s* actor = ActorOf(body);
        if (IsLocal(actor)) {
          DropLastPath(body, actor);
        }
      }
    } else {
      avatar::avatarInst_s* actor = ActorOf(body);
      if (IsLocal(actor)) {
        DropLastPath(body, actor);
      }
      entry->currentNodeIdx = kNoNode;
    }
    entry->pathAvatar = nullptr;
  }
}
DETIP_NATIVE(sub_82389088, entityBodyPinataPathExchangeAvatar);

// entityBodyPinataPathForgetLost(body), native only: after a load that left out a path a pinata was on, as its mod is
// missing (game/tags/tags_dormant.h): what entityBodyPinataPathExchangeAvatar does for one that is removed. The load has
// taken the path itself out already, so here the pinata is off its path when it has none left, and heads for no node of
// the one it lost. For a pinata that lost none, only its next node is picked again.
void entityBodyPinataPathForgetLost(entityBodyPinataInst_s* body) {
  const entityBodyPinataPath_s* last = LastPath(body);
  ClearMovement(body);
  if ((last == nullptr || last->pathAvatar == nullptr) && Flag(body, kFlagOnPath) != 0) {
    Flag(body, kFlagOnPath) = 0;
    SetTriggerEnabled(ActorOf(body), 1);
  }
}

// entityBodyPinataPositionMonitorTick(body): the pinata's garden paving updated on its turn of the scene's tick, its
// garden region found and sent to it when it changes (or on its first tick), and a visitor outside the garden's regions
// 2 and 3 counted each tick it stays out (but in some body states), removed by its own box after 40.
void entityBodyPinataPositionMonitorTick(entityBodyPinataInst_s* body) {
  avatar::avatarInst_s* actor = ActorOf(body);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  app::appScene_s* scene = actor->scene;
  ml::mlVec position;
  avatar::avatarPosGet(actor, &position);
  if (scene != nullptr) {
    const uint32_t tick = scene->game->flagsScene->timer.elapsedTicks;
    if (((tick ^ body->randomSlot) & 0x3u) == 0 && garden != nullptr) {
      entityBodyPinata_meUpdatePaving(actor, body, garden);
    }
  }
  garden::gardenMain_s* ownGarden = PinataActorPartOf(actor)->juice.garden;
  const int32_t region = garden::gardenRegionGetClosestRegionId(ownGarden, &position);
  if (actor->_lifetime.ticks == 0) {
    entityMsgGardenRegion_s msg{};
    msg.msg.id = kMsgGardenRegion;
    msg.region = region;
    msg.previousRegion = 0;
    SendMsg(actor, &msg.msg);
    return;
  }
  entityBodyPinataInst_s* pinata = BodyOfActor(actor);
  int32_t known = 3;
  if (Flag(pinata, kFlagInRegion3) == 0) {
    known = Flag(pinata, kFlagInRegion2) != 0 ? 2 : 1;
  }
  const int32_t now = garden::gardenRegionGetClosestRegionId(ownGarden, &position);
  if (now != known) {
    entityMsgGardenRegion_s msg{};
    msg.msg.id = kMsgGardenRegion;
    msg.region = now;
    msg.previousRegion = known;
    SendMsg(actor, &msg.msg);
  }
  if (support::supportPinataObjIsDecoy(actor) != 0) {
    return;
  }
  entityBodyPinataInst_s* inGarden = BodyOfActor(actor);
  if (Flag(inGarden, kFlagInRegion3) != 0 || Flag(inGarden, kFlagInRegion2) != 0) {
    return;
  }
  if (IsStuckExempt(body->pinataBody.actorBody._state.id)) {
    body->stuckTick = 0;
    body->stuckCount = 0;
    return;
  }
  app::appScene_s* sceneNow = actor->scene;
  const uint32_t tick = sceneNow != nullptr ? sceneNow->timer.elapsedTicks : 0u;
  if (body->stuckTick < tick - 1) {
    body->stuckCount = 0;
  } else if (frame_rate::ConsoleFrameDue()) {
    // Frame rate fix: the original counts every tick, so above 30 fps a visitor had less time to find its way back in.
    ++body->stuckCount;
  }
  body->stuckTick = tick;
  if (IsLocal(actor) && !(body->stuckCount < kStuckTicksToRemove)) {
    scene::sceneAvatarRemoveInstX(actor);
  }
}
DETIP_NATIVE(sub_823899A8, entityBodyPinataPositionMonitorTick);

}  // namespace detip::native::entity

namespace detip::native::actor {

// The pinata body's path fields the avatar and scene vertex path code reads and writes inline on the guest, through the
// actor's body: its path list (+2332, the visits; the top one current, whose path avatar and node lead each block),
// the node its path movement heads for (+2240) and the occupant in front of it (+2280). Native only.
ds::dsList2_s* actorBodyGetVertexPathVisits(actorBodyInst_s* body) {
  return &entity::EntityPinataBodyOf(body)->pathList;
}

// The pinata body's path movement (+0x8C0), which the scene's target paths reset and scale.
entity::entityBodyPinataPathMovement_s* actorBodyGetPinataPathMovement(actorBodyInst_s* body) {
  return &entity::EntityPinataBodyOf(body)->_pathMovement;
}

int32_t actorBodyGetVertexPathPreviousNode(const actorBodyInst_s* body) {
  return entity::EntityPinataBodyOf(body)->_pathMovement.nextNodeIdx;
}

avatar::avatarInst_s* actorBodyGetInFront(const actorBodyInst_s* body) {
  return entity::EntityPinataBodyOf(body)->_pathMovement.avatarInFront;
}

void actorBodySetInFront(actorBodyInst_s* body, avatar::avatarInst_s* inFront) {
  entity::EntityPinataBodyOf(body)->_pathMovement.avatarInFront = inFront;
}

}  // namespace detip::native::actor
