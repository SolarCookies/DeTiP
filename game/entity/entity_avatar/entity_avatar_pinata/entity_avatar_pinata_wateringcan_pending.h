#pragma once

// entity_avatar_pinata_wateringcan, native: what the watering can calls that has no native version yet. Declared only,
// with the guest symbol each stands for. The can reads the scene's structures (the scene's A* for the surface under its
// pour, the pole messages), so it includes the scene's headers and not entity_avatar_pending.h, whose
// game/avatar/avatar_pending.h stands in for the scene's structures differently; the pinata avatar's functions and the
// few of avatar_pending.h it needs are repeated here word for word.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::audio {

// assetIdText_Serialise(stream, aid) (sub_821D9D90): an asset id kept as its text (128 bytes) read or written. (As in
// actor_body_pending.h.)
int32_t assetIdText_Serialise(serialise::serialiseStream_s* stream, char* aid);

}  // namespace detip::native::audio

namespace detip::native::player {

struct playerInst_s;  // a player

// playerInstGetFromKey(key) (sub_8223C0F8). (As in game/avatar/avatar_pending.h.)
playerInst_s* playerInstGetFromKey(uint32_t key);

}  // namespace detip::native::player

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorTarget_s;  // a cursor's target info
struct cursorTool_s;    // a cursor's tool

// A cursor's target info (+220). (As in entity_scenecontrol_misc_pending.h.)
cursorTarget_s* cursorInstGetTarget(const cursorInst_s* cursor);

// A cursor's tool (the slot at +4040). (As in entity_scenecontrol_pinata_garden_pending.h.)
Ptr<cursorTool_s>* cursorInstGetToolSlot(cursorInst_s* cursor);

// A cursor's speed scale (+4000; stage 1 cursor_inst.cpp kCursorSpeedScale), which the can calls the cursor's move
// delta, and the key of the box that owns the cursor (the byte at +173). Read and written inline.
float* cursorInstGetSpeedScale(cursorInst_s* cursor);
uint8_t cursorInstGetOwnerKey(const cursorInst_s* cursor);

// A tool's owner (+0, the cursor it belongs to) and its avatar (+60). Read inline.
cursorInst_s* cursorToolGetOwner(const cursorTool_s* tool);
avatar::avatarInst_s* cursorToolGetAvatar(const cursorTool_s* tool);

// cursorTargetToolListAddAvatar(target, avatar) (sub_822E6EA8): the avatar put at the head of the target's tool list.
void cursorTargetToolListAddAvatar(cursorTarget_s* target, avatar::avatarInst_s* avatar);

}  // namespace detip::native::cursor

namespace detip::native::garden {

struct gardenMain_s;  // the garden a pinata avatar lives in (its juice's garden)

// The garden's scene (+0). Read inline. (As in bif_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): the guest CRT's. (As in game/avatar/avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8). (As in game/avatar/avatar_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinataavatar {

// The pinata avatar's class, tick, draw and messages. (As in entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

}  // namespace detip::native::pinataavatar

namespace detip::native::support {

// supportPinataMsg_Send_AbilityModify (sub_82588BF8) and supportPinataMsg_Send_ActionModify (sub_82589018), native in
// support_pinata_msg.h, which cannot sit beside the other entity pending headers.
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);
int32_t supportPinataMsg_Send_ActionModify(avatar::avatarInst_s* target, uint32_t group, uint32_t slot, const uint32_t* action);

}  // namespace detip::native::support
