#pragma once

// entity_avatar_pinata_projectile, native: what the projectile's file calls that has no native version yet. Declared
// only, with the guest symbol each stands for; they get their definitions when their modules go native. Declarations
// other pending headers already have are repeated word for word: the pinata avatar's from entity_avatar_pending.h and
// avatarPosGet from game/avatar/avatar_pending.h, neither of which is included, since game/avatar/avatar_pending.h's
// stand ins for the scene's structures clash with game/scene/scene_types.h, which the projectile reads.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::garden {

struct gardenMain_s;  // the garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::garden {

// The garden object the garden's link at +1644 holds (an avatar of kind 23 whose +3712 is the diggable surface): the
// garden's diggable surface, null when the link is not the garden. Read inline. (As in
// entity_avatar_pinata_bifplant_pending.h.)
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

// SpaceCheck2(kind) (sub_824DD508): nonzero when the garden has no room for the kind. (As in bif_pending.h.)
int32_t SpaceCheck2(uint32_t kind);

}  // namespace detip::native::garden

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
