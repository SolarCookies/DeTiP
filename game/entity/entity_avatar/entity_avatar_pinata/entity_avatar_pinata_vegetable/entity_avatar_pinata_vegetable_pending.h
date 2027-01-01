#pragma once

// entity_avatar_pinata_vegetable, native: what the vegetable's scene side files call that has no native version yet, or
// whose native header cannot sit beside the scene's headers. Declared only, with the guest symbol each stands for. The
// pinata avatar's functions, the juice's calls and the live session tests come from
// entity_avatar_pinata_produce_common.h; the net sync files use entity_avatar_pinata_vegetable_net.h.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in
// game/avatar/avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::entity {

// entityAvatarPinataToyNetSyncGetCreateParamsSize(params) (sub_8236FA88, the toy's, which the vegetable's live create
// shares). (As in entity_avatar_pinata_trap_pending.h.)
uint32_t entityAvatarPinataToyNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameIdPatchupCancelTask(task) (sub_82221C28): a patch up task dropped. (As in bif_pending.h.)
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;

// The garden's played seconds (+19964). (As in generator2_pending.h.) CheckSpace() (sub_824DD4B0): nonzero when the
// garden is full. (As in entity_scenecontrol_pinata_helperchars_pending.h.)
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);
int32_t CheckSpace();

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelSetDoubleBufferedPoseDirty(model) (sub_82226C98). (As in entity_avatar_pinata_bifplant_pending.h.)
void glModelSetDoubleBufferedPoseDirty(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest
// CRT's. (As in game/avatar/avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::pinataavatar {

// The pinata avatar's impacts: pinataavatarImpactGetHitStrength(avatar, a) (sub_82512BF0; as in
// entity_avatar_pending.h), pinataavatarImpactInflictDamage(avatar, strength, a) (sub_82512AC0; as in
// entity_avatar_pinata_bifplant_pending.h) and pinataavatarImpactPlayImpactSfx(avatar, a, user, cursor) (sub_82512B58;
// as in support_pinata_sweet_pending.h, whose parameters the vegetable passes: a user of -1 and the impact's cursor).
uint32_t pinataavatarImpactGetHitStrength(avatar::avatarInst_s* avatar, uint32_t a);
uint32_t pinataavatarImpactInflictDamage(avatar::avatarInst_s* avatar, uint32_t strength, uint32_t a);
void pinataavatarImpactPlayImpactSfx(avatar::avatarInst_s* avatar, uint32_t a, int32_t user, cursor::cursorInst_s* cursor);

}  // namespace detip::native::pinataavatar

namespace detip::native::support {

// supportPinataObjIsDecoy(object) (sub_8258D258) and supportPinataMsg_Send_Impact(target, from, pos, unused, c, d,
// flag, e) (sub_8258A080), native in support_pinata_msg.h, which cannot sit beside the support avatar headers.
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object);
uint32_t supportPinataMsg_Send_Impact(avatar::avatarInst_s* target, avatar::avatarInst_s* from, const ml::mlVec* pos, uint32_t unused, uint32_t c, uint32_t d, uint32_t flag, cursor::cursorInst_s* cursor);

}  // namespace detip::native::support
