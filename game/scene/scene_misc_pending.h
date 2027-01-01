#pragma once

// scene, native: what the misc area of the scene module (visibility, partition, search, extent, flags, setup,
// multiplayer, action) calls that has no native version yet. Declared only, with the guest symbol each stands for; they
// get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads or writes inline in structures that have no native
// layout here yet (avatars, actors, pads, textures, the app's globals). They are declared as accessors, with the guest
// address or offset the original uses.

#include <cstdint>

#include "game/anim/anim_pending.h"  // asset::assetManOpen_821D1CD0, asset::meFindUnitByData, asset::assetManCloseData
#include "game/asset/asset.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_astar.h"  // sceneAStarListGrabNodes
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_obj.h"    // sceneObjHitLock, sceneObjHitUnlock, sceneObjHitTestMovingPoint, sceneObjHitTestFrustumVolCallback, sceneObj_meGetOffset48
#include "game/scene/scene_region.h"
#include "game/script/script_types.h"  // script::scriptListEntry_s
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::gpu {

struct D3DDevice;  // the Direct3D device

}  // namespace detip::native::gpu

namespace detip::native::db {

struct dbTexture_s;  // an opened texture asset

}  // namespace detip::native::db

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // a pinata's juice (game/pinatajuice)

}  // namespace detip::native::pinatajuice

namespace detip::native::scene {

// scene, another area (scene_region): not yet declared there.

// scene, another area (scene_main): not yet declared there.

// The scene hooks (the static block at 0x82C4EB34, whose +0 scene_main_tick calls when a scene starts loading): +4 is
// told the aid of the script sceneSetupEnterScene opens, +8 the script it ran. Each null when not set. Read inline.
using sceneSetupScriptAidHookFunc = void (*)(const uint8_t* aid);
using sceneSetupScriptHookFunc = void (*)(const void* script);

}  // namespace detip::native::scene

namespace detip::native::app {

// appSceneIsThreadId(scene, id) (sub_821CACD0): whether the scene's thread id is id.
bool appSceneIsThreadId(const appScene_s* scene, int32_t id);

// appSceneGetThreadId(scene): the scene's thread id (app/app_scene.h).
int32_t appSceneGetThreadId(const appScene_s* scene);

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (Also in generator2_pending.h
// and diggablesurface_pending.h.)
float appGetDeltaTick();

// The count of holds on pausing (appMainPauseDisable, the word at 0x83D26F60) and on the no controller test (the word
// at +16 of appMainNoControllerInst, 0x82C344F8). Read inline.
int32_t* appMainGetPauseDisable();
int32_t* appMainGetNoControllerTestDisable();

// The scene stack's flags that a transition's fade in (+0x80, tickTransitionIn) and fade out (+0x84,
// tickTransitionOut) are ticking (appSceneWorkspace_s at 0x83D26F70). Read inline.
int32_t* appSceneWorkspaceGetTickTransitionIn();
int32_t* appSceneWorkspaceGetTickTransitionOut();

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (Also in bif_pending.h and fx_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The avatar's scene (+248). Read inline. (Also in bif_pending.h and generator2_pending.h.)
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);

// The avatar's juice (+120), null for an avatar without one. Read inline. (Also in pinatajuice_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);

// avatarInstFromListNode(node) (sub_821E5930): the avatar whose avatarListNode (+0x910) is node.
avatarInst_s* avatarInstFromListNode(ds::dsLinkedListNode_s* node);

// The avatar whose subclass list node is node: the node just past avatarInst_s (+0x960), an actor's actorListNode in
// the scene's actor list or a background's in its background list. The original subtracts 2400. Read inline.
avatarInst_s* avatarInstFromSceneListNode(ds::dsLinkedListNode_s* node);

// The avatar's partition entry (+0x318, avatarPartition_s.instance), its delete list node (+0x920, its prevPtr set
// once the avatar is to be deleted) and the unique id of the marker it was made from (+0x244). Read inline.
scene::scenePartitionInst_s* avatarInstGetPartitionInst(avatarInst_s* avatar);
const ds::dsLinkedListNode_s* avatarInstGetDeleteListNode(const avatarInst_s* avatar);
uint16_t avatarInstGetMarkerUniqueId(const avatarInst_s* avatar);

// An actor's type (actorInst_s.type, the word at +0xA84): 2 for the actor the player controls. Read inline.
uint32_t avatarInstGetActorType(const avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// meCustomSearchShouldBeScared(avatar, other) (sub_82468168): whether other scares avatar.
int32_t meCustomSearchShouldBeScared(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other);

}  // namespace detip::native::entity

namespace detip::native::pad {

// A pad's link in a multiplayer scene's pad list: the node at +0, its prevPtr and nextPtr the other pads' nodes (each
// at its pad's +0). Read inline.
ds::dsLinkedListNode_s* padInfoGetNode(padInfo_s* pad);

// The pad's index and setting it, through its class's slots at +0x104 and +0x108 (-1 for no index).
int32_t padInfoGetPadIndex(padInfo_s* pad);
void padInfoSetPadIndex(padInfo_s* pad, int32_t index);

// padManagerPush(pad, name) (sub_82254690) and padManagerPop(pad) (sub_82254720): the pad manager's entry for the pad
// pushed under the name, and popped.
void padManagerPush(padInfo_s* pad, const char* name);
void padManagerPop(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes. (Also in other pending
// headers.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::asset {

// assetIdPrintf(aid, format, ...) (sub_821D17F0): format printed into an aid text. (Also in stats_pending.h.)
void assetIdPrintf(char* aid, const char* format, ...);

}  // namespace detip::native::asset

namespace detip::native::script {

// scriptListTick(inst) (sub_8227B6A0): the top script of the object's script stack (its +0x1190, the scene's
// scriptList) run; nonzero when it ended or waits (0 without a stack).
int32_t scriptListTick(app::appScene_s* inst);

}  // namespace detip::native::script

namespace detip::native::db {

// A texture asset's frame count (the byte at +17). Read inline. (Also in fx_pending.h.)
uint8_t dbTextureGetFrameCount(const dbTexture_s* texture);

}  // namespace detip::native::db

namespace detip::native::render {

// The render device (*0x83DBD520). Read inline. (Also in scenegraph_pending.h.)
gpu::D3DDevice* renderGetDevice();

// drawCommonResetStateNoBlock(device) (sub_82202BD8): the device's render state reset without waiting for the GPU.
void drawCommonResetStateNoBlock(gpu::D3DDevice* device);

// drawCommonSetAlphaTest() (sub_822023A8): alpha testing on at 5 / 255, then alpha blending on.
void drawCommonSetAlphaTest();

// drawCommonSetZMode(device, mode) (sub_822021D0): the depth state of a z mode (2 compares without writing).
void drawCommonSetZMode(gpu::D3DDevice* device, uint32_t mode);

// drawCommonSetScreenQuadState() (sub_82202E20): stencil off, depth off, and the screen quad shaders.
void drawCommonSetScreenQuadState();

// meDraw2dCommonWithUVs(texture, position, scale, colour, frame) (sub_82201AE0): the texture as a 2D quad at position,
// half its size in pixels times scale, in colour (the guest's word, red in the top byte), showing frame when it is not
// -1 and below the texture's frame count. The original takes the colour and the frame on its caller's stack.
void meDraw2dCommonWithUVs(db::dbTexture_s* texture, const ml::mlVec2* position, const ml::mlVec2* scale, uint32_t colour, int32_t frame);

// drawColourTriBegin() (sub_82201A80): depth on for coloured triangles, the main camera updated once if it asked.
void drawColourTriBegin();

// The draw flags held internally (the word at 0x83D28DBC); bit 8 while a scene transition is not idle. Read inline.
uint32_t* drawGetFlagsInternalSet();

}  // namespace detip::native::render
