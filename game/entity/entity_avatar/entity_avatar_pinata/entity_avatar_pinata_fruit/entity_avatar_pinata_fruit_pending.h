#pragma once

// entity_avatar_pinata_fruit, native: what the fruit's scene side files call that has no native version yet, or whose
// native header cannot sit beside the scene's headers. Declared only, with the guest symbol each stands for. The pinata
// avatar's functions, the juice's calls and the live session tests come from entity_avatar_pinata_produce_common.h; the
// net sync files use entity_avatar_pinata_fruit_net.h.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_types.h"

namespace detip::native::live {

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);

}  // namespace detip::native::live

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::model {

struct modelInst_s;  // an avatar's model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in
// game/avatar/avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::game {

// gameIdPatchupCancelTask(task) (sub_82221C28): a patch up task dropped. (As in bif_pending.h.)
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;

// The garden's played seconds (+19964). (As in generator2_pending.h.) SpaceCheck2(kind) (sub_824DD508): nonzero when
// the garden has no room for the kind. (As in bif_pending.h.)
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);
int32_t SpaceCheck2(uint32_t kind);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelSetColourDisplacementInBaseTargetFormat(model, origin, target, blend) (sub_82226320). (As in
// game/avatar/avatar_pending.h.)
void glModelSetColourDisplacementInBaseTargetFormat(model::modelInst_s* model, uint32_t origin, uint32_t target, float blend);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in game/avatar/avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::pinataavatar {

// The pinata avatar's impacts: pinataavatarImpactGetHitStrength(avatar, a) (sub_82512BF0; as in
// entity_avatar_pending.h), pinataavatarImpactInflictDamage(avatar, strength, a) (sub_82512AC0; as in
// entity_avatar_pinata_bifplant_pending.h) and pinataavatarImpactPlayImpactSfx(avatar, a, user, cursor) (sub_82512B58;
// as in support_pinata_sweet_pending.h).
uint32_t pinataavatarImpactGetHitStrength(avatar::avatarInst_s* avatar, uint32_t a);
uint32_t pinataavatarImpactInflictDamage(avatar::avatarInst_s* avatar, uint32_t strength, uint32_t a);
void pinataavatarImpactPlayImpactSfx(avatar::avatarInst_s* avatar, uint32_t a, int32_t user, cursor::cursorInst_s* cursor);

}  // namespace detip::native::pinataavatar

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0) and the live message data
// buffers (meLiveMsgsInstGetDataBuffer, sub_8222ED40, and its release, inlined). (As in game/avatar/avatar_pending.h.)
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);
using live::meLiveMsgsInstReleaseDataBuffer;

}  // namespace detip::native::platform::online

namespace detip::native::support {

// The pinata messages the fruit sends, native in support_pinata_msg.h, which cannot sit beside the support avatar
// headers: supportPinataObjIsDecoy(object) (sub_8258D258), supportPinataMsg_Send_Impact(target, from, pos, unused, c, d,
// flag, e) (sub_8258A080), supportPinataMsg_Send_GameEvent(event) (sub_8258A558), supportPinataMsg_Send_JournalEntryUnlock
// (tag) (sub_8258B240) and supportPinataMsg_Send_ForceDropFruitAvatarFromSlot(target) (sub_8258C548).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object);
uint32_t supportPinataMsg_Send_Impact(avatar::avatarInst_s* target, avatar::avatarInst_s* from, const ml::mlVec* pos, uint32_t unused, uint32_t c, uint32_t d, uint32_t flag, cursor::cursorInst_s* cursor);
uint32_t supportPinataMsg_Send_GameEvent(const supportPinataGameEvent_s* event);
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);
uint32_t supportPinataMsg_Send_ForceDropFruitAvatarFromSlot(avatar::avatarInst_s* target);

}  // namespace detip::native::support
