#pragma once

// support core, native: what the core support files call that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native. Declarations other pending headers
// already have are repeated here word for word.
//
// Fields the original reads inline from structures that have no native layout yet (the app scene's A* map, object hits,
// marker list and time steps, the scene units, a pad's current frame, the stats' flags, the camera assets) are declared
// as accessors with the offset they stand for.

#include <cstdint>

#include "game/anim/anim_types.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/marker/marker.h"  // marker::markerGetExecuteTable, markerTypeGetExecuteHandler
#include "game/marker/marker_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_astar_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_core_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorBodyInst_s;

}  // namespace detip::native::actor

namespace detip::native::anim {

struct animCtrl_s;

// meSetAnimation(ctrl, anim, position, duration, playMode, playDirection, aid) (sub_821C0648): the controller's stream
// set to play an animation (the stats' animation by aid when anim is null) from a position, over a duration (negative
// for its own length), once or looped, forward or backward.
uint32_t meSetAnimation(animCtrl_s* ctrl, const animBase* anim, float position, float duration, uint32_t playMode, uint32_t playDirection, const uint8_t* aid);

// animCtrlUpdate(ctrl, build, secs, noDecompress) (sub_821C0238): the controller stepped by secs.
void animCtrlUpdate(animCtrl_s* ctrl, model::modelInst_s* build, float secs, uint32_t noDecompress);

// animCtrlBuild(ctrl, build) (sub_821C0408): the controller's pose built into a model.
void animCtrlBuild(animCtrl_s* ctrl, model::modelInst_s* build);

}  // namespace detip::native::anim

namespace detip::native::app {

struct appScene_s;

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type (appSceneId_e) at +16. Read inline. (As in avatar_pending.h.)
inline constexpr uint32_t kAppSceneUnits = 5;
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The scene's A* at +212. (As in actor_body_pending.h.)
scene::sceneAStar_s* appSceneGetAStar(appScene_s* scene);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (As in
// diggablesurface_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// The scene's object hits at +1816. (As in avatar_pending.h.)
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);

// The scene's marker list at +1416, null for none.
const marker::markerList_s* appSceneGetMarkerList(const appScene_s* scene);

// The number of fixed time steps the scene runs this frame, at +3136.
uint32_t appSceneGetTimeSteps(const appScene_s* scene);

// appSceneKeepGardenTicking(scene) (sub_821CB680): the garden's loading step run while a long load holds the frame.
void appSceneKeepGardenTicking(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdPrintf(cue, format, ...) (sub_821D9C38): a cue's name printed. audioCueIdGetToken(name) (sub_821D9CD8): the
// token of a cue's name. audioCueExists(token) (sub_82A4A020): nonzero in the low byte when the cue exists. (As in
// actor_body_pending.h.)
int32_t audioCueIdPrintf(char* cueId, const char* format, ...);
uint32_t audioCueIdGetToken(const char* name);
uint32_t audioCueExists(uint32_t token);

}  // namespace detip::native::audio

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (sub_821EBC08): the avatar's world position. (As in actor_mind_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::gpu {

struct D3DDevice;

}  // namespace detip::native::gpu

namespace detip::native::d3dx {

// D3DXVec4Transform(out, in, mtx) (sub_82711340): a vector transformed by a matrix.
ml::mlVec4* D3DXVec4Transform(ml::mlVec4* out, const ml::mlVec4* in, const ml::mlMtx44* mtx);

}  // namespace detip::native::d3dx

namespace detip::native::gl {

// A model's model asset (+8). Read inline. (As in avatar_pending.h.)
const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::ml {

using mlMotionAccelFunc = void (*)(void* data, const mlVec* velocity, const mlVec* position, mlVec* accel);
using mlMotionPostUpdateVelocityFunc = void (*)(void* data, const mlVec* velocityOld, mlVec* velocityNew);
using mlMotionPostUpdatePositionFunc = void (*)(void* data, const mlVec* positionOld, mlVec* positionNew);

// mlMotionEulerIntegrateVec(velocityResult, positionResult, velocityOld, positionOld, timeStep, numTimeSteps, accelFunc,
// postVelocityUpdateFunc, postPositionUpdateFunc, data) (sub_822462E0): a velocity and a position integrated over
// numTimeSteps steps by Euler's method, the callbacks run on each step.
void mlMotionEulerIntegrateVec(mlVec* velocityResult, mlVec* positionResult, const mlVec* velocityOld, const mlVec* positionOld, float timeStep, uint32_t numTimeSteps, mlMotionAccelFunc accelFunc, mlMotionPostUpdateVelocityFunc postVelocityUpdateFunc, mlMotionPostUpdatePositionFunc postPositionUpdateFunc, void* data);

}  // namespace detip::native::ml

namespace detip::native::pad {

struct padInfo_s;

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20) and its two triggers (two floats from its +36). Written inline. (As in actor_pending.h.)
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (As in cam_pending.h.)
gpu::D3DDevice* renderGetDevice();

}  // namespace detip::native::render

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::ui {

// Whether the tutorial is frozen (the guest word at 0x83DC25EC). Read inline. (As in entity_body_pinata_pending.h.)
uint32_t uiTutorialGetFrozen();

}  // namespace detip::native::ui

namespace detip::native::support {

// supportAvatarGetMoveTurnRadius(avatar, radius) (sub_8228A0F0, stage 1 support_avatar_trail.cpp): while a pinata walks
// or runs, the radius set to 1.2 times the distance its anim moves it, when that is beyond its turning reach.
void supportAvatarGetMoveTurnRadius(avatar::avatarInst_s* avatar, float* radius);


}  // namespace detip::native::support
