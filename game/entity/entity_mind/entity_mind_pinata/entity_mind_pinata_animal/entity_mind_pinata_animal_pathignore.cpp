// entity mind pinata animal pathignore, native (stage 1 game/entity/entity_mind/entity_mind_pinata/
// entity_mind_pinata_animal/entity_mind_pinata_animal_pathignore.cpp): the avatars an animal's path finding ignores for
// a tick: the extra path costs their nodes get and take back.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_pathignore.h"

#include <bit>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_target.h"

namespace detip::native::entity {

namespace {

// The extra cost an ignored avatar's nodes get each tick when ignored avatars cost extra.
constexpr float kIgnoredExtraCost = 5.0f;  // 0x820E6E90

// No node's extra cost falls below 1.
constexpr float kMinimumNodeCost = 1.0f;

// A fence panel is an avatar of kind 21 (its pinata tag class).
constexpr uint32_t kKindFencePanel = 21;

// A node of the graph by its index.
astar::aStarNodeData_s* GraphNode(const astar::aStarData_s* graph, uint32_t index) {
  return reinterpret_cast<astar::aStarNodeData_s*>(graph->nodes + graph->nodeStride * index);
}

// A node's extra cost set, never below 1.
void ClampNodeCost(astar::aStarNodeData_s* node, float cost) {
  node->extraCostScale = cost;
  if (cost < kMinimumNodeCost) {
    node->extraCostScale = kMinimumNodeCost;
  }
}

// The pinata game's dirty node list (its A* proximity workspace's node list, the pinata workspace's +0x858).
astar::aStarNodeList_s* DirtyNodes(const app::appScene_s* scene) {
  return PinataGame(scene)->aStar.nodeList;
}

// meAdjustIgnoredAvatarExtraCost(mind, avatar, cost): adds `cost` to the extra cost of the A* nodes the avatar covers,
// never letting one fall below 1. A path object raises the nodes of its occupied list (only for a positive cost, each
// node also put on the pinata game's dirty list); a fence panel the two nodes beside it and the two nodes of its
// posts. Returns whether any nodes were touched (0 for no cost, or an avatar with neither).
int32_t meAdjustIgnoredAvatarExtraCost(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar, float cost) {
  if (cost == 0.0f) {
    return 0;
  }
  const scene::scenePathObject_s* const pathObject = avatar->_pathObject.pathObject;
  if (pathObject != nullptr) {
    const astar::aStarNodeList_s* const cells = pathObject->nodeList;
    astar::aStarNodeList_s* const dirty = DirtyNodes(AnimalActor(mind)->scene);
    if (cells == nullptr) {
      return 0;
    }
    const astar::aStarData_s* const graph = cells->data;
    if (!(cost > 0.0f)) {
      return 1;
    }
    const uint8_t* const top = cells->nodeList.top;
    for (const uint8_t* cell = cells->nodeList.base; cell < top; cell += sizeof(uint16_t)) {
      const uint32_t value = *reinterpret_cast<const uint16_t*>(cell);
      if ((value & 1u) != 0) {
        continue;  // a partial unit is not a whole node
      }
      const uint32_t index = value >> 1;
      astar::aStarNodeData_s* const node = GraphNode(graph, index);
      ClampNodeCost(node, cost + node->extraCostScale);
      uint16_t* const entry = static_cast<uint16_t*>(ds::dsList2Insert(&dirty->nodeList));
      *entry = static_cast<uint16_t>((index << 1) & 0xFFFEu);
    }
    return 1;
  }
  if (avatar->_pinata.tagClass != kKindFencePanel) {
    return 0;
  }
  // A fence panel: the two nodes beside it and the nodes of its two posts.
  app::appScene_s* const scene = avatar->scene;
  garden::gardenMain_s* const garden = PinataGame(scene)->garden;
  const astar::aStarData_s* const graph = AnimalActor(mind)->scene->aStar.data;
  const scene::scenePinataFencePanels_s* const panels = garden::gardenMainGetFencePanels(garden);
  const scene::scenePinataFencePosts_s* const posts = garden::gardenMainGetFencePosts(garden);
  ml::mlVec position;
  int32_t nodes[2];
  avatar::avatarPosGet(avatar, &position);
  scene::scenePinataFencePanelsGetNodesAdjacentToPanelAtPos(panels, nodes, &position, static_cast<uint32_t>(pinatajuice::meGetAxisClosestToCurrentAngle(JuiceOf(avatar))));
  const uint32_t axis = static_cast<uint32_t>(pinatajuice::meGetAxisClosestToCurrentAngle(JuiceOf(avatar)));
  // The posts' nodes share the original's frame words with the position's x and y: without posts (or post indexes)
  // the position's float bits are taken as node indexes, a retail quirk kept here.
  int32_t postNodes[2] = {std::bit_cast<int32_t>(position.x), std::bit_cast<int32_t>(position.y)};
  if (posts->grid != nullptr) {
    const astar::aStarData_s* const aStar = scene->aStar.data;
    int32_t corners[4];
    if (scene::meGetPostIndexes(posts, &position, axis, corners) != 0) {
      ml::mlVec cellA;
      ml::mlVec cellB;
      scene::scenePinataFencePostsGetCellPos(posts, corners[0], corners[1], &cellA);
      scene::scenePinataFencePostsGetCellPos(posts, corners[2], corners[3], &cellB);
      astar::aStarDataPPGetClosestNodeToPosition(aStar, &cellA, &postNodes[0]);
      astar::aStarDataPPGetClosestNodeToPosition(aStar, &cellB, &postNodes[1]);
    }
  }
  const int32_t indexes[4] = {nodes[0], nodes[1], postNodes[0], postNodes[1]};
  for (const int32_t index : indexes) {
    astar::aStarNodeData_s* const node = GraphNode(graph, static_cast<uint32_t>(index));
    if (cost > 0.0f) {
      ClampNodeCost(node, node->extraCostScale + cost);
    } else {
      ClampNodeCost(node, node->extraCostScale - -cost);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_823981D8, meAdjustIgnoredAvatarExtraCost);

// meRemoveAllExtraCost(scene): the extra cost of every dirty node lowered by an ignored avatar's 5, never below 1 (the
// original unrolls the walk by four).
void meRemoveAllExtraCost(const app::appScene_s* scene) {
  const astar::aStarNodeList_s* const dirty = DirtyNodes(scene);
  const uint8_t* const top = dirty->nodeList.top;
  const astar::aStarData_s* const graph = dirty->data;
  for (const uint8_t* entry = dirty->nodeList.base; entry < top; entry += sizeof(uint16_t)) {
    astar::aStarNodeData_s* const node = GraphNode(graph, static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(entry)) >> 1);
    ClampNodeCost(node, node->extraCostScale - kIgnoredExtraCost);
  }
}
DETIP_NATIVE(sub_823985E0, meRemoveAllExtraCost);

// A list emptied in place (its blocks kept).
void EmptyList(ds::dsList2_s* list) {
  list->listSize = 0;
  list->top = list->base;
}

}  // namespace

// entityMindPinataAnimalPathIgnorePreTick(mind): on the owning box, each ignored avatar stops affecting the A* graph
// (raising its nodes' extra cost first when ignored avatars cost extra), and the dirty nodes are flushed when there are
// any.
void entityMindPinataAnimalPathIgnorePreTick(entityMindPinataAnimalInst_s* mind) {
  if (!IsLocal(AnimalActor(mind))) {
    return;
  }
  const uint8_t* const top = mind->_pathIgnore.list.top;
  for (uint8_t* cursor = mind->_pathIgnore.list.base; cursor < top; cursor += sizeof(entityMindPinataAnimalPathIgnoreEntry_s)) {
    entityMindPinataAnimalPathIgnoreEntry_s* const entry = reinterpret_cast<entityMindPinataAnimalPathIgnoreEntry_s*>(cursor);
    if (mind->_pathIgnore.treatIgnoredAsExtraCost != 0) {
      if (meAdjustIgnoredAvatarExtraCost(mind, entry->avatar, kIgnoredExtraCost) != 0) {
        ++entry->extraCostCount;
      }
    }
    pinataobj::pinataobjAffectAStar(entry->avatar, 0);
  }
  if (mind->_pathIgnore.list.top.get() != mind->_pathIgnore.list.base.get()) {
    scene::sceneMainPinataAStarFlushDirtyNodesToAStar(&PinataGame(AnimalActor(mind)->scene)->aStar);
  }
}
DETIP_NATIVE(sub_82397FB8, entityMindPinataAnimalPathIgnorePreTick);

// entityMindPinataAnimalPathIgnorePostTick(mind): on the owning box, each ignored avatar affects the A* graph again
// (its nodes' extra cost lowered by what the pre tick raised when ignored avatars cost extra, and every extra cost
// taken back after); the dirty nodes are emptied and flushed, and the ignore list emptied.
void entityMindPinataAnimalPathIgnorePostTick(entityMindPinataAnimalInst_s* mind) {
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  if (!IsLocal(actor)) {
    return;
  }
  ds::dsList2_s* const list = &mind->_pathIgnore.list;
  const uint8_t* const top = list->top;
  app::appScene_s* const scene = actor->scene;
  for (uint8_t* cursor = list->base; cursor < top; cursor += sizeof(entityMindPinataAnimalPathIgnoreEntry_s)) {
    entityMindPinataAnimalPathIgnoreEntry_s* const entry = reinterpret_cast<entityMindPinataAnimalPathIgnoreEntry_s*>(cursor);
    pinataobj::pinataobjAffectAStar(entry->avatar, 1);
    if (mind->_pathIgnore.treatIgnoredAsExtraCost != 0) {
      const float raised = static_cast<float>(entry->extraCostCount);
      meAdjustIgnoredAvatarExtraCost(mind, entry->avatar, -(raised * kIgnoredExtraCost));
    }
  }
  if (mind->_pathIgnore.treatIgnoredAsExtraCost != 0) {
    meRemoveAllExtraCost(scene);
  }
  EmptyList(&DirtyNodes(scene)->nodeList);
  if (list->top.get() != list->base.get()) {
    scene::sceneMainPinataAStarFlushDirtyNodesToAStar(&PinataGame(AnimalActor(mind)->scene)->aStar);
  }
  EmptyList(list);
  mind->_pathIgnore.treatIgnoredAsExtraCost = 0;
}
DETIP_NATIVE(sub_82398078, entityMindPinataAnimalPathIgnorePostTick);

// entityMindPinataAnimalPathIgnoreAdd(mind, avatar): an avatar that affects the A* graph (pinataobjIsAffectingAStar,
// inlined) added to the mind's ignore list, with no extra cost yet.
void entityMindPinataAnimalPathIgnoreAdd(entityMindPinataAnimalInst_s* mind, avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(avatar);
  if (juice != nullptr && juice->isAffectingAStar != 0) {
    entityMindPinataAnimalPathIgnoreEntry_s* const entry = static_cast<entityMindPinataAnimalPathIgnoreEntry_s*>(ds::dsList2Insert(&mind->_pathIgnore.list));
    entry->avatar = avatar;
    entry->extraCostCount = 0;
  }
}
DETIP_NATIVE(sub_82398180, entityMindPinataAnimalPathIgnoreAdd);

}  // namespace detip::native::entity
