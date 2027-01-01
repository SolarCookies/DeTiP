#pragma once

// scene, native: the functions of the pinata target and fence area of the scene module (scene_pinata_target.cpp,
// scene_pinata_target/, scene_pinata_fence/), by the source file they mirror. Each is marked with its guest symbol
// where it is defined.
//
// The pinata game's actors head for targets: a land circle, a node of an avatar's vertex path or one of its perches.
// Targets come in groups and are held through counted handles of the scene's handle workspace, so a handle parameter
// is the field that holds the handle (a Ptr<ds::dsHandleUnit_s>). The garden's fence keeps its gates in a list, its
// panels in a byte grid (they change the A* nodes around them) and its posts in a grid of the avatars standing there.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_pinata_target_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::actor {

struct actorBodyInst_s;

}  // namespace detip::native::actor

namespace detip::native::scene {

struct sceneRegion_s;

// A field holding a handle of the scene's handle workspace.
using scenePinataTargetHandle_s = Ptr<ds::dsHandleUnit_s>;

// scene_pinata_target.cpp
void scenePinataTargetGroupHandleCopy(scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* src, scenePinataTargetHandle_s* dst);  // *dst counted on *src's handle
void scenePinataTargetRemove(scenePinataTargetWorkspace_s* targets, scenePinataTargetHandle_s* handle);  // the held target and its handle deleted
int32_t scenePinataTargetIsAvailableEx(const scenePinataTargetUnion_s* target, int32_t size);  // usable by an avatar of the size
avatar::avatarInst_s* scenePinataTargetGetFirstOccupant(const scenePinataTargetHandle_s* handle);  // a path's first occupant or a perch's
int32_t scenePinataTargetGetRoom(const scenePinataTargetHandle_s* handle);  // how many more the held target takes
int32_t scenePinataTargetIsPathDirectionValid(const scenePinataTargetHandle_s* handle, int32_t dir);
int32_t scenePinataTargetIsDisabledEx(const scenePinataTargetUnion_s* target);
uint32_t scenePinataTargetTypeFilter(uint32_t type, uint32_t filter);  // nonzero when the type passes the filter
int32_t scenePinataTargetUnion_Serialise(serialise::serialiseStream_s* stream, scenePinataTargetUnion_s* target);
int32_t scenePinataTarget_Serialise(serialise::serialiseStream_s* stream, scenePinataTarget_s* target);
int32_t sceneAStarGetUnoccupiedPositionWithinRadiusSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t jitter, uint32_t closest);
uint32_t scenePinataTargetSize();  // native only: the target page list's block size (44 bytes on the guest)

// scene_pinata_target/scene_pinata_target_group.cpp
ds::dsHandleUnit_s* scenePinataTargetGroupCreate(scenePinataTargetWorkspace_s* targets, scenePinataTargetHandle_s* handleOut, avatar::avatarInst_s* owner, int32_t groupType, int32_t allocSize);
scenePinataTargetHandle_s* scenePinataTargetGroupRegisterTarget(scenePinataTargetWorkspace_s* targets, scenePinataTargetGroupUnit_s* group, scenePinataTargetUnion_s* target);  // the group's slot
void scenePinataTargetGroupUnregisterTarget(scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* groupHandle, const scenePinataTargetHandle_s* targetHandle);
scenePinataTargetGroupUnit_s* scenePinataTargetGroupGetFirst(ds::dsPageList_s* list, ds::dsPageListIter_s* iter);  // the first group in use
int32_t scenePinataTargetSerialise(serialise::serialiseStream_s* stream, scenePinataTargetHandle_s* handle, const scenePinataTargetGroupUnit_s* group, app::appScene_s* scene);
int32_t scenePinataTargetGroupSerialiseX(serialise::serialiseStream_s* stream, scenePinataTargetHandle_s* handle, app::appScene_s* scene, const char* name);
void scenePinataTargetGroupUpdate(scenePinataTargetWorkspace_s* targets, scenePinataTargetHandle_s* handle, const ml::mlMtx44* basis, const anim::animPose_s* pose, int32_t* nodes, uint32_t* count, int32_t replay);
uint32_t scenePinataTargetGroupSize();  // native only: the group page list's block size (52 bytes on the guest)

// scene_pinata_target/scene_pinata_target_land.cpp
scenePinataTargetHandle_s* scenePinataTargetCreateLandCircle(scenePinataTargetHandle_s* handleOut, scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* groupHandle, float radius, const ml::mlVec* pos);

// scene_pinata_target/scene_pinata_target_path.cpp
void scenePinataTargetPathPush(actor::actorBodyInst_s* body, const scenePinataTargetHandle_s* handle);  // the body sent along the target's path
scenePinataTargetHandle_s* scenePinataTargetCreatePath(scenePinataTargetHandle_s* handleOut, scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* groupHandle, int32_t index);
scenePinataTargetHandle_s* scenePinataTargetCreatePerch(scenePinataTargetHandle_s* handleOut, scenePinataTargetWorkspace_s* targets, const scenePinataTargetHandle_s* groupHandle, int32_t index);

// scene_pinata_fence/scene_pinata_fence_gates.cpp
scenePinataFenceGatesUnit_s* scenePinataFenceGatesAdd(scenePinataFenceGatesWorkspace_s* gates, avatar::avatarInst_s* avatar);
int32_t scenePinataFenceGatesUnit_Serialise(serialise::serialiseStream_s* stream, scenePinataFenceGatesUnit_s* unit);
int32_t scenePinataFenceGatesWorkspace_Serialise(serialise::serialiseStream_s* stream, scenePinataFenceGatesWorkspace_s* gates);

// scene_pinata_fence/scene_pinata_fence_panels.cpp
void scenePinataFencePanelsAddNoAStar(scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir, uint32_t bits);  // without telling the A* graph
uint32_t scenePinataFencePanelsGetPanelsHere(const scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir);
void meGetIndexes(const scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir, int32_t* column, int32_t* row, int32_t* layer);
scenePinataFencePanels_s* scenePinataFencePanelsConstruct(app::appScene_s* owner, garden::gardenMain_s* garden);
void scenePinataFencePanelsAdd(scenePinataFencePanels_s* panels, avatar::avatarInst_s* inst, const ml::mlVec* pos, uint32_t dir, uint32_t bits);
void scenePinataFencePanelsRemove(scenePinataFencePanels_s* panels, avatar::avatarInst_s* inst, const ml::mlVec* pos, uint32_t dir, uint32_t bits);
void scenePinataFencePanelsGetNodesAdjacentToPanelAtPos(const scenePinataFencePanels_s* panels, int32_t* out, const ml::mlVec* pos, uint32_t dir);  // two nodes
void scenePinataFencePanelsGetNodesForPathingThroughGate(const scenePinataFencePanels_s* panels, int32_t* out, int32_t* gateNode, const ml::mlVec* pos, uint32_t dir, uint32_t wanted, uint32_t nearOnly);  // four nodes
void meUpdateNodeRadiiForAdjacentNodes(const scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir, uint32_t added);
void scenePinataFencePanelsGetNodesAroundPanelAtPos(const scenePinataFencePanels_s* panels, int32_t* out, const ml::mlVec* pos, uint32_t dir);  // six nodes
void scenePinataFencePanelsUpdateAllNodeRadii(scenePinataFencePanels_s* panels);
void scenePinataFencePanelsUpdateNodeRadius(const scenePinataFencePanels_s* panels, int32_t node, astar::aStarDataPP_s* grid);  // the node's moves
astar::aStarNodeList_s* scenePinataFencePanelsGetGateSideNodes(const scenePinataFencePanels_s* panels, const ml::mlVec* pos, uint32_t dir, int32_t count);  // a new list

// scene_pinata_fence/scene_pinata_fence_posts.cpp
void scenePinataFencePostsGetCellPos(const scenePinataFencePosts_s* posts, int32_t x, int32_t z, ml::mlVec* pos);
int32_t meGetPostIndexes(const scenePinataFencePosts_s* posts, const ml::mlVec* pos, uint32_t dir, int32_t* out);  // two corners, 0 when one is outside
scenePinataFencePosts_s* scenePinataFencePostsConstruct(const garden::gardenMain_s* garden);
void scenePinataFencePostsAdd(scenePinataFencePosts_s* posts, avatar::avatarInst_s* avatar, uint32_t dir);
void scenePinataFencePostsRemove(scenePinataFencePosts_s* posts, avatar::avatarInst_s* avatar, uint32_t dir);
void scenePinataFencePostsUpdate(const scenePinataFencePosts_s* posts, const avatar::avatarInst_s* avatar, uint32_t dir, int32_t* cornersFree);  // two words
uint32_t scenePinataFencePostsGetAreHere(const scenePinataFencePosts_s* posts, const ml::mlVec* pos, uint32_t dir);  // bit 1 the first corner, bit 0 the second

}  // namespace detip::native::scene
