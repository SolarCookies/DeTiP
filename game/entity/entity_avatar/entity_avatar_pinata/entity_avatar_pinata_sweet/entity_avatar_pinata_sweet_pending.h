#pragma once

// entity_avatar_pinata_sweet, native: what the sweet's and life sweet's files call that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
// Declarations other pending headers already have are repeated word for word: entity_avatar_pending.h is not included
// here, since game/avatar/avatar_pending.h (which it brings in) declares supportPinataMsg_Send_SetAnimDuration with
// another return type than the native support_pinata_msg.h the sweets call. The net sync files, which call no support
// message, include entity_avatar_pending.h through entity_avatar_pinata_sweet_net.h instead.
//
// Fields the original writes or reads inline in the juice where the native pinata juice leaves them unknown, or types
// them otherwise, are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::garden {

struct gardenMain_s;  // the garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene a scene slot in the state holds (the five app scene units, their type read as a state), null when none
// is; the active scene is in state 1. Inlined by the original. (As in avatar_pending.h.)
appScene_s* appSceneGetSceneInState(int32_t state);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in entity_body_pinata_animal_pending.h.)
gardenMain_s* gardenMainGetGarden();

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelReleaseTextureOverides(model) (sub_82226478): every texture override of a model released. (As in
// support_pinata_garden_pending.h.)
void glModelReleaseTextureOverides(model::modelInst_s* model);

// glModelTexOverrideAlloc(model, name) (sub_822241E0), glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328) and glModelTexOverrideUpdate(override, time) (sub_82224268). (As in asset_pending.h and
// entity_avatar_pinata_houseblock_pending.h; the model is the avatar's drawn model.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strstr(haystack, needle) (sub_82ADEBD8): the guest CRT's own. (As in bif_pending.h.)
const char* strstr(const char* haystack, const char* needle);

}  // namespace detip::native::libcmt

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinataavatar {

// pinataavatarClassFuncInit(funcs) (sub_82511E18), _pinataavatarMessageHandler(avatar, msg) (sub_82513A08),
// pinataavatarInstTick(avatar) (sub_82516080) and pinataavatarInstDraw(avatar, params) (sub_825131B0). (As in
// entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// What decides whether a pinata may eat the avatar (the juice's +424, the sweets' a function that answers 1), and how
// the avatar is put back on the ground (+436, which the native juice types as its onSetXZ with three words): set
// inline by the sweets.
using pinatajuiceCanBeEatenFunc = uint32_t (*)(avatar::avatarInst_s* avatar);
using pinatajuiceRePosFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
void pinatajuiceSetCanBeEaten(pinatajuiceInst_s* juice, pinatajuiceCanBeEatenFunc canBeEaten);
void pinatajuiceSetRePos(pinatajuiceInst_s* juice, pinatajuiceRePosFunc rePos);

// The juice's value as the sweets read it (+600). Read inline.
int32_t pinatajuiceGetCurrentValue(const pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice
