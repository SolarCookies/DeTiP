// scene_pinata_astar, native: the pinata game's astar bookkeeping: path object node lists that dirty the graph (each
// solid node's proximity map applied around it), the dirty nodes flushed into the graph's free space radii, and a walk
// over the active scene's avatars of one definition.

#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "game/astar/astar_support.h"
#include "game/ds/ds_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_astar_pending.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

using astar::aStarData_s;
using astar::aStarDataPP_s;

// The guest addresses of the two path object callbacks, which saves store (serialise_functionaddress.cpp).
constexpr uint32_t kPathObjectPreReleaseAddress = 0x8253D108;
constexpr uint32_t kPathObjectUpdatedAddress = 0x8253D130;

// A graph node list unit (aStarNodeListUnit_s): the node above a flag bit that marks the unit unused.
constexpr uint16_t kUnitUnused = 1;

const aStarDataPP_s* PP(const aStarData_s* data) {
  return reinterpret_cast<const aStarDataPP_s*>(data);
}

// a + b and a * b + c as the original's 32 bit add and mullw, wrapping instead of overflowing.
int32_t Add(int32_t a, int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

int32_t MulAdd(int32_t a, int32_t b, int32_t c) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b) + static_cast<uint32_t>(c));
}

// divw with the traps the compiler put after the division by the row width (twllei on a zero divisor, twlgei on
// INT32_MIN / -1): either stops the program, as the guest's trap does.
int32_t DivideWord(int32_t dividend, int32_t divisor) {
  if (divisor == 0 || (dividend == INT32_MIN && divisor == -1)) {
    std::abort();
  }
  return dividend / divisor;
}

// A grid index split into its column and row by the row width.
struct Cell {
  int32_t x;
  int32_t z;
};

Cell SplitIndex(int32_t index, int32_t width) {
  const int32_t z = DivideWord(index, width);
  const int32_t x = static_cast<int32_t>(static_cast<uint32_t>(index) - static_cast<uint32_t>(z) * static_cast<uint32_t>(width));
  return {x, z};
}

// A path object's node list applied to the scene's pinata proximity workspace, unless it stands for occupancy or cost.
void DirtyNodeList(app::appScene_s* scene, const astar::aStarNodeList_s* nodeList, uint32_t representation, uint32_t increment) {
  if (static_cast<int32_t>(representation) == kSceneAStarListOccupancy || static_cast<int32_t>(representation) == kSceneAStarListCost) {
    return;
  }
  sceneMainPinataAStarDirtyNodeList(&scene->game->aStar, nodeList, representation, increment);
}

#if DETIP_NATIVE_POINTER_BITS == 32
// The scene's lists the stage 1 offsets name: its first avatar (+0x624).
static_assert(offsetof(app::appScene_s, obj) + offsetof(sceneObjWorkspace_s, avatarListSentinel) + offsetof(ds::dsLinkedListNode_s, nextPtr) == 0x624);
#endif

}  // namespace

// sceneMainPinataAStarDirtyNodeList(pp, nodeList, representation, increment): the proximity maps of a path object's
// solid base nodes applied (or taken off): the full 7 by 7 map for a node at least three cells inside the base grid,
// the map clipped to the grid nearer its edge, then the node's layer change maps. Retail quirk: both the column and
// the row are tested against the base grid's width, and the representation is not read.
void sceneMainPinataAStarDirtyNodeList(scenePinataAStarPPWorkspace_s* pp, const astar::aStarNodeList_s* nodeList, [[maybe_unused]] uint32_t representation, uint32_t increment) {
  const uint16_t* const end = reinterpret_cast<const uint16_t*>(nodeList->nodeList.top.get());
  const uint16_t* unit = reinterpret_cast<const uint16_t*>(nodeList->nodeList.base.get());
  const aStarData_s* const data = pp->sceneAStar->data;
  const int32_t width = PP(data)->numberOfNodesBaseX;
  for (; unit < end; ++unit) {
    const uint32_t value = *unit;
    if ((value & kUnitUnused) != 0) {
      continue;
    }
    const int32_t node = static_cast<int32_t>(value >> astar::kNodeListUnitNodeShift);
    if (!(node < PP(data)->numberOfNodesBase)) {
      continue;
    }
    const Cell cell = SplitIndex(node, PP(data)->numberOfNodesBaseX);
    const bool inside = !(Add(cell.x, -3) < 0) && Add(cell.x, 3) < width && !(Add(cell.z, -3) < 0) && Add(cell.z, 3) < width;
    if (inside) {
      _sceneMainPinataAStarPPDirtyNodeList(pp, data, node, increment);
    } else {
      meApplyProximityMapOwnLayer(pp, data, node, increment);
    }
    meApplyProximityMapLayerChanges(pp, data, node, increment);
  }
}
DETIP_NATIVE(sub_8253B648, sceneMainPinataAStarDirtyNodeList);

// meApplyProximityMapOwnLayer(pp, data, node, increment): the workspace's standard 7 by 7 proximity map around the
// node, each cell only where it lies on the base grid. Retail quirk: an overlay node is split by the overlay grid's
// width, but its cells are bounded by the base grid's size and indexed on the base grid.
void meApplyProximityMapOwnLayer(scenePinataAStarPPWorkspace_s* pp, const aStarData_s* data, int32_t node, uint32_t increment) {
  const int32_t base = PP(data)->numberOfNodesBase;
  const int32_t sizeX = pp->numNodesBaseX;
  const int32_t sizeZ = pp->numNodesBaseZ;
  const Cell cell = node < base ? SplitIndex(node, PP(data)->numberOfNodesBaseX) : SplitIndex(Add(node, -base), PP(data)->numberOfNodesOverlayX);
  const uint32_t* const table = static_cast<const uint32_t*>(pp->proximityTables[kPinataAStarTableStandard].get());
  uint32_t rowWeights = 0;
  for (int32_t row = -3; row <= 3; ++row) {
    uint32_t weight = rowWeights;
    rowWeights += 7;
    const int32_t z = Add(row, cell.z);
    int32_t x = Add(cell.x, -3);
    for (int32_t column = 0; column < 7; ++column) {
      if (!(x < 0) && x < sizeX && !(z < 0) && z < sizeZ) {
        const int32_t target = MulAdd(PP(data)->numberOfNodesBaseX, z, x);
        meApplyProximityMapStandard(pp, data, target, table[weight], increment);
      }
      ++x;
      ++weight;
    }
  }
}
DETIP_NATIVE(sub_8253B750, meApplyProximityMapOwnLayer);

// sceneMainPinataAStarFlushDirtyNodesToAStar(pp): each dirty node's free space radius set from its proximity level (0
// for none), then the dirty list emptied and the dirty bits cleared. Nothing when there is no list or it is empty.
void sceneMainPinataAStarFlushDirtyNodesToAStar(scenePinataAStarPPWorkspace_s* pp) {
  const ds::dsList_s* const dirty = pp->dirtyList;
  if (dirty == nullptr || dirty->listSize == 0) {
    return;
  }
  const ds::dsList_s* const list = pp->dirtyList;
  aStarData_s* const data = pp->sceneAStar->data;
  const scenePinataAStarPPTables_s* const tables = scenePinataAStarPPGetTables();
  const int32_t* const end = reinterpret_cast<const int32_t*>(list->top.get());
  for (const int32_t* entry = reinterpret_cast<const int32_t*>(list->base.get()); entry < end; ++entry) {
    const int32_t node = *entry;
    const uint32_t level = _sceneMainPinataAStarPPFlushDirtyNodesToAStar(data, node);
    float radius = 0.0f;
    if (level != 0) {
      radius = node < PP(data)->numberOfNodesBase ? tables->radiusBase[level] : tables->radiusOverlay[level];
    }
    astar::Node(data, node)->freeSpaceRadius = radius;
  }
  ds::dsList_s* const emptied = pp->dirtyList;
  emptied->listSize = 0;
  emptied->top = emptied->base;
  const ds::dsBitArray_s* const bits = pp->dirtyBits;
  gl::glMemClear1(bits->base.get(), 0, bits->numberOfBytes);
}
DETIP_NATIVE(sub_8253D000, sceneMainPinataAStarFlushDirtyNodesToAStar);

// sceneMainPinataAStarPathObjectNodeListPreRelease(scene, list, representation): a path object's solid node list about
// to go takes its proximity maps off.
void sceneMainPinataAStarPathObjectNodeListPreRelease(app::appScene_s* scene, astar::aStarNodeList_s* list, uint32_t representation) {
  DirtyNodeList(scene, list, representation, 0);
}
DETIP_NATIVE(sub_8253D108, sceneMainPinataAStarPathObjectNodeListPreRelease);

// sceneMainPinataAStarPathObjectNodeListUpdated(scene, list, representation): a path object's solid node list just
// updated applies its proximity maps.
void sceneMainPinataAStarPathObjectNodeListUpdated(app::appScene_s* scene, astar::aStarNodeList_s* list, uint32_t representation) {
  DirtyNodeList(scene, list, representation, 1);
}
DETIP_NATIVE(sub_8253D130, sceneMainPinataAStarPathObjectNodeListUpdated);

// scenePinataForEachAvatarOfDefinition(definition, callback, data): callback(avatar, data) for each avatar of the
// active scene made from the object definition and not taken out of it; how many (name proposed). Without an active
// scene the original walks a list at guest address 0x624, which holds none; natively there are none.
int32_t scenePinataForEachAvatarOfDefinition(uint32_t definition, scenePinataAvatarCallback callback, avatar::avatarInst_s* data) {
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  if (scene == nullptr) {
    return 0;
  }
  int32_t count = 0;
  ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr;
  while (node != nullptr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromAvatarListNode(node);
    ds::dsLinkedListNode_s* const next = node->nextPtr;
    if (avatar::avatarInstGetIsRemoved(avatar) == 0 && avatar::avatarInstGetType(avatar) == definition) {
      ++count;
      callback(avatar, data);
    }
    node = next;
  }
  return count;
}
DETIP_NATIVE(sub_8253D180, scenePinataForEachAvatarOfDefinition);

// The two path object callbacks given their guest addresses, which saves store for them; has to run once before a
// path object with them is saved or loaded (native only).
void scenePinataAStarFunctionAddressInstall() {
  serialise::serialiseFunctionAddressInstall(kPathObjectPreReleaseAddress, reinterpret_cast<serialise::serialiseAnyFunction>(&sceneMainPinataAStarPathObjectNodeListPreRelease));
  serialise::serialiseFunctionAddressInstall(kPathObjectUpdatedAddress, reinterpret_cast<serialise::serialiseAnyFunction>(&sceneMainPinataAStarPathObjectNodeListUpdated));
}

}  // namespace detip::native::scene
