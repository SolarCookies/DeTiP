#pragma once

// entity_avatar_pinata_spadepart, native: what the spade's parts call that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native. The spade's pending
// header includes this one, so the spade and its parts share each declaration.
//
// Declarations other pending headers already have are repeated word for word: the pinata avatar's from
// entity_avatar_pending.h, the sound cues' from scene_sfx_pending.h, the rest as noted. This header does not include
// entity_avatar_pending.h, since the game/avatar/avatar_pending.h behind it clashes with game/scene/scene_types.h and
// game/support/support_pinata_msg.h, which the spade's files read.
//
// Fields the original reads inline from structures that have no native layout yet are declared as accessors with the
// offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;  // glModel_s, an avatar's drawn model (stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::pinataavatar {

// The pinata avatar class (stage 1 game/pinataavatar/pinataavatar_class.cpp): pinataavatarClassFuncInit(funcs)
// (sub_82511E18), the avatar's table with the pinata avatar's functions over it. (As in entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);

// _pinataavatarMessageHandler(avatar, msg) (sub_82513A08), pinataavatarInstTick(avatar) (sub_82516080) and
// pinataavatarInstDraw(avatar, params) (sub_825131B0): the messages, tick and draw every entity class passes on to.
// (As in entity_avatar_pending.h.)
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

}  // namespace detip::native::pinataavatar

namespace detip::native::audio {

// The cue functions (audioCueStop, audioCueSetVolume, audioCueSetPosition, audioCueSetSliderValue, audioPrepare2d and
// audioCuePlayPrepared) are native (lib/fwaudio/audiosystemwrapper.h); a cue is a uint32_t handle, 0 for none.

// audioCueIdGetToken(name) (sub_821D9CD8): a cue name's token. (As in entity_body_pinata_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// A model's override pose of a pose buffer (the word at +20 for buffer 0, +28 for buffer 1). Written inline.
void glModelSetPoseOverride(model::modelInst_s* model, uint32_t buffer, anim::animPose_s* pose);

}  // namespace detip::native::gl

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags)
// (rex_spawn_supportPinataCreateGeneral_82575AB8): a new object of the tag, or null. (As in bif_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn
