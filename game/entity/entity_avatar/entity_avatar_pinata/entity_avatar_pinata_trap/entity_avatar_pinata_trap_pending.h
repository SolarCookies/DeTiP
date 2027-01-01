#pragma once

// entity_avatar_pinata_trap, native: what the trap's and the toy's functions call that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
// Declarations other pending headers already have are repeated word for word, with the header they come from (those the
// home shares as in entity_avatar_pinata_home_pending.h). Like the home's, this header does not include
// game/avatar/avatar_pending.h, whose stand ins for the scene's structures clash with game/scene/scene_types.h.
//
// Fields the original reads inline from structures of other modules that leave them unknown are declared as accessors
// with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "ml/ml_types.h"

namespace detip::native::ds {

struct dsList_s;
struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::game {

struct gameIdPatchupTask_s;

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;  // a garden's main workspace (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::platform::online

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::support {

struct supportPinataAvatarSquashScaleEffect_s;

}  // namespace detip::native::support

namespace detip::native::traps {

struct trapsManagerTrap_s;

}  // namespace detip::native::traps

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name. (As in scene_sfx_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// meOnImpact_4(avatar, other, pos, dir, b, force, threshold) (sub_82347648, stage 1 entity_avatar_pinata_paving.cpp): the impact
// callback the home and the toy give their juice (a jump to supportPinataImpactHandleImpact), typed as the juice's
// onImpact.
void meOnImpact_4(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);

// The toy's train, pod and prop functions (stage 1 entity_avatar_pinata_sweet.cpp), each given the toy:
// entityAvatarPinataToy_meInstConstruct there (sub_823717A0; stage 1 gives the train's construct the toy constructor's
// name, so it is declared here as entityAvatarPinataToyTrain_meInstConstruct), the train's mode change (sub_82372450),
// tick (sub_82371908) and messages (sub_82371F70), the pod's toy event (sub_823711F8), tick (sub_82371040) and messages
// (sub_82371110), the prop's toy event (sub_82371540) and mode (sub_82371628), the snap to the ground (sub_823723A8),
// the mode and parts messages (sub_82370648 send, sub_82370748 and sub_823709B8 handle), the pod's and the prop's
// serialisers (sub_82371488, sub_82371718) and the toy's create net sync (sub_8236FA90 pack, sub_8236FB38 unpack,
// sub_8236FA00 size, sub_8236FA88 params size, sub_8236FC00 execute).
uint32_t entityAvatarPinataToyTrain_meInstConstruct(avatar::avatarInst_s* toy, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataToyTrainOnModeChange(avatar::avatarInst_s* toy, uint32_t previous, uint32_t mode);
void entityAvatarPinataToyTrainTick(avatar::avatarInst_s* toy);
void entityAvatarPinataToyTrainMessage(avatar::avatarInst_s* toy, obj::objMsg_s* msg);
void entityAvatarPinataToyPod_meOnToyEvent(avatar::avatarInst_s* toy, uint32_t user, uint32_t event);
void entityAvatarPinataToyPod_meTick(avatar::avatarInst_s* toy);
void entityAvatarPinataToyPod_meMessage(avatar::avatarInst_s* toy, obj::objMsg_s* msg);
void entityAvatarPinataToyProp_meOnToyEvent(avatar::avatarInst_s* toy, uint32_t user, uint32_t event);
void entityAvatarPinataToyProp_meSetMode(avatar::avatarInst_s* toy, uint32_t mode);
void entityAvatarPinataToy_meSnapToGround(avatar::avatarInst_s* toy, uint32_t snap);
void entityAvatarPinataToyNetSyncSendMode(avatar::avatarInst_s* toy, uint32_t mode);
void entityAvatarPinataToyNetSyncHandleMode(avatar::avatarInst_s* toy, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataToyNetSyncHandleParts(avatar::avatarInst_s* toy, platform::online::liveMsg_s* msg, uint32_t offset);
int32_t entityAvatarPinataToyPod_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataToyPod_s* pod);
int32_t entityAvatarPinataToyProp_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataToyProp_s* prop);
void entityAvatarPinataToyNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void entityAvatarPinataToyNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
uint32_t entityAvatarPinataToyNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t entityAvatarPinataToyNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
obj::objInst_s* entityAvatarPinataToyNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// The toys' list (g_entityAvatarPinataToyPack, 0x83DBDA94: its trains, a dsList2_s at +32). Read inline.
ds::dsList2_s* entityAvatarPinataToyGetToyList();

}  // namespace detip::native::entity

namespace detip::native::game {

// gameIdPatchupCancelTask(task) (sub_82221C28) drops a game id patch up task. (As in bif_pending.h.)
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// gardenMainGetTopMostGardenScene() (sub_824E1158). (As in entity_strategy_pending_id05.h.)
app::appScene_s* gardenMainGetTopMostGardenScene();

// The garden's clock (gardenMain_s +19204) and the garden object its link at +1644 holds (an avatar of kind 23
// whose +3712 is the diggable surface): the garden's diggable surface, null when the link is not the garden. Read
// inline. (As in entity_avatar_pinata_bifplant_pending.h.)
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

// The garden's played seconds (+19964). (As in generator2_pending.h.)
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);

// gardenPavingIsPavingPresentAtPos(garden, pos) (sub_824E3C70): the paving at pos, null for none. (The pending header
// of entity_scenecontrol_pinata_gardenparts types the paving as a word; stage 1 reads it as the paving's avatar.)
// gardenPaving_meGetPavingArrayIndicesForPos(garden, pos, column, row) (sub_824E3D58): the paving grid cell of pos.
avatar::avatarInst_s* gardenPavingIsPavingPresentAtPos(gardenMain_s* garden, const ml::mlVec* pos);
void gardenPaving_meGetPavingArrayIndicesForPos(gardenMain_s* garden, const ml::mlVec* pos, int32_t* column, int32_t* row);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::pinataactor {

// The accessories of a toy train's owner (its accessory workspace's list, +4392), each slowing the train. Read inline;
// natively in pinataactor_accessory.cpp. (As in pinataactor_accessory.h.)
ds::dsList_s* pinataactorGetAccessoryList(const avatar::avatarInst_s* actor);

}  // namespace detip::native::pinataactor

namespace detip::native::pinataavatar {

// The pinata avatar's functions the trap and the toy call (as in entity_avatar_pending.h, word for word).
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

// The pinata avatar's target group handle (pinataavatarInst_s +0x960, a scenePinataTargetHandle_s). Read inline. (As
// in entity_avatar_pinata_bifplant_pending.h.)
Ptr<ds::dsHandleUnit_s>* pinataavatarInstGetTargetGroup(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// The juice's hard impact call (+0x1B0, beside onImpact, of its type). Written inline. (As in
// entity_avatar_pinata_home_pending.h.)
void pinatajuiceInstSetOnImpactHard(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc func);

// The juice's surface check (+0x1A4: whether a position suits the object) and its place check (+0x1A8, a
// callback(object, pos, rot); the type as in entity_scenecontrol_pinata_gardenparts_pending.h). Written inline.
using pinatajuiceSurfaceCheckFunc = uint32_t (*)(avatar::avatarInst_s* object, const ml::mlVec* pos);
using pinatajuicePlaceCheckFunc = uint32_t (*)(avatar::avatarInst_s* object, const ml::mlVec* pos, const ml::mlRot_s* rot);
void pinatajuiceInstSetSurfaceCheck(pinatajuiceInst_s* juice, pinatajuiceSurfaceCheckFunc func);
void pinatajuiceInstSetPlaceCheck(pinatajuiceInst_s* juice, pinatajuicePlaceCheckFunc func);

}  // namespace detip::native::pinatajuice

namespace detip::native::support {

}  // namespace detip::native::support

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags)
// (rex_spawn_supportPinataCreateGeneral_82575AB8): a new object of the tag, or null. (As in bif_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::traps {

// The traps manager's list (the dsList2_s at +96 of 0x83D1DFB0). (As in
// entity_scenecontrol_pinata_gardenparts_pending.h.)
ds::dsList2_s* trapsManagerGetTraps();

// trapsManagerAddTrap(avatar) (sub_825AB2B0), trapsManagerTrapClosing(avatar) (sub_825AB788),
// trapsManagerTrapReadyToBeSent(avatar, waiting, force) (sub_825ABA18) and trapsManagerNetSendTrapCatch(trapTag,
// animalTag, sceneId, pos, ready) (sub_825AA710).
void trapsManagerAddTrap(avatar::avatarInst_s* avatar);
int32_t trapsManagerTrapClosing(avatar::avatarInst_s* avatar);
int32_t trapsManagerTrapReadyToBeSent(avatar::avatarInst_s* avatar, uint32_t waiting, uint32_t force);
void trapsManagerNetSendTrapCatch(int32_t trapTag, int32_t animalTag, int32_t sceneId, const ml::mlVec* pos, uint32_t ready);

}  // namespace detip::native::traps
