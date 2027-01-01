#pragma once

// entity_avatar_pinata_signpost, native: what the signpost's file calls that has no native version yet, beyond what
// the store's pending header (included: the pinata avatar's, the scene slots and the XUI calls) and the fence's
// (included: the garden being played) already declare. Declared only, with the guest symbol each stands for.
// Declarations other pending headers already have are repeated word for word (the source is named with each).
//
// Fields and globals the original reads inline from modules with no native layout (a cursor's pad, the players' session
// keys, the ui's flags) are declared as accessors with the address or offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store_pending.h"

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMarker_s;  // a cursor's marker (+224 of a cursor)

// A cursor's marker (+224). Read inline. (As in entity_scenecontrol_misc_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);

// cursorMarkerRecoil(marker, a, b) (sub_822DDD20). (As in entity_scenecontrol_misc_pending.h.)
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);

// cursorInstOpenToolEx(cursor, toolClass, level, a, params, paramsSize) (sub_822C9CE0). (As in
// entity_avatar_pinata_fertiliserpile_pending.h.)
uint32_t cursorInstOpenToolEx(cursorInst_s* cursor, uint32_t kind, uint32_t sub, uint32_t a, const void* data, uint32_t size);

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the second cursor, or null. (As in
// entity_scenecontrol_misc_pending.h.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// cursorMarkerSetWaitingForLiveReply(marker, waiting, a) (sub_822E05D0). (As in
// entity_scenecontrol_pinata_garden_pending.h.)
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);

// The pad user of a cursor: its pad's (+212) instance (+8) asked through the function at +260 of that instance. Read
// inline.
uint32_t cursorInstGetPadUser(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::game {

// The callback a character's line calls when it is answered: its context, a word and whether the user signed in. (As
// in entity_scenecontrol_pinata_garden_pending.h.)
using gameEventCallbackFunc = void (*)(void* context, uint32_t unused, uint32_t signedIn);

// gameEventSendCharacterFromTableWithArgs(character, line, a, avatar, b, c, callback, context, d, user) (sub_824CB3D0):
// a character's line said, its answer handed to the callback. (As in entity_scenecontrol_pinata_garden_pending.h.)
uint32_t gameEventSendCharacterFromTableWithArgs(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, uint32_t b, uint32_t c, gameEventCallbackFunc callback, void* context, uint32_t d, uint32_t user);
uint32_t gameEventSendCharacterPip(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* ingame, uint32_t user);

}  // namespace detip::native::game

namespace detip::native::garden {

// The players' session keys (0x83DC1F70, 13 bytes, 0xFE for none; the garden's settings of gardenMainGetSettings).
// Written inline. (As in scene_pinata_pending.h.)
uint8_t* gardenMainGetPlayerKeys();

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced

// glModelTexOverrideAlloc(model, name) (sub_822241E0), glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328) and glModelTexOverrideUpdate(override, time) (sub_82224268). (As in asset_pending.h, with the model as
// model::modelInst_s.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

// The texture an override shows (+8). Read inline. (As in entity_scenecontrol_pinata_store_pending.h.)
const void* glModelTexOverrideGetTexture(const glModelTexOverride_s* override);

}  // namespace detip::native::gl

namespace detip::native::live {

// Whether a user of the user groups (0x82C4AC80, 72 bytes a user) is signed in (its first word nonzero). Read inline.
// (As in entity_scenecontrol_pending.h.)
int32_t liveUserGroupIsSignedIn(uint32_t user);

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);
// Whether others can be in the garden: a player alone has a session too, of one.
int32_t liveSessionInstIsMultiplayerGame(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// A player's stage (+28: 1 in the starter stage). Read inline. (As in support_pinata_shop_pending.h.)
int32_t playerInstGetStage(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in scene_pinata_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// g_happy_meter_events_frozen_flag (0x83DC25EC): nonzero while the happy meter's events are frozen. Read inline. (As
// in entity_avatar_pinata_bifplant_pending.h.)
int32_t supportPinataGetHappyMeterEventsFrozen();

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAlertCheckViewed(alert) (sub_825AD8E0): nonzero once the alert has been seen. (As in bif_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

// uiGameViewHouseInterior(house, user) (sub_825B4D98): the interior's splash scene opened over
// the user's cursor unless tag 103 is usable; 1 when it opened, else 0.
uint32_t uiGameViewHouseInterior(uint32_t house, uint32_t user);

// uiXuiSceneDbGetScene(name) (sub_8228E360): the scene of a name in the ui scene database. (As in
// entity_scenecontrol_misc_pending.h.)
int32_t uiXuiSceneDbGetScene(const char* name);

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C), the pinata net workspace's user index at the same place.
// (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();

// g_uiXuiSecondCursorPending (0x83D21714): set when a scene switch leaves the second cursor to come back. Written
// inline.
uint32_t& uiXuiGetSecondCursorPending();

}  // namespace detip::native::ui
