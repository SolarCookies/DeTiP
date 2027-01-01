#pragma once

// entity_avatar_pinata_trickstick, native: what the trick stick's file calls that has no native version yet. Declared
// only, with the guest symbol each stands for; they get their definitions when their modules go native. Declarations
// other pending headers already have are repeated word for word: entity_avatar_pending.h is not included, since
// game/avatar/avatar_pending.h (which it brings in) declares supportPinataMsg_Send_SetAnimDuration with another
// return type than the native support_pinata_msg.h the stick calls.
//
// Fields the original reads inline from structures of modules that are not native (the cursor, its tool, the player)
// are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor), an avatar
struct cursorTarget_s;  // a cursor's target info (+220 of a cursor), whose tool list the stick joins
struct cursorTool_s;    // the tool a cursor holds (+4040 of a cursor)

// cursorNetSyncSendToolAction(cursor, action, target, pos, data, a, b) (sub_822E2F28): a tool action sent to the host.
// (As in entity_avatar_pinata_fertiliser_pending.h.)
void cursorNetSyncSendToolAction(cursorInst_s* cursor, int32_t action, avatar::avatarInst_s* target, const ml::mlVec* pos, const void* data, uint32_t a, uint32_t b);

// cursorTargetToolListAddAvatar(target, avatar) (sub_822E6EA8): the avatar joins the target info's tool list.
void cursorTargetToolListAddAvatar(cursorTarget_s* target, avatar::avatarInst_s* avatar);

// A cursor's session key (the byte at +172). (As in entity_body_pinata_animal_pending.h.)
uint8_t cursorInstGetSessionKey(const cursorInst_s* cursor);

// A cursor's target info (+220). (As in entity_scenecontrol_misc_pending.h.)
cursorTarget_s* cursorInstGetTarget(const cursorInst_s* cursor);

// A cursor's tool (+4040), the tool's cursor (its +0) and the avatar it holds (its +60). Read inline.
cursorTool_s* cursorInstGetTool(const cursorInst_s* cursor);
cursorInst_s* cursorToolGetCursor(const cursorTool_s* tool);
avatar::avatarInst_s* cursorToolGetAvatar(const cursorTool_s* tool);

}  // namespace detip::native::cursor

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in avatar_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
uint32_t liveUserGroupGetMember(uint32_t user);

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

}  // namespace detip::native::live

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

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// A player's stage (+28: 1 in the starter stage). Read inline. (As in support_pinata_shop_pending.h.)
int32_t playerInstGetStage(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::ui {

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C), the pinata net workspace's user index at the same place.
// (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui
