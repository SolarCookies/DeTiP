#pragma once

// scene, native: what the control area (the controllers and their object class, the clock, timers and transitions, the
// lighting, the look at points, the markers, the effects and the screen saver's blend) calls that has no native
// version yet. Declared only, with the guest symbol each stands for; they get their definitions when their modules go
// native.
//
// A few are not guest functions but globals or fields the original reads or writes inline in structures that have no
// native layout yet (the app's counters, avatars, the live sessions, the net packs, the ui system, the cutscene). They
// are declared as accessors, with the guest address or offset the original uses.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_obj.h"  // sceneObjMsgSendToAllInScene, sceneObjMsgSendToAllAvatars
#include "ml/ml_types.h"

namespace detip::native::gpu {

struct D3DDevice;  // the Direct3D device

}  // namespace detip::native::gpu

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (Also in fx_pending.h.)
float appGetDeltaTick();

// The count of holds on pausing (appMainPauseDisable, the word at 0x83D26F60) and on the no controller test (the word
// at +16 of appMainNoControllerInst, 0x82C344F8). Written inline. (Also in scene_misc_pending.h.)
int32_t* appMainGetPauseDisable();
int32_t* appMainGetNoControllerTestDisable();

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// app scene id at +16. Read inline. (Also in obj_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// appSceneKeepGardenTicking(scene) (sub_821CB680): the garden scene kept ticking while the scene's controllers begin.
void appSceneKeepGardenTicking(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (stage 1 game/avatar)

// The avatar's scene (+0xF8) and its world matrix (_mtx.basis at +0x290). Read inline. (Also in bif_pending.h.)
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);

// The avatar's look at list (_lookat.listSentinel at +0x23C) and its timer list (_target.listSentinel at +0x6D8).
// Read and linked inline.
ds::dsLinkedListNode_s* avatarInstGetLookAtSentinel(avatarInst_s* avatar);
ds::dsLinkedListNode_s* avatarInstGetTargetSentinel(avatarInst_s* avatar);

// The avatar's partition entry (+0x318, avatarPartition_s.instance), whose listMask has bit 0x20 while the avatar holds
// a timer. Written inline. (Also in scene_misc_pending.h.)
scene::scenePartitionInst_s* avatarInstGetPartitionInst(avatarInst_s* avatar);

// avatarAnimJointGetPositionOffset(avatar, joint, offset, out, flags) (sub_821DD0F8): a joint's position, offset in its
// space. (Also in bif_pending.h and fx_pending.h.)
void avatarAnimJointGetPositionOffset(avatarInst_s* avatar, uint32_t joint, const ml::mlVec* offset, ml::mlVec* out, uint32_t flags);

// avatarModelLocatorGetPosition(avatar, locator, pos) (sub_821E7D10): a locator's position in the world. (As
// game/avatar/avatar.h has it.)
void avatarModelLocatorGetPosition(avatarInst_s* inst, const db::dbLocatorUnit_s* locator, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// scene, functions stage 1 has not decompiled yet (they sit beside the screen saver's tick).

}  // namespace detip::native::scene

namespace detip::native::cutscene {

// How many cutscenes are blending in (the word at 0x83DC25E0). Read inline.
int32_t cutsceneMainGetBlendCount();

}  // namespace detip::native::cutscene

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none.
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t requestIfMissing, uint32_t skipDestroyed);

}  // namespace detip::native::game

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

// The session of the current group (101), the word at g_liveSessions + 28 (0x82C4A4D8), null for none. Read inline.
// (Also in obj_pending.h.)
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's state at +12 (2, 3 and 4 are the started states) and its word at +484, set on the box that hosts it. Read
// inline. (Also in obj_pending.h and diggablesurface_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// liveSessionObjSyncRequestSync(obj, how) (sub_8223A840): the object queued for a net sync message of kind how. (Also in
// obj_pending.h.)
int32_t liveSessionObjSyncRequestSync(obj::objInst_s* inst, uint32_t how);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user, else
// key unchanged. (Also in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::net {

struct netPackInst_s;  // a net pack: how a message's fields are packed into bits (stage 1 game/net)

// The scene controller's create, update and destroy packs (0x83DBD340, 0x83DBD360 and 0x83DBD350, set up by
// netMainInit). Read inline.
netPackInst_s* netMainGetSceneControlCreatePack();
netPackInst_s* netMainGetSceneControlUpdatePack();
netPackInst_s* netMainGetSceneControlDestroyPack();

// A pack's size in bits (+8). Read inline.
uint32_t netPackInstGetSizeInBits(const netPackInst_s* pack);

// netPackInstCompressTo(pack, buffer, data, index, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, index, bitOffset) (sub_8224EAE0): the pack's fields of data packed into buffer at the bit offset, or unpacked
// from it.
void netPackInstCompressTo(netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t bitOffset);
void netPackInstCompressFrom(netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t bitOffset);

}  // namespace detip::native::net

namespace detip::native::serialise {

// The serialise manager's stage (0x82C54BF8 + 12): 2 and on while a save is loaded. Read inline. (Also in
// marker_pending.h.)
int32_t serialiseManagerGetStage();

}  // namespace detip::native::serialise

namespace detip::native::ui {

struct uiScene_s;          // the ui system's XUI scene
struct uiHandleManager_s;  // an XUI scene's handle manager

// uiSystemMessageHandler(msg) (sub_8228E258). (Also in award_pending.h and generator2_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// The ui system (MeUiSystemInst, 0x83DBD4C0): its XUI scene at +0x28 and the controller it has focused at +0x38. Read
// and written inline.
uiScene_s* uiSystemGetScene();
obj::objInst_s* uiSystemGetFocusController();
void uiSystemSetFocusController(obj::objInst_s* controller);

// An XUI scene's handle manager (+0x54) and its focused controller (+0x64). Read and written inline. The original reads
// the manager of a null scene too (guest address 0x54).
uiHandleManager_s* uiSceneGetHandleManager(uiScene_s* scene);
void uiSceneSetFocusController(uiScene_s* scene, obj::objInst_s* controller);

// XuiHandleManager_c::IterateAllAssets(manager, callback, owner) (sub_82297EB0) with the callbacks the controllers use:
// the XUI scenes of the owner destroyed (sub_8229A0F0), the controller promoted on the ui's stack (meStackPromote,
// sub_8229A1A8) or demoted (meStackDemote, sub_8229A228).
void uiHandleManagerDestroyScenesOf(uiHandleManager_s* manager, obj::objInst_s* owner);
void uiHandleManagerStackPromote(uiHandleManager_s* manager, obj::objInst_s* controller);
void uiHandleManagerStackDemote(uiHandleManager_s* manager, obj::objInst_s* controller);

}  // namespace detip::native::ui

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (Also in cam_pending.h and diggablesurface_pending.h.)
gpu::D3DDevice* renderGetDevice();

// drawCommonResetStateNoBlock(device) (sub_82202BD8): the device's render state reset without waiting for the GPU.
// (Also in diggablesurface_pending.h.)
void drawCommonResetStateNoBlock(gpu::D3DDevice* device);

// drawCommonSetZMode(device, mode) (sub_822021D0): the depth state of a z mode (2 compares without writing). (Also in
// scene_misc_pending.h.)
void drawCommonSetZMode(gpu::D3DDevice* device, uint32_t mode);

}  // namespace detip::native::render

