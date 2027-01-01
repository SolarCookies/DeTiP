#pragma once

// fx, native: what the native effect and particle code calls that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native. Where another pending
// header already declares the same function, the signature here is the same one.
//
// A few are not guest functions but fields the original reads inline from structures that have no native layout yet
// (the scene, the avatar, a model asset, the op code runtime). They are declared as accessors, with the offset the
// original reads, and are replaced by plain field reads once those structures are native.
//
// The GPU calls the native effects still make (a texture or vertex buffer made or released by a constructor or a
// destructor, the perturbation particles drawn) are declared in gpu; the functions that only drive the GPU are not
// native at all (see fx.h).

#include <cstdint>

#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar_volume_support.h"
#include "game/fx/fx_types.h"
#include "game/ml/ml_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_sfx.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animPose_s;  // the pose a model is in

}  // namespace detip::native::anim

namespace detip::native::db {

struct dbModel_s;            // a model asset (_model.model of an avatar)
struct dbModelVolume_s;      // the model's first volume record, its radius at +16
struct dbModelVolumeList_s;  // the model's volume list: a count, then the volumes from +8, each its own size

}  // namespace detip::native::db

namespace detip::native::garden {

struct gardenMain_s;  // a scene's garden

}  // namespace detip::native::garden

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state

}  // namespace detip::native::pinata

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;      // a locked object hit workspace
struct sceneObjHitWorkspaceMain_s;  // a scene's object hits (+1816 of the scene)

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

struct scenegraphInst_s;  // game/scenegraph/scenegraph_types.h

}  // namespace detip::native::scenegraph

namespace detip::native::app {

// Me_24.ticks (0x82C34528): the game's tick count. Read inline.
uint32_t appGetTickCount();

// The scene's effect lists: the word at +272, an array of list heads, 8 bytes a list. Read inline.
fx::effectNode_s* appSceneGetEffectLists(appScene_s* scene);

// The scene's clock at +3104. (Also in diggablesurface_pending.h.)
scene::sceneTime_s* appSceneGetTime(appScene_s* scene);

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (Also in
// diggablesurface_pending.h.)
float appGetDeltaTick();

// The scene's object hits at +1816. (Also in diggablesurface_pending.h.)
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);

// The scene's sound units at +3504. Read inline. (Also in weather_pending.h.)
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

// The scene's game clock state: its +18944, that one's +2276, that one's +19204. Read inline. (Also in
// weather_pending.h.)
pinata::pinataClockState_s* appSceneGetClockState(appScene_s* scene);

// The garden of a scene: the word at +2276 of its pinata workspace at +18944. Read inline. (Also in
// award_pending.h.)
garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (Also in
// diggablesurface_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::garden {

// The garden's scene, its word at +0. Read inline.
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::pinata {

// The clock state's +4: the seconds of the day. Read inline. (Also in weather_pending.h.)
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::scene {

// sceneTimerCountDown(time, timer) (sub_8226EF18): the timer run down by the scene's step; nonzero when it ran out.
// (Also in generator2_pending.h.)
int32_t sceneTimerCountDown(sceneTime_s* time, float* timer);

// The clock's time scale (+4) and pause (+28). Read inline. (Also in generator2_pending.h.)
float sceneTimeGetScale(const sceneTime_s* time);
float sceneTimeGetPause(const sceneTime_s* time);

// sceneObjHitLock(hits) (sub_82265D30): a hit workspace of the scene's object hits, locked. (Also in
// diggablesurface_pending.h.)
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* hits);

// sceneObjHitUnlock(hits), inlined: the workspace's result list emptied (+268: its +8 cleared, its +12 its +4) and its
// owner's lock word for its slot (+0, +264, the owner's +664 words) cleared. (Also in diggablesurface_pending.h.)
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

// sceneAvatarRemoveInstX(avatar) (sub_8225D888): the avatar taken out of its scene.
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

// sceneSfxUnitInit, sceneSfxUnitIsActiveOrPending, sceneSfxUnitRelease and sceneSfxUnitRequestPlay are native in
// game/scene/scene_sfx.h (an emitter's sound unit is the scene's sceneSfxUnit_s).

// sceneSfxOneShotHash(scene, token, position, direction, volume) (sub_8226CA28): the cue of token played once, at
// position when there is one (with the direction), else without a place. weather_pending.h declares the fourth
// argument as flags; it is the direction audioMainPlayHashPosDir takes.
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* position, const ml::mlVec* direction, float volume);

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08) and avatarRotGetPYR(avatar, rot) (sub_821EBFB0). (Also in
// pinatajuice_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);
void avatarRotGetPYR(const avatarInst_s* avatar, ml::mlRot_s* rot);

// avatarAnimJointGetPositionFromRef(avatar, ref, pos, a) (sub_821DD038): nonzero with the joint's position. (Also in
// pinatajuice_pending.h.)
int32_t avatarAnimJointGetPositionFromRef(avatarInst_s* avatar, uint32_t ref, ml::mlVec* pos, uint32_t a);

// avatarAnimJointGetPositionOffset(avatar, joint, offset, out, flags) (sub_821DD0F8) and
// avatarAnimJointGetRotation(avatar, joint, out, flags) (sub_821DD230): a joint's position (offset in its space) and
// rotation in the world.
void avatarAnimJointGetPositionOffset(avatarInst_s* avatar, uint32_t joint, const ml::mlVec* offset, ml::mlVec* out, uint32_t flags);
void avatarAnimJointGetRotation(avatarInst_s* avatar, uint32_t joint, ml::mlRot_s* out, uint32_t flags);

// avatarExtentGetBoundingSphereTransformed(avatar, centre, radius) (sub_821E3400): the avatar's bounding sphere in the
// world. (Native in game/avatar/avatar.h.)
int32_t avatarExtentGetBoundingSphereTransformed(avatarInst_s* inst, ml::mlVec* centre, float* radius);

// avatarModelLocatorGetFirst(avatar, id) (sub_821E7BC0): the avatar's first locator with the id, null for none. (Also
// in pinatajuice_pending.h.)
const db::dbLocatorUnit_s* avatarModelLocatorGetFirst(avatarInst_s* inst, uint32_t id);

// A volume's sphere in the world (meSphereTransform) is in game/avatar/avatar_volume_support.h.

// avatarInst_s fields read inline: its def id (+4, objInst_s.defId), scale (+176, __scale), model (+596,
// _model.draw) and matrix (+656, _mtx.basis), and the height of its extent (+524, _extent's cylinder above). (Also in
// pinatajuice_pending.h.)
int32_t avatarInstGetDefId(const avatarInst_s* avatar);
ml::mlVec* avatarInstGetScale(avatarInst_s* avatar);
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);
float avatarInstGetExtentHeight(const avatarInst_s* avatar);

// More avatarInst_s fields read inline: its extent's cylinder below (+528), its bounding sphere radius (+552), its
// model scale's z (+592), its model asset (+600, _model.model) and locators (+604, _model.locators), the word at +240
// (in unknown_EC; an emitter follows the avatar only while it is 0), the model whose alpha a fade lowers (+120, in
// unknown_78), and its draw alpha byte (+447, in _draw).
float avatarInstGetExtentBelow(const avatarInst_s* avatar);
float avatarInstGetBoundingSphereRadius(const avatarInst_s* avatar);
float avatarInstGetModelScaleZ(const avatarInst_s* avatar);
db::dbModel_s* avatarInstGetDbModel(const avatarInst_s* avatar);
db::dbLocator_s* avatarInstGetLocators(const avatarInst_s* avatar);
uint32_t avatarInstGetUnknownF0(const avatarInst_s* avatar);
model::modelInst_s* avatarInstGetFadeModel(const avatarInst_s* avatar);
uint8_t* avatarInstGetDrawAlpha(avatarInst_s* avatar);

// A pinatabg's diggable ground (+3712 of the background avatar). Read inline.
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

// A volume unit of a model's volume list: +0 a byte that is 0 for a usable volume, +1 its size in bytes (0 ends the
// list), +2 its type, +8 its joint (0xFFFF for none; also in diggablesurface_pending.h). Read inline.
uint8_t avatarVolumeUnitGetUnusable(const avatarVolumeUnit_s* unit);
uint8_t avatarVolumeUnitGetSize(const avatarVolumeUnit_s* unit);
int16_t avatarVolumeUnitGetType(const avatarVolumeUnit_s* unit);
uint16_t avatarVolumeUnitGetJoint(const avatarVolumeUnit_s* unit);

// The op code runtime the particle code fills for the effects a hit plays (the global at 0x83EA04C0, IDA's runTime).
// (Also in avatar.h.)
dbOpCodeRunTime_s* avatarGetFxRunTime();

}  // namespace detip::native::avatar

namespace detip::native::db {

// The optional parts of an op code runtime (dbScenegraphBitGetPivot, GetRotation, GetScale, GetUserData, GetFlags),
// the locators (dbLocatorGetNextUnitWithId, dbLocatorGetPosition, dbLocatorGetMtx), a model asset's volumes and bone
// map (dbModelGetFirstVolume, dbModelGetBoneMap, dbModelGetVolumeList, dbModelVolumeGetRadius,
// dbModelVolumeListGetCount, dbModelVolumeListGetFirst) and a texture's frame count (dbTextureGetFrameCount) are native
// in game/db/db.h.

// The runtime parts the emitter asks for.
inline constexpr uint32_t kBitHasUserData = 0x8;
inline constexpr uint32_t kBitHasScale = 0x40;

}  // namespace detip::native::db

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890). (Also in pinatajuice_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelMake(aid, a) (sub_822245A0): a model made from a model asset id. glModelKill(model) (sub_82224F30): one freed.
model::modelInst_s* glModelMake(const uint8_t* aid, uint32_t a);
void glModelKill(model::modelInst_s* model);

// glModelSetAllVisible(model, mtx, a, view) (sub_82224E18): every part of the model shown, from the eye at view.
void glModelSetAllVisible(model::modelInst_s* model, const ml::mlMtx44* mtx, uint32_t a, const ml::mlVec* view);

// The model's scenegraph instance at +324. Read inline.
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);

// A model's alpha at +484. Read and written inline.
float* glModelGetAlpha(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::ml {

// mlFrameAnimClampRate(anim) (sub_82242A80): a frame animation's rate kept within what its range allows.
void mlFrameAnimClampRate(mlFloatPingPong_s* anim);

// mlRangeVecSet(anims, min, max) (sub_8224B448): each axis's frame animation given its range.
void mlRangeVecSet(mlVecPingPong_s* anims, const mlRot_s* min, const mlRot_s* max);

}  // namespace detip::native::ml

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src copied into the size bytes of dst,
// terminated. (Also in weather_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::drawcommon {

// drawCommonGetPrevCamPos(out) (sub_82203FE0): where the camera was when the last frame was drawn. (Also in
// weather_pending.h.)
void drawCommonGetPrevCamPos(ml::mlVec* out);

}  // namespace detip::native::drawcommon

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (Also in
// pinatajuice_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::audio {

// audioCueIdGetToken, audioCueGetToken and audioCueInfoFlag are native in game/audio/audio.h (a cue is the engine's
// sound handle).

}  // namespace detip::native::audio

namespace detip::native::support {

// supportFootStepGetBestMatch(cue, tag, suffix, surface) (sub_8228B8B8): the name of the footstep cue for a surface.
void supportFootStepGetBestMatch(char* cue, const char* tag, const char* suffix, uint32_t surface);

// supportFxNextGenQuickPos(scene, aid, pos) (sub_8228C2D8): an effect asset played once at pos.
void supportFxNextGenQuickPos(app::appScene_s* scene, const uint8_t* aid, const ml::mlVec* pos);

}  // namespace detip::native::support

namespace detip::native::pad {

// padHardwareRumbleExecAsset(aid, pos, scale, joint, local, scene) (sub_82252CD8): a rumble asset played.
void padHardwareRumbleExecAsset(const uint8_t* aid, const ml::mlVec* pos, float scale, int32_t joint, uint32_t local, app::appScene_s* scene);

}  // namespace detip::native::pad

namespace detip::native::gpu {

// D3DResource_Release(resource) (D3DResource_Release, 0x8265CDA8): a reference to a texture or vertex buffer given
// back. (The vertex buffer one is also in weather_pending.h.)
void D3DResource_Release(D3DVertexBuffer* resource);
void D3DResource_Release(D3DTexture* resource);

// D3DDevice_CreateTexture(width, height, depth, levels, usage, format, pool, type) (D3DDevice_CreateTexture,
// 0x8265C168): a new texture.
D3DTexture* D3DDevice_CreateTexture(uint32_t width, uint32_t height, uint32_t depth, uint32_t levels, uint32_t usage, uint32_t format, uint32_t pool, uint32_t type);

}  // namespace detip::native::gpu

namespace detip::native::fx {

// The reform effect's vertex buffer made, filled and unlocked (sub_824C61F0, native in fx_effect_pinata_reform.cpp).
gpu::D3DVertexBuffer* effectPinataReformCreateVertexBuffer();

// fxNextGenParticleDrawPerturbation(emitter) (sub_8221DF58): an emitter's particles drawn into the perturbation pass
// (native in fx_effect_perturbation_draw.cpp).
void fxNextGenParticleDrawPerturbation(fxNextGenEmitter_s* emitter);

}  // namespace detip::native::fx
