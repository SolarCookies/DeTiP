#pragma once

// scene, native: the A* area's functions, by the source file they mirror. Each is marked with its guest symbol where it
// is defined.
//
// The scene's A* workspace holds its path graph: built when the scene loads (from the background model's A* unit, or
// generated over the scene's bounds) and touched up by the preprocessing passes; asked about positions (the floor, the
// surface, whether a node is clear or solid); searched for free positions and cylinders; and gathered into node lists
// that, registered on the graph, count as occupancy, solidity or cost while an object stands on them.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_astar_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::db {

struct dbAStarBreakConnection_s;  // a model's A* unit 14, the connections it breaks (db_types.h)

}  // namespace detip::native::db

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::scene {

struct sceneRegion_s;

// scene_astar.cpp
void sceneAStarLoad(sceneAStarWorkspace_s* aStarWorkspace, app::appScene_s* scene, int32_t isSerialising);
int32_t sceneAStarGetFloorY(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float* floorY);
int32_t sceneAStarGetNodeFromPosition(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position);
int32_t sceneAStarGetUnoccupiedPositionWithinRegion(sceneAStarWorkspace_s* aStarWorkspace, const sceneRegion_s* region, const sceneRegion_s* excludeRegion, ml::mlVec* out, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarGetUnoccupiedCylinderWithinRadiusSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, float cylinderRadius, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable, int32_t preferNearest, int32_t needVisibility);
int32_t sceneAStarGetUnoccupiedCylinderWithinXZBoxSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* min, const ml::mlVec* max, float cylinderRadius, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarGetUnoccupiedCylinderFromNodeList(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* source, float cylinderRadius, astar::aStarNodeList_s* nodeList, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable, int32_t preferNearest, int32_t needVisibility);
int32_t sceneAStarGetUnoccupiedPositionWithinXZBoxSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* min, const ml::mlVec* max, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);
uint8_t sceneAStarGetSurfaceTypeAtPosition(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position);
int32_t sceneAStarIsPositionClear(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarIsPositionRadiusAllClear(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarIsPositionNoneSolid(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarIsPositionRadiusNoneSolid(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneAStarListGetNearestNodePos(const sceneAStarWorkspace_s* aStarWorkspace, const astar::aStarNodeList_s* list, const ml::mlVec* position, ml::mlVec* out);
int32_t sceneAStarListGetNearestClearNodePos(const sceneAStarWorkspace_s* aStarWorkspace, const astar::aStarNodeList_s* list, const ml::mlVec* position, ml::mlVec* out, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t meGetFloorPosition(const sceneAStarWorkspace_s* aStarWorkspace, ml::mlVec* position);
int32_t sceneAStarWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneAStarWorkspace_s* toBeSerialised);

// scene_astar/scene_astar_init.cpp
sceneAStarPreProcess_s* sceneAStarGetPreProcess();  // native only: the passes switches (the guest's 0x82BEFE18)
void sceneAStarInitSetupData(app::appScene_s* scene, int32_t isSerialising);
int32_t meIsNodeSizeOkForAutoGeneratedData(float nodeSize, const ml::mlVec* aabbMin, const ml::mlVec* aabbMax);
void mePreProcessBackgroundModelData(sceneAStarWorkspace_s* aStarWorkspace, astar::aStarData_s* data, const db::dbAStarBreakConnection_s* breakConnection, const ds::dsBitArray_s* floorFailureArray);
ds::dsBitArray_s* meAutomaticallyGenerateData(sceneAStarWorkspace_s* aStarWorkspace);
ds::dsBitArray_s* meInitialiseDataFromBackgroundModelData(sceneAStarWorkspace_s* aStarWorkspace, int32_t isSerialising, Ptr<astar::aStarData_s>* out, const db::dbAStar_s* unit);
void meInitialiseAutomaticData(uint32_t layer, sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* min, const ml::mlVec* max, int32_t numberOfNodesX, int32_t numberOfNodesZ, float floorY, float topY, float nodeSize, float step);

// scene_astar/scene_astar_list.cpp
astar::aStarNodeList_s* sceneAStarListGrabUnoccupiedNodes(sceneAStarWorkspace_s* aStarWorkspace, Ptr<astar::aStarNodeList_s>* nodeList, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, const sceneRegion_s* region, const sceneRegion_s* ownRegion, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);
astar::aStarNodeList_s* sceneAStarListGrabUnoccupiedNodesXZBox(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* min, const ml::mlVec* max, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);
astar::aStarNodeList_s* sceneAStarListGrabUnoccupiedNodesXZBoxEx(sceneAStarWorkspace_s* aStarWorkspace, Ptr<astar::aStarNodeList_s>* nodeList, const ml::mlVec* position, const ml::mlVec* min, const ml::mlVec* max, const sceneRegion_s* region, const sceneRegion_s* ownRegion, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable);
astar::aStarNodeList_s* sceneAStarListGrabNodes(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radiusMin, float radiusMax);
astar::aStarNodeList_s* sceneAStarListGrabNodesBox(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* min, const ml::mlVec* max);
astar::aStarNodeList_s* sceneAStarListGrabNodesLine(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* from, const ml::mlVec* to);
astar::aStarNodeList_s* sceneAStarListGrabNodesWithCost(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius);
astar::aStarNodeList_s* sceneAStarListGrabNodesWithSurfaceType(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius, uint32_t surfaceTypeMask);
void sceneAStarListRegister(astar::aStarNodeList_s* nodeList, int32_t representation);
void sceneAStarListUnregister(astar::aStarNodeList_s* nodeList, int32_t representation);
void sceneAStarListUpdateFromCylinder(sceneAStarWorkspace_s* aStarWorkspace, Ptr<astar::aStarNodeList_s>* nodeList, int32_t representation, const ml::mlVec* position, float radius, uint32_t markAllAsOccupied);
void sceneAStarListUpdateFromAvatarVolumeList(sceneAStarWorkspace_s* aStarWorkspace, const avatar::avatarInst_s* avatar, Ptr<astar::aStarNodeList_s>* nodeList, int32_t representation, const ml::mlMtx44* basis, const anim::animPose_s* pose, const ml::mlVec* centre, float radius, const db::dbModelVolume_s* firstUnit, uint32_t surfaceMask);
void sceneAStarListRelease(Ptr<astar::aStarNodeList_s>* nodeList, int32_t representation);

// The node iterators' callbacks (aStarDataIteratorFunc): callerData is the grab, cylinder or volume list record its
// sceneAStarList function passes. Each returns 0, which the iterators do not read.
uint32_t meDonutIteratorCallback_GrabUnoccupiedNodes(const astar::aStarData_s* data, int32_t node, const ml::mlVec* nodePosition, void* callerData);
uint32_t meDonutIteratorCallback_GrabNodesCost(const astar::aStarData_s* data, int32_t node, const ml::mlVec* nodePosition, void* callerData);
uint32_t meDonutIteratorCallback_GrabNodesSurfaceType(const astar::aStarData_s* data, int32_t node, const ml::mlVec* nodePosition, void* callerData);
uint32_t meDonutIteratorCallback_UpdateOccupancyCylinder(const astar::aStarData_s* data, int32_t node, const ml::mlVec* nodePosition, void* callerData);
uint32_t meDonutIteratorCallback_UpdateOccupancyVolumeList(const astar::aStarData_s* data, int32_t node, const ml::mlVec* nodePosition, void* callerData);
uint32_t meBoxIteratorCallback_GrabUnoccupiedNodes(const astar::aStarData_s* data, int32_t node, const ml::mlVec* nodePosition, void* callerData);
uint32_t meBoxIteratorCallback_GrabUnoccupiedNodesEx(const astar::aStarData_s* data, int32_t node, const ml::mlVec* nodePosition, void* callerData);

void meRegisterListUnit(const astar::aStarData_s* data, const uint16_t* unit, int32_t representation);
void meUnregisterListUnit(const astar::aStarData_s* data, const uint16_t* unit, int32_t representation);

// scene_astar/scene_astar_preprocess.cpp
void meIncreaseOutermostCost(astar::aStarData_s* data);
void meExtendEdges(astar::aStarData_s* data, const ds::dsBitArray_s* floorFailureArray);
void meSolidifyIsolatedNodes(astar::aStarData_s* data);
void meBreakConnectionsByHeight(sceneAStarWorkspace_s* aStarWorkspace, astar::aStarData_s* data);
int32_t meGetFloorNormal(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, ml::mlVec* normal);
void meBreakConnections(astar::aStarData_s* data, const db::dbAStarBreakConnection_s* breakConnection);

}  // namespace detip::native::scene
