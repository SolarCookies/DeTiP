#pragma once

// entity_avatar_pinata_money, native: what the coin's files call that has no native version yet. Declared only, with
// the guest symbol each stands for; they get their definitions when their modules go native. Declarations other
// pending headers already have are repeated word for word, so this header can sit beside entity_avatar_pending.h in the
// net sync file; the coin's main file calls the native support messages, so it does not include that header.
//
// Fields the original reads or writes inline in structures of modules that are not native (the cursor, the garden, the
// drawn model) are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor), an avatar
struct cursorMain_s;    // the scene's cursors (+2280 of the pinata workspace)
struct cursorMarker_s;  // a cursor's marker (+224 of a cursor)

}  // namespace detip::native::cursor

namespace detip::native::garden {

struct gardenMain_s;  // the garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::audio {

// assetId_Serialise(stream, aid) (sub_821D1AB8): an assetId_s (8 bytes) read or written. (As in avatar_pending.h.)
int32_t assetId_Serialise(serialise::serialiseStream_s* stream, uint8_t* aid);

}  // namespace detip::native::audio

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorMainGetWorkspace(scene) (sub_821F6840): the scene's cursors (the original reads them inline, the scene's
// +18944, its +2280). (As in entity_avatar_pinata_crate_pending.h.)
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);

// The two players' cursors of the cursors' workspace (+20 the first, +24 the second). Read inline. (As in
// entity_avatar_pinata_crate_pending.h.)
cursorInst_s* cursorMainGetPlayerCursor(cursorMain_s* cursors, uint32_t player);

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// entity_scenecontrol_misc_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// cursorInstGetPos(cursor): the cursor's position (+3924). (As in entity_avatar_pinata_fertiliser_pending.h.)
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);

// A cursor's session key (the byte at +172). (As in entity_body_pinata_animal_pending.h.)
uint8_t cursorInstGetSessionKey(const cursorInst_s* cursor);

// A cursor's marker (+224). Read inline. (As in entity_avatar_pinata_crate_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);

// A cursor's player key (the byte at +173), and the reach of a marker's tokens (the token at +36 for 0 and +40 for 1,
// its ring's size at +4148; as in cursor_marker.h, native there).
uint8_t cursorInstGetPlayerKey(const cursorInst_s* cursor);
float cursorMarkerGetTokenReach(const cursorMarker_s* marker, uint32_t token);

}  // namespace detip::native::cursor

namespace detip::native::entity {


}  // namespace detip::native::entity

namespace detip::native::garden {

// The garden's money multiplier (+19136) and whether it is on (+19132, above 0), and half its width (+8). Read inline.
float gardenMainGetMoneyMultiplier(const gardenMain_s* garden);
int32_t gardenMainGetMoneyMultiplierOn(const gardenMain_s* garden);
int32_t gardenMainGetHalfSize(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// A drawn model's own colour (+584) and whether it is used (+588). Written inline.
uint32_t* glModelGetColour(model::modelInst_s* model);
uint32_t* glModelGetUseColour(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsClient(session) (sub_821C21A8). (As in
// bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);
uint32_t liveSessionInstIsClient(uint32_t session);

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

// playerInstGetFromKey(key) (sub_8223C0F8). (As in avatar_pending.h.)
playerInst_s* playerInstGetFromKey(uint32_t key);

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// A player's stage (+28: 1 in the starter stage). Read inline. (As in support_pinata_shop_pending.h.)
int32_t playerInstGetStage(const playerInst_s* player);

// playerCreditsCredit(player, amount, a) (sub_8252B960). (As in entity_avatar_pinata_crate_pending.h.)
void playerCreditsCredit(playerInst_s* player, uint32_t amount);

}  // namespace detip::native::player
