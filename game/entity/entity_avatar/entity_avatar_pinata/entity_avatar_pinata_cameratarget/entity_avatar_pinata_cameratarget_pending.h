#pragma once

// entity_avatar_pinata_cameratarget, native: what the camera target's and the competitor's files call that has no
// native version yet. Declared only, with the guest symbol each stands for; they get their definitions when their
// modules go native. Declarations other pending headers already have are repeated word for word: entity_avatar_pending.h
// is not included, since game/avatar/avatar_pending.h (which it brings in) declares supportPinataMsg_Send_SetAnimDuration
// with another return type than the native support_pinata_msg.h these files call, and declares the live functions
// under other types than the race's headers. The race's types bring in entity_scenecontrol_pinata_competition_pending.h,
// whose live messages, session, net pack and performance counter declarations these files use.
//
// Fields the original reads or writes inline in structures of modules that are not native (the pads, the competition
// workspace, the thread's draw state) are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competition_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::db {

struct dbTexture_s;  // a texture asset (game/db)

}  // namespace detip::native::db

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::scenegraph {

struct scenegraphInst_s;  // a model's scene graph (game/scenegraph)

}  // namespace detip::native::scenegraph

namespace detip::native::pad {

struct padInfo_s;  // a pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::scene {

struct sceneMultiplayerWorkspace_s;  // the pads of a multiplayer scene
struct sceneObjDrawParams_s;         // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's competitor order counter: its pinata workspace (+18944), that workspace's +8, the byte at +15 there (1 to
// 127). Read and written inline.
uint8_t* appSceneGetCompetitorOrderCounter(appScene_s* scene);

// The tick counter (+3128) of the scene at +28 of the scene's pinata workspace (+18944). Read inline. (As in
// avatar_pending.h.)
uint32_t appSceneGetPinataSceneTick(const app::appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::draw {

// draw25dAddSprite(texture, pos, size, angle, colour) (sub_82200B40): a sprite in the 2.5D list. (As in
// pinatajuice_pending.h.)
void draw25dAddSprite(db::dbTexture_s* texture, const ml::mlVec* position, const ml::mlVec2* size, float angle, uint32_t colour);

}  // namespace detip::native::draw

namespace detip::native::entity {

// meFootStepGetBestMatch(actor, surface, cue) (sub_8255DA40): the footstep cue for the actor's tag on the surface tag.
// Native in entity_body_pinata_animevent.cpp (entity_body_pinata_animevent.h); copied here, as that header brings in
// the body's types.
void meFootStepGetBestMatch(avatar::avatarInst_s* actor, int32_t surface, char* cue);

}  // namespace detip::native::entity

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. (As in avatar_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

// A model's scenegraph and a texture override's mapping index, model and name. Read inline. (As in
// support_pinata_garden_pending.h.)
scenegraph::scenegraphInst_s* glModelGetScenegraph(model::modelInst_s* model);
int32_t* glModelTexOverrideGetMappingIndex(glModelTexOverride_s* override);
model::modelInst_s* glModelTexOverrideGetModel(glModelTexOverride_s* override);
const char* glModelTexOverrideGetName(glModelTexOverride_s* override);

// glModelTexOverrideClearTexture(override): the override's texture cleared. glModelRestoreMappingTexture(model, index):
// a mapping given back its own texture. (As in support_pinata_garden_pending.h.)
void glModelTexOverrideClearTexture(glModelTexOverride_s* override);
void glModelRestoreMappingTexture(model::modelInst_s* model, int32_t index);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in
// avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionGroupUserIsLocal(session, key, a) (sub_8223A278). (As in entity_scenecontrol_pinata_garden_pending.h.)
uint32_t liveSessionGroupUserIsLocal(uint32_t sessionKey, uint32_t userKey);

}  // namespace detip::native::live

namespace detip::native::model {

// A drawn model's fade (+680 the amount, +676 on). Read and written inline. (As in
// entity_scenecontrol_pinata_mate_pending.h.)
float* glModelGetFadeAmount(modelInst_s* model);
uint32_t* glModelGetFadeOn(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::pad {

// padInfoInit(slot, kind, flags) (sub_82254150): a virtual pad made into slot. padInfoRelease(pad) (sub_82254400).
// (As in actor_pending.h.)
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);

// A pad's port set (the function its +264 holds, called with the pad and the port). Called inline.
void padInfoSetPort(padInfo_s* pad, uint32_t port);

// The pad's state in use (its states, 40 bytes each, from +20, the one in use given by the word there): its buttons
// (+4), the stick the throttle reads (+20) and the stick the lane changes read (+24). Read inline.
uint32_t padInfoGetButtons(const padInfo_s* pad);
float padInfoGetThrottleStick(const padInfo_s* pad);
float padInfoGetLaneStick(const padInfo_s* pad);

// The position the race keeps for a pad port (36 bytes a port from 0x82C4E5A0, the position at +8). Written inline.
ml::mlVec* padGetRacePosition(uint32_t port);

}  // namespace detip::native::pad

namespace detip::native::pinataavatar {

// pinataavatarClassFuncInit(funcs) (sub_82511E18). (As in entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);

}  // namespace detip::native::pinataavatar


namespace detip::native::ui {

// uiGameGetImageFromTag(tag, image) (sub_825B4698). (As in entity_scenecontrol_pinata_slotmachine_pending.h.)
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C), the pinata net workspace's user index at the same place.
// (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui
