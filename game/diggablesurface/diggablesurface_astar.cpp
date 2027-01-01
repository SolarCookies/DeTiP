// diggablesurface_astar, native: the diggable surface's part in the A* graph: the nodes it updates when the ground
// changes, with the drink sources on them. The linker also placed some desc code here: two desc handlers and the desc
// list's execute.

#include <bit>

#include "game/astar/astar_support.h"
#include "game/desc/desc.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"

namespace detip::native::diggablesurface {

using namespace constant;

namespace {

constexpr float kNodeMargin = 16.0f;                                    // 0x8200843C: nodes this far outside the box update too
constexpr float kCoverageHalfSize = 8.0f;                               // 0x82152408: the ground a node takes its surface type from
constexpr float kLowestNodeHeight = std::bit_cast<float>(0xC03CCCCDu);  // -2.95, 0x821611F0: nodes over water stay this high
constexpr uint32_t kSourceEnabled = 0x200000;                           // a food source's flag while it can be eaten

// The scene's partition a food source's occupancy lives in: its manager's scene's.
scene::scenePartitionCube_s* SourcePartition(const scene::scenePinataFoodSource_s* source) {
  return app::appSceneGetPartitionCube(scene::scenePinataFoodSourceWorkspaceGetScene(scene::scenePinataFoodSourceGetManager(source)));
}

}  // namespace

// diggablesurfaceAStarUpdateRadius(surface, pos, radius, updateNodeHeight, preserveBoundaryNodeSurfaces): the A* nodes
// over the square of radius around pos updated, from 20 below to 20 above.
void diggablesurfaceAStarUpdateRadius(diggablesurfaceInst_s* surface, const mlVec* pos, float radius, uint32_t updateNodeHeight, uint32_t preserveBoundaryNodeSurfaces) {
  const mlVec min{pos->x - radius, kBoxBottom, pos->z - radius};
  const mlVec max{pos->x + radius, kBoxTop, pos->z + radius};
  diggablesurfaceAStarUpdateXZBox(surface, &min, &max, updateNodeHeight, preserveBoundaryNodeSurfaces);
}
DETIP_NATIVE(sub_822EFB90, diggablesurfaceAStarUpdateRadius);

// diggablesurfaceAStarUpdateXZBox(surface, min, max, updateNodeHeight, preserveBoundaryNodeSurfaces): the A* nodes over
// the box (16 wider on x and z, -20 to 20 high) brought up to date with the ground: with updateNodeHeight each node
// inside takes the height of its vertex (at least -2.95); unless preserveBoundaryNodeSurfaces keeps a garden boundary
// node as it is, each takes the surface type of the ground 8 around it, and the drink source on it is enabled and moved
// to the drinkable water there, or disabled when there is none. Then the IMap passability is marked dirty over it.
//
// The drinkable water search compares against the height its out position already holds (a retail quirk): the
// original's frame slot keeps the last node's result, and holds whatever the stack had before for the first. Native
// code keeps the slot across nodes the same way and starts it at 0, which every water vertex is below.
void diggablesurfaceAStarUpdateXZBox(diggablesurfaceInst_s* surface, const mlVec* boxMin, const mlVec* boxMax, uint32_t updateNodeHeight, uint32_t preserveBoundaryNodeSurfaces) {
  const float maxX = boxMax->x;
  const float maxZ = boxMax->z;
  const float minX = boxMin->x;
  const float minZ = boxMin->z;
  app::appScene_s* scene = SceneOf(surface);
  const float highX = maxX + kNodeMargin;
  const float highZ = maxZ + kNodeMargin;
  const mlVec high{highX, kBoxTop, highZ};
  scene::scenePinataIMap_s* iMap = scene::scenePinataGetIMap(app::appSceneGetPinata(scene));
  const mlVec low{minX - kNodeMargin, kBoxBottom, minZ - kNodeMargin};
  astar::aStarNodeList_s* list = scene::sceneAStarListGrabNodesBox(app::appSceneGetAStar(scene), &low, &high);
  if (list != nullptr) {
    mlVec drinkPos{0.0f, 0.0f, 0.0f};
    const uint16_t* end = reinterpret_cast<const uint16_t*>(list->nodeList.top.get());
    for (const uint16_t* entry = reinterpret_cast<const uint16_t*>(list->nodeList.base.get()); entry < end; ++entry) {
      const int32_t node = static_cast<int32_t>(*entry >> astar::kNodeListUnitNodeShift);
      const astar::aStarNodeData_s* nodeData = astar::Node(list->data, node);
      mlVec nodePos;
      mlVec place = nodeData->position;
      nodePos = place;
      scene::scenePinataFoodSource_s* drinkSource = diggablesurfaceInstGetDrinkSourceFromWorldPosition(surface, &nodePos);
      int32_t vertexX;
      int32_t vertexZ;
      diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(place.x), Int(place.z), &vertexX, &vertexZ);
      if (updateNodeHeight != 0 && !(place.x < low.x) && !(place.y < low.y) && !(place.z < low.z) && !(place.x > highX) && !(place.y > kBoxTop) && !(place.z > highZ)) {
        mlVec ground;
        diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, vertexX, vertexZ, &ground);
        float height = ground.y;
        if (height < kLowestNodeHeight) {
          height = kLowestNodeHeight;
          ground.y = height;
        }
        nodePos.y = height;
        astar::aStarData_s* data = list->data;
        data->virtualFns.setNodePositionFn(data, node, &nodePos);
        place = nodePos;
      }
      if (preserveBoundaryNodeSurfaces != 0) {
        if (garden::gardenAStarIsBoundaryNode(surface->garden, node) != 0) {
          continue;
        }
        place = nodePos;
      }
      const mlVec coverageLow{place.x - kCoverageHalfSize, place.y, place.z - kCoverageHalfSize};
      const mlVec coverageHigh{place.x + kCoverageHalfSize, place.y, place.z + kCoverageHalfSize};
      astar::aStarData_s* data = list->data;
      const uint32_t tag = diggablesurfaceInstGetHighestCoverageSurfaceXZBox(surface, &coverageLow, &coverageHigh);
      const uint32_t type = support::supportPinataSurfaceGetTypeFromTag(tag);
      astar::Node(data, node)->surface = static_cast<uint8_t>(type);
      if (drinkSource == nullptr) {
        continue;
      }
      const int32_t valid = diggablesurfaceInstGetValidDrinkableWaterPosAtAstarNodePos(surface, &drinkPos, &nodePos);
      uint32_t* flags = scene::scenePinataFoodSourceGetFlags(drinkSource);
      const uint32_t was = *flags;
      if (valid != 0) {
        if ((was & kSourceEnabled) == 0) {
          scene::scenePartitionCube_s* partition = SourcePartition(drinkSource);
          *flags = was | kSourceEnabled;
          scene::_scenePartitionCubeUpdateOccupancy(partition, scene::scenePinataFoodSourceGetPartition(drinkSource));
        }
        scene::scenePinataFoodSourceUpdate(drinkSource, &drinkPos, scene::scenePinataFoodSourceWorkspaceGetScene(scene::scenePinataFoodSourceGetManager(drinkSource)));
      } else if ((was & kSourceEnabled) != 0) {
        scene::scenePartitionCube_s* partition = SourcePartition(drinkSource);
        *flags = was & ~kSourceEnabled;
        scene::_scenePartitionCubeRemoveOccupancy(partition, scene::scenePinataFoodSourceGetPartition(drinkSource), scene::scenePinataFoodSourceGetOccupancyA(drinkSource), scene::scenePinataFoodSourceGetOccupancyB(drinkSource));
      }
    }
    ds::dsList2Destruct(&list->nodeList);
    gl::glMemFree(list);
  }
  scene::scenePinataIMapLogPassibilityDirtyXZBox(iMap, &low, &high);
}
DETIP_NATIVE(sub_822EFBF8, diggablesurfaceAStarUpdateXZBox);

// diggablesurfaceAStar_meGetDataSize() (name proposed): 20.
uint32_t diggablesurfaceAStar_meGetDataSize() {
  return 20;
}
DETIP_NATIVE(sub_822EF998, diggablesurfaceAStar_meGetDataSize);

// diggablesurfaceAStar_meLoadUnlockable(a, item, b, c, out) (name proposed): the unlockable of the item (its asset id
// at +68) loaded through the current player's unlockables manager (its profile's), into out: the tutorial's player in
// the tutorial and just for fun modes when there is one, else the local player. Nothing without a player. Returns 0.
uint32_t diggablesurfaceAStar_meLoadUnlockable(uint32_t a, const uint8_t* item, uint32_t b, uint32_t c, uint32_t* out) {
  constexpr uint32_t kItemUnlockable = 68;
  player::playerInst_s* player = player::playerInstGetLocalPlayer();
  if ((player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) && player::playerInstGetTutorialPlayer() != nullptr) {
    player = player::playerInstGetTutorialPlayer();
  }
  if (player == nullptr) {
    return 0;
  }
  const player::profileInst_s* profile = player::playerInstGetProfile(player);
  ui::uiGameShopUnlockablesManagerInst_s* manager = profile != nullptr ? player::profileInstGetUnlockablesManager(profile) : nullptr;
  *out = ui::uiGameShopUnlockablesManagerInstLoadUnlockable(manager, item + kItemUnlockable);
  return 0;
}
DETIP_NATIVE(sub_822EF9A0, diggablesurfaceAStar_meLoadUnlockable);

namespace {

// The header every desc of a desc list starts with: its type (0 ends the list), the software version it was saved at
// and its size in bytes.
struct descHeader_s {
  int32_t type;
  uint16_t version;
  uint16_t unknown_06;
  uint32_t size;
};

static_assert(sizeof(descHeader_s) == 12);

// Whether the desc was saved at its type's current version (the version getter's low half word).
bool DescCurrent(const descHeader_s* desc) {
  return (desc::descTypeGetVersion(static_cast<uint32_t>(desc->type)) & 0xFFFF) == desc->version;
}

const descHeader_s* NextDesc(const descHeader_s* desc) {
  return reinterpret_cast<const descHeader_s*>(reinterpret_cast<const uint8_t*>(desc) + desc->size);
}

}  // namespace

// descComExecuteList(unused, list) (name proposed; the linker placed this desc code here): a desc list executed back
// into the game when every desc saved at its type's current version can be: then each such desc is executed (an
// execute may stop the walk through keepGoing, and each gets the last nonzero result before it), the game ids are
// ticked, and 1 is returned. 0 without a list or when one cannot be executed.
uint32_t descComExecuteList(uint32_t unused, const uint8_t* list) {
  if (list == nullptr) {
    return 0;
  }
  uint32_t keepGoing = 1;
  uint32_t ok = 1;
  for (const descHeader_s* desc = reinterpret_cast<const descHeader_s*>(list); desc->type != 0;) {
    if (DescCurrent(desc)) {
      ok = desc::descTypeCanExecute(static_cast<uint32_t>(desc->type), desc);
      keepGoing = ok;
    } else {
      ok = keepGoing;
    }
    desc = NextDesc(desc);
    if (ok == 0) {
      return 0;
    }
  }
  if (ok == 0) {
    return 0;
  }
  uint32_t previous = 0;
  for (const descHeader_s* desc = reinterpret_cast<const descHeader_s*>(list); desc->type != 0;) {
    if (DescCurrent(desc)) {
      const uint32_t result = desc::descTypeExecute(static_cast<uint32_t>(desc->type), desc, previous, &keepGoing);
      if (result != 0) {
        previous = result;
      }
    }
    desc = NextDesc(desc);
    if (keepGoing == 0) {
      break;
    }
  }
  game::gameIdMasterTick();
  return 1;
}
DETIP_NATIVE(sub_822EFA30, descComExecuteList);

}  // namespace detip::native::diggablesurface
