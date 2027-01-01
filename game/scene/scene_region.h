#pragma once

// scene, native: the region area's functions, by the source file they mirror. Each is marked with its guest symbol
// where it is defined.
//
// The scene's regions are spheres, upright cylinders and turned boxes with flags, made from the level's region markers
// and searched by position (the first region of a mask that holds a point) or by kind. The path objects are what the
// avatars occupy the A* graph with: their node lists, their extra cost zones and the hot spots they avoid. The pinata
// part counts the garden's objects that pass a filter, runs the pinata scene script's commands and makes the garden's
// ripples and splashes.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_region_types.h"
#include "ml/ml_types.h"

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // a diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::script {

struct scriptOp_s;  // an op of a script (game/script/script_types.h)

}  // namespace detip::native::script

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::scene {

struct scenePinataSearchFlags_s;  // what a search asks of an avatar (game/scene/scene_pinata_foodsource_types.h)

// scene_region.cpp
sceneRegion_s* sceneRegionInsertRegionBox(sceneRegions_s* regions, uint32_t kind, uint32_t flags, uint32_t parentMarker, const ml::mlVec* centre, float x, float y, float z, float yaw, int32_t extraData1, int32_t extraData2, int32_t extraData3, int32_t extraData4, int32_t id);
int32_t sceneRegionGetRandomPosInRegion(sceneRegionWorkspace_s* regions, const sceneRegion_s* region, const sceneRegion_s* excludeRegion, ml::mlVec* out);
sceneRegion_s* sceneRegionGetRegionFlags(sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t mask);
sceneRegion_s* sceneRegionGetRegionFlagsWithIgnoreOption(sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t mask, uint32_t unused, uint32_t id);
void sceneRegionGetFirstOfKind3Position(const sceneRegionWorkspace_s* regions, uint32_t unused, ml::mlVec* out);
int32_t meInRegion(const sceneRegion_s* region, const ml::mlVec* position, float* distance);
sceneRegion_s* meMakeRegion(sceneRegions_s* regions, uint32_t shape, uint32_t kind, uint32_t flags, uint32_t parentMarker, int32_t extraData1, int32_t extraData2, int32_t extraData3, int32_t extraData4, int32_t id);
int32_t sceneRegionWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneRegionWorkspace_s* toBeSerialised);
int32_t sceneRegionBoxIsInRegionXZ(const sceneRegion_s* box, const ml::mlVec* pos);
int32_t sceneRegionGetBoundingBoxXZ(sceneRegions_s* regions, uint32_t kind, ml::mlVec* min, ml::mlVec* max);
int32_t sceneRegion_Serialise(serialise::serialiseStream_s* stream, sceneRegion_s* region);
int32_t sceneRegionCircle_Serialise(serialise::serialiseStream_s* stream, sceneRegionCircle_s* circle);
int32_t sceneRegionBox_Serialise(serialise::serialiseStream_s* stream, sceneRegionBox_s* box);

// A region's fields, as the other areas and modules read them inline (native only): its shape, its centre, its radius
// (a box's half size in x), a box's half size in z and its yaw, and its tag.
uint16_t sceneRegionGetShape(const sceneRegion_s* region);
const ml::mlVec* sceneRegionGetCentre(const sceneRegion_s* region);
float sceneRegionGetRadius(const sceneRegion_s* region);
float sceneRegionGetBoxHalfZ(const sceneRegion_s* region);
float sceneRegionGetBoxYaw(const sceneRegion_s* region);
uint32_t sceneRegionGetTag(const sceneRegion_s* region);

// scene_region_box.cpp
int32_t scenePathPassesThrough(const scenePathObject_s* pathObject, const int32_t* pair, int32_t target, int32_t limit);
int32_t sceneStreamLoadNextBundle(sceneMainLoadWorkspace_s* load);
int32_t sceneRegionBoxGetClosestBoundaryPoint(const sceneRegion_s* box, const ml::mlVec* pos, ml::mlVec* out, int32_t ignoreHeight);
int32_t sceneRegionBoxIsInRegion(const sceneRegion_s* box, const ml::mlVec* position, float* distance);

// scene_pathobject.cpp
scenePartitionInst_s* scenePartitionFindClosest(scenePartitionCubeWorkspace_s* partition, const ml::mlVec* pos, uint32_t unused, uint32_t mask, scenePartitionClosestFilterFunc filter, void* filterData, float radius);
int32_t scenePartitionFindClosestCallback(scenePartitionInst_s* inst, void* search);
scenePathObject_s* scenePathObjectInsert(scenePathObjectSystem_s* pathObjects, avatar::avatarInst_s* avatar, uint32_t flags, uint32_t flightModel, uint32_t surfacesAffectedBy, uint32_t occupancyModel, uint32_t volumeMask, uint32_t representation, const ml::mlVec* position, float radius, float height, float pathingRadius, scenePathObjectCallback onUnregister, scenePathObjectCallback onRegister);
void scenePathObjectFree(scenePathObject_s* pathObject);
int32_t scenePathObject_Serialise(serialise::serialiseStream_s* stream, scenePathObject_s* pathObject);
void scenePathObjectSetExtraCostZone(scenePathObject_s* pathObject);
void scenePathObjectClearExtraCostZone(scenePathObject_s* pathObject);
void scenePathObjectSetAvoidableHotspots(scenePathObject_s* pathObject);
void scenePathObjectClearAvoidableHotspots(scenePathObject_s* pathObject);
void scenePathObjectAStarRegister(scenePathObject_s* pathObject);
void scenePathObjectAStarUnregister(scenePathObject_s* pathObject);
int32_t scenePathObjectAvoidUnit_Serialise(serialise::serialiseStream_s* stream, scenePathObjectAvoidUnit_s* unit);
void scenePathObjectSwitchAstarRepresentation(scenePathObject_s* pathObject, uint32_t representation);

// A path object's fields, as the actor module reads them inline (native only): its flags and its ignore list.
uint32_t* scenePathObjectGetFlags(scenePathObject_s* pathObject);
ds::dsList2_s* scenePathObjectGetIgnoreList(scenePathObject_s* pathObject);

// scene_pinata/scene_pinata_count.cpp
int32_t scenePinataCountGetNumWithTag(int32_t sceneId, int32_t tag, const scenePinataSearchFlags_s* filter, uint32_t size, uint32_t residency, uint32_t maturity);
int32_t scenePinataCount_meCountSceneObjects(int32_t sceneId, int32_t tag, int32_t tagClass, const scenePinataSearchFlags_s* filter, uint32_t size, uint32_t residency, uint32_t maturity, uint32_t minValue, uint32_t minSize, uint32_t unused, uint32_t kind, uint32_t accessory, uint32_t countOnAvatar, uint32_t unused2);
int32_t scenePinataCountIsCandidateAcceptable(avatar::avatarInst_s* avatar, int32_t tag, int32_t tagClass, const scenePinataSearchFlags_s* filter, int32_t size, int32_t residency, uint32_t maturity, int32_t minValue, uint32_t unused, int32_t minSize, uint32_t kind, int32_t accessory, int32_t tagLimited);

// scene_pinata/scene_pinata_script2.cpp
void meScenePinataSavingCursorIdle(int32_t* ready);
uint32_t scenePinataScript2Execute(const script::scriptOp_s* op, app::appScene_s* scene, uint32_t command);  // op the script's current op (the original passes the entry)

// scene_pinata/scene_pinata_effect.cpp
void scenePinataEffectCreateRipple(app::appScene_s* scene, const ml::mlVec* position, const char* aid, float sizeLand, float sizeWater);
float scenePinataEffectCreateRippleFromAnimal(avatar::avatarInst_s* avatar, const char* aid);
void meCreateRipple(app::appScene_s* scene, const char* aid, const ml::mlVec* pos, avatar::avatarInst_s* owner, uint32_t alpha, float size, float growth, float spread);
int32_t meClampPosToFloor(const diggablesurface::diggablesurfaceInst_s* surface, ml::mlVec* pos);
void scenePinataEffectCreateWaterSplash(app::appScene_s* scene, const ml::mlVec* pos, float size);
void meGetRandomSpotInFrontOfCamera(ml::mlVec* out);

}  // namespace detip::native::scene
