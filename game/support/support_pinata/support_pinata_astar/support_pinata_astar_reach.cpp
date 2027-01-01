// support_pinata_astar_reach, native: whether an actor can path between two positions, by a path calculated on its own
// A* search (with itself off the graph and, outside the sub gardens, the gates it may pass ignored).

#include <cstdint>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_pathignore.h"
#include "game/entity/entity_mind_types.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_world_pending.h"
#include "game/support/support_pinata_world_support.h"

namespace detip::native::support {

using namespace world;

namespace {

constexpr uint32_t kInstStateCalculating = 1;
constexpr uint32_t kInstStateDone = 3;

}  // namespace

// supportPinataAStarReachCanPathFromActorToPosition(result, actor, from, to, recalculate): nonzero (with *result the
// path) when the actor can path from one position to the other. Unless told to recalculate, the last path counts when
// it was for the same two nodes.
uint32_t supportPinataAStarReachCanPathFromActorToPosition(ds::dsList_s** result, avatar::avatarInst_s* actor, const ml::mlVec* from, const ml::mlVec* to, uint32_t recalculate) {
  scene::scenePathObject_s* pathing = actor->_pathObject.pathObject;
  app::appScene_s* scene = actor->scene;
  uint32_t ignoringGates = 0;
  if (pathing == nullptr) {
    return 0;
  }
  astar::aStarInst_s* inst = pathing->aStarInstance;
  if (inst == nullptr) {
    return 0;
  }
  const astar::aStarData_s* data = inst->data;
  int32_t startNode = 0;
  int32_t targetNode = 0;
  if (!astar::aStarDataPPGetClosestNodeToPosition(data, from, &startNode)) {
    return 0;
  }
  if (!astar::aStarDataPPGetClosestNodeToPosition(data, to, &targetNode)) {
    return 0;
  }
  if (recalculate == 0) {
    ds::dsList_s* last = inst->path;
    *result = last;
    if (last != nullptr && inst->currentNode == startNode && inst->destinationNode == targetNode) {
      return 1;
    }
  }
  pinataobj::pinataobjAffectAStar(actor, 0u);
  if (supportSceneIsThisASubGardenScene(scene) == 0) {
    ignoringGates = supportPinataAStarRemoveGatesIfPathable(actor, 0u, 0.0f);
  }
  astar::aStarInstReset(inst);
  inst->currentNode = startNode;
  inst->destinationNode = targetNode;
  inst->status = kInstStateCalculating;
  astar::aStarInstCalculatePath(inst, nullptr, pathing->surfacesAffectedBy, from, to, actor->_timer.secs, pathing->pathingRadius);
  pinataobj::pinataobjAffectAStar(actor, 1u);
  if (ignoringGates != 0) {
    entity::entityMindPinataAnimalPathIgnorePostTick(entity::EntityAnimalMindOf(MindOf(actor)));
  }
  if (inst->status == kInstStateDone && inst->valid != 0) {
    *result = astar::aStarInstGeneratePath(inst, from, to);
  } else {
    *result = nullptr;
  }
  return *result != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_8255F4E8, supportPinataAStarReachCanPathFromActorToPosition);

}  // namespace detip::native::support
