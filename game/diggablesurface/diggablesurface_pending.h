#pragma once

// diggablesurface, native: what the native diggable surface code calls that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Many are not guest functions but fields the original reads inline from structures with no native layout yet (the
// scene stack and the scenes, the garden, the avatars, the food sources, the live sessions, the player workspace). They
// are declared as accessors, with the guest address or offset each stands for; one returning a pointer stands for a
// field the original also writes. They become plain field reads once those structures are native. The few the visitor
// generator also uses (generator2_pending.h) are declared here the same way.
//
// The diggable surface's own functions that stay out of native code (they reach D3D or pack guest net messages) are
// declared here too, under their guest symbols.

#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_volume_support.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats_pending.h"  // support::supportPinataTagClassify, support::supportPinataTagClassFirstTag, player::playerInstGetJustForFunFlag
#include "ml/ml_isect.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;  // sceneMainWorkspace_s, a scene of the scene stack

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;         // an object in the world
struct avatarVolumeUnit_s;   // one of an avatar's collision volumes

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbMoldGeometry_s;  // a model's mould of the ground (the shape it presses in)

}  // namespace detip::native::db

namespace detip::native::gpu {

struct D3DDevice;  // the Direct3D device

}  // namespace detip::native::gpu

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

}  // namespace detip::native::live

namespace detip::native::model {

struct modelInst_s;  // an avatar's model

}  // namespace detip::native::model

namespace detip::native::player {

struct playerInst_s;   // a local player
struct playerSlot_s;   // the scene workspace's current player entry
struct profileInst_s;  // a player's profile

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjHitWorkspace_s;             // a locked object hit workspace
struct sceneObjHitWorkspaceMain_s;         // a scene's object hits (+1816 of the scene)
struct scenePartitionInst_s;               // an entry of the partition
struct scenePinataFoodSourceWorkspace_s;   // the food sources of a scene (+2172 of the pinata workspace)

}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiGameShopUnlockablesManagerInst_s;  // a profile's shop unlockables

}  // namespace detip::native::ui

namespace detip::native::weather {

struct weatherObject_s;  // the scene's weather (game/weather)

}  // namespace detip::native::weather

namespace detip::native::app {

// The scene of the first scene stack unit in state 1, the active scene, or null when none is: the five 504 byte units
// from g_appSceneWorkspace + 144 (0x83D27000), a unit's +16 its state and +4 its scene. The original inlines the walk.
appScene_s* appSceneGetActiveScene();

// The app scene id of a scene (the unit of the scene stack holding it), 29 when none does or for no scene. Inlined.
int32_t appSceneGetId(const appScene_s* scene);

// The scene's clock at +3104.
scene::sceneTime_s* appSceneGetTime(appScene_s* scene);

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240.
float appGetDeltaTick();

// The scene's A* at +212.
scene::sceneAStar_s* appSceneGetAStar(appScene_s* scene);

// The scene's object hits at +1816.
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);

// The scene's partition at +2648.
scene::scenePartitionCube_s* appSceneGetPartitionCube(appScene_s* scene);

// The scene's weather object at +17116.
weather::weatherObject_s* appSceneGetWeather(appScene_s* scene);

// The scene's pinata workspace at +18944.
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none.
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarInst_s fields read inline: the tag at +132, the type at +136, the scene at +248, the model at +596 and the
// matrix (_mtx.basis) at +656.
int32_t avatarInstGetTag(const avatarInst_s* avatar);
uint32_t avatarInstGetType(const avatarInst_s* avatar);
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);

// The word at +236: whether the diggable surface monitors the avatar.
uint32_t* avatarInstGetMonitoredByGround(avatarInst_s* avatar);

// The one exclusion sphere an avatar of type 5 keeps: its centre at +4436 and radius at +4448.
ml::mlVec* avatarInstGetExclusionCentre(avatarInst_s* avatar);
float* avatarInstGetExclusionRadius(avatarInst_s* avatar);

// avatarMtxBuild(avatar) (sub_821EA3D8): the avatar's matrices built.
void avatarMtxBuild(avatarInst_s* avatar);

// avatarModelGetPose and avatarVolumeGetFirstVolumeUnitMatching are native in game/avatar/avatar.h; the next volume
// and a volume's sphere in game/avatar/avatar_volume_support.h.

}  // namespace detip::native::avatar

namespace detip::native::db {

// dbMoldGeometry_s's two bound points at +16 and +28.
const ml::mlVec* dbMoldGeometryGetBoundA(const dbMoldGeometry_s* mold);
const ml::mlVec* dbMoldGeometryGetBoundB(const dbMoldGeometry_s* mold);

// dbMoldGeometryDoXZHitTest(mold, x, z, matrix, maxHits, height, types, values) (sub_821FB958): the mould at matrix
// tested straight down at world (x, z): its height there, and up to maxHits layers (types) with their values. Returns
// the layers hit, 0 for a miss.
int32_t dbMoldGeometryDoXZHitTest(const dbMoldGeometry_s* mold, float x, float z, const ml::mlMtx44* matrix, uint32_t maxHits, float* height, int32_t* types, float* values);

}  // namespace detip::native::db

namespace detip::native::game {

// gameIdMasterTick() (sub_822219C0) (rex_gameIdMasterTick).
void gameIdMasterTick();

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// The garden's scene (+0).
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's half size in world units (+8), and half its largest size (+36), half the surface.
int32_t gardenMainGetHalfSize(const gardenMain_s* garden);
int32_t gardenMainGetMaxHalfSize(const gardenMain_s* garden);

// gardenAStarIsBoundaryNode(garden, node) (sub_824DB148): nonzero for an A* node on the garden's boundary.
int32_t gardenAStarIsBoundaryNode(gardenMain_s* garden, int32_t node);

// gardenPavingGetPavingFactorAtPos(garden, pos) (sub_824E3BF0): how much the paving at pos raises what stands on it.
float gardenPavingGetPavingFactorAtPos(gardenMain_s* garden, const ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::gs {

struct gsState_s;  // a graphics state

// The graphics state's frustum at +14572 and the byte at +14756 the frustum tests start from and leave their culling
// plane in.
const ml::mlFrustum_s* gsStateGetFrustum(const gsState_s* gs);
uint8_t* gsStateGetFrustumCullPlane(gsState_s* gs);

}  // namespace detip::native::gs

namespace detip::native::libcmt {

// exp(x) (sub_82AE1048) and log(x) (sub_82AE1200): the guest C runtime's, whose last bits a host runtime need not
// share.
double exp(double x);
double log(double x);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of group 0 at +20 and of the current group (101) at +28,
// null for none.
liveSessionInst_s* liveSessionsGetGroupZero();
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's state at +12 and its word at +484, set on the box that hosts it.
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40): a live message's data buffer, its 1264 bytes zeroed first when
// clear is 1.
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

// meLiveMsgsInstReleaseDataBuffer(buffer), inlined: the outbox buffer's use count lowered (the word at +1264 of the
// 1268 byte buffer). Retail quirk: a buffer not in the outbox lowers the word at guest address 1264.
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// liveSessionSendMessage(a, group, target, b, id, kind, c, buffer, size) (sub_822340F8): a message sent to the session.
void liveSessionSendMessage(uint32_t a, uint32_t group, uint32_t target, uint32_t b, uint32_t id, uint32_t kind, uint32_t c, const void* buffer, uint32_t size);

}  // namespace detip::native::live

namespace detip::native::model {

// A model's poses: per pose set an 8 byte entry from +16, its default pose first and its current pose at +4.
anim::animPose_s* modelInstGetPose(const modelInst_s* model, uint32_t set);
anim::animPose_s* modelInstGetDefaultPose(const modelInst_s* model, uint32_t set);

}  // namespace detip::native::model

namespace detip::native::player {

// The player workspace (0x83DBED4C): the local player (+4), the tutorial's player (+24) and the tutorial flag (+48).
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();

// A player's profile at +7792.
profileInst_s* playerInstGetProfile(const playerInst_s* player);

// A profile's shop unlockables manager at +724.
ui::uiGameShopUnlockablesManagerInst_s* profileInstGetUnlockablesManager(const profileInst_s* profile);

}  // namespace detip::native::player

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline.
gpu::D3DDevice* renderGetDevice();

// drawCommonResetStateNoBlock(device) (sub_82202BD8): the device's render state reset without waiting for the GPU.
void drawCommonResetStateNoBlock(gpu::D3DDevice* device);

}  // namespace detip::native::render

namespace detip::native::scene {

// The scene clock's time scale (+4) and pause (+28, above 0 while paused).
float sceneTimeGetScale(const sceneTime_s* time);
float sceneTimeGetPause(const sceneTime_s* time);

// The pinata workspace's influence map (+2104) and food sources (+2172).
scenePinataIMap_s* scenePinataGetIMap(scenePinata_s* pinata);
scenePinataFoodSourceWorkspace_s* scenePinataGetFoodSources(scenePinata_s* pinata);

// sceneAStarListGrabNodesBox(astar, min, max) (sub_8225A500): a new list of the A* nodes in the box, null for none. The
// caller destructs and frees it.
astar::aStarNodeList_s* sceneAStarListGrabNodesBox(sceneAStar_s* astar, const ml::mlVec* min, const ml::mlVec* max);

// scenePinataIMapLogPassibilityDirtyXZBox(imap, min, max) (sub_82541658): the cells of the box marked for a passability
// update.
void scenePinataIMapLogPassibilityDirtyXZBox(scenePinataIMap_s* imap, const ml::mlVec* min, const ml::mlVec* max);

// The food sources (scenePinataFoodSourceInsert, Update, Remove and the field accessors) are native in
// game/scene/scene_pinata_foodsource.h, the partition's occupancy (_scenePartitionCubeUpdateOccupancy,
// _scenePartitionCubeRemoveOccupancy) in game/scene/scene_misc.h.

// sceneObjMsgSendToAllInRadius(scene, msg, pos, reach, reach2) (sub_82266878): the message sent to every object within
// reach of pos.
void sceneObjMsgSendToAllInRadius(app::appScene_s* scene, void* msg, const ml::mlVec* pos, float reach, float reach2);

// sceneObjHitLock(hits) (sub_82265D30): a hit workspace of the scene's object hits, locked.
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* hits);

// sceneObjHitTestStaticSphereVol(hits, centre, radius, mask) (sub_822665F8): the objects whose volumes of the surfaces
// in mask touch the sphere, kept in the workspace. Returns how many.
int32_t sceneObjHitTestStaticSphereVol(sceneObjHitWorkspace_s* hits, const ml::mlVec* centre, float radius, uint32_t mask);

// The avatar of a locked workspace's contact (8 bytes each from +8, the avatar first).
avatar::avatarInst_s* sceneObjHitWorkspaceGetContact(const sceneObjHitWorkspace_s* hits, int32_t index);

// sceneObjHitUnlock(hits), inlined: the workspace's result list emptied (+268: its +8 cleared, its +12 its +4) and its
// owner's lock word for its slot (+0, +264, the owner's +664 words) cleared.
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataSurfaceGetTypeFromTag(tag) (sub_825A0318): the A* surface byte of a surface tag.
uint32_t supportPinataSurfaceGetTypeFromTag(uint32_t tag);

// supportPinataMsg_Send_DiggableSurface_Modified(scene, x0, z0, x1, z1) (sub_8258A820): the scene told the ground
// changed over the box.
void supportPinataMsg_Send_DiggableSurface_Modified(app::appScene_s* scene, int32_t x0, int32_t z0, int32_t x1, int32_t z1);

// supportPinataMsg_Send_JournalEntryUnlock(tag) (sub_8258B240).
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0).
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// supportPinataTagGetNumberOfLamps(tag) (sub_825A1DE0): how many lamps the object of tag carries.
uint32_t supportPinataTagGetNumberOfLamps(int32_t tag);

// supportGenCubeMapGenerate(scene, pos) (sub_8228C4A8): the scene's environment cube map rendered at the origin. (Native in
// support_gen_cubemap.cpp, declared in support_core.h.)
void supportGenCubeMapGenerate(app::appScene_s* scene, const ml::mlVec* pos);

}  // namespace detip::native::support

namespace detip::native::traps {

// trapsManagerIsTrapHere(sceneId, pos) (sub_825AC020): the height a trap at pos raises what stands on it, 0 for none.
float trapsManagerIsTrapHere(int32_t sceneId, const ml::mlVec* pos);

}  // namespace detip::native::traps

namespace detip::native::ui {

// uiGameShopUnlockablesManagerInstLoadUnlockable(manager, aid) (sub_825B1E08): the unlockable an asset id names,
// loaded.
uint32_t uiGameShopUnlockablesManagerInstLoadUnlockable(uiGameShopUnlockablesManagerInst_s* manager, const void* aid);

}  // namespace detip::native::ui

namespace detip::native::diggablesurface {

// The locked rectangles of a field texture pair, as diggableSurfaceLockBufferSurfaces writes them (two D3DLOCKED_RECTs:
// pitch, then the GPU address of the texels).
struct diggablesurfaceLockedPair_s {
  int32_t pitchA;
  uint32_t bitsA;
  int32_t pitchB;
  uint32_t bitsB;
};

// The surface's own functions that reach D3D, kept out of native code (see diggablesurface.h).

// diggableSurfaceBuildFinBuffers(surface) (sub_822FD2A8).
void diggableSurfaceBuildFinBuffers(diggablesurfaceInst_s* surface);

// diggableSurfaceUploadFields(surface, rebuildPatches, unused, uploadTextures, anywhere, pair) (sub_822FF7E0).
void diggableSurfaceUploadFields(diggablesurfaceInst_s* surface, uint32_t rebuildPatches, uint32_t unused, uint32_t uploadTextures, uint32_t anywhere, uint32_t pair);

// diggableSurfaceCopyUploadedRect(surface, to, from) (sub_82301858): the pending rectangle's texels copied from the
// texel addresses `from` (A, B) to `to`.
void diggableSurfaceCopyUploadedRect(diggablesurfaceInst_s* surface, const uint32_t* to, const uint32_t* from);

// diggableSurfaceLockBufferSurfaces(surface, pair, out) (sub_82301A30).
void diggableSurfaceLockBufferSurfaces(diggablesurfaceInst_s* surface, uint32_t pair, diggablesurfaceLockedPair_s* out);

// diggableSurfaceLockVB(surface, index, out) (sub_82301AE8): the fin vertex buffer locked once, its data into *out
// (left as it is when the buffer is locked already).
void diggableSurfaceLockVB(diggablesurfaceInst_s* surface, uint32_t index, diggablesurfaceFinVertex_s** out);

// diggableSurfaceUnlockVB(surface, index) (sub_82301B70): a locked fin vertex buffer unlocked. Also what the brushes
// inline.
void diggableSurfaceUnlockVB(diggablesurfaceInst_s* surface, uint32_t index);

// The surface's own functions that pack guest net messages, kept out of native code.

// diggablesurfaceNetDigTo(buffer, x, z, radius, height, depth, mode, smooth, flag) (sub_82303748): the bits written.
uint32_t diggablesurfaceNetDigTo(void* buffer, float x, float z, float radius, float height, float depth, uint32_t mode, uint32_t smooth, uint32_t flag);

// diggablesurfaceNetGrassTo(buffer, x, z, radius, mode, extra, flag) (sub_823039C8): the bits written.
uint32_t diggablesurfaceNetGrassTo(void* buffer, float x, float z, float radius, uint32_t mode, uint32_t extra, uint32_t flag);

// diggablesurfaceNetSendPlantFieldUpdate(row, column, plant) (sub_82303CF0).
void diggablesurfaceNetSendPlantFieldUpdate(int32_t row, int32_t column, uint32_t plant);

// diggablesurfaceNetSendMold(avatar, flag) (sub_82303FB8).
void diggablesurfaceNetSendMold(avatar::avatarInst_s* avatar, uint32_t flag);

// diggablesurfaceSandAndSnow_meSendApplyBrush(pos, radius, mode, which) (sub_82304C10).
void diggablesurfaceSandAndSnow_meSendApplyBrush(const ml::mlVec* pos, float radius, uint32_t mode, uint32_t which);

}  // namespace detip::native::diggablesurface
