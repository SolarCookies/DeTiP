#pragma once

// entity_avatar_pinata_journal, native: what the journal's file calls that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native. Declarations other
// pending headers already have are repeated word for word.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

// glModelTexOverrideReplaceTexture(override, texture, frame) (sub_82224328): the override's texture set (null restores
// the model's own). (As in asset_pending.h.)
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);

// glModelTexOverrideUpdate(override, time) (sub_82224268). (As in entity_avatar_pinata_houseblock_pending.h.)
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

// The texture an override shows (+8). Read inline. (As in entity_scenecontrol_pinata_store_pending.h.)
const void* glModelTexOverrideGetTexture(const glModelTexOverride_s* override);

}  // namespace detip::native::gl

namespace detip::native::pinataavatar {

// pinataavatarClassFuncInit(funcs) (sub_82511E18), _pinataavatarMessageHandler(avatar, msg) (sub_82513A08),
// pinataavatarInstTick(avatar) (sub_82516080) and pinataavatarInstDraw(avatar, params) (sub_825131B0). (As in
// entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

}  // namespace detip::native::pinataavatar
