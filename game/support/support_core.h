#pragma once

// support core, native: the functions of the core support files (the actor body and mind input, goals and moves, the
// actor search, the anim, A* fill, path and node list, the avatar path object input, the background, blend shape, camera,
// cameron, footstep, frustum, effect, hit, marker list, motion, message send, pad and scene files), by the source file
// they mirror (stage 1 game/support). Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/support/support_core_types.h"
#include "ml/ml_types.h"

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindGoal_s;
struct actorMindInst_s;
struct actorMoveInst_s;

}  // namespace detip::native::actor

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarData_s;
struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cam {

struct camMainWorkspace_s;

}  // namespace detip::native::cam

namespace detip::native::ds {

struct dsList2_s;
struct dsList_s;

}  // namespace detip::native::ds

namespace detip::native::ml {

struct mlFrustum_s;
struct mlRot_s;

}  // namespace detip::native::ml

namespace detip::native::obj {

struct objInst_s;

}  // namespace detip::native::obj

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::render {

struct TextureId;

}  // namespace detip::native::render

namespace detip::native::scene {

struct scenePathObject_s;
struct sceneRegion_s;

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

struct dbScenegraph_s;

}  // namespace detip::native::scenegraph

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::support {

// support_actor/support_actor_body/support_actor_body_input.cpp
void supportActorBodyInputGetStickMainPolar(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* length);
void supportActorBodyInputGetStickSubPolar(actor::actorBodyInst_s* body, pad::padInfo_s* pad, float* angle, float* length);

// support_actor/support_actor_mind/support_actor_mind_achievegoal.cpp
avatar::avatarInst_s* supportActorCreateFromStatsTag(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, const char* tag);
uint32_t supportActorMindAchieveGoalWalkToPoint(actor::actorMindInst_s* mind, actor::actorMindGoal_s* goal, pad::padInfo_s* pad);

// support_actor/support_actor_mind/support_actor_mind_goal.cpp
actor::actorMindGoal_s* supportActorMindGoalAdd_TurnToFaceDestination(actor::actorMindInst_s* mind);
actor::actorMindGoal_s* supportActorMindGoalAdd_WaitForFlagX(actor::actorMindInst_s* mind, uint32_t unused, uint32_t set);
actor::actorMindGoal_s* supportActorMindGoalAdd_ClearGoalsIfExitStatus(actor::actorMindInst_s* mind);
actor::actorMindGoal_s* supportActorMindGoalAdd_SetActorPadSticksX(actor::actorMindInst_s* mind, const float* mainStick, const float* subStick);

// support_actor/support_actor_mind/support_actor_mind_move.cpp
int32_t meIsPotentiallyInTrouble(actor::actorBodyInst_s* body, float* dotOut, uint32_t* flagOut);
int32_t meIsCloseEnough(actor::actorBodyInst_s* body, float* dotOut);
int32_t supportActorMindMoveShouldAbortWalkToDestination(actor::actorMindInst_s* mind, const ml::mlVec* destination, float* distance, uint32_t* reason);

// support_actor/support_actor_move.cpp
void supportActorMoveAdjustDeltaForSlopeSimple(actor::actorMoveInst_s* move, actor::actorBodyInst_s* body, ml::mlVec* delta);
float supportActorMoveCalculateRequiredTurningCircle(avatar::avatarInst_s* avatar, const ml::mlVec* target, float minDistance, uint32_t flatten);

// support_actor/support_actor_search.cpp
uint32_t supportActorSearchGetUnoccupiedPosInFront(avatar::avatarInst_s* avatar, ml::mlVec* out, float angle);

// support_anim.cpp
float supportAnimCalculateForwardMoveSpeed(const char* tag);
int32_t supportAnimGetTotalMoveData(ml::mlVec4* out, const char* tag);
void supportAnimGetMinMaxExtentsFromBoundingVolumes(avatar::avatarInst_s* avatar, ml::mlVec* min, ml::mlVec* max);
void supportAnimGetMinMaxExtents(avatar::avatarInst_s* avatar, const uint8_t* aid, ml::mlVec* min, ml::mlVec* max, float unused, float scale);

// support_astar.cpp
uint32_t meIsSpotUnoccupied(app::appScene_s* scene, const ml::mlVec* pos, float yaw, float near, float far, float radius, float height, const supportAStarSpotWords_s* spotWords);
uint32_t supportAStarSearchForUnoccupiedWithSectorExpandEx(app::appScene_s* scene, const ml::mlVec* pos, float yaw, float step, int32_t steps, float near, float far, float radius, float height, const scene::sceneRegion_s* region, const scene::sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t d, uint32_t flags, uint32_t tag, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t closest);
uint32_t supportAStarGetUnoccupiedLineFromPoint(app::appScene_s* scene, const ml::mlVec* point, float* angleOut, ml::mlVec* out, float distance);

// support_astar/support_astar_fill.cpp
int32_t supportAStarFillVisitedNode_Serialise(serialise::serialiseStream_s* stream, supportAStarFillVisitedNode_s* node);
int32_t supportAStarFillWorkspace_Serialise(serialise::serialiseStream_s* stream, supportAStarFillWorkspace_s* workspace);

// support_astar/support_astar_fill/support_astar_fill_pp.cpp
void supportAStarFillPPSeedFill(supportAStarFillWorkspace_s* fill, const ml::mlVec* position, void* isIncludedContext, void* actionContext);
void supportAStarFillPP_meSetIsVisited(supportAStarFillWorkspace_s* fill, int32_t index, uint32_t visited);
uint32_t meCanVisitNode(const supportAStarFillWorkspace_s* fill, int32_t index);
void meOpenQueuePush(supportAStarFillOpenQueue_s* queue, int32_t node, uint32_t depth, int32_t parent);
int32_t meOpenQueuePop(supportAStarFillOpenQueue_s* queue, uint32_t* depthOut, int32_t* parentOut);
void meGetSuccessorList(Ptr<ds::dsList2_s>* holder, const astar::aStarData_s* data, int32_t node);

// support_astar/support_astar_nodelist.cpp
void supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(astar::aStarNodeList_s** out, const astar::aStarNodeList_s* list, const ml::mlVec* point, float maxDistance);
const uint16_t* supportAStarNodeListGetClosestUnitToPoint(const astar::aStarNodeList_s* list, const ml::mlVec* point);

// support_astar/support_astar_path.cpp
uint32_t supportAStarPathGetClosestNodeToBlockage(int32_t* node, int32_t* previous, const ds::dsList_s* path, const astar::aStarSurfaceTable_s* table, float height, const astar::aStarData_s* astar);

// support_avatar/support_avatar_pathobject/support_avatar_pathobject_input.cpp
void supportAvatarPathObjectInputInitNodeQueryDefault(avatar::avatarInst_s* avatar, supportAvatarPathObjectNodeQuery_s* query);
uint32_t supportAvatarPathObjectInputTraverseNodeQueryDefault(const supportAvatarPathObjectNodeQuery_s* query, int32_t from, const astar::aStarData_s* graph, int32_t to, int32_t kind);
uint32_t supportAvatarPathObjectInputGenerateWalkToPointXZ(avatar::avatarInst_s* avatar, pad::padInfo_s* pad, const ml::mlVec* dest, float share, float speed, float tolerance, uint32_t* failed);
uint32_t supportAvatarPathObjectInputGenerateWalkToPointUsingTurningCircleXZ(avatar::avatarInst_s* avatar, pad::padInfo_s* pad, const ml::mlVec* dest, float tight, float least, float radius, float speed, float tolerance, uint32_t avoidBlocked, uint32_t* failed, uint32_t direct);
uint32_t meCalculateMovementDirection(avatar::avatarInst_s* avatar, scene::scenePathObject_s* pathObject, const astar::aStarData_s* graph, const ml::mlVec* dest, int32_t targetNode, ml::mlVec* out, int32_t* nodeOut);
uint32_t meGenerateWalk(avatar::avatarInst_s* avatar, pad::padInfo_s* pad, const ml::mlVec* dest, scene::scenePathObject_s* pathObject, const astar::aStarData_s* graph, float speed, float tolerance, uint32_t avoidBlocked, uint32_t* failed, uint32_t direct);

// support_background.cpp
avatar::avatarInst_s* supportBackgroundGetFirstBackgroundInst(const app::appScene_s* scene);

// support_blendshape.cpp
void meStoreLODBlendShapeIndices(const scenegraph::dbScenegraph_s* set, int32_t groupCount, uint32_t base, const char* prefix, supportBlendShapeBaseLODMapping_s* mapping);
void supportBlendShapeSetBaseLODMapping(avatar::avatarInst_s* avatar, supportBlendShapeBaseLODMapping_s* mapping);

// support_cam.cpp
uint32_t supportCamMapPosToPixel(const ml::mlVec* pos, float* out, uint32_t* onScreen, uint32_t mapped);
void meGetVecThroughPixel(const float* pixel, float depth, ml::mlVec* out);
uint32_t meIsBoxInMainCameraFrustum(const ml::mlVec* min, const ml::mlVec* max);
void supportCamCalculateNearFarFromView(cam::camMainWorkspace_s* view, float* nearPlane, float* farPlane);
// Native only. On the console the frame and the UI's canvas were both 1280 by 720, so the game placed UI at the 3D
// view's pixels as they were. Natively the frame is the window's size and the canvas is fitted into it
// (render/ui/ui_placement.h), so UI placed over the world goes through these: a frame pixel to the canvas point drawn
// there, and back, for an element anchored in the middle (uiXuiElementSetPlacedOverWorld); supportCamMapPosToPixel's
// result in canvas units; and the frame's pixels per pixel of the console's screen in the 3D view (its vertical view
// is kept on every window), for a distance the game gives in screen pixels.
void supportCamPixelToCanvas(const float* pixel, float* canvas);
void supportCamCanvasToPixel(const float* canvas, float* pixel);
uint32_t supportCamMapPosToCanvas(const ml::mlVec* pos, float* out, uint32_t* onScreen, uint32_t mapped);
float supportCamPixelsPerConsolePixel();

// support_cameron.cpp
void supportCameronReleaseAssets();
uint32_t supportCameronWatchAvatar(obj::objInst_s* cameron, avatar::avatarInst_s* avatar, uint32_t mode, float time);
uint32_t supportCameronBoundedCam(obj::objInst_s* cameron, avatar::avatarInst_s* avatar, const float* min, const float* max);
uint32_t supportCameronTwoPointCam(obj::objInst_s* cameron, const ml::mlVec* from, const ml::mlVec* to, uint32_t mode);

// support_footstep.cpp
void supportFootStepGetBestMatch(char* cue, const char* step, const char* unused, uint32_t surface);
int32_t supportFormatDateTime(char* buffer, uint32_t unused, int32_t hour, int32_t minute, int32_t day, int32_t month, int32_t year);

// support_frustum.cpp
void supportFrustumTransformFrustum(ml::mlFrustum_s* dst, const ml::mlFrustum_s* src, const ml::mlMtx44* mtx);
void supportFrustumNegateD(ml::mlFrustum_s* frustum);
int32_t supportFrustumIsSpherePartiallyEnclosed(const ml::mlFrustum_s* frustum, const ml::mlVec* center, float radius);
void supportFrustumConstructFrustum(const ml::mlMtx44* matrix, ml::mlFrustum_s* frustum);

// support_fxnextgen.cpp
void supportFxNextGenQuickPos(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos);
int32_t supportFxNextGenQuickPosRotScale(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale);
int32_t supportFxNextGenIfMadeThenSetEmitterQuick(app::appScene_s* scene, float time);

// support_gen_cubemap.cpp: the water's environment cube, drawn once from the origin, and the render texture it is
// (none before the first draw).
void supportGenCubeMapGenerate(app::appScene_s* scene, const ml::mlVec* pos);
render::TextureId supportGenCubeMapGetTexture();

// support_hit.cpp
float supportHitGetFloorHeight(app::appScene_s* scene, const ml::mlVec* pos, float radius, uint32_t* hitOut);
void supportHitBounce(const ml::mlVec* normal, ml::mlVec* velocity, float damping);

// support_markerlist.cpp
void supportMarkerListExecute(app::appScene_s* scene);

// support_motion.cpp
void supportMotionUpdateVelocity(ml::mlVec* velocity, const ml::mlVec* target, float gain, float limit, float slowGain, app::appScene_s* scene);
void meEulerIntegrateVecAccelFunc(void* data, const ml::mlVec* velocity, const ml::mlVec* position, ml::mlVec* accel);
void meEulerIntegrateVecPostUpdateVelocityFunc(void* data, const ml::mlVec* velocityOld, ml::mlVec* velocityNew);

// support_msg/support_msg_send.cpp
uint32_t supportMsg_Send_AvatarAttach(avatar::avatarInst_s* inst, avatar::avatarInst_s* avatar);
uint32_t supportMsg_Send_NotifyOfAvatarInserted(obj::objInst_s* inst, avatar::avatarInst_s* avatar);

// support_pad.cpp
void supportPadTranslateStickInputToBeCameraRelative(float* stick, const ml::mlVec* cameraDir);

// support_scene.cpp
int32_t supportSceneIsThisAGardenScene(const app::appScene_s* scene);
int32_t supportSceneIsThisTheFrontEndGardenScene(const app::appScene_s* scene);
int32_t supportSceneIsThisTheMainGardenScene(const app::appScene_s* scene);
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

}  // namespace detip::native::support
