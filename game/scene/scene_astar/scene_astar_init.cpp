// scene_astar_init, native: building the scene's A* graph, from the background model's A* unit or generated from the
// scene's bounds, its preprocessing passes, and the node states its searches share.

#include <bit>
#include <cstdint>

#include "game/app/app_trap_areas.h"
#include "game/astar/astar.h"
#include "game/astar/astar_nodestates.h"
#include "game/astar/astar_support.h"
#include "game/db/db.h"
#include "game/ds/ds_bitarray.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/hit/hit_types.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_astar_pending.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

namespace fpu = ml::fpu;

using astar::aStarData_s;
using astar::aStarDataPP_s;
using astar::aStarNodeData_s;
using ml::mlVec;

constexpr float kMaxNodes = 32767.0f;                                           // 0x821614B0
constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0x821611A0, 0.49999999

// The box and node sizes the automatic graph uses: the default box without scene bounds (its x and z from rdata, its
// y from two words the original shares with other code), the node size, the step each side shrinks by until the grid
// is small enough (also the half node the overlay layer is set in by), and the cells per unit the box snaps to.
constexpr float kDefaultMinXZ = -256.0f;      // 0x821619E4
constexpr float kDefaultMaxXZ = 256.0f;       // 0x821611CC
constexpr float kDefaultMinY = -10.0f;        // 0x82BF7BFC
constexpr float kDefaultMaxY = 10.0f;         // 0x8210A9F4
constexpr float kAutoNodeSize = 16.0f;        // 0x8200843C
constexpr float kAutoShrinkStep = 8.0f;       // 0x82152408
constexpr float kAutoCellsPerUnit = 0.0625f;  // 0x821611C8

// The solid probe of the automatic graph: the node's half size times this is the sphere's radius, and the first sphere
// sits this far above the half size.
constexpr float kSphereRadiusScale = std::bit_cast<float>(0x3F59999Au);  // 0x82BF7BF8, 0.85
constexpr float kSphereLift = 4.0f;                                     // 0x8216118C

// The hit tests the automatic graph asks for: the floor under a node, then the solids around it.
constexpr uint32_t kHitMaskFloor = 12;
constexpr uint32_t kHitMaskSolid = 4;

// The layers of a PP graph meInitialiseAutomaticData fills.
constexpr uint32_t kLayerBase = 1;
constexpr uint32_t kLayerOverlay = 2;

// The units of a model the background graph comes from (meGetUnit types).
constexpr int32_t kModelUnitAStar = 9;
constexpr int32_t kModelUnitBreakConnection = 14;

// The graph type the preprocessing passes run on. Retail compares with 1, while aStarDataAlloc makes every graph type
// 3 (kDataTypePP), so in retail the passes never run.
constexpr uint32_t kAStarDataPP = 1;

// The node flags a background model's A* unit sets, and the solid count's bits.
constexpr uint16_t kFlagConfined = 1u << astar::kNodeConfinedShift;
constexpr uint16_t kFlagDeadEnd = 1u << astar::kNodeDeadEndShift;
constexpr uint16_t kFlagSeeThrough = 1u << astar::kNodeSeeThroughShift;
constexpr uint16_t kFlagSolidCount = 0x78;
constexpr uint16_t kSolidCountOne = 0x8;

// The first hit of a locked workspace's first contact, which a hit test that hit leaves there.
const hit::HitResult_s* FirstHit(const sceneObjHitWorkspace_s* hits) {
  return reinterpret_cast<const hit::HitResult_s*>(hits->contacts[0].hitResultList->base.get());
}

// An integer as a float the way the original turns it: through a double.
float IntToFloat(int64_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// The solid count of a node's flags one higher (its 4 bits wrap).
uint16_t SolidCountUp(uint16_t flags) {
  return static_cast<uint16_t>((((flags & 0xFFF8u) + kSolidCountOne) & kFlagSolidCount) | (flags & ~static_cast<uint32_t>(kFlagSolidCount)));
}

// The node's bit set in the floor failure bit array.
void MarkFloorFailure(ds::dsBitArray_s* floorFailures, int32_t node) {
  uint8_t& bits = floorFailures->base[static_cast<uint32_t>(node) >> 3];
  bits = static_cast<uint8_t>(bits | (1u << (static_cast<uint32_t>(node) & 7u)));
}

// The passes for a preprocessed graph, as both builders run them.
void PreProcess(sceneAStarWorkspace_s* aStarWorkspace, aStarData_s* data, const ds::dsBitArray_s* floorFailureArray) {
  const sceneAStarPreProcess_s* passes = sceneAStarGetPreProcess();
  const uint32_t breakByHeight = passes->breakByHeight;
  const uint32_t solidify = passes->solidifyIsolatedNodes;
  if (data->type != kAStarDataPP) {
    return;
  }
  if (passes->increaseOutermostCost != 0) {
    meIncreaseOutermostCost(data);
  }
  if (passes->extendEdges != 0) {
    meExtendEdges(data, floorFailureArray);
  }
  if (solidify != 0) {
    meSolidifyIsolatedNodes(data);
  }
  if (breakByHeight != 0) {
    meBreakConnectionsByHeight(aStarWorkspace, data);
  }
}

// A value rounded to the nearest integer as the original does it: less a hair under 0.5 (or plus it), then fctid.
double RoundDown(double value) {
  return static_cast<double>(fpu::ConvertToInt64(value - kAlmostHalf));
}

double RoundUp(double value) {
  return static_cast<double>(fpu::ConvertToInt64(value + kAlmostHalf));
}

// A node's flags from the background model's flags for it: bit 0 confined, bit 1 clear adds one to the not player see
// through count (set, it is left alone), bit 2 force visibility, bit 3 camera solid, bits 13 to 15 how it stands on the
// floor (0 open, 1 solid and failed, 2 solid failed and dead end, 3 cleared failed and see through), and the top byte's
// low five bits its surface.
void ApplyUnitNodeFlags(aStarNodeData_s* entry, const db::dbAStarNode_s* record, ds::dsBitArray_s* floorFailures, int32_t node) {
  const uint16_t from = record->flags;
  entry->flags = static_cast<uint16_t>((entry->flags & 0xFFFEu) | (from & kFlagConfined));
  if (((from >> 1) & 1u) == 0) {
    // Retail reads the flag a second time here and, were it set by then, would count one down instead.
    entry->flags2 = static_cast<uint8_t>((entry->flags2 & 0x0Fu) | ((entry->flags2 & 0xF0u) + 0x10u));
  }
  entry->flags2 = static_cast<uint8_t>((((from >> 2) << 1) & 0x2u) | (entry->flags2 & 0xFDu));
  entry->flags2 = static_cast<uint8_t>((entry->flags2 & 0xFEu) | ((from >> 3) & 0x1u));
  switch (static_cast<uint32_t>(from) >> 13) {
    case 0:
      entry->flags = static_cast<uint16_t>(entry->flags & ~kFlagSolidCount);
      entry->flags = static_cast<uint16_t>(entry->flags | kFlagSeeThrough);
      entry->flags = static_cast<uint16_t>(entry->flags & ~kFlagDeadEnd);
      break;
    case 1:
      entry->flags = SolidCountUp(entry->flags);
      entry->flags = static_cast<uint16_t>(entry->flags | kFlagSeeThrough);
      MarkFloorFailure(floorFailures, node);
      entry->flags = static_cast<uint16_t>(entry->flags & ~kFlagDeadEnd);
      break;
    case 2:
      entry->flags = SolidCountUp(entry->flags);
      entry->flags = static_cast<uint16_t>(entry->flags & ~kFlagSeeThrough);
      MarkFloorFailure(floorFailures, node);
      entry->flags = static_cast<uint16_t>(entry->flags & ~kFlagDeadEnd);
      break;
    case 3:
      entry->flags = static_cast<uint16_t>(entry->flags & ~kFlagSolidCount);
      entry->flags = static_cast<uint16_t>(entry->flags | kFlagSeeThrough);
      MarkFloorFailure(floorFailures, node);
      entry->flags = static_cast<uint16_t>(entry->flags | kFlagDeadEnd);
      break;
    default:
      break;
  }
  entry->surface = static_cast<uint8_t>((from >> 8) & 0x1Fu);
}

// Native only: whether the scene is a trap area of a mod's, whose land the game never saw.
bool IsModArea(const app::appScene_s* scene) {
  return app::IsModTrapArea(app::appSceneGetThreadId(scene));
}

// Native only: whether every node of the grid over a box, the overlay's too, has a number a search can hold (an int16_t).
// The original counts the base layer alone, which is enough for the lands it has.
bool BothLayersFit(const mlVec& min, const mlVec& max) {
  const auto cells = [](float from, float to) { return static_cast<int64_t>(RoundUp(to * kAutoCellsPerUnit) - RoundDown(from * kAutoCellsPerUnit)); };
  const int64_t x = cells(min.x, max.x);
  const int64_t z = cells(min.z, max.z);
  return x * z + (x - 1) * (z - 1) < static_cast<int64_t>(kMaxNodes);
}

}  // namespace

// sceneAStarGetPreProcess(): which preprocessing passes a new graph gets and whether every scene loads one (the guest's
// switches at 0x82BEFE18, as retail builds them: the outermost cost, isolated node and height passes on, the edge pass
// and every scene loading off). Native only: the guest's data is a global the pinata game's init and the scene script
// write.
sceneAStarPreProcess_s* sceneAStarGetPreProcess() {
  static sceneAStarPreProcess_s preProcess = {1, 0, 1, 1, 0};
  return &preProcess;
}

// sceneAStarInitSetupData(scene, isSerialising): the scene's A* graph from its background model's A* unit, else
// generated, preprocessed; then the node states, each numbered.
void sceneAStarInitSetupData(app::appScene_s* scene, [[maybe_unused]] int32_t isSerialising) {
  sceneAStarWorkspace_s* aStarWorkspace = &scene->aStar;
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(scene);
  if (background != nullptr) {
    const db::dbModel_s* model = avatar::avatarInstGetDbModel(background);
    if (model != nullptr) {
      const db::dbAStarBreakConnection_s* breakConnection = static_cast<const db::dbAStarBreakConnection_s*>(db::meGetUnit(model, kModelUnitBreakConnection));
      const db::dbAStar_s* unit = static_cast<const db::dbAStar_s*>(db::meGetUnit(model, kModelUnitAStar));
      if (unit != nullptr) {
        ds::dsBitArray_s* floorFailures = meInitialiseDataFromBackgroundModelData(aStarWorkspace, 0, &aStarWorkspace->data, unit);
        mePreProcessBackgroundModelData(aStarWorkspace, aStarWorkspace->data, breakConnection, floorFailures);
        if (floorFailures != nullptr) {
          gl::glMemFree(floorFailures);
        }
      }
    }
  }
  if (aStarWorkspace->data == nullptr) {
    ds::dsBitArray_s* floorFailures = meAutomaticallyGenerateData(aStarWorkspace);
    aStarData_s* data = aStarWorkspace->data;
    if (data != nullptr) {
      PreProcess(aStarWorkspace, data, floorFailures);
    }
    if (floorFailures != nullptr) {
      gl::glMemFree(floorFailures);
    }
    if (aStarWorkspace->data == nullptr) {
      return;
    }
  }
  const int32_t numberOfNodes = aStarWorkspace->data->numberOfNodes;
  astar::aStarNodeInst_s* nodes = static_cast<astar::aStarNodeInst_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(numberOfNodes) * static_cast<uint32_t>(sizeof(astar::aStarNodeInst_s))));
  for (int32_t i = 0; i < numberOfNodes; ++i) {
    nodes[i].node = static_cast<int16_t>(i);
  }
  astar::aStarNodeStatesForget(nodes);  // native only: a new array, whatever was once at its address
  aStarWorkspace->nodes = nodes;
}
DETIP_NATIVE(sub_82259390, sceneAStarInitSetupData);

// meIsNodeSizeOkForAutoGeneratedData(nodeSize, aabbMin, aabbMax): whether a grid of nodeSize over the box, its corners
// rounded out to whole nodes, has fewer than 32767 nodes.
int32_t meIsNodeSizeOkForAutoGeneratedData(float nodeSize, const mlVec* aabbMin, const mlVec* aabbMax) {
  const float perNode = 1.0f / nodeSize;
  const float minX = aabbMin->x * perNode;
  const float minZ = aabbMin->z * perNode;
  const float maxX = aabbMax->x * perNode;
  const float maxZ = aabbMax->z * perNode;
  const float firstZ = static_cast<float>(RoundDown(minZ));
  const float firstX = static_cast<float>(RoundDown(minX));
  const float lastZ = static_cast<float>(RoundUp(maxZ));
  const float lastX = static_cast<float>(RoundUp(maxX));
  const float depth = lastZ * nodeSize - firstZ * nodeSize;
  const float width = lastX * nodeSize - firstX * nodeSize;
  const float nodesZ = static_cast<float>(RoundDown(depth * perNode + 0.5f));
  const float nodesX = static_cast<float>(RoundDown(width * perNode + 0.5f));
  return nodesZ * nodesX < kMaxNodes ? 1 : 0;
}
DETIP_NATIVE(sub_822597A0, meIsNodeSizeOkForAutoGeneratedData);

// mePreProcessBackgroundModelData(aStarWorkspace, data, breakConnection, floorFailureArray): the preprocessing passes
// on a graph from the background model, then its authored broken connections.
void mePreProcessBackgroundModelData(sceneAStarWorkspace_s* aStarWorkspace, aStarData_s* data, const db::dbAStarBreakConnection_s* breakConnection, const ds::dsBitArray_s* floorFailureArray) {
  if (data->type != kAStarDataPP) {
    return;
  }
  PreProcess(aStarWorkspace, data, floorFailureArray);
  if (breakConnection != nullptr) {
    meBreakConnections(data, breakConnection);
  }
}
DETIP_NATIVE(sub_82259ED8, mePreProcessBackgroundModelData);

// meAutomaticallyGenerateData(aStarWorkspace): a PP graph generated over the scene's bounds (or the defaults without
// them), the box shrunk until the grid is small enough, snapped to whole nodes of 1/16 cells; every base and overlay
// node placed on the floor the scene's hit tests find. Returns the floor failure bit array, which nothing here marks.
ds::dsBitArray_s* meAutomaticallyGenerateData(sceneAStarWorkspace_s* aStarWorkspace) {
  const sceneExtentBounds_s& bounds = aStarWorkspace->scene->extent.bgBound;
  const uint8_t known = bounds.isValid;
  mlVec low = bounds.min;
  mlVec high = bounds.max;
  mlVec boxMin = low;
  mlVec boxMax = high;
  if (known == 0) {
    low.x = kDefaultMinXZ;
    high.x = kDefaultMaxXZ;
    low.z = low.x;
    low.y = kDefaultMinY;
    high.z = high.x;
    high.y = kDefaultMaxY;
    boxMin = low;
    boxMax = high;
  }
  int32_t ok = meIsNodeSizeOkForAutoGeneratedData(kAutoNodeSize, &boxMin, &boxMax);
  const bool modArea = IsModArea(aStarWorkspace->scene);  // native only
  while (ok == 0 || (modArea && !BothLayersFit(boxMin, boxMax))) {
    low.x += kAutoShrinkStep;
    boxMin.x = low.x;
    low.z += kAutoShrinkStep;
    boxMin.z = low.z;
    high.x -= kAutoShrinkStep;
    boxMax.x = high.x;
    high.z -= kAutoShrinkStep;
    boxMax.z = high.z;
    ok = meIsNodeSizeOkForAutoGeneratedData(kAutoNodeSize, &boxMin, &boxMax);
  }
  boxMax.y = high.y;

  // The box snapped out to whole cells, then the cells across it.
  const float cellsPerUnit = kAutoCellsPerUnit;
  const float firstZ = static_cast<float>(RoundDown(low.z * cellsPerUnit));
  const float lastZ = static_cast<float>(RoundUp(high.z * cellsPerUnit));
  const float firstX = static_cast<float>(RoundDown(low.x * cellsPerUnit));
  const float lastX = static_cast<float>(RoundUp(high.x * cellsPerUnit));
  boxMin.x = firstX * kAutoNodeSize;
  boxMin.y = low.y;
  boxMin.z = firstZ * kAutoNodeSize;
  const float snappedMaxX = lastX * kAutoNodeSize;
  const float snappedMaxZ = lastZ * kAutoNodeSize;
  const float depth = snappedMaxZ - boxMin.z;
  const float width = snappedMaxX - boxMin.x;
  // Retail converts both counts through the box's max x and y on the stack, leaving them overwritten; nothing reads
  // the box's max afterwards, so the native box keeps its values.
  const int32_t nodesZ = fpu::ConvertToInt32TowardZero(depth * cellsPerUnit + 0.5f);
  const int32_t nodesX = fpu::ConvertToInt32TowardZero(width * cellsPerUnit + 0.5f);
  // Retail passes the box's max and 2 to aStarDataPPAlloc as well, which does not read them.
  aStarWorkspace->data = astar::aStarDataPPAlloc(nodesX, nodesZ, &boxMin, kAutoNodeSize);
  const uint32_t bits = static_cast<uint32_t>(nodesZ - 1) * static_cast<uint32_t>(nodesX - 1) + static_cast<uint32_t>(nodesZ) * static_cast<uint32_t>(nodesX);
  ds::dsBitArray_s* floorFailures = ds::dsBitArrayAlloc(bits);

  // The base layer over the snapped box. Retail also hands meInitialiseAutomaticData the floor failures on the stack,
  // where it never reads them.
  meInitialiseAutomaticData(kLayerBase, aStarWorkspace, &boxMin, &boxMax, nodesX, nodesZ, low.y, high.y, kAutoNodeSize, kAutoShrinkStep);

  // The overlay layer: one node fewer each way, half a node in.
  boxMax.x = snappedMaxX - kAutoShrinkStep;
  boxMax.z = snappedMaxZ - kAutoShrinkStep;
  boxMin.x += kAutoShrinkStep;
  boxMin.z += kAutoShrinkStep;
  meInitialiseAutomaticData(kLayerOverlay, aStarWorkspace, &boxMin, &boxMax, nodesX - 1, nodesZ - 1, low.y, high.y, kAutoNodeSize, kAutoShrinkStep);
  return floorFailures;
}
DETIP_NATIVE(sub_82259510, meAutomaticallyGenerateData);

// meInitialiseDataFromBackgroundModelData(aStarWorkspace, isSerialising, out, unit): a PP graph from the background
// model's A* unit into *out: the base nodes placed and flagged as the unit gives them (their floor failures in the
// returned bit array), then each overlay node at the average height of the base nodes around it, solid when any of
// them is.
ds::dsBitArray_s* meInitialiseDataFromBackgroundModelData(sceneAStarWorkspace_s* aStarWorkspace, [[maybe_unused]] int32_t isSerialising, Ptr<aStarData_s>* out, const db::dbAStar_s* unit) {
  const app::appScene_s* scene = aStarWorkspace->scene;
  const int32_t numberX = unit->width;
  const int32_t numberZ = unit->height;
  const float nodeSize = IntToFloat(unit->cell);
  mlVec boxMin;
  mlVec boxMax;
  boxMin.y = scene->extent.bgBound.min.y;
  boxMax.y = scene->extent.bgBound.max.y;
  const int32_t count = static_cast<int32_t>(static_cast<uint32_t>(numberX) * static_cast<uint32_t>(numberZ));
  const float half = nodeSize * 0.5f;
  float minXZ[2];
  float maxXZ[2];
  db::dbAStarGetMinMaxXZ(unit, &minXZ[0], &minXZ[1], &maxXZ[0], &maxXZ[1]);
  boxMin.x = minXZ[0];
  boxMin.z = minXZ[1];
  boxMax.x = maxXZ[0];
  boxMax.z = maxXZ[1];
  // Retail passes the box's max and 2 to aStarDataPPAlloc as well, which does not read them.
  *out = astar::aStarDataPPAlloc(numberX, numberZ, &boxMin, nodeSize);
  ds::dsBitArray_s* floorFailures = ds::dsBitArrayAlloc(static_cast<uint32_t>(count));
  for (int32_t node = 0; node < count; ++node) {
    const db::dbAStarNode_s* record = &unit->nodes[node];
    aStarData_s* data = *out;
    data->virtualFns.setNodePositionFn(data, node, &record->position);
    aStarData_s* sized = *out;
    sized->virtualFns.setNodeRadiusFn(sized, node, half);
    ApplyUnitNodeFlags(astar::Node(*out, node), record, floorFailures, node);
  }
  const aStarData_s* graph = *out;
  const int32_t overlayX = numberX - 1;
  const int32_t overlayZ = numberZ - 1;
  const float firstX = boxMin.x + half;
  const float firstZ = boxMin.z + half;
  for (int32_t z = 0; z < overlayZ; ++z) {
    if (overlayX <= 0) {
      continue;
    }
    const float rowZ = firstZ + IntToFloat(z) * nodeSize + half;
    for (int32_t x = 0; x < overlayX; ++x) {
      int32_t corners[4];
      astar::aStarDataPPGetLayerChangeSuccessors(graph, x, z, kLayerOverlay, corners);
      bool solid = false;
      float height = 0.0f;
      uint32_t found = 0;
      for (const int32_t base : corners) {
        if (base == -1) {
          continue;
        }
        const aStarData_s* data = *out;
        ++found;
        height += astar::Node(data, base)->position.y;
        if (!solid) {
          solid = (astar::Node(data, base)->flags & kFlagSolidCount) != 0;
        }
      }
      // Retail quirk: the overlay node's index comes from the workspace's graph, its position goes to out's (the one
      // caller passes the workspace's own graph as out).
      const aStarDataPP_s* indexed = reinterpret_cast<const aStarDataPP_s*>(aStarWorkspace->data.get());
      aStarData_s* target = *out;
      mlVec overlayPosition;
      overlayPosition.z = rowZ;
      const int32_t overlayNode = static_cast<int32_t>(static_cast<uint32_t>(indexed->numberOfNodesOverlayX) * static_cast<uint32_t>(z) + static_cast<uint32_t>(indexed->numberOfNodesBase) + static_cast<uint32_t>(x));
      overlayPosition.y = height / IntToFloat(static_cast<int64_t>(found));
      overlayPosition.x = firstX + IntToFloat(x) * nodeSize + half;
      target->virtualFns.setNodePositionFn(target, overlayNode, &overlayPosition);
      if (solid) {
        aStarNodeData_s* entry = astar::Node(*out, overlayNode);
        entry->flags = static_cast<uint16_t>((entry->flags & ~kFlagSolidCount) | kSolidCountOne);
      }
    }
  }
  return floorFailures;
}
DETIP_NATIVE(sub_82259878, meInitialiseDataFromBackgroundModelData);

// meInitialiseAutomaticData(layer, aStarWorkspace, min, max, numberOfNodesX, numberOfNodesZ, floorY, topY, nodeSize,
// step): the nodes of one layer (1 base, 2 overlay) of the automatic graph, step in from min: each placed, given step
// as its radius and marked see through, then probed down from two nodes above topY to floorY. A hit puts it on the
// floor with the surface found, and a sphere probe (two tries, the second a radius higher) makes it solid instead of
// see through. The scene's hits are locked for the probes and unlocked after. Retail passes two more registers before
// min and the floor failures on the stack, none of which it reads, and never reads max either.
void meInitialiseAutomaticData(uint32_t layer, sceneAStarWorkspace_s* aStarWorkspace, const mlVec* min, [[maybe_unused]] const mlVec* max, int32_t numberOfNodesX, int32_t numberOfNodesZ, float floorY, float topY, float nodeSize, float step) {
  sceneObjHitWorkspace_s* hits = sceneObjHitLock(&aStarWorkspace->scene->objhit);
  if (numberOfNodesZ > 0) {
    for (int32_t z = 0; z < numberOfNodesZ; ++z) {
      if (numberOfNodesX <= 0) {
        continue;
      }
      const float probeTop = nodeSize * 2.0f + topY;
      const float rowZ = IntToFloat(z) * nodeSize;
      for (int32_t x = 0; x < numberOfNodesX; ++x) {
        aStarData_s* data = aStarWorkspace->data;
        const aStarDataPP_s* pp = reinterpret_cast<const aStarDataPP_s*>(data);
        int32_t node = -1;
        if ((layer & kLayerBase) != 0) {
          node = static_cast<int32_t>(static_cast<uint32_t>(pp->numberOfNodesBaseX) * static_cast<uint32_t>(z) + static_cast<uint32_t>(x));
        } else if ((layer & kLayerOverlay) != 0) {
          node = static_cast<int32_t>(static_cast<uint32_t>(pp->numberOfNodesOverlayX) * static_cast<uint32_t>(z) + static_cast<uint32_t>(pp->numberOfNodesBase) + static_cast<uint32_t>(x));
        }
        const float cellZ = rowZ + step;
        const float minX = min->x;
        mlVec position;
        position.y = 0.0f;
        position.z = cellZ + min->z;
        position.x = minX + IntToFloat(x) * nodeSize + step;
        data->virtualFns.setNodePositionFn(data, node, &position);
        {
          aStarNodeData_s* entry = astar::Node(aStarWorkspace->data, node);
          entry->flags = static_cast<uint16_t>(entry->flags | kFlagSeeThrough);
        }
        aStarData_s* sized = aStarWorkspace->data;
        sized->virtualFns.setNodeRadiusFn(sized, node, step);
        {
          aStarNodeData_s* entry = astar::Node(aStarWorkspace->data, node);
          entry->flags = static_cast<uint16_t>(entry->flags & ~kFlagDeadEnd);
        }
        mlVec to = {position.x, floorY, position.z};
        mlVec from = {position.x, probeTop, position.z};
        if (sceneObjHitTestMovingPoint(hits, &from, &to, kHitMaskFloor, 0) != 1) {
          continue;
        }
        const hit::HitResult_s* hit = FirstHit(hits);
        astar::Node(aStarWorkspace->data, node)->surface = hit->surfaceType;
        // Retail quirk: the sphere probe starts from the placed position's height, still 0, not from the floor found.
        const float py = position.y;
        aStarData_s* placed = aStarWorkspace->data;
        from = {position.x, (py + step) + kSphereLift, position.z};
        placed->virtualFns.setNodePositionFn(placed, node, &to);
        const float radius = step * kSphereRadiusScale;
        for (int32_t tries = 0; tries < 2; ++tries) {
          if (sceneObjHitTestStaticSphere(hits, &from, radius, kHitMaskSolid, 0) > 0) {
            aStarNodeData_s* entry = astar::Node(aStarWorkspace->data, node);
            entry->flags = SolidCountUp(entry->flags);
            entry->flags = static_cast<uint16_t>(entry->flags & ~kFlagSeeThrough);
            break;
          }
          from.y += radius;
        }
      }
    }
  }
  // sceneObjHitUnlock, inlined.
  sceneObjHitUnlock(hits);
}
DETIP_NATIVE(sub_82259F80, meInitialiseAutomaticData);

}  // namespace detip::native::scene
