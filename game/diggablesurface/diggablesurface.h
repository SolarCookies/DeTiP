#pragma once

// diggablesurface, the garden's ground, native: the brushes that dig it, grow and cut its grass and pour sand and snow
// on it, the questions the rest of the game asks of it (the surface type of a vertex or an area, the height under a
// point, the drinkable water by an A* node), its hit tests, the A* nodes and drink sources it keeps up, the avatars
// whose volumes keep long grass off it, and the net units the row sync leaves for its update.
//
// Not native, and declared in diggablesurface_pending.h where native code calls them:
// - What reaches D3D: diggableSurfaceInstInit and diggablesurfaceInstDestructor (they create and release the field
//   textures, the fin, patch and factor buffers inline), diggableSurfaceBuildFinBuffers (it fills the fin vertex and
//   index buffers through D3D locks), diggableSurfaceComputeTessFactors, diggableSurfaceUploadFields,
//   diggableSurfaceDrawProjectedDecal, diggableSurfaceSetWaterAspectConstant, diggableSurfaceCopyUploadedRect,
//   diggableSurfaceLockBufferSurfaces, diggableSurfaceLockVB and diggableSurfaceUnlockVB.
// - What packs or unpacks a guest net message: diggablesurfaceNetInitDataTable (the pack table of guest data),
//   diggablesurfaceNetPack and diggablesurfaceNetUnpack, the To and From pairs of the dig and grass brushes,
//   diggablesurfaceNetCompressSandOrSnowTo, diggablesurfaceNetSendPlantFieldUpdate,
//   diggableSurfaceNetHandlePlantFieldUpdate, diggablesurfaceNetSendMold, diggablesurfaceNetHandleMold,
//   diggablesurfaceSandAndSnow_meSendApplyBrush and diggablesurfaceSandAndSnowHandleRemoteBrush.

#include <cstdint>

#include "game/diggablesurface/diggablesurface_types.h"
#include "game/hit/hit_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::db {
struct dbMoldGeometry_s;
}  // namespace detip::native::db

namespace detip::native::gs {
struct gsState_s;
}  // namespace detip::native::gs

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::diggablesurface {

// diggablesurface_astar.cpp
void diggablesurfaceAStarUpdateRadius(diggablesurfaceInst_s* surface, const mlVec* pos, float radius, uint32_t updateNodeHeight, uint32_t preserveBoundaryNodeSurfaces);
void diggablesurfaceAStarUpdateXZBox(diggablesurfaceInst_s* surface, const mlVec* boxMin, const mlVec* boxMax, uint32_t updateNodeHeight, uint32_t preserveBoundaryNodeSurfaces);
uint32_t diggablesurfaceAStar_meGetDataSize();
uint32_t diggablesurfaceAStar_meLoadUnlockable(uint32_t a, const uint8_t* item, uint32_t b, uint32_t c, uint32_t* out);
uint32_t descComExecuteList(uint32_t unused, const uint8_t* list);

// diggablesurface_dig.cpp
void diggablesurfaceDigApplyRemoteBrush(diggablesurfaceInst_s* surface, float x, float z, float radius, float height, float depth, uint32_t mode, uint32_t smooth, uint32_t flag);
void diggablesurfaceDigApplyLocalBrush(diggablesurfaceInst_s* surface, const mlVec* sphere, float radius, float height, float depth, uint32_t mode, uint32_t smooth, uint32_t flag, uint32_t makeDryGround, uint32_t unused, uint32_t lock);
void meApplyBrush(diggablesurfaceInst_s* surface, float x, float z, float radius, float height, float depth, uint32_t mode, uint32_t smooth, mlVec* boxMin, mlVec* boxMax, uint32_t makeDryGround, uint32_t unused, uint32_t lock);
void diggablesurface_meApplyBrushRemotely(float x, float z, float radius, float height, float depth, uint32_t mode, uint32_t smooth, uint32_t flag);
void diggablesurfaceDigApplyAreaBrush(diggablesurfaceInst_s* surface, const mlVec* points, uint32_t count, float height, float depthScale, uint32_t mode, const mlVec* boxMin, const mlVec* boxMax);
void diggablesurfaceDigNotifyGroundChangedInBox(diggablesurfaceInst_s* surface, const mlVec* boxMin, const mlVec* boxMax);
void diggablesurfaceDigNotifyGroundChanged(diggablesurfaceInst_s* surface, const mlVec* centre, mlVec boxMin, mlVec boxMax, uint32_t flag, float radius);
uint32_t diggableSurfaceIsBoxInGsFrustum(const mlVec* min, const mlVec* max, gs::gsState_s* gs);

// diggablesurface_grass.cpp
float reflectionGetWaterPlaneY();
void diggableSurfaceBuildWaterQuad(const diggablesurfaceInst_s* surface, mlVec* quad);
uint32_t reflectionIsObjectCategoryReflected(const avatar::avatarInst_s* avatar);
void diggablesurfaceUpdateLongGrassXZBox(diggablesurfaceInst_s* surface, int32_t x0, int32_t z0, int32_t x1, int32_t z1, uint32_t lock);
void meApplyGrassBrush(diggablesurfaceInst_s* surface, float x, float z, float radius, uint32_t mode, uint32_t mask, uint32_t lock, uint32_t instant);
void meApplyGrassRemoteBrush(float x, float z, float radius, uint32_t mode, uint32_t mask, uint32_t flag);
void meSuppressLongGrassUnderObjects(diggablesurfaceInst_s* surface, float x, float z, float radius, uint32_t lock);
void diggablesurfaceClearGrassOnGardenEdge(diggablesurfaceInst_s* surface);

// diggablesurface_hits.cpp
void diggablesurfaceClearGrassInBox(diggablesurfaceInst_s* surface, int32_t x0, int32_t x1, int32_t z0, int32_t z1, diggablesurfaceFinVertex_s* finVertices);
int32_t diggablesurfaceHitsDoVerticalBarycentricHitTest(const diggablesurfaceInst_s* surface, const mlVec* pos, float* heightOut);
uint32_t diggablesurfaceHitsTestVerticalSphereForAnimalHitsResolver(const diggablesurfaceInst_s* surface, const mlVec* from, const mlVec* to, float radius, uint32_t ignorePaving, float* heightOut);
int32_t diggablesurfaceHitsTestMovingPoint(const diggablesurfaceInst_s* surface, const mlVec* from, const mlVec* to, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* hit);
int32_t diggablesurfaceHitsTestStaticSphere(const diggablesurfaceInst_s* surface, const mlVec* origin, float radius, uint32_t mask, uint32_t ignoreMask, Ptr<ds::dsList_s>* hitList);
int32_t diggablesurfaceHitsTestMovingSphere(const diggablesurfaceInst_s* surface, const mlVec* from, mlVec* to, float radius, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* hit);
void diggablesurfaceHitsUpdateHalfResolutionHitVertices(diggablesurfaceInst_s* surface, int32_t minX, int32_t minZ, int32_t maxX, int32_t maxZ);

// diggablesurface_inst.cpp: the getters and the changed boxes
uint32_t diggablesurfaceInstGetSurfaceTypeAtWorldPosition(const diggablesurfaceInst_s* surface, const mlVec* pos);
uint32_t diggablesurfaceInstGetSurfaceTypeAtWorldPositionWithExclusions(const diggablesurfaceInst_s* surface, const mlVec* pos, uint32_t exclusions);
void diggablesurfaceInstGetWorldPositionFromVertexCoords(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, mlVec* pos);
int32_t diggablesurfaceInstGetPositionIsWithin(const diggablesurfaceInst_s* surface, const mlVec* pos);
void diggablesurfaceInstGetClampedQuadCoordsFromWorldPosition(const diggablesurfaceInst_s* surface, const mlVec* pos, int32_t* quadX, int32_t* quadZ);
void diggableSurfaceSetHeights(diggablesurfaceInst_s* surface, const diggableSurfaceField_s* fields);
void diggableSurfaceSwapBuffers(diggablesurfaceInst_s* surface);
void diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, int32_t* outX, int32_t* outZ);
void diggablesurfaceInstClampVertexCoords(diggablesurfaceInst_s* surface, int32_t x0, int32_t z0, int32_t x1, int32_t z1);
void diggablesurfaceInstUpdateAttributeTextureDirtyRectangle(diggablesurfaceInst_s* surface, int32_t x0, int32_t z0, int32_t x1, int32_t z1);

// diggablesurface_inst.cpp: the update and the moulds
float meGetTaperedSurfaceValue(uint32_t x, uint32_t z, uint32_t width, uint32_t low, uint32_t high);
void diggablesurfaceInstAfterAstarInit(diggablesurfaceInst_s* surface);
void diggableSurfaceUpdateSnowAreaField(diggablesurfaceInst_s* surface);
float diggableSurfaceGetSnowAreaAtPosition(const diggablesurfaceInst_s* surface, const mlVec* pos);
void diggableSurfaceUpdate(diggablesurfaceInst_s* surface);
void diggablesurfaceInstFilterBox(diggablesurfaceInst_s* surface, int32_t minX, int32_t minZ, int32_t maxX, int32_t maxZ);
void diggablesurfaceInstApplyMoldGeometry(diggablesurfaceInst_s* surface, const db::dbMoldGeometry_s* mold, const ml::mlMtx44* matrix, avatar::avatarInst_s* avatar, uint32_t additive);

// diggablesurface_inst.cpp: the queries
void diggablesurfaceInstGetCoverageStats(const diggablesurfaceInst_s* surface, float* longGrass, float* grass, float* water, float* soil, float* hardSoil, float* snow, float* sand, float* outside);
uint32_t diggablesurfaceInstGetSurfaceTypeAtVertex(const diggablesurfaceInst_s* surface, int32_t x, int32_t z);
uint32_t diggablesurfaceInstGetSurfaceTypeAtVertexWithExclusions(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, uint32_t excluded);
uint32_t diggablesurfaceInstGetHighestCoverageSurfaceXZBox(const diggablesurfaceInst_s* surface, const mlVec* min, const mlVec* max);
int32_t diggablesurfaceInstGetIsAnyOfRadiusOfType(const diggablesurfaceInst_s* surface, const mlVec* pos, float radius, uint32_t tag);
int32_t diggablesurfaceInstGetNumVerticesInRectangleOfTypes(const diggablesurfaceInst_s* surface, const mlVec* pos, int32_t halfX, int32_t halfZ, uint32_t tagA, uint32_t tagB, uint32_t* total);
int32_t diggablesurfaceInstGetValidDrinkableWaterPosAtAstarNodePos(const diggablesurfaceInst_s* surface, mlVec* out, const mlVec* nodePos);
scene::scenePinataFoodSource_s* diggablesurfaceInstGetDrinkSourceFromWorldPosition(const diggablesurfaceInst_s* surface, const mlVec* pos);
float diggablesurfaceInstGetSurfaceHeightFromWorldPosition(const diggablesurfaceInst_s* surface, const mlVec* pos);
void diggablesurfaceInstCalculateNBT(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, mlVec* normal, mlVec* binormal, mlVec* tangent);
void diggablesurfaceInstCalculateCompressedNBT(const diggablesurfaceInst_s* surface, int32_t x, int32_t z, uint32_t* normal, uint32_t* binormal, uint32_t* tangent);
void meTickTagCountCache(diggablesurfaceInst_s* surface);
void diggablesurfaceInstExcludeArea(diggablesurfaceInst_s* surface, avatar::avatarInst_s* avatar, const mlVec* pos, float radius, uint32_t exclude);
void diggableSurfaceGenerateMud(diggablesurfaceInst_s* surface, int32_t x, int32_t z);

// diggablesurface_monitor.cpp
void diggableSurfaceSwapFinBuffers(diggablesurfaceInst_s* surface);
void diggableSurfaceMonitorAvatar(diggablesurfaceInst_s* surface, avatar::avatarInst_s* avatar, uint32_t monitor);
void meInformDiggableSurfaceOfExclusionVolumes(diggablesurfaceInst_s* surface, avatar::avatarInst_s* avatar, uint32_t exclude);

// diggablesurface_net.cpp
void diggablesurfaceNetTick(diggablesurfaceInst_s* surface);
void diggablesurfaceNetRebuildAfterRows(diggablesurfaceInst_s* surface);
void meDiggableSurfaceNetCreateNewUnit(diggablesurfaceInst_s* surface, diggablesurfaceNetUnit_s** unitPtr);
void meDiggableSurfaceNetClearList(diggablesurfaceInst_s* surface);
void meDiggablesurfaceInstIncrementRowsAndColumns(const diggablesurfaceInst_s* surface, uint32_t row, uint32_t column, uint32_t* kind, float* value);

// diggablesurface_plant.cpp
void diggablesurfacePlantUpdateAtWp(diggablesurfaceInst_s* surface, const mlVec* wp, float radius, uint32_t add);

// diggablesurface_sandandsnow.cpp
void diggablesurfaceSandAndSnowApplyLocalBrush(diggablesurfaceInst_s* surface, const mlVec* pos, float radius, uint32_t mode, uint32_t which, uint32_t lock);
void diggablesurfaceSandAndSnow_meApplyBrush(diggablesurfaceInst_s* surface, float x, float z, float radius, uint32_t mode, uint32_t which, mlVec* boxMin, mlVec* boxMax, uint32_t lock);

// diggablesurface_inst.cpp: the serialisers. diggableSurfaceSerialiseInstall puts them in the serialise node type
// table (the guest's is constant data); it runs once before a save is loaded.
int32_t diggableSurfaceFieldSerialise(serialise::serialiseStream_s* stream, diggableSurfaceField_s* field);
int32_t diggableSurfaceStateSerialise(serialise::serialiseStream_s* stream, diggablesurfaceInst_s* surface);
int32_t diggableSurfaceParamsSerialise(serialise::serialiseStream_s* stream, diggableSurfaceParams_s* params);
void diggableSurfaceSerialiseInstall();

}  // namespace detip::native::diggablesurface
