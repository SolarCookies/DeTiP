#pragma once

// astar, the path finder, native: graphs (the PP two layer grid), searches over them, the node lists and the paths they
// produce, and their _Serialise functions. The A* callbacks a save points to belong to the modules that pass them
// (serialise_functionaddress.cpp), so no _Serialise here saves a function.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/ds/ds_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::astar {

// astar_data.cpp
aStarData_s* aStarDataAlloc(int32_t type, int32_t dataSize, int32_t nodeDataSize, int32_t numberOfNodes, float heuristicScalar, const aStarDataVirtualFuncs_s* virtualFns);
aStarData_s* aStarDataClone(const aStarData_s* data);
bool aStarDataIsSolid(const aStarData_s* data, int32_t node, const aStarSurfaceTable_s* surfaceTable);
bool aStarDataIsNodeClear(const aStarData_s* data, int32_t node, const aStarSurfaceTable_s* surfaceTable);
uint8_t aStarDataGetSurfacePtr(const aStarNodeData_s* node);
bool aStarDataIsNodeIsolated(const aStarData_s* data, int32_t node, const aStarSurfaceTable_s* surfaceTable, float freeSpaceRadius, uint32_t checkClosedDoor, uint32_t excludeDiagonalsAcrossSolid);
bool aStarDataIsNodeIsolatedSolidOnly(const aStarData_s* data, int32_t node, const aStarSurfaceTable_s* surfaceTable, float freeSpaceRadius);
int32_t aStarData_Serialise(serialise::serialiseStream_s* stream, aStarData_s* data);
int32_t aStarNodeData_Serialise(serialise::serialiseStream_s* stream, aStarNodeData_s* node);

// astar_data/astar_data_2d.cpp
int32_t aStarData2D_Serialise(serialise::serialiseStream_s* stream, aStarData2D_s* data);
int32_t aStarNodeData2D_Serialise(serialise::serialiseStream_s* stream, aStarNodeData2D_s* node);

// astar_data/astar_data_pp.cpp
const aStarDataVirtualFuncs_s* aStarDataPPVirtualFuncs();
aStarData_s* aStarDataPPAlloc(int32_t numberOfNodesX, int32_t numberOfNodesZ, const mlVec* min, float nodeSize);
void aStarDataPPGetNumberOfNodesXZ(const aStarData_s* data, uint32_t layerMask, int32_t* numberOfNodesX, int32_t* numberOfNodesZ);
void aStarDataPPGetNodeXZ(const aStarData_s* data, int32_t node, int32_t* x, int32_t* z, uint32_t* layer);
uint32_t aStarDataPPGetConnectionMaskFromNodeIndices(const aStarData_s* data, int32_t from, int32_t to);
bool _aStarDataPPAreNodesConnected(const aStarData_s* data, int32_t from, int32_t to);
void aStarDataPPGetLayerChangeSuccessors(const aStarData_s* data, int32_t x, int32_t z, uint32_t layer, int32_t* successors);
bool aStarDataPPGetClosestNodeToPositionForceLayer(const aStarData_s* data, uint32_t layer, const mlVec* position, int32_t* node);
void aStarDataPPProximityCountIncrement(const aStarData_s* data, int32_t node, uint32_t radiusConstraint);
void aStarDataPPProximityCountDecrement(const aStarData_s* data, int32_t node, uint32_t radiusConstraint);
void _aStarDataPPSetNodeRadius(aStarData_s* data, int32_t node, float radius);
void _aStarDataPPSetNodePosition(aStarData_s* data, int32_t node, const mlVec* position);
float _aStarDataPPPathCostEstimate(const aStarData_s* data, int32_t from, int32_t to);
float _aStarDataPPPathCostEstimateFromPos(const aStarData_s* data, const mlVec* position, int32_t node);
void _aStarDataPPXZBoxGrabIterator(const aStarData_s* data, const mlVec* from, const mlVec* to, aStarDataIteratorFunc callback, void* context);
int32_t meGetCylinderXZExtentsOnLayer(const aStarData_s* data, float minX, float minZ, int32_t numberOfNodesX, int32_t numberOfNodesZ, const mlVec* centre, float radius, int32_t* outMinX, int32_t* outMaxX, int32_t* outMinZ, int32_t* outMaxZ);
int32_t meDonutGrabLayerIterator(const aStarData_s* data, const mlVec* centre, uint32_t layer, int32_t minX, int32_t minZ, int32_t maxX, int32_t maxZ, uint32_t testInner, float innerSq, float outerSq, uint32_t testOuter, aStarDataIteratorFunc callback, void* context);
void aStarDataPPDonutGrabIterator(const aStarData_s* data, const mlVec* centre, float innerRadius, float outerRadius, aStarDataIteratorFunc callback, void* context);
int32_t meGetNodeXZExtentsOnLayer(const aStarData_s* data, float minX, float minZ, int32_t numberOfNodesX, int32_t numberOfNodesZ, const mlVec* corners, int32_t* outMinX, int32_t* outMaxX, int32_t* outMinZ, int32_t* outMaxZ);
bool meIsDiagonalAcrossSolid(const aStarData_s* data, const aStarNodeData_s* from, int32_t x, int32_t z, int32_t direction, uint32_t layer, const aStarSurfaceTable_s* surfaceTable);
bool meXZBoxGrabLayerIterator(const aStarData_s* data, uint32_t layer, int32_t minX, int32_t minZ, int32_t maxX, int32_t maxZ, aStarDataIteratorFunc callback, void* context);
bool meGetSuccessorXZ(const aStarData_s* data, int32_t x, int32_t z, uint32_t layer, int32_t direction, int32_t* successorX, int32_t* successorZ, uint32_t* successorLayer);
bool meGetClosestNodeToPositionOnLayer(const mlVec* position, float nodeSize, float minX, float minZ, int32_t numberOfNodesX, int32_t numberOfNodesZ, int32_t* x, int32_t* z);
bool aStarDataPP_meIsOtherLayerDiagonalSolid(const aStarData_s* data, int32_t fromX, int32_t fromZ, int32_t toX, int32_t toZ, uint32_t layer, const aStarSurfaceTable_s* surfaceTable);
uint32_t j_meLineGrabBothLayersIterator(const aStarData_s* data, const mlVec* from, const mlVec* to, aStarDataIteratorFunc callback, void* context);
aStarNodeData_s* aStarDataPPGetNodeSuccessor(const aStarDataGetNodeSuccessorContextIn_s* in, float* cost, int32_t* successor, int32_t* direction);
bool aStarDataPPGetClosestNodeToPosition(const aStarData_s* data, const mlVec* position, int32_t* node);
uint32_t meLineGrabBothLayersIterator(const aStarData_s* data, const mlVec* from, const mlVec* to, aStarDataIteratorFunc callback, void* context);
int32_t aStarDataPP_Serialise(serialise::serialiseStream_s* stream, aStarDataPP_s* data);
int32_t aStarNodeDataPP_Serialise(serialise::serialiseStream_s* stream, aStarNodeDataPP_s* node);

// astar_inst.cpp
void aStarInstInitialiseForData(aStarInst_s* inst, aStarNodeInst_s* nodeInstances, aStarData_s* data, int32_t numberOfNodes);
void aStarInstFree(aStarInst_s* inst);
void aStarInstReset(aStarInst_s* inst);
bool aStarInstCanGeneratePath(const aStarInst_s* inst);
ds::dsList_s* aStarInstGeneratePath(aStarInst_s* inst, const mlVec* initialPosition, const mlVec* finalPosition);
int32_t aStarInstCalculatePath(aStarInst_s* inst, const void* queryInfo, uint32_t surfacesAffectedBy, const mlVec* startPosition, const mlVec* destinationPosition, float secs, float freeSpaceRadius);
int32_t aStarInst_meInstContinueProcessing(aStarInst_s* inst, const void* queryInfo, uint32_t surfacesAffectedBy, float secs, float freeSpaceRadius, uint32_t allowSolid, uint32_t unused, uint32_t allowOccupied);
bool aStarInst_meAreNodesConnected(const aStarInst_s* inst, int32_t from, int32_t to);
int32_t aStarInst_Serialise(serialise::serialiseStream_s* stream, aStarInst_s* inst);

// astar_nodelist.cpp
aStarNodeList_s* aStarNodeListAlloc(aStarData_s* data);
void aStarNodeListConcat(const Ptr<aStarNodeList_s>* listPtr, const aStarNodeList_s* other);
void aStarNodeListSortedRelativeTo(aStarNodeList_s* list, const mlVec* position, int32_t closerFirst);
void aStarNodeListQuickSortRelativeTo(aStarNodeList_s* list, const mlVec* position, float radius);
int meIs1CloserToPointThan2(const void* unit1, const void* unit2);
int32_t aStarNodeList_Serialise(serialise::serialiseStream_s* stream, aStarNodeList_s* list);
int32_t aStarNodeListUnit_Serialise(serialise::serialiseStream_s* stream, uint16_t* unit);

// astar_path.cpp
void aStarPathGenerate(const aStarInst_s* inst, Ptr<ds::dsList_s>* pathPtr, const mlVec* initialPosition, const mlVec* finalPosition);
void aStarPathAddNode(Ptr<ds::dsList_s>* pathPtr, int32_t node, const mlVec* position, float radius);
bool aStarPathIsStillClear(const ds::dsList_s* path, const aStarInst_s* inst);
float aStarPathGetLength(const ds::dsList_s* path);
void aStarPathGetPosAtCycle(const ds::dsList_s* path, float cycle, mlVec* position);
void aStarPathGetInterpolatedPosAtCycle(const ds::dsList_s* path, float cycle, mlVec* position);
int32_t aStarPathTryPatchUp(aStarInst_s* inst, int32_t node, int32_t target, uint32_t keepStart);
void meGetDirection(const ds::dsList_s* path, mlVec* direction, mlVec* position, float lookahead);
float meGetDeltaFromLookaheadDistance(float lookahead, const mlVec* points);
int32_t aStarPathSerialise(serialise::serialiseStream_s* stream, Ptr<ds::dsList_s>* pathPtr);
int32_t aStarPathUnit_Serialise(serialise::serialiseStream_s* stream, aStarPathUnit_s* unit);

// astar_surfacetable.cpp
void aStarSurfaceTableCopy(aStarSurfaceTable_s* output, const aStarSurfaceTable_s* input);
bool aStarSurfaceTableIsTransitionCostEnabled(const aStarSurfaceTable_s* table);
int32_t aStarSurfaceTable_Serialise(serialise::serialiseStream_s* stream, aStarSurfaceTable_s* table);

}  // namespace detip::native::astar
