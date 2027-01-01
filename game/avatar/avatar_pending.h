#pragma once

// avatar, native: what the native avatar code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads or writes inline in structures of other modules that
// have no native layout yet (the scene, models, assets). They are declared as accessors, with the offset the original
// uses. Services the Xbox provided go through interfaces of our own: platform (files, time, memory), platform::input,
// platform::audio, platform::online (local only: offline, no sessions), render (docs/native_renderer.md) and assets.
//
// The declarations are grouped by the part of the module that needs them, each part in its own namespace blocks; a
// function two parts call is declared in both, with the same signature.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar_types.h"
#include "game/gl/gl_model_types.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_pack.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_sfx.h"
#include "ml/ml_types.h"

// [part anim]
namespace detip::native::fx {

struct fxNextGenSceneWorkspace_s;  // the scene's particle emitters (game/fx)

}  // namespace detip::native::fx

namespace detip::native::scene {

struct sceneLookAtWorkspace_s;   // the scene's look at system (+436 of the scene)

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's particle emitters at +3072 and its sound units at +3504. Read inline.
fx::fxNextGenSceneWorkspace_s* appSceneGetFxNextGen(appScene_s* scene);
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

// The scene's skeleton manager at +3452 (the page list skeletonManagerOpenSkeleton takes). Read inline.
ds::dsPageList_s* appSceneGetSkeletonManager(appScene_s* scene);

// The scene's look at system at +436. Read inline.
scene::sceneLookAtWorkspace_s* appSceneGetLookAts(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::scene {

// The sound units' functions (sceneSfxUnitIsActive, sceneSfxUnitRelease, sceneSfxOneShotHash, sceneSfxGetLock,
// sceneSfxUnitRequestHash, sceneSfxUnitIsPendingOrJustStarted, sceneSfxUnitIsActiveOrPending, meUnitReset,
// sceneSfxAvatarRemoved) are native in game/scene/scene_sfx.h.

// meInsertLookAt(lookAts, avatar, type) (sub_82260400): a new scene look at on the avatar. sceneLookAtChangeOffset(lookAt,
// jointId, localOffset) (sub_8225FD00): its position brought up to date (the retail build reads neither jointId nor
// localOffset; game/scene/scene_control.h). sceneLookAtRemove(lookAt, scene) (sub_8225FC38).
sceneLookAt_s* meInsertLookAt(sceneLookAtWorkspace_s* lookAts, avatar::avatarInst_s* avatar, int32_t type);
void sceneLookAtChangeOffset(sceneLookAt_s* lookAt, int32_t jointId, const ml::mlVec* localOffset);
void sceneLookAtRemove(sceneLookAt_s* lookAt, app::appScene_s* scene);

// A look at's locator unit (+16, written inline), its position (+32, read inline), and the look at whose node in its
// avatar's list (+4) a node is.
void sceneLookAtSetLocator(sceneLookAt_s* lookAt, const db::dbLocatorUnit_s* unit);
const ml::mlVec* sceneLookAtGetPosition(const sceneLookAt_s* lookAt);
sceneLookAt_s* sceneLookAtFromAvatarNode(ds::dsLinkedListNode_s* node);

}  // namespace detip::native::scene

namespace detip::native::anim {

// animMixerStartStream(mixer, streamId, params, aid, anim) (sub_821C24C0): a stream started from an asset or an animation
// of the caller's. (Also in bif_pending.h.)
uint32_t animMixerStartStream(animMixer_s* mixer, uint32_t streamId, const animMixerStreamParams_s* params, const uint8_t* aid, const animBase* anim);

// animMixerUpdate(mixer, model, build, noDecompress, secs) (sub_821C2910) and animMixerBuild(mixer, model, build)
// (sub_821C2B48): the mixer advanced, and the model's pose built from it.
uint32_t animMixerUpdate(animMixer_s* mixer, model::modelInst_s* model, skeleton::skeletonBuild_s* build, int32_t noDecompress, float secs);
void animMixerBuild(animMixer_s* mixer, model::modelInst_s* model, skeleton::skeletonBuild_s* build);

// animMixerGetStreamAnimationName(stream) (sub_821C2DC0): the name of a stream's animation.
const char* animMixerGetStreamAnimationName(const animMixerStreamUnit_s* stream);

// animMixerLinkStreamStats(mixer, table) (sub_821C1FC8, stage 1 game/live): the mixer's streams pointed at the table's
// entries again.
void animMixerLinkStreamStats(animMixer_s* mixer, animTable_s* table);

// animTable_Serialise(stream, table) (sub_821C3C08) and animTableFindEntry(table, label) (sub_821C39B8).
int32_t animTable_Serialise(serialise::serialiseStream_s* stream, animTable_s* table);
const animTableEntry_s* animTableFindEntry(const animTable_s* table, const char* label);

// animIsBlendShapePresent(anim, name) (sub_82926498): nonzero when the animation drives the blend shape.
uint32_t animIsBlendShapePresent(const animState* anim, const char* name);

}  // namespace detip::native::anim

namespace detip::native::skeleton {

// skeletonLookAtUpdate(build, avatar) (sub_822851E0): the look at joints' targets taken into the avatar's frame.
void skeletonLookAtUpdate(skeletonBuild_s* build, const avatar::avatarInst_s* avatar);

}  // namespace detip::native::skeleton

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set.
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelBlendShapeGetWeightPtrFromName(model, name) (sub_82224140): the model's weight of a blend shape, null for none.
float* glModelBlendShapeGetWeightPtrFromName(model::modelInst_s* model, const char* name);

// glModelSetColourDisplacementInBaseTargetFormat(model, origin, target, blend) (sub_82226320). (Also in bif_pending.h.)
void glModelSetColourDisplacementInBaseTargetFormat(model::modelInst_s* model, uint32_t origin, uint32_t target, float blend);

// The model's mask words (+32, one per index; an anim event's index may be negative). Read and written inline.
uint32_t* glModelGetMaskWords(model::modelInst_s* model);

// The model's double buffered pose dirty word (+732; glModelSetDoubleBufferedPoseDirty, inlined). Written inline.
uint32_t* glModelGetDoubleBufferedPoseDirty(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::db {

struct dbModelVolume_s;  // a volume record of a model (game/db/db_types.h)

// dbLocatorGetNextUnitWithId(locators, unit, id) (sub_821FAFD8): *unit moved to the next locator unit with the id
// (from the first when null), nonzero when there is one.
int32_t dbLocatorGetNextUnitWithId(const dbLocator_s* locators, Ptr<const dbLocatorUnit_s>* unit, uint32_t id);

// A model asset's joint remap table (the bytes at +32 of its data at +16; null for none). Read inline.
const uint8_t* dbModelGetJointRemap(const dbModel_s* model);

}  // namespace detip::native::db

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the object is this box's.
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pad {

// padHardwareRumbleExecAsset(aid, pos, scale, joint, local, scene) (sub_82252CD8): a rumble asset played (the pad module
// reaches the pads through platform::input).
void padHardwareRumbleExecAsset(const uint8_t* aid, const ml::mlVec* pos, float scale, int32_t joint, uint32_t local, app::appScene_s* scene);

}  // namespace detip::native::pad

namespace detip::native::support {

// supportFxNextGenIfMadeThenSetEmitterQuick(scene, time) (sub_8228C448): the effect just made given its lifetime.
int32_t supportFxNextGenIfMadeThenSetEmitterQuick(app::appScene_s* scene, float time);

// supportPinataMsg_Send_SetAnimDuration(avatar, duration, a) (sub_82588018): the avatar told its animations' duration
// scale.
uint32_t supportPinataMsg_Send_SetAnimDuration(avatar::avatarInst_s* avatar, float duration, uint32_t a);

}  // namespace detip::native::support

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest
// CRT's.
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either.
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

}  // namespace detip::native::d3dx

namespace detip::native::ml {

// mlMtxStackTranslate(x, y, z) (sub_82246C08): the calling thread's top matrix translated.
void mlMtxStackTranslate(float x, float y, float z);

}  // namespace detip::native::ml

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. Stage 1 has no decompiled
// version of it.
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar
// [end part anim]

// [part model]
#include "game/scenegraph/scenegraph_types.h"
#include "platform/platform_online_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::scene {

struct sceneObjDrawView_s;   // a view an object is drawn for (draw params +16; name proposed)
struct sceneObjDrawLight_s;  // the light of a shadow or reflection pass (draw params +20; name proposed)

// The draw params' pass (+4), draw mode (+8, 2 draws without the colour), view (+16) and light (+20, null outside a
// light's pass). Read inline.
uint32_t sceneObjDrawParamsGetPass(const sceneObjDrawParams_s* params);
int32_t sceneObjDrawParamsGetMode(const sceneObjDrawParams_s* params);
const sceneObjDrawView_s* sceneObjDrawParamsGetView(const sceneObjDrawParams_s* params);
const sceneObjDrawLight_s* sceneObjDrawParamsGetLight(const sceneObjDrawParams_s* params);

// A draw view's index (+0) and camera (+8), whose sum picks an avatar's cull plane slot; its camera position (+14548),
// aspect (+14748), field of view (+14764), viewport (+14768) and frame count (+14792); the pose buffer its membranes tick
// in (+14808) and whether membranes are paused in it (+14812). Read inline.
uint32_t sceneObjDrawViewGetIndex(const sceneObjDrawView_s* view);
uint32_t sceneObjDrawViewGetCamera(const sceneObjDrawView_s* view);
const ml::mlVec* sceneObjDrawViewGetCameraPos(const sceneObjDrawView_s* view);
float sceneObjDrawViewGetAspect(const sceneObjDrawView_s* view);
float sceneObjDrawViewGetFov(const sceneObjDrawView_s* view);
const void* sceneObjDrawViewGetViewport(const sceneObjDrawView_s* view);
uint32_t sceneObjDrawViewGetFrame(const sceneObjDrawView_s* view);
uint32_t sceneObjDrawViewGetPoseBuffer(const sceneObjDrawView_s* view);
uint32_t sceneObjDrawViewGetMembranesPaused(const sceneObjDrawView_s* view);

// A draw light's basis (+4), eye (+68), the gravity its membranes fall by (+92), colour (+104, RGBA with red in the high
// byte), opaque dithering (+108) and membrane time step (+112). Read inline.
const ml::mlMtx44* sceneObjDrawLightGetBasis(const sceneObjDrawLight_s* light);
const ml::mlVec* sceneObjDrawLightGetEye(const sceneObjDrawLight_s* light);
const ml::mlVec* sceneObjDrawLightGetGravity(const sceneObjDrawLight_s* light);
uint32_t sceneObjDrawLightGetColour(const sceneObjDrawLight_s* light);
uint32_t sceneObjDrawLightGetUseOpaqueDithering(const sceneObjDrawLight_s* light);
float sceneObjDrawLightGetTime(const sceneObjDrawLight_s* light);

// The sentinel of a view's draw list in the scene (+1592, 8 bytes a view). Read and written inline.
ds::dsLinkedListNode_s* sceneGetDrawListSentinel(app::appScene_s* scene, uint32_t view);

// The scene's point lights: the dsList_s of lightMainPointLight_s at +100 of its light system (+488). Read inline.
ds::dsList_s* sceneGetPointLightList(const app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

// The membrane records of a scene graph (dbScenegraphMembraneUnit_s and the rest) are in scenegraph_types.h.

}  // namespace detip::native::scenegraph

namespace detip::native::db {

// dbScenegraphGetMembraneBoundingBox(object, stream, unused, min, max) (sub_821FBEF0): a membrane's box in object
// space, and meGetStreamDataSize(object, index) (sub_821FC000): the bytes of a membrane's fixed joint list as the guest
// lays it out (32 a fixed joint, 8 an influence). (As game/db/db.h has them.)
void dbScenegraphGetMembraneBoundingBox(const scenegraph::dbScenegraph_s* object, uint32_t stream, uint32_t unused, ml::mlVec* min, ml::mlVec* max);
uint32_t meGetStreamDataSize(const scenegraph::dbScenegraph_s* object, int32_t index);

// A model asset's scene graph, locators and switches (dbModelGetScenegraph, dbModelGetLocators, dbModelGetSwitches) and
// a locator list's units (dbLocatorGetNumUnits, dbLocatorGetUnit, dbLocatorUnitGetId, dbLocatorUnitGetBindPosition)
// are native in game/db/db.h.

// dbLocatorGetNextUnitWithId(locators, unit, id) (sub_821FAFD8): *unit moved to the next locator unit with the id
// (from the first when null), nonzero when there is one.
int32_t dbLocatorGetNextUnitWithId(const dbLocator_s* locators, Ptr<const dbLocatorUnit_s>* unit, uint32_t id);

// dbLocatorGetPosition(unit, mtx, pose, position) (sub_821FB040) and dbLocatorGetMtx(unit, mtx, pose, out)
// (sub_821FB170): a locator placed on a posed model.
void dbLocatorGetPosition(const dbLocatorUnit_s* unit, const ml::mlMtx44* mtx, const anim::animPose_s* pose, ml::mlVec* position);

// A locator unit's bind position, its matrix's last column (native in game/db/db.h, which avatar_vertexpath.cpp cannot
// include beside its own vertex path records).
ml::mlVec dbLocatorUnitGetBindPosition(const dbLocatorUnit_s* unit);
void dbLocatorGetMtx(const dbLocatorUnit_s* unit, const ml::mlMtx44* mtx, const anim::animPose_s* pose, ml::mlMtx44* out);

}  // namespace detip::native::db

namespace detip::native::gl {

// The dump workspace (0x82C3BF60): the word at +4 and the dsList_s of glModelDumpEntry_s at +8. Read and written
// inline.
uint32_t* glModelDumpGetWord04();
Ptr<ds::dsList_s>* glModelDumpGetList();

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set.
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelMake(aid, a) (sub_822245A0): a model made from a model asset id. glModelKill(model) (sub_82224F30): one freed.
// meModelDestruct(model) (sub_82224FC0): a model's parts released.
model::modelInst_s* glModelMake(const uint8_t* aid, uint32_t a);
void glModelKill(model::modelInst_s* model);
void meModelDestruct(model::modelInst_s* model);

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0).
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);

// glModelCalculateFurLOD(model, pos, eye, camera, viewport, distance, aspect, fov) (sub_82226500): the fur's level of
// detail from where the model is seen. Its r5 and r8 are never set by the avatar's draw and are left out.
void glModelCalculateFurLOD(model::modelInst_s* model, const ml::mlVec* pos, const ml::mlVec* eye, const void* camera, const void* viewport, float distance, float aspect, float fov);

// glModelDrawWithInvBasisMtx(model, basis, invBasis, pass, view) (sub_82225218): the model drawn into a pass. Natively the
// gl model module's draw, a render::DrawModel record (docs/native_renderer.md 3.5 and 3.14).
void glModelDrawWithInvBasisMtx(model::modelInst_s* model, const ml::mlMtx44* basis, const ml::mlMtx44* invBasis, uint32_t pass, const scene::sceneObjDrawView_s* view);

// glModel_Serialise(stream, model) (sub_822265B8).
int32_t glModel_Serialise(serialise::serialiseStream_s* stream, model::modelInst_s* model);

// A model's asset id (+0), model asset (+8), poses (an 8 byte entry per pose buffer from +16: its standard pose, then its
// override at +4), solid colour switch (+192), solid colour (+196, RGBA with red in the high byte), opaque dithering
// (+320), switch states (+212, two bits a switch), scene light ids (+260), their count (+292), whether it uses them
// (+296) and its scenegraph instance (+324). Read and written inline.
const uint8_t* glModelGetAid(const model::modelInst_s* model);
const db::dbModel_s* glModelGetDbModel(const model::modelInst_s* model);
anim::animPose_s* glModelGetPoseStandard(model::modelInst_s* model, uint32_t buffer);
anim::animPose_s* glModelGetPoseOverride(model::modelInst_s* model, uint32_t buffer);
uint32_t* glModelGetSolidColourEnabled(model::modelInst_s* model);
uint32_t* glModelGetSolidColour(model::modelInst_s* model);
uint32_t* glModelGetUseOpaqueDithering(model::modelInst_s* model);
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);
const int32_t* glModelGetLightIds(const model::modelInst_s* model);
int32_t glModelGetLightCount(const model::modelInst_s* model);
uint32_t glModelGetLightsUsed(const model::modelInst_s* model);
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::support {

// supportBlendShapeIndividualMapping_s: one base blend shape and the weights of each LOD's copy of it, which follow it
// (40 bytes; names proposed).
inline constexpr uint32_t kBlendShapeLodLevels = 8;

struct supportBlendShapeIndividualMapping_s {
  Ptr<const char> name;                          // the base shape's name (the model's own string)
  int32_t baseWeightIndex;                        // the scenegraph instance weight copied
  int32_t lodWeightIndex[kBlendShapeLodLevels];  // the weights it is copied to, -1 for none
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportBlendShapeIndividualMapping_s) == 40);
#endif

}  // namespace detip::native::support

namespace detip::native::app {

// Me_24.ticks (0x82C34528): the game's tick count. Read inline.
uint32_t appGetTickCount();

}  // namespace detip::native::app

namespace detip::native::d3dx {

// D3DXMatrixScaling(out, x, y, z) (sub_827118F8, render_D3DXMatrixScaling).
ml::mlMtx44* D3DXMatrixScaling(ml::mlMtx44* out, float x, float y, float z);

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either.
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

// D3DXMatrixInverse(out, determinant, m) (sub_82711658, render_mlMtxInverse).
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::ml {

// mlInfSprSortConstraints(system) (sub_822436B0): the constraints sorted once and the system marked sorted.
void mlInfSprSortConstraints(mlInfSprSystem_s* system);

// mlInfSprSystem_Serialise(stream, system) (sub_82244108).
int32_t mlInfSprSystem_Serialise(serialise::serialiseStream_s* stream, mlInfSprSystem_s* system);

}  // namespace detip::native::ml
// [end part model]

// [part volume]
namespace detip::native::astar {

struct aStarData_s;      // an A* graph (game/astar)
struct aStarNodeList_s;  // the nodes an object occupies

}  // namespace detip::native::astar

namespace detip::native::hit {

struct HitResult_s;  // game/hit/hit_types.h

}  // namespace detip::native::hit

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::db {

// A model asset's hit units, laid out in game/db/db_types.h (which avatar's files that read them include, as the
// vertex path files do for the vertex path record).
struct dbTriHit_s;
struct dbTriHitUnit_s;

// A model asset's units the avatar reads (its hit units, extent, joint map and volume list) are native in
// game/db/db.h (dbModelGetTriHits, dbModelGetExtent, dbModelGetJointTable, dbModelGetVolumeList).

// A volume record placed in the world (meSphereTransform, dbVolumeCylinderTransformToVerticalPrimCylinder,
// dbVolumeSphereTransformToPrimSphere) is native in game/db/db.h on db::dbModelVolume_s, the record avatarVolumeUnit_s
// names; game/avatar/avatar_volume_support.h calls them with an avatar volume unit.

// dbTriHitTestMovingPoint(hits, mtx, invMtx, joints, jointHits, start, end, mask, flags, unused, result) (sub_821FEF48)
// and dbTriHitTestMovingSphere(hits, mtx, invMtx, joints, jointHits, start, end, radius, mask, flags, unused, result)
// (sub_821FF0A0): the segment or the moving sphere against the hit units, end cut short at a hit; nonzero with result
// on a hit. (As game/db/db.h has them.)
int32_t dbTriHitTestMovingPoint(const dbTriHit_s* hits, const ml::mlMtx44* mtx, const ml::mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* jointHits, const ml::mlVec* start, ml::mlVec* end, uint32_t mask, uint32_t flags, uint32_t unused, hit::HitResult_s* result);
int32_t dbTriHitTestMovingSphere(const dbTriHit_s* hits, const ml::mlMtx44* mtx, const ml::mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* jointHits, const ml::mlVec* start, ml::mlVec* end, float radius, uint32_t mask, uint32_t flags, uint32_t unused, hit::HitResult_s* result);

// The static sphere test of a hit unit type (the word at +12 of its 24 byte row of the hit function table at
// 0x82109688): (unit, mtx, invMtx, pose, jointHits, positions, centre, radius, mask, ignoreMask, results), nonzero on a
// hit; null when the type has none. Natively the table is the db module's.
using dbTriHitStaticSphereFunc = int32_t (*)(const dbTriHitUnit_s* unit, const ml::mlMtx44* mtx, const ml::mlMtx44* invMtx, const anim::animPose_s* pose, const void* jointHits, const void* positions, const ml::mlVec* centre, float radius, uint32_t mask, uint32_t ignoreMask, Ptr<ds::dsList_s>* results);
dbTriHitStaticSphereFunc dbTriHitGetStaticSphereTest(uint32_t type);

}  // namespace detip::native::db

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set.
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// The surfaces a model's switch has on: the word at +32 + index * 4 of the glModel_s (index -1 reads +28, as the
// original does for a volume of any switch). Read inline.
uint32_t glModelGetSwitchSurfaces(const model::modelInst_s* model, int32_t index);

// What the triangle hit units read of a model per joint (+228 of the glModel_s). Read inline.
const void* glModelGetJointHits(const model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply): a times b; out may be either.
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);

}  // namespace detip::native::d3dx

namespace detip::native::ml {

// mlIntersectMovingSphereWithSphere(centre1, radius1, path1, centre2, radius2, time) (sub_82245470),
// mlIntersectMovingPointWithStaticSphereTime(from, dir, centre, radius, time) (sub_822454E0) and
// mlIntersectMovingSphereWithBox(from, path, radius, boxCentre, boxAxes, boxExtents, time) (sub_82245948): the swept
// tests at full scale; nonzero on a hit at a time of 0 or more, written to time.
int32_t mlIntersectMovingSphereWithSphere(const mlVec* centre1, float radius1, const mlVec* path1, const mlVec* centre2, float radius2, float* time);
int32_t mlIntersectMovingPointWithStaticSphereTime(const mlVec* from, const mlVec* dir, const mlVec* centre, float radius, float* time);
int32_t mlIntersectMovingSphereWithBox(const mlVec* sphereFrom, const mlVec* spherePath, float sphereRadius, const mlVec* boxCentre, const float* boxAxes, const mlVec* boxExtents, float* time);

// intrStaticSphereOBB(centre, radius, boxCentre, boxExtents, boxAxes) (sub_829370F0): whether the sphere touches the
// oriented box.
int32_t intrStaticSphereOBB(const mlVec* centre, float radius, const mlVec* boxCentre, const mlVec* boxExtents, const float* boxAxes);

}  // namespace detip::native::ml

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session.
uint32_t liveSessionInstIsClient(uint32_t session);

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
int32_t liveMsgsOutboxCanSendThisFrame();
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);
int32_t liveSessionGroupUserIsSet(uint32_t sessionKey, uint32_t userKey);
uint32_t liveSessionInstIsClient(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_8224F6E8): -1 (as a byte) when the id was made on this box.
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::scene {

struct sceneObjDeflectWorkspace_s;  // what the scene's deflect pass tests an avatar with

// The path object workspace (scenePathObjectSystem_s), scenePathObject_s and scenePathObjectCallback are the scene's
// (game/scene/scene_region_types.h).

// scenePathObject_s.flags.
inline constexpr uint32_t kPathObjectFlagSolid = 0x1;
inline constexpr uint32_t kPathObjectFlagDisabled = 0x8;
inline constexpr uint32_t kPathObjectFlagRemoveOnly = 0x20;
inline constexpr uint32_t kPathObjectFlagKeepPrevious = 0x40;

// scenePathObjectInsert(pathObjects, avatar, flags, flightModel, surfacesAffectedBy, occupancyModel, volumeMask,
// representation, position, radius, height, pathingRadius, onUnregister, onRegister) (sub_822684C0): a new path object
// filled and placed at position.
scenePathObject_s* scenePathObjectInsert(scenePathObjectSystem_s* pathObjects, avatar::avatarInst_s* avatar, uint32_t flags, uint32_t flightModel, uint32_t surfacesAffectedBy, uint32_t occupancyModel, uint32_t volumeMask, uint32_t representation, const ml::mlVec* position, float radius, float height, float pathingRadius, scenePathObjectCallback onUnregister, scenePathObjectCallback onRegister);

// scenePathObject_Serialise(stream, pathObject) (sub_82268AF8).
int32_t scenePathObject_Serialise(serialise::serialiseStream_s* stream, scenePathObject_s* pathObject);

// sceneAStarListUpdateFromCylinder(aStar, nodeList, representation, position, radius, markAllAsOccupied)
// (sub_8225A7E8), sceneAStarListUpdateFromAvatarVolumeList(aStar, avatar, nodeList, representation, basis, pose, centre,
// radius, firstUnit, surfaceMask) (sub_8225A8F8; the beta's last three arguments are fixed in retail at 0, 0xFFFF and
// 0, so they are left out) and sceneAStarListRelease(nodeList, representation) (sub_8225AA58): an object's nodes in
// the scene's A* made from a cylinder or the avatar's volumes, or let go.
void sceneAStarListUpdateFromCylinder(sceneAStar_s* aStar, Ptr<astar::aStarNodeList_s>* nodeList, int32_t representation, const ml::mlVec* position, float radius, uint32_t markAllAsOccupied);
void sceneAStarListUpdateFromAvatarVolumeList(sceneAStar_s* aStar, const avatar::avatarInst_s* avatar, Ptr<astar::aStarNodeList_s>* nodeList, int32_t representation, const ml::mlMtx44* basis, const anim::animPose_s* pose, const ml::mlVec* centre, float radius, const db::dbModelVolume_s* firstUnit, uint32_t surfaceMask);
void sceneAStarListRelease(Ptr<astar::aStarNodeList_s>* nodeList, int32_t representation);

// The graph of the scene's A* (its +0), null when there is none. Read inline.
astar::aStarData_s* sceneAStarGetData(const sceneAStar_s* aStar);

// _scenePartitionCubeUpdateOccupancy(partition, inst) (sub_822673C0): the partition's cubes told where the entry is.
void _scenePartitionCubeUpdateOccupancy(scenePartitionCube_s* partition, scenePartitionInst_s* inst);

// scenePartitionInst_Serialise(stream, inst) (sub_82268168).
int32_t scenePartitionInst_Serialise(serialise::serialiseStream_s* stream, scenePartitionInst_s* inst);

// sceneObjDeflectCylindersApart(a, b) (sub_82263F38): nonzero when the two cylinders cannot touch.
int32_t sceneObjDeflectCylindersApart(const prim::PrimCylinder_s* a, const prim::PrimCylinder_s* b);

// sceneObjDeflectPoleCullTest(workspace, pole, cylinder, push, delta) (sub_82263FD0) and
// sceneObjDeflectPoleBoxTest(workspace, box, cylinder, cylinderBase, push, delta) (sub_822640F8): nonzero with the push
// out of a pole or a box in delta.
int32_t sceneObjDeflectPoleCullTest(sceneObjDeflectWorkspace_s* workspace, const avatar::avatarVolumePole_s* pole, const prim::PrimCylinder_s* cylinder, const ml::mlVec* push, ml::mlVec* delta);
int32_t sceneObjDeflectPoleBoxTest(sceneObjDeflectWorkspace_s* workspace, const avatar::avatarVolumeBox_s* box, const prim::PrimCylinder_s* cylinder, const ml::mlVec* cylinderBase, const ml::mlVec* push, ml::mlVec* delta);

// The normal of a deflect workspace's current hit: the vector at +40 + 12 * the word at +4. Read inline.
const ml::mlVec* sceneObjDeflectWorkspaceGetNormal(const sceneObjDeflectWorkspace_s* workspace);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's tick counter at +3128. Read inline.
uint32_t appSceneGetTick(const app::appScene_s* scene);

// The tick counter (+3128) of the scene at +28 of the scene's pinata workspace (+18944). Read inline.
uint32_t appSceneGetPinataSceneTick(const app::appScene_s* scene);

// The scene's A* at +212, its partition at +2648 and its path objects at +2772.
scene::sceneAStar_s* appSceneGetAStar(appScene_s* scene);
scene::scenePartitionCube_s* appSceneGetPartitionCube(appScene_s* scene);
scene::scenePathObjectSystem_s* appSceneGetPathObjects(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// The word at +28 of an avatar's team data (+120): 6 while a pinata sleeps. Read inline.
int32_t avatarTeamDataGetState(const void* teamData);

// A byte of the block at +2416 of a pinata avatar (its body; the deflect test reads +1092 and +1096 whatever the
// avatar is). Read inline.
uint8_t avatarInstGetBodyByte(const avatarInst_s* avatar, uint32_t offset);

// An actor's current strategy id (its strategy, +0x968, its strategyId, +0x74; 1222 for a catcher that lets toys
// through). Read inline; natively in avatar_inst_fields.cpp.
int32_t avatarInstGetStrategyId(const avatarInst_s* avatar);

}  // namespace detip::native::avatar
// [end part volume]

// [part netsync]
namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

// diggablesurfaceNetPack(surface, buffer, bit, piece, sizeOnly, scratch) (sub_82302558): one piece of the surface
// packed at *bit (only its size counted when sizeOnly is set), *bit moved past it; scratch is 4192 bytes.
void diggablesurfaceNetPack(diggablesurfaceInst_s* surface, uint8_t* buffer, uint32_t* bit, uint32_t piece, uint32_t sizeOnly, uint8_t* scratch);

}  // namespace detip::native::diggablesurface

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

// The game's network bit packing (stage 1 game/ml/ml_net and game/net) and the Xbox Live sessions and messages it
// rides on. Local only for now: no sessions, nothing sent or received.

// netPackInstCompressTo(pack, buffer, data, index, extraOffset) (sub_8224E998) and netPackInstCompressFrom
// (sub_8224EAE0): entry index of the pack written from, or read into, the 4 byte value at data, at the entry's bit
// offset plus extraOffset.
void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset);
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset);

// meNetPackSetValues(entry) (sub_8224EC30) and meNetPackRecalculateBitOffsets(pack) (sub_8224ECC0).
void meNetPackSetValues(netPackEntry_s* entry);
void meNetPackRecalculateBitOffsets(netPackInst_s* pack);

// The pack instances of other modules the avatar packs with. Read inline: the create message's scene type (0x83D3CC08
// + 80), the one flag pack of the diggable surface message (0x83DBE370 + 80; the create's "position in full" flag uses
// it too), that message's piece count (0x83DBE370 + 496) and the bit its pieces start at (the word at 0x83DBE370 +
// 504), the rotation and yaw of the maths library's net code (0x83D3CAB4, + 16) and its position entries, stored x, z,
// y (0x82C4DC50 + 1872).
netPackInst_s* netPackGetCreateScenePack();
netPackInst_s* netPackGetFlagPack();
netPackInst_s* netPackGetPieceCountPack();
uint32_t netPackGetFirstPieceBit();
netPackInst_s* mlNetRotGetPack();
netPackInst_s* mlNetRotGetYawPack();
netPackInst_s* mlNetPosGetPack();

// The entry tables of the avatar's own pack instances, constant data of the original: the net sync scenes' pack
// (0x82BC0D7C), the data table (0x82BF5744: the version 2 create's entry, the version 1 create's three, the destroy's
// at +4) and the update's still flag (0x82BF5608), position (0x82BF5674), three positions (0x82BF56A8) and yaw
// (0x82BF5640).
enum class netPackAvatarEntries : uint32_t {
  kNetSyncScenes,
  kDataTable,
  kUpdateStill,
  kUpdatePosition,
  kUpdatePositions,
  kUpdateYaw,
};

netPackEntry_s* netPackGetAvatarEntries(netPackAvatarEntries table);

struct liveSessionInst_s;     // a live session
struct liveSessionMember_s;   // a session's member table
struct liveSessionUser_s;     // a session user
struct liveMsg_s;             // a received live message
struct liveMsgAddress_s;      // where a live message came from

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own), the
// current group's (101) at +28. Read inline.
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's state at +12 (0 idle), its word at +484 (set on the box that hosts it), its own member at +508 and its
// member table at +176 (68 bytes a member, the member's user at +4). Read inline.
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);
uint8_t liveSessionInstGetOwnMember(const liveSessionInst_s* session);
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);

// A session user's flags at +12 (bit 0 connected) and its in session word of a key (the word (key + 14024) * 4 into
// the user, which liveSessionUserIsInSession reads). Read and written inline.
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);
uint32_t* liveSessionUserGetInSession(liveSessionUser_s* user, uint32_t key);

// The box's live user group (the word at 0x82C4AC74, -1 for none) and liveUserGroupGetSessionKey(user, key)
// (sub_8223EA30): its member in the key's session.
int32_t liveUserGroupGetDefault();

// The live module's net workspace (0x83D3C8A0): whether the session has started (+72) and the word at +80 that runs
// the join tick whatever the session. Read inline.
int32_t liveNetGetStarted();
int32_t liveNetGetForceJoinTick();

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40): a live message's data buffer, its 1264 bytes zeroed first when
// clear is 1. meLiveMsgsInstReleaseDataBuffer(buffer), inlined: the outbox buffer's use count lowered (the word at
// +1264 of the 1268 byte buffers listed at 0x83D3C88C).
using live::meLiveMsgsInstReleaseDataBuffer;

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) and liveMsgsOutboxSendEx(a, key, b,
// msgId, properties, data, extra, extraBits, address, c, d, e, f) (sub_822308F0, sub_82230E28) under the platform's
// names, for the modules that send and receive with its message types (native in game/live/live_access_msgs.cpp).
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t key, uint32_t b, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

}  // namespace detip::native::platform::online

namespace detip::native::live {

struct liveNetworkAddress_s;  // a box's address
struct liveMsgsStorage_s;     // an outbox storage
struct liveFriendsListInst_s;  // a live friends list (live_types.h, also named liveFriendsList_s)

// Native in game/live (as in live.h): liveMsgsInstUnpackUsingStaticBufferForEx(src, data, extra, extraBitsPtr,
// bitOffset) (sub_822308F0), a received message's data and extra bits unpacked; liveMsgsOutboxSendEx(storagePtr, from,
// channel, msgId, properties, data, extra, extraBits, address, a, lock, terminate, d) (sub_82230E28), a message sent on
// a session; liveMsgsSizeInBits(msgId), the data bits of a message id (the original calls the live messages
// workspace's getSizeInBitsFromIdFn, 0x82C495E8 + 4, for the game's ids); and liveFriendsListRelease(list)
// (sub_8222CEE8).
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset);
uint32_t liveMsgsOutboxSendEx(Ptr<liveMsgsStorage_s>* storagePtr, uint32_t from, uint32_t channel, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveNetworkAddress_s* address, uint32_t a, int32_t lock, int32_t terminate, uint32_t d);
uint32_t liveMsgsSizeInBits(uint32_t msgId);
void liveFriendsListRelease(liveFriendsListInst_s* list);

}  // namespace detip::native::live

namespace detip::native::avatar::netsync {

struct avatarNetSyncScene_s;  // a box joining the session (avatar_netsync/avatar_netsync_support.h)

}  // namespace detip::native::avatar::netsync

namespace detip::native::game {

// gameLiveSessionPropertiesJoinTick(join, secs) (sub_824D2118; native in game/game_live, whose join record is the net sync
// scene): nonzero once a net sync scene's join step is done. (As in game_live.h.)
int32_t gameLiveSessionPropertiesJoinTick(avatar::netsync::avatarNetSyncScene_s* join, float secs);

}  // namespace detip::native::game

namespace detip::native::app {

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type at +16. Read inline. (Also in obj_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The scene a scene slot in the state holds (the same five units, their type read as a state), null when none is; the
// active scene is in state 1. Inlined by the original. (Also in pinatajuice_pending.h.)
appScene_s* appSceneGetSceneInState(int32_t state);

}  // namespace detip::native::app

namespace detip::native::gl {

// glTickerWorkspace_s.secs (the float at 0x83D30254): the frame's length in seconds. Read inline. (Also in
// obj_pending.h.)
float glTickerGetSecs();

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. The attach
// inlines it (stage 1 ActiveModelPose).
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::db {

// dbLocatorGetMtx(locator, basis, pose, mtx) (sub_821FB170) and dbLocatorGetPosition(locator, basis, pose, pos)
// (sub_821FB040): a locator's matrix and position on a posed model placed by basis.
void dbLocatorGetMtx(const dbLocatorUnit_s* locator, const ml::mlMtx44* basis, const anim::animPose_s* pose, ml::mlMtx44* mtx);
void dbLocatorGetPosition(const dbLocatorUnit_s* locator, const ml::mlMtx44* basis, const anim::animPose_s* pose, ml::mlVec* pos);

}  // namespace detip::native::db

namespace detip::native::d3dx {

// D3DXMatrixMultiply(out, a, b) (sub_827113F0, render_D3DXMatrixMultiply) and D3DXMatrixInverse(out, determinant, m)
// (sub_82711658, render_mlMtxInverse). (Also in cam_pending.h.)
ml::mlMtx44* D3DXMatrixMultiply(ml::mlMtx44* out, const ml::mlMtx44* a, const ml::mlMtx44* b);
ml::mlMtx44* D3DXMatrixInverse(ml::mlMtx44* out, float* determinant, const ml::mlMtx44* m);

}  // namespace detip::native::d3dx

namespace detip::native::ml {

// mlMtxStackTranslate(x, y, z) (sub_82246C08): the top matrix of the calling thread's stack translated.
void mlMtxStackTranslate(float x, float y, float z);

}  // namespace detip::native::ml

namespace detip::native::scene {

struct sceneObjWorkspace_s;
using sceneTickTree_s = sceneObjWorkspace_s;  // the scene's tick tree avatars are inserted in

// The scene's tick tree (+1568), its object node list (the first node at +240, each 112 bytes into its object), its
// avatar list (the first node at +1572, each an avatar's avatarListNode) and its diggable surface avatar (the word at
// +1644 points 2400 bytes into it; null when the word is 0). Read inline.
sceneTickTree_s* sceneMainGetTickTree(app::appScene_s* scene);
ds::dsLinkedListNode_s* sceneMainGetObjNodes(const app::appScene_s* scene);
obj::objInst_s* sceneObjFromNode(ds::dsLinkedListNode_s* node);
ds::dsLinkedListNode_s* sceneMainGetAvatarNodes(const app::appScene_s* scene);
avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene);

// sceneObjTickTreeInsertAvatarAsChild(tree, avatar, parent) (sub_82267190): avatar hung under parent in the tick tree.
void sceneObjTickTreeInsertAvatarAsChild(sceneTickTree_s* tree, avatar::avatarInst_s* avatar, avatar::avatarInst_s* parent);

// meRecursiveRemove(child, avatar) (sub_8225D9A8) and meRemoveInst(avatar) (sub_8225D8D0): an avatar's children (its
// first child's tick tree node passed as the original passes it) and the avatar taken out of the scene.
void meRecursiveRemove(ds::dsTreeNode_s* child, avatar::avatarInst_s* avatar);
void meRemoveInst(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none.
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameLiveMainWithdraw(value) (sub_824CE320): native in game/game_live (game_live.h, which this header cannot include
// beside its own live records).
void gameLiveMainWithdraw(uint32_t value);

}  // namespace detip::native::game

namespace detip::native::support {

// supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8) and supportAvatarFxExplode(avatar) (sub_82289488).
int32_t supportPinataAnimalGetBaseTag(int32_t tag);
avatar::avatarInst_s* supportAvatarFxExplode(avatar::avatarInst_s* avatar);

}  // namespace detip::native::support

namespace detip::native::player {

struct playerInst_s;  // a player

// playerInstGetFromKey(key) (sub_8223C0F8), and the player's key, its first byte. Read inline.
playerInst_s* playerInstGetFromKey(uint32_t key);
uint8_t playerInstGetKey(const playerInst_s* player);

// playerNetSyncStartupGetPackets(player, perPacket, total, packets) (sub_825305B0),
// playerNetSyncStartupSendAwards(key, address, packet) (sub_82530460) and playerNetSyncSendOpenPartyMap(player,
// address, joining) (sub_82531268), as game/player/player.h has them (the address a live message address).
void playerNetSyncStartupGetPackets(playerInst_s* player, uint32_t* perPacket, uint32_t* total, uint32_t* packets);
uint32_t playerNetSyncStartupSendAwards(uint32_t key, void* address, uint32_t packet);
void playerNetSyncSendOpenPartyMap(const playerInst_s* player, void* address, uint32_t joining);

}  // namespace detip::native::player

namespace detip::native::ui {

// uiGameShopUnlockablesNetSyncSendUnlockedItems(player, address) (sub_825B29E0).
void uiGameShopUnlockablesNetSyncSendUnlockedItems(player::playerInst_s* player, const platform::online::liveMsgAddress_s* address);

}  // namespace detip::native::ui

namespace detip::native::garden {

struct gardenMain_s;         // a garden's main workspace
struct gardenHiddenItemsWorkspace_s;  // the garden's hidden items
using gardenHiddenItems_s = gardenHiddenItemsWorkspace_s;

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// gardenHiddenItemsNetSyncSendBatchOfItems(address, items, a) (sub_824DF0F8).
void gardenHiddenItemsNetSyncSendBatchOfItems(const platform::online::liveMsgAddress_s* address, gardenHiddenItems_s* items, uint32_t a);

// The garden's fields the join messages read inline: its scene (+0), hidden items (+2280), time in seconds (the float at
// +4 of the block whose address is at +19204) and the list of avatars sent to joining boxes (the dsList2_s whose address
// is at +29016, null for none).
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);
gardenHiddenItems_s* gardenMainGetHiddenItems(gardenMain_s* garden);
float gardenMainGetTimeSecs(const gardenMain_s* garden);
ds::dsList2_s* gardenMainGetJoinAvatars(const gardenMain_s* garden);

// The garden's 12 bytes of settings (0x83DC1F70). Read inline.
const uint8_t* gardenMainGetSettings();

}  // namespace detip::native::garden

namespace detip::native::avatar {

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (Also in bif_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

// The avatar's resident flag: the byte at +1120 of the block whose address is at +2416, null when it has none. Read
// inline. (Also in obj_pending.h.)
const uint8_t* avatarInstGetResidentFlag(const avatarInst_s* avatar);

}  // namespace detip::native::avatar
// [end part netsync]

// [part emitter]
namespace detip::native::fx {

struct fxNextGenSceneWorkspace_s;  // the scene's particle emitters (game/fx)

}  // namespace detip::native::fx

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;      // a locked object hit workspace
struct sceneObjHitWorkspaceMain_s;  // a scene's object hits (+1816 of the scene)

}  // namespace detip::native::scene

namespace detip::native::thread {

struct threadSpinLockNested_s;  // a spin lock the owning thread may take again

// threadSpinLockNestedLock(lock) (sub_8228D8C0).
void threadSpinLockNestedLock(threadSpinLockNested_s* lock);

// threadSpinLockNestedUnlock(lock) (sub_8220AEA0): one level less, freed at the last. Inlined by the original.
void threadSpinLockNestedUnlock(threadSpinLockNested_s* lock);

}  // namespace detip::native::thread

namespace detip::native::app {

// The scene's particle emitters at +3072 (768 words in). Read inline.
fx::fxNextGenSceneWorkspace_s* appSceneGetFxNextGen(appScene_s* scene);

// The scene's sound units at +3504. Read inline.
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

// The scene's object hits at +1816.
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);

// The scene's pinata workspace at +18944.
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

// The scene's tick counter at +3128. Read inline.
uint32_t appSceneGetTick(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::scene {

// The pinata workspace's target groups (+2004).
scenePinataTargetGroup_s* scenePinataGetTargetGroups(scenePinata_s* pinata);

// sceneObjHitLock(hits) (sub_82265D30): a hit workspace of the scene's object hits, locked.
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* hits);

// sceneObjHitUnlock(hits), inlined: the workspace's result list emptied (+268: its +8 cleared, its +12 its +4) and its
// owner's lock word for its slot (+0, +264, the owner's +664 words) cleared.
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

// sceneObjHitTestMovingPoint(hits, from, to, mask, ignoreMask) (sub_82265ED0): the point moved from from to to,
// stopped at the first surface of mask; to is left where it stopped.
int32_t sceneObjHitTestMovingPoint(sceneObjHitWorkspace_s* hits, const ml::mlVec* wpFrom, ml::mlVec* wpTo, uint32_t mask, uint32_t ignoreMask);

}  // namespace detip::native::scene

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name.
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::pad {

// padHardwareRumbleExecAsset(aid, pos, scale, joint, local, scene) (sub_82252CD8): a rumble asset played (the pad module
// reaches the pads through platform::input).
void padHardwareRumbleExecAsset(const uint8_t* aid, const ml::mlVec* pos, float scale, int32_t joint, uint32_t local, app::appScene_s* scene);

}  // namespace detip::native::pad

namespace detip::native::support {

// meSetupRunTimeForAvatar(avatar, aid, runTime) (sub_822896D0): an effect asset started for the avatar; its handle.
int32_t meSetupRunTimeForAvatar(avatar::avatarInst_s* avatar, const uint8_t* aid, avatar::dbOpCodeRunTime_s* runTime);

// supportPinataTargetUpdateGroup(targets, handleField, force) (sub_82547DF8): the target group of the object whose target
// handle field is given brought up to date.
void supportPinataTargetUpdateGroup(scene::scenePinataTargetGroup_s* targets, void* handleField, uint32_t force);

}  // namespace detip::native::support

namespace detip::native::db {

struct dbModelVolume_s;  // a volume record of a model (game/db/db_types.h)

// dbLocatorGetNextUnitWithId(locators, unit, id) (sub_821FAFD8): *unit moved to the next locator unit with the id
// (from the first when null), nonzero when there is one.
int32_t dbLocatorGetNextUnitWithId(const dbLocator_s* locators, Ptr<const dbLocatorUnit_s>* unit, uint32_t id);

// dbLocatorGetPosition(unit, mtx, pose, position) (sub_821FB040): a locator placed on a posed model.
void dbLocatorGetPosition(const dbLocatorUnit_s* unit, const ml::mlMtx44* mtx, const anim::animPose_s* pose, ml::mlVec* position);

// A model asset's joint remap table (the bytes at +32 of its data at +16; null for none). Read inline.
const uint8_t* dbModelGetJointRemap(const dbModel_s* model);

}  // namespace detip::native::db

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set.
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelGetDbVertexPath(model) (sub_822258E8): the vertex path asset of the model, null for none.
const db::dbVertexPath_s* glModelGetDbVertexPath(model::modelInst_s* model);

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match.
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session.
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user,
// else 0 (the callers test the low byte).
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::actor {

struct actorBodyInst_s;  // an actor's body (game/actor)
struct actorMindInst_s;  // an actor's mind (game/actor)

// An actor's body (+2416 of the actor). Read inline. (Native in actor.h.)
actorBodyInst_s* actorInstGetBody(const avatar::avatarInst_s* actor);

// The body's vertex path state: its visits (a dsList2_s of avatarVertexPathVisit_s at +2332, the last one current),
// the data node it came from (+2240, -1 for none) and the occupant ahead of it (+2280). Read and written inline.
ds::dsList2_s* actorBodyGetVertexPathVisits(actorBodyInst_s* body);
int32_t actorBodyGetVertexPathPreviousNode(const actorBodyInst_s* body);
avatar::avatarInst_s* actorBodyGetInFront(const actorBodyInst_s* body);
void actorBodySetInFront(actorBodyInst_s* body, avatar::avatarInst_s* inFront);

}  // namespace detip::native::actor

namespace detip::native::entity {

// entityStrategyPinataAnimalGetSubState(actor): the sub state of an animal's strategy (actor +2408, its +4904), which
// the vertex path branches read inline. (Native in entity_strategy_decl_animal.h.)
int32_t entityStrategyPinataAnimalGetSubState(const avatar::avatarInst_s* actor);

}  // namespace detip::native::entity

namespace detip::native::avatar {

// A pinata avatar's target handle field (+2400, past avatarInst_s), which its target group keeps. Read inline.
void* avatarInstGetPinataTargetHandle(avatarInst_s* avatar);

}  // namespace detip::native::avatar
// [end part emitter]

// [part inst]
namespace detip::native::scene {

struct sceneObjWorkspace_s;            // the scene's object lists (game/scene/scene_obj_types.h)
struct sceneLightWorkspace_s;          // the scene's lighting (game/scene/scene_control_types.h)
struct scenePartitionCubeWorkspace_s;  // the scene's cube partition (game/scene/scene_partition_types.h)
struct scenePathObject_s;              // laid out in the volume part above

// sceneAvatarRemoveInstX(avatar) (sub_8225D888): the avatar taken out of its scene. (As in bif_pending.h; native in
// game/scene/scene_obj.h, which cannot be included beside this header yet.)
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

// scenePathObjectFree(pathObject) (scenePathObjectFree_822685F0): a path object let go.
void scenePathObjectFree(scenePathObject_s* pathObject);

// The pinata workspace's 24 bytes at +2492 (the scene module's scenePinataRenderJobs_s), which an avatar takes as its
// anim manager, and its load balance key counter (the byte at +14, flags[6] there). Read inline.
avatar::avatarAnimManagerWorkspace_s* scenePinataGetAnimManager(scenePinata_s* pinata);
uint8_t* scenePinataGetLoadBalanceKey(scenePinata_s* pinata);

// _sceneControlNetSyncUpdateGetParamsSize(params) (_sceneControlNetSyncUpdateGetParamsSize_8225DC20): 12, the bytes of
// a scene control's update params. The avatar class shares it.
uint32_t _sceneControlNetSyncUpdateGetParamsSize(const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::scene

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (As in obj_pending.h.)
appScene_s* appSceneGetActiveScene();

// The scene's object lists (+1568), lighting (+488), cube partition (+2648), handle page list (+3784), pose buffer in
// use (+196) and pinata workspace (+18944, as the emitter part reads it). Read inline.
scene::sceneObjWorkspace_s* appSceneGetObj(appScene_s* scene);
scene::sceneLightWorkspace_s* appSceneGetLight(appScene_s* scene);
scene::scenePartitionCubeWorkspace_s* appSceneGetPartitionCubeWorkspace(appScene_s* scene);
ds::dsHandleWorkspace_s* appSceneGetHandles(appScene_s* scene);
uint32_t appSceneGetPoseIndex(const appScene_s* scene);
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

// The skeleton pool (+3452), as the anim part reads it.
ds::dsPageList_s* appSceneGetSkeletonManager(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::ml {

// mlNetVecIsNear(a, b, scene) (mlNetVecIsNear_822481E0): nonzero when the two positions pack to the same net sync
// position in the scene.
int32_t mlNetVecIsNear(const mlVec* a, const mlVec* b, const app::appScene_s* scene);

}  // namespace detip::native::ml

namespace detip::native::support {

// supportBlendShapeSetBaseLODMapping(avatar, mapping) (supportBlendShapeSetBaseLODMapping_8228AA08): the avatar's
// model's base blend shapes mapped to its LODs.
void supportBlendShapeSetBaseLODMapping(avatar::avatarInst_s* avatar, supportBlendShapeBaseLODMapping_s* mapping);

// supportAvatarHideRemoveFromVisibleLists(avatar) (supportAvatarHideRemoveFromVisibleLists_82289650): the avatar taken
// off the draw lists and the look ats while hidden.
int32_t supportAvatarHideRemoveFromVisibleLists(avatar::avatarInst_s* avatar);

}  // namespace detip::native::support

namespace detip::native::rendermanager {

// rendermanagerSystemPinataPurgeJobsOnAvatarRemoval(scene, avatar)
// (rendermanagerSystemPinataPurgeJobsOnAvatarRemoval_82534518): the render manager's jobs on the avatar dropped.
void rendermanagerSystemPinataPurgeJobsOnAvatarRemoval(app::appScene_s* scene, avatar::avatarInst_s* avatar);

}  // namespace detip::native::rendermanager

namespace detip::native::gl {

// glModelInsertPointLightsIntoScene(model, scene) (glModelInsertPointLightsIntoScene_82225CA0): the model's point
// lights added to the scene.
void glModelInsertPointLightsIntoScene(model::modelInst_s* model, app::appScene_s* scene);

// glModel_s field read and written inline: the word at +296 set while its point lights are in the scene.
uint32_t* glModelGetLightsInScene(model::modelInst_s* model);

// As the anim and model parts read them: the pose dirty word (+732) and the standard pose of a buffer (+16 + 8 times
// the buffer), the model's point light ids (+260) and count (+292).
uint32_t* glModelGetDoubleBufferedPoseDirty(model::modelInst_s* model);
anim::animPose_s* glModelGetPoseStandard(model::modelInst_s* model, uint32_t buffer);
const int32_t* glModelGetLightIds(const model::modelInst_s* model);
int32_t glModelGetLightCount(const model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::anim {

// animMixer_Serialise(stream, mixer) (animMixer_Serialise_821C1290): the avatar's mixer, made on a read when the save
// has one.
int32_t animMixer_Serialise(serialise::serialiseStream_s* stream, Ptr<animMixer_s>* mixer);

}  // namespace detip::native::anim

namespace detip::native::entity {

// _entityAvatarPinataSpadeNetSyncGetUpdateDataSize(params) (_entityAvatarPinataSpadeNetSyncGetUpdateDataSize_8236D498):
// 16. The avatar class shares it for its destroy params.
uint32_t _entityAvatarPinataSpadeNetSyncGetUpdateDataSize(const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::entity

namespace detip::native::avatar {

// The word at +796 of the avatar's team data (a pinata's juice), cleared once the avatar's bundle aid is known.
// Written inline.
uint32_t* avatarTeamDataGetBundleKnown(void* teamData);

}  // namespace detip::native::avatar

// [end part inst]
