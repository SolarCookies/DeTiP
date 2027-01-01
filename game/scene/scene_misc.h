#pragma once

// scene, native: the functions of the scene module's misc area that have native versions, by the source file they
// mirror: the visibility tests over the A* graph (and the scene transition texture fade the linker put among them),
// the cube partition, the avatar searches, the background's extent, the flags, entering a scene, the multiplayer pads
// and the actions. Each is marked with its guest symbol where it is defined.
//
// The partition files the scene's objects in a grid of cubes. An instance (scenePartitionInst_s) is filed in every cube
// its cylinder covers; the iterators visit the instances of a box of cubes once each, stamping them per iteration slot
// (one per hit test workspace), then the scene's background avatars.

#include <cstdint>

#include "game/scene/scene_fwd.h"
#include "game/scene/scene_misc_types.h"
#include "game/scene/scene_partition_types.h"
#include "ml/ml_types.h"

namespace detip::native::astar {

struct aStarData_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::obj {

struct gameIdComplete_s;

}  // namespace detip::native::obj

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::scene {

// scene_visibility.cpp
sceneVisibilityStaticWorkspace_s* sceneVisibilityGetStaticWorkspace();  // native only: the tests at 0x82C4FD68
int32_t sceneVisibilityStaticWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneVisibilityStaticWorkspace_s* workspace);

// scene_visibility/scene_visibility_astar.cpp
sceneVisibilityAStarDebug_s* sceneVisibilityAStarGetDebug();  // native only: the flags override at 0x83DBD380 and 0x82C4EBAC
int32_t sceneVisibilityAStarCheck(app::appScene_s* scene, const ml::mlVec* sourcePosition, const ml::mlVec* destinationPosition, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneVisibilityAStarCheckWithExclusions(app::appScene_s* scene, const ml::mlVec* sourcePosition, const ml::mlVec* destinationPosition, uint32_t flags, const sceneRegion_s* ignoreRegion, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneVisibilityAStarCheckEx(app::appScene_s* scene, const ml::mlVec* sourcePosition, const ml::mlVec* destinationPosition, uint32_t flags, ml::mlVec* lastClear, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneVisibilityAStarCheckFromAvatar(avatar::avatarInst_s* avatarFrom, const ml::mlVec* destinationPosition, uint32_t flags, const sceneRegion_s* ignoreRegion, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneVisibilityAStarCheckFromAvatarToAvatar(avatar::avatarInst_s* avatarFrom, avatar::avatarInst_s* avatarTo, uint32_t flags, const sceneRegion_s* ignoreRegion, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneVisibilityAStarCheckFromNode(app::appScene_s* scene, int32_t sourceNode, const ml::mlVec* destinationPosition, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneVisibilityAStarCheckFromNodeToNode(app::appScene_s* scene, int32_t sourceNode, int32_t destinationNode, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneVisibilityAStarIsCylinderVisible(app::appScene_s* scene, const prim::PrimCylinder_s* cyl, const ml::mlVec* currentPos, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable);

// scene_visibility/scene_visibility_astar/scene_visibility_astar_common.cpp
void sceneTransitionRegisterType(sceneTransition_s* transition);
void sceneTransitionTextureKill(sceneTransition_s* transition);
void sceneTransitionTextureStartFadeOut(sceneTransition_s* transition);
void sceneTransitionTextureStartFadeIn(sceneTransition_s* transition);
void sceneTransitionSetMode(sceneTransition_s* transition, int32_t mode);
int32_t sceneTransitionTextureTick(sceneTransition_s* transition);
void sceneTransitionTextureDraw(sceneTransition_s* transition);
sceneTransitionType_s* sceneTransitionGetTypes();  // native only: g_sceneTransitionTypes at 0x82C4EB48, appMainInit fills it
int32_t _sceneVisibilityAStarCommonTestNode(app::appScene_s* scene, const astar::aStarData_s* data, int32_t node, int32_t nodePrev, uint32_t flags, const sceneRegion_s* region, uint32_t owner, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t _sceneVisibilityAStarCommonTestNodeConnection(const astar::aStarData_s* data, int32_t node, int32_t nodePrev);

// scene_visibility/scene_visibility_astar/scene_visibility_astar_pp.cpp
int32_t _sceneVisibilityAStarPPCheck(app::appScene_s* scene, const ml::mlVec* source, const ml::mlVec* destination, uint32_t flags, const sceneRegion_s* ignoreRegion, ml::mlVec* lastClear, uint32_t tag, const astar::aStarSurfaceTable_s* surfaceTable);
int32_t sceneVisibilityAStarCountObstructions(app::appScene_s* scene, const ml::mlVec* source, const ml::mlVec* destination, uint32_t unused3, uint32_t unused4, uint32_t unused5, uint32_t unused6, const astar::aStarSurfaceTable_s* surfaceTable);

// scene_partition.cpp
void scenePartitionSceneInit(scenePartitionCubeWorkspace_s* partitionWorkspace, app::appScene_s* scene);

// scene_partition/scene_partition_cube.cpp
scenePartitionCubeStaticWorkspace_s* scenePartitionCubeGetStaticWorkspace();  // native only: the settings at 0x82C4E77C
scenePartitionCubeWorkspace_s* scenePartition_meCalculateCubeMinMax(scenePartitionCubeWorkspace_s* partition, const ml::mlVec* a, const ml::mlVec* b, float radius, ml::mlIntVec_s* outMin, ml::mlIntVec_s* outMax);
void scenePartition_meCommonIterator(scenePartitionCubeWorkspace_s* partition, const ml::mlIntVec_s* min, const ml::mlIntVec_s* max, uint32_t mask, scenePartitionIteratorCallback callback, uint32_t slot, void* context);
void _scenePartitionCubeRemoveOccupancy(scenePartitionCubeWorkspace_s* partition, scenePartitionInst_s* inst, const ml::mlIntVec_s* min, const ml::mlIntVec_s* max);
void _scenePartitionCubeUpdateOccupancy(scenePartitionCubeWorkspace_s* partition, scenePartitionInst_s* inst);
void _scenePartitionCubeMovingPointIterator(scenePartitionCubeWorkspace_s* partition, const ml::mlVec* points, uint32_t mask, scenePartitionIteratorCallback callback, uint32_t slot, void* context);
void _scenePartitionCubeSceneInit(app::appScene_s* scene, int32_t* min, int32_t* max, int32_t* size, int32_t* offset);

// scene_partition/scene_partition_inst.cpp
void scenePartitionInstInitialise(scenePartitionInst_s* partitionInstance, void* object);
int32_t scenePartitionInst_Serialise(serialise::serialiseStream_s* stream, scenePartitionInst_s* toBeSerialised);
void scenePartitionSceneKill(scenePartitionCubeWorkspace_s* partitionWorkspace);

// scene_search.cpp
avatar::avatarInst_s* sceneSearchFindClosestScaryAvatar(app::appScene_s* scene, avatar::avatarInst_s* avatar, float radius);
avatar::avatarInst_s* sceneSearchFindAvatarFromMarkerId(app::appScene_s* scene, uint32_t markerId);
avatar::avatarInst_s* sceneSearchFindAvatarFromCompleteId(app::appScene_s* scene, const obj::gameIdComplete_s* completeId);

// scene_extent.cpp
int32_t sceneExtentTestBackgroundBoundingBox(const sceneExtentWorkspace_s* extentWorkspace, const ml::mlVec* position);
int32_t sceneExtentGetSafeFloorPositionFromXZ(const sceneExtentWorkspace_s* extentWorkspace, ml::mlVec* position);

// scene_flags.cpp
int32_t sceneFlagsWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneFlagsWorkspace_s* toBeSerialised);

// scene_setup.cpp
void sceneSetupEnterScene(app::appScene_s* scene, const char* sceneName);

// scene_multiplayer.cpp
void sceneMultiplayerAddPad(sceneMultiplayerWorkspace_s* multiplayerWorkspace, pad::padInfo_s* pad, const char* name);
void sceneMultiplayerRemovePad(sceneMultiplayerWorkspace_s* multiplayerWorkspace, pad::padInfo_s* pad);

// scene_action.cpp
void sceneActionSetActionEnabled(sceneActionWorkspace_s* actionWorkspace, app::appScene_s* scene, uint32_t mask, int32_t enabled);
int32_t sceneActionWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneActionWorkspace_s* toBeSerialised);

}  // namespace detip::native::scene
