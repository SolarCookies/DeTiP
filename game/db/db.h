#pragma once

// db, native (stage 2): the asset database's functions on the native structures of db_types.h: models and their
// units, textures and their frames, locators, cameras, the hit tests of a model's triangles and volumes, and the
// smaller asset kinds. The asset type callbacks (model, anim, cutscene, callout) are installed in the asset module's
// Types table (asset::assetTypeGet) by dbModelInit and the modules that own the other types.

#include <cstddef>
#include <cstdint>

#include "game/anim/anim_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/hit/hit_types.h"
#include "game/prim/prim_types.h"
#include "render/render_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
struct dbOpCodeRunTime_s;
}  // namespace detip::native::avatar

namespace detip::native::gpu {
struct D3DDevice;
}  // namespace detip::native::gpu

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::db {

// The search callback of a primitive array: 0 stops the search.
using dbTriHitPrimSearchFunc = int32_t (*)(dbTriHitPrim_s* prim, void* data);

// db_anim
bool dbAnimInitCallback(void* asset);

// db_astar
void j_nullsub_2();
void dbAStarGetMinMax(const dbAStar_s* astar, mlVec* min, mlVec* max);
void dbAStarGetMinMaxXZ(const dbAStar_s* astar, float* minX, float* minZ, float* maxX, float* maxZ);

// db_audiocuelist
int32_t dbAudioCueListGetNumEntries(const dbAudioCueList_s* list);
const uint32_t* dbAudioCueListGetRandomCueFromList(const dbAudioCueList_s* list);
bool dbAudioCueListIsCueInList(const dbAudioCueList_s* list, const uint32_t* cue);
const uint32_t* dbAudioCueListGetCue(const dbAudioCueList_s* list, int32_t index);

// db_callout_asset
int32_t dbCalloutAsset_meInitAsset(dbCallout_CommonAndSize_s* asset);
void dbCalloutAsset_meReleaseAsset(dbCallout_CommonAndSize_s* asset);

// db_camera
void dbCameraRelocate(dbCamera_s* camera, ptrdiff_t offset);
void dbCameraGetPositionAtTime(const dbCamera_s* camera, float time, mlVec* position, int32_t interpolate);
void dbCameraGetRotationAtTime(const dbCamera_s* camera, float time, mlQuat* rotation, int32_t interpolate);

// db_cutscene
void dbCutsceneRelocataCallback(dbCutscene_s* cutscene);
uint32_t dbCutsceneInitCallback(dbCutscene_s* cutscene);
void dbCutsceneReleaseCallback(dbCutscene_s* cutscene);

// db_floatstream
float dbFloatStreamGetLinearlyInterpolatedPositionAtTime(const dbFloatStream_s* stream, float time, float* from, float* to);

// db_gardensetup
void dbGardenSetupInit(dbGardenSetup_s* setup);
int32_t _netSyncBifPartGetCreateParamsSize();

// db_id
dbIdCommon_s* dbIdGetNextOfType(dbIdCommon_s* common, int32_t enumId);

// db_locator
int32_t dbLocatorGetNextUnitWithId(const dbLocator_s* locators, Ptr<const dbLocatorUnit_s>* last, uint32_t id);
void dbLocatorGetPosition(const dbLocatorUnit_s* unit, const mlMtx44* mtx, const anim::animPose_s* joints, mlVec* position);
void dbLocatorGetMtx(const dbLocatorUnit_s* unit, const mlMtx44* mtx, const anim::animPose_s* joints, mlMtx44* out);
// A locator list's count and units, a unit's id and its bind position (its matrix's last column), read inline by the
// console (native only).
uint32_t dbLocatorGetNumUnits(const dbLocator_s* locators);
const dbLocatorUnit_s* dbLocatorGetUnit(const dbLocator_s* locators, uint32_t index);
uint16_t dbLocatorUnitGetId(const dbLocatorUnit_s* unit);
mlVec dbLocatorUnitGetBindPosition(const dbLocatorUnit_s* unit);

// db_memtable
uint8_t* dbMemTableGetPhysicalAddressFromLookup(const dbMemTable_s* header, uint32_t lookup);

// db_model
void* meGetUnit(const dbModel_s* model, int32_t type);
void meGetModelUnits(const dbModel_s* model);
int32_t meInitModel(dbModel_s* model);
void meReleaseModel(const dbModel_s* model);
void dbModelInit();
int32_t dbModel_Serialise(serialise::serialiseStream_s* stream, dbModel_s* model);
int32_t dbModelRuntime_Serialise(serialise::serialiseStream_s* stream, const dbModelRuntime_s* runtime);

// A model's units the other modules read inline (native only: the console read the runtime record at fixed offsets),
// each null when the model has none: the scene graph (unit 0), the locators (2), the volume list (4), the extent (5),
// the triangle hits (6, not installed yet: always null), the joint map (8; dbModelGetBoneMap, dbModelGetJointRemap and
// dbModelGetJointTable are its joints, by joint reference) and the switches (24).
const scenegraph::dbScenegraph_s* dbModelGetScenegraph(const dbModel_s* model);
const dbLocator_s* dbModelGetLocators(const dbModel_s* model);
const dbModelVolumeList_s* dbModelGetVolumeList(const dbModel_s* model);
const dbExtent_s* dbModelGetExtent(const dbModel_s* model);
const float* dbModelGetPathWidth(const dbModel_s* model);
const dbLightVolumes_s* dbModelGetPointLights(const dbModel_s* model);  // the light volumes (17)
const dbTriHit_s* dbModelGetTriHits(const dbModel_s* model);
const uint8_t* dbModelGetBoneMap(const dbModel_s* model);
const uint8_t* dbModelGetJointRemap(const dbModel_s* model);
const uint8_t* dbModelGetJointTable(const dbModel_s* model);
const dbModelSwitches_s* dbModelGetSwitches(const dbModel_s* model);

// The extent's fields other modules read through a float pointer (null without an extent): its bounding sphere's
// radius (dbModelGetExtentBoundingSphereRadius, and dbModelGetGaitSpeed for the ripple an animal makes), its bounding
// cylinder (offset x, y, z, height, radius from the returned float on) and that cylinder's radius
// (dbModelGetBoundsRadius).
const float* dbModelGetExtentBoundingSphereRadius(const dbModel_s* model);
const float* dbModelGetGaitSpeed(const dbModel_s* model);
const float* dbModelGetExtentBoundingCylinder(const dbModel_s* model);
const float* dbModelGetBoundsRadius(const dbModel_s* model);

// A volume list's records in order: how many, the first (null for none) and the one after a record (null after the
// last). The console stepped by each record's size to the one of size 0; natively they are the list's array.
int32_t dbModelVolumeListGetCount(const dbModelVolumeList_s* list);
const dbModelVolume_s* dbModelVolumeListGetFirst(const dbModelVolumeList_s* list);
const dbModelVolume_s* dbModelVolumeListGetNext(const dbModelVolumeList_s* list, const dbModelVolume_s* volume);

// Whether a model has a switch (its switch unit's bit; none without the unit or past its count).
bool dbModelSwitchesHas(const dbModelSwitches_s* switches, uint32_t index);

// db_model_textureunit
void dbModelTextureUnitInit(scenegraph::dbModelTextureUnit_s* unit, const dbModel_s* model);
void dbModelTextureUnitRelease(scenegraph::dbModelTextureUnit_s* unit);

// db_moldgeometry
int32_t dbMoldGeometryDoXZHitTest(const dbMoldGeometry_s* mold, float x, float z, const mlMtx44* matrix, uint32_t maxHits, float* heights, int32_t* types, float* values);
const mlVec* dbMoldGeometryGetBoundA(const dbMoldGeometry_s* mold);  // native only, read inline by the diggable surface
const mlVec* dbMoldGeometryGetBoundB(const dbMoldGeometry_s* mold);

// db_scenegraph
const mlVec* dbScenegraphBitGetPivot(const avatar::dbOpCodeRunTime_s* bit);
const mlRot_s* dbScenegraphBitGetRotation(const avatar::dbOpCodeRunTime_s* bit);
float dbScenegraphBitGetScale(const avatar::dbOpCodeRunTime_s* bit);
const void* dbScenegraphBitGetUserData(const avatar::dbOpCodeRunTime_s* bit);
uint32_t dbScenegraphBitGetFlags(const avatar::dbOpCodeRunTime_s* bit, uint32_t mask);
uint32_t dbScenegraphGetColourDisplacementMappingTableName(int32_t id);
float dbScenegraphBitGetMinimumAxialWorldSpaceRadius(const scenegraph::dbScenegraph_s* scenegraph, int32_t index, const mlMtx44* basisMtx);
float dbScenegraphBitGetWorldSpaceRadius(const scenegraph::dbScenegraph_s* scenegraph, int32_t index, const mlMtx44* basisMtx);

// db_texture
uint32_t meGetStreamDataSize(const scenegraph::dbScenegraph_s* object, int32_t index);
render::TextureRef dbTextureGetCurrentFrameHeader(dbTexture_s* texture);

// The Direct3D format word of a db texture's format (dbTextureFormatLookupTable, 0x82BF4F38, read inline): -1 for
// format 0 and for a format past the table. Native only.
uint32_t dbTextureFormatLookup(uint32_t format);
void dbTextureSetTextureFrame(const dbTexture_s* texture, uint32_t sampler, int32_t frame, gpu::D3DDevice* device);
uint8_t dbTextureGetFrameAtTime(const dbTexture_s* texture, float time);
void dbTextureRelocateFrames(dbTriHitBanjoCubes_s* trihit, ptrdiff_t offset);
void dbScenegraphGetMembraneBoundingBox(const scenegraph::dbScenegraph_s* object, uint32_t stream, uint32_t unused, mlVec* min, mlVec* max);
void* dbTriHitBanjoCubesCollectPrims(const dbTriHitBanjoCubes_s* object, uint32_t unused, Ptr<ds::dsList_s>* vertices, Ptr<ds::dsList_s>* triangles);
void dbTextureReleaseDbTexture(dbTexture_s* texture);
dbTexture_s* dbTextureCreateDbTextureFromExistingD3DTexture(render::TextureId d3dTexture, dbTexture_s* texture);
dbTexture_s* dbTextureCreateDbTexture640x480();
// A texture whose texels the game allocated (a camera frame) locked for reading and unlocked: its texels and row
// pitch (D3D__LockSurface and D3D_UnlockResource over its header on the console). Native only.
void dbTextureLockTexels(dbTexture_s* texture, uint32_t* pitch, uint8_t** texels);
void dbTextureUnlockTexels(dbTexture_s* texture);
void dbTextureInitTexture(dbTexture_s* texture);
void dbTextureSetTextureAnimated(dbTexture_s* texture, uint32_t stage);
void dbTextureSetTextureNow(dbTexture_s* texture, uint32_t stage, gpu::D3DDevice* device);
void dbTextureSetTextureAtTime(dbTexture_s* texture, uint32_t stage, uint32_t unused, gpu::D3DDevice* device, float time);
uint8_t dbTextureGetFrameCount(const dbTexture_s* texture);  // native only, read inline by the effects

// db_trihit
int32_t dbTriHitTestMovingPoint(const dbTriHit_s* hits, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* jointHits, const mlVec* start, mlVec* end, uint32_t mask, uint32_t flags, uint32_t unused, hit::HitResult_s* result);
int32_t dbTriHitTestMovingSphere(const dbTriHit_s* hits, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* jointHits, const mlVec* start, mlVec* end, float radius, uint32_t mask, uint32_t flags, uint32_t unused, hit::HitResult_s* result);

// db_trihit_banjocubes
void meCalculateCubeMinMax(const dbTriHitBanjoCubes_s* trihit, const mlVec* start, const mlVec* end, float radius, int32_t* min, int32_t* max);
int32_t dbTriHitBanjoCubesPrimSearch(dbTriHitBanjoCubes_s* trihit, uint32_t mask, uint32_t typeA, uint32_t typeB, dbTriHitPrimSearchFunc callback, void* data);
void dbTriHitBanjoCubes_meMakeHitResult(hit::HitResult_s* result, const dbTriHitPrim_s* prim, const mlMtx44* mtx, const mlVec* verts, const mlVec* point, const mlVec* normal, float push);
int32_t dbTriHitBanjoCubesTestStaticSphere(const dbTriHitBanjoCubes_s* trihit, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* centre, float radius, uint32_t mask, uint32_t flags, Ptr<ds::dsList_s>* hits);
int32_t dbTriHitBanjoCubesTestMovingPoint(const dbTriHitBanjoCubes_s* trihit, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, uint32_t mask, uint32_t flags, hit::HitResult_s* result);
int32_t dbTriHitBanjoCubesTestMovingSphere(const dbTriHitBanjoCubes_s* trihit, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, float radius, uint32_t mask, uint32_t flags, hit::HitResult_s* result);

// db_trihit_joint
void dbTriHitJointRelocate(dbTriHitJoint_s* part, ptrdiff_t offset);
void meCalculateJointMatrices(const anim::animPose_s* joints, uint32_t joint, const mlMtx44* mtx, const mlMtx44* invMtx, mlMtx44* outMtx, mlMtx44* outInvMtx);
int32_t dbTriHitJointTestStaticSphere(const dbTriHitJoint_s* part, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* centre, float radius, uint32_t mask, uint32_t flags, Ptr<ds::dsList_s>* hits);
int32_t dbTriHitJointTestMovingPoint(const dbTriHitJoint_s* part, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, uint32_t mask, uint32_t flags, hit::HitResult_s* result);
int32_t dbTriHitJointTestMovingSphere(const dbTriHitJoint_s* part, const mlMtx44* mtx, const mlMtx44* invMtx, const anim::animPose_s* joints, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* end, float radius, uint32_t mask, uint32_t flags, hit::HitResult_s* result);

// db_trihit_primarray
int32_t dbTriHitSearchPrims(dbTriHitJoint_s* trihit, uint32_t mask, uint32_t typeA, uint32_t typeB, dbTriHitPrimSearchFunc callback, void* data);
int32_t dbTriHitPrimArraySearch(const dbTriHitPrimArray_s* array, uint32_t mask, uint32_t typeA, uint32_t typeB, dbTriHitPrimSearchFunc callback, void* data);
void dbTriHitPrimArray_meMakeHitResult(hit::HitResult_s* result, const dbTriHitPrim_s* prim, const mlMtx44* mtx, const mlVec* verts, const mlVec* point, float push);
int32_t dbTriHitPrimArrayTestStaticSphere(const dbTriHitPrimArray_s* array, const mlMtx44* mtx, const uint8_t* groups, const mlVec* verts, const mlVec* centre, float radius, uint32_t mask, uint32_t flags, Ptr<ds::dsList_s>* hits);
const dbTriHitPrim_s* dbTriHitPrimArrayTestMovingPoint(const dbTriHitPrimArray_s* array, const uint8_t* groups, const mlVec* verts, const mlVec* start, mlVec* dir, mlVec* normal, uint32_t mask, uint32_t flags, float* time);
const dbTriHitPrim_s* dbTriHitPrimArrayTestMovingSphere(const dbTriHitPrimArray_s* array, const uint8_t* groups, const mlVec* verts, const mlVec* from, mlVec* dir, float radius, mlVec* normal, uint32_t mask, uint32_t flags, float* time);

// db_uimenuitems
const dbUIMenuItem_s* dbUIMenuItemsGetNextItemByType(const dbUIMenuItems_s* items, const dbUIMenuItem_s* item, int32_t itemType);

// db_vertexpath
int32_t dbVertexPathNode_Serialise(serialise::serialiseStream_s* stream, dbVertexPathNode_s* node);

// db_volume_cylinder
void dbVolumeCylinderTransformToVerticalPrimCylinder(const dbModelVolume_s* volume, const mlMtx44* mtx, const anim::animPose_s* joints, prim::PrimCylinder_s* cylinder);
void meCylinderTransform(const dbModelVolume_s* volume, const mlMtx44* mtx, const anim::animPose_s* joints, mlVec* base, mlVec* axis, float* radius, float* top, float* bottom);

// db_volume_sphere
float meSphereTransform(const dbModelVolume_s* volume, const mlMtx44* mtx, const anim::animPose_s* joints, mlVec* centre);
void dbVolumeSphere_meMakeHitResult(hit::HitResult_s* result, const dbModelVolume_s* volume, const mlMtx44* mtx, const mlVec* position, const mlVec* centre, float radius);
bool dbVolumeSphereTestStaticSphere(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* position, float radius, Ptr<ds::dsList_s>* hits);
void dbVolumeSphereTransformToPrimSphere(const dbModelVolume_s* volume, const mlMtx44* mtx, const anim::animPose_s* joints, prim::PrimSphere_s* sphere);
void dbVolumeUnitTransform(const dbModelVolume_s* unit, const mlMtx44* mtx, const anim::animPose_s* joints, const mlVec* point, mlVec* out);
const dbModelVolume_s* avatarVolumeFindUnit(const avatar::avatarInst_s* avatar, const void* volumes, uint32_t mask, uint32_t unused, uint32_t id);
int32_t dbVolumeSphereTestMovingPoint(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, hit::HitResult_s* result);
int32_t dbVolumeSphereTestMovingPointGrab(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, Ptr<ds::dsList_s>* hits);
int32_t dbVolumeSphereTestMovingSphere(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, float radius, hit::HitResult_s* result);
int32_t dbVolumeSphereTestMovingSphereGrab(const dbModelVolume_s* volume, const mlMtx44* mtx, const mlMtx44* toLocal, const anim::animPose_s* joints, const mlVec* start, mlVec* end, float radius, Ptr<ds::dsList_s>* hits);

}  // namespace detip::native::db
