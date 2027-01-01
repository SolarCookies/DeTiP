#pragma once

// scene, native: what the sound area calls that has no native version yet. Declared only, with the guest symbol each
// stands for; they get their definitions when their modules (or the other areas of this module) go native.
//
// A few are not guest functions but fields the original reads or writes inline in structures or globals that have no
// native layout yet (the avatar, the app's scene units, the listener, the script flags, the light's fog, models and
// regions). They are declared as accessors, with the guest address or offset the original uses. The sounds are the
// game's cue layer (stage 1 game/audio), which plays through our own mixer; this area calls no sound output directly.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/ds/ds_types.h"
#include "game/gl/gl_model_types.h"
#include "game/marker/marker_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_partition_types.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_sfx_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::gpu {

struct D3DDevice;  // the Direct3D device

}  // namespace detip::native::gpu

namespace detip::native::scenegraph {

struct scenegraphInst_s;  // a model's scenegraph instance (game/scenegraph)

}  // namespace detip::native::scenegraph

namespace detip::native::script {

struct scriptListEntry_s;  // an entry of a script stack (scene_misc_pending.h)

}  // namespace detip::native::script

namespace detip::native::assetman {

struct assetManUnit_s;  // an open asset (stage 1 game/asset/asset_man.cpp)

}  // namespace detip::native::assetman

namespace detip::native::scene {

// scene, another area (scene_pinata): not yet declared there.

// scene, another area (scene_region): not yet declared there.

// A region's id (+0) and flags (+4). Read and written inline.
uint32_t sceneRegionGetRegionId(const sceneRegion_s* region);  // scene_access.h
uint32_t* sceneRegionGetFlags(sceneRegion_s* region);

}  // namespace detip::native::scene

namespace detip::native::app {

// The app scene id of a scene (the unit of the scene stack holding it), 29 when none does or for no scene. Inlined.
// (Also in scene_main_pending.h and scene_pinata_pending.h.)
int32_t appSceneGetId(const appScene_s* scene);

// The app's scene units (appSceneWorkspace_s at 0x83D26F70, five of 504 bytes from +144): a unit's scene (+4) read and
// its app scene id (+16) written inline. (The first also in scene_main_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
void appSceneWorkspaceSetUnitType(uint32_t unit, int32_t type);

// Whether the guide is up (g_appMainGuideInst, the word at 0x82C33E58). Read inline. (Also in scene_main_pending.h.)
uint32_t appMainGetGuideActive();

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (Also in other pending headers.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarInst_s fields read inline: its scene (+248), whether it is on its scene's delete list (+2336,
// deleteListNode.prevPtr), its scale (+176; the respawn opcode takes its z, +184), its tick tree node (+0x938), its timer
// list (_target.listSentinel at +0x6D8), its partition entry (+0x318) and its model (+596, _model.draw). (Also in
// scene_obj_pending.h, scene_control_pending.h and scene_misc_pending.h.)
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
uint32_t avatarInstGetIsRemoved(const avatarInst_s* avatar);
ml::mlVec* avatarInstGetScale(avatarInst_s* avatar);
ds::dsTreeNode_s* avatarInstGetTickTreeNode(avatarInst_s* avatar);
ds::dsLinkedListNode_s* avatarInstGetTargetSentinel(avatarInst_s* avatar);
scene::scenePartitionInst_s* avatarInstGetPartitionInst(avatarInst_s* avatar);
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);

// The avatar whose subclass list node is node (+0x960): an actor's actorListNode in the scene's actor list or a
// background's in its background list. The original subtracts 2400. (Also in scene_misc_pending.h.)
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node);

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08), avatarRotGetPYR(avatar, rot) (sub_821EBFB0) and
// avatarRotGetDirectionVector(avatar, dir) (sub_821EC048).
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);
void avatarRotGetDirectionVector(const avatarInst_s* avatar, ml::mlVec* dir);

// avatarModelSetSwitchState(avatar, index, state) (sub_821E9EE0): a switch of the avatar's model set.
void avatarModelSetSwitchState(avatarInst_s* avatar, uint32_t index, uint32_t state);

}  // namespace detip::native::avatar

namespace detip::native::audio {

// The cue functions (audioCueGetPlayingStatus, audioCueStop, audioCuePause, audioCueSetVolume, audioCueSetPosition,
// audioCueSetDirection, audioCueSetSliderValue, audioPrepare2d, audioCuePlayPrepared, audioMainPlayHash,
// audioMainPlayHashPosDir, audioCueIdGetToken) are native in game/audio/audio.h, which the sound files include; a cue
// is the engine's sound handle.

}  // namespace detip::native::audio

namespace detip::native::thread {

struct threadSpinLockNested_s;  // a spin lock the owning thread may take again (stage 1 game/thread)

// threadSpinLockNestedLock(lock) (sub_8228D8C0) and threadSpinLockNestedUnlock(lock) (sub_8220AEA0, inlined by the
// original). (Also in scene_main_pending.h.)
void threadSpinLockNestedLock(threadSpinLockNested_s* lock);
void threadSpinLockNestedUnlock(threadSpinLockNested_s* lock);

}  // namespace detip::native::thread

namespace detip::native::gl {

// glModelMake(aid, a) (sub_822245A0): a model made from a model asset id. glModelKill(model) (sub_82224F30): one freed.
// (Also in avatar_pending.h and fx_pending.h.)
model::modelInst_s* glModelMake(const uint8_t* aid, uint32_t a);
void glModelKill(model::modelInst_s* model);

// glModelSetAllVisible(model, mtx, a, view) (sub_82224E18): every part of the model shown, from the eye at view. (Also
// in fx_pending.h.)
void glModelSetAllVisible(model::modelInst_s* model, const ml::mlMtx44* mtx, uint32_t a, const ml::mlVec* view);

// glModelDrawPYR(model, pos, rot, alpha, pass, a) (sub_82225058): the model drawn into the pass at pos turned by rot (the
// sky dome passes its layer's draw scale as the float).
void glModelDrawPYR(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlRot_s* rot, float alpha, uint32_t pass, uint32_t a);

// glModelTexOverrideUpdate(override, time) (sub_82224268): the replaced texture's animation stepped.
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

// The model's scenegraph instance at +324. Read inline. (Also in fx_pending.h.)
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);

// The model's switch states (+0xD4, two bits a switch). Written inline.
uint8_t* glModelGetSwitches(model::modelInst_s* model);

// glStringIndexOfStringSorted(argc, argv, string) (sub_82227658): the index of string among the sorted argv, -1 when it
// is not there.
int32_t glStringIndexOfStringSorted(int32_t argc, const char* const* argv, const char* string);

}  // namespace detip::native::gl

namespace detip::native::asset {

// assetIdPrintf(aid, format, ...) (sub_821D17F0): format printed into an aid text. (Also in scene_misc_pending.h.)
void assetIdPrintf(char* aid, const char* format, ...);

// statsCommonGetStatsAidFromTag(tag, aid) (rex_statsCommonGetStatsAidFromTag_821D1890): the assetId_s of an aid string,
// 0 for anything else. (Also in bif_pending.h and fx_pending.h.)
void statsCommonGetStatsAidFromTag(const char* tag, uint8_t* aid);

}  // namespace detip::native::asset

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (Also in scene_control_pending.h and scene_main_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (Also in scene_control_pending.h and other pending headers.)
gpu::D3DDevice* renderGetDevice();

}  // namespace detip::native::render

namespace detip::native::d3dx {

// D3DXMatrixRotationAxis(out, axis, angle) (sub_82711AE0): a rotation of angle about axis.
ml::mlMtx44* D3DXMatrixRotationAxis(ml::mlMtx44* out, const ml::mlVec* axis, float angle);

}  // namespace detip::native::d3dx

namespace detip::native::post {

// postSetDarknessTint(r, g, b, desaturation, gain, instant) (sub_822065B0). (Also in weather_pending.h.)
void postSetDarknessTint(float r, float g, float b, float desaturation, float gain, uint32_t instant);

}  // namespace detip::native::post

namespace detip::native::draw {

struct postParams_s;     // the post process settings a scene script gives (stage 1 game/draw)
struct postParamsCopy_s;  // the scene's copy of them (sceneMainWorkspace_s +0x4A04, 124 bytes)

// sceneSetPostParams(params, copy) (sub_82206CE8): the post parameters taken from a scene script into the scene's copy.
void sceneSetPostParams(const postParams_s* params, postParamsCopy_s* copy);

}  // namespace detip::native::draw
