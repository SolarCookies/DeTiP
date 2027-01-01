#pragma once

// scene, native: the A* area's structures (scene_astar.cpp and scene_astar/): the scene's A* workspace, which holds
// the scene's path graph and the node states its searches share, what the node lists registered on that graph stand
// for, what the node grabs ask of a node, and the preprocessing passes a new graph gets. Names follow the beta PDB.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/scene/scene_fwd.h"
#include "core/native_ptr.h"

namespace detip::native::scene {

// sceneAStarWorkspace_s: the scene's A* graph (sceneMainWorkspace_s +0xD4, 24 bytes; sceneAStarWorkspace_Serialise
// gives the size).
inline constexpr int kSceneAStarDoors = 12;
struct sceneAStarWorkspace_s {
  Ptr<astar::aStarData_s> data;          // +0x00 the graph, null until sceneAStarInitSetupData builds one
  Ptr<astar::aStarNodeInst_s> nodes;     // +0x04 a search state per node, each numbered
  uint8_t doorStatus[kSceneAStarDoors];  // +0x08
  Ptr<app::appScene_s> scene;            // +0x14
};

// The name other native modules gave the workspace.
using sceneAStar_s = sceneAStarWorkspace_s;

// sceneAStarListRepresentation_e: what a node list registered on the graph does to its nodes (meRegisterListUnit).
inline constexpr int32_t kSceneAStarListOccupancy = 1;  // the occupancy count, or the partial occupancy count of a partial unit
inline constexpr int32_t kSceneAStarListSolid = 2;      // the solid count
inline constexpr int32_t kSceneAStarListCost = 3;       // the cost, never below 1

// What the unoccupied node grabs ask of a node (their flags).
inline constexpr uint32_t kSceneAStarGrabCheapOnly = 0x01;       // no node whose extra cost scale is above 1
inline constexpr uint32_t kSceneAStarGrabNoDeadEnds = 0x02;      // no dead end node
inline constexpr uint32_t kSceneAStarGrabExcludeRegions = 0x04;  // no node in an exclusion region of the tag but the grab's own
inline constexpr uint32_t kSceneAStarGrabVisibleOnly = 0x10;     // the node has to be visible from the grab's position
inline constexpr uint32_t kSceneAStarGrabCostlyOnly = 0x20;      // only nodes whose extra cost scale is above 1
inline constexpr uint32_t kSceneAStarGrabUnoccupiedOnly = 0x80;  // only the occupancy count decides, not aStarDataIsNodeClear

// sceneAStarPreProcess_s (name proposed): which preprocessing passes a preprocessed graph gets, and whether every scene
// loads a graph (the guest's 20 bytes at 0x82BEFE18, made at build time; the pinata game's init turns the passes off
// and the scene script's background opcode sets loadForEveryScene). sceneAStarGetPreProcess holds it.
struct sceneAStarPreProcess_s {
  uint32_t increaseOutermostCost;  // +0x00
  uint32_t extendEdges;            // +0x04
  uint32_t solidifyIsolatedNodes;  // +0x08
  uint32_t breakByHeight;          // +0x0C
  uint32_t loadForEveryScene;      // +0x10
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneAStarWorkspace_s) == 24);
#endif
static_assert(sizeof(sceneAStarPreProcess_s) == 20);

}  // namespace detip::native::scene
