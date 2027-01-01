#pragma once

// ui_game, native: what the ui game (stage 1 game/ui/ui_game.cpp) and its alert, avatar and helper files call that has
// no native version yet, declared only, each with the guest symbol it stands for. Structures the original reads in
// place that no native module lays out yet (the game profile, the credits and saving scenes, the live net pack) are
// laid out here as far as these files read them, or read through accessors with the offset the original uses.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/game_event/game_event_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with (gameEventSendCharacter)

}  // namespace detip::native::ui

namespace detip::native::app {
struct appMainFileSubUnit_s;
struct appMainFileUnit_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::fs {
struct fsGameEnumInst_s;
}  // namespace detip::native::fs

namespace detip::native::pinatajuice {
struct pinatajuiceInst_s;
}  // namespace detip::native::pinatajuice

namespace detip::native::pinatascript {
struct pinatascriptPlayerStatInst_s;
}  // namespace detip::native::pinatascript

namespace detip::native::player {
struct playerInst_s;
}  // namespace detip::native::player

namespace detip::native::stats {
struct statsCommon_s;
}  // namespace detip::native::stats

namespace detip::native::ui {

// XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8): the object of a scene's id. (As in
// ui_xui_module_pending.h.)
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// The credits scene (Credits, stage 1 ui_xui_ingame_credits.cpp), as far as the ui game reads it: XuiClass_Scene_Pinata
// whose localPlayer word (+468) holds the user it shows for, the seconds its saving notice stays up, whether it is
// shown and whether it shows the saving notice. A stand in until the credits scene is native.
struct Credits_s {
  uiXuiScenePinata_s base;   // +0x000
  uint8_t unknown_1D8[24];   // +0x1D8
  float savingSeconds;       // +0x1F0
  uint32_t shown;            // +0x1F4
  uint32_t saving;           // +0x1F8
};

// The saving scene (Saving, stage 1 ui_xui_ingame_saving.cpp), as far as the ui game writes it: its close request at
// +472. A stand in until the saving scene is native.
struct Saving_s {
  uiXuiScenePinata_s base;   // +0x000
  uint32_t closeRequested;   // +0x1D8
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(Credits_s, savingSeconds) == 496 && offsetof(Credits_s, saving) == 504 && offsetof(Saving_s, closeRequested) == 472);
#endif

}  // namespace detip::native::ui

namespace detip::native::live {

struct liveMsg_s;          // a received live message (stage 1 game/live)
struct liveSessionInst_s;  // a session of the session workspace

// netPackValue_s, netPackEntry_s and netPackInst_s (stage 1 game/ml/ml_net/ml_net.h): a pack instance is a run of
// entries laid end to end in a bit stream. The avatar ui keeps one in its workspace. (As in avatar_pending.h, under
// platform::online there.)
struct netPackValue_s {
  float floatValue;
  uint32_t intValue;
  uint32_t u32Value;
};

struct netPackEntry_s {
  uint32_t type;  // netPackValueType_e
  uint32_t sizeInBits;
  uint32_t mask;
  uint32_t indexInBits;
  netPackValue_s min;
  netPackValue_s max;
  netPackValue_s range;
};

struct netPackInst_s {
  uint32_t numOfEntries;
  Ptr<netPackEntry_s> firstEntry;  // [numOfEntries]
  uint32_t sizeInBits;
  uint32_t sizeInBytes;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(netPackEntry_s) == 52 && sizeof(netPackInst_s) == 0x10);
#endif

inline constexpr uint32_t kSessionKeyCurrent = 101;

// The session workspace's current session (g_liveSessions +20, 0x82C4A4EC; read inline). (As in
// app_scene_pending.h.)
liveSessionInst_s* liveSessionsGetCurrent();

// A session's fields: its state (+12), its members (+176) and their count and keys, whether a member is connected,
// and the flag at +484. Read inline. (As in support_pinata_label_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);
int32_t liveSessionInstGetHosting(const liveSessionInst_s* session);

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// pinataactor_body_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// liveSessionGroupGetAddress(members, member) (sub_82235540), liveMsgsOutboxSendEx(...) (sub_82230E28) and
// liveSessionSendMessage(a, group, target, b, id, kind, c, buffer, size) (sub_822340F8). (As in
// support_pinata_actor_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
void liveSessionSendMessage(uint32_t a, uint32_t group, uint32_t target, uint32_t b, uint32_t id, uint32_t kind, uint32_t c, const void* buffer, uint32_t size);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40), the buffer let go (inlined), and
// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0). (As in
// support_pinata_actor_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8) and netPackCommonAvatarFrom(buffer, id, bit, a)
// (sub_822228D0): a game id packed or read; the bits it takes. (As in support_pinata_actor_pending.h and
// pinataactor_pending.h.)
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit, uint32_t a);

// netPackPinataCompressBoolTo(buffer, value, bit) (sub_824F9E18) and netPackPinataCompressBoolFrom(buffer, value, bit)
// (sub_824F9E78): a flag packed or read; the bits it takes. (As in pinataactor_pending.h.)
uint32_t netPackPinataCompressBoolTo(uint8_t* buffer, uint32_t value, uint32_t bit);
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);

// netPackPinataCompressSupportPinataTagTo(buffer, tag, bit) (sub_824F9F48): a pinata tag packed; the bits it takes.
uint32_t netPackPinataCompressSupportPinataTagTo(uint8_t* buffer, int32_t tag, uint32_t bit);

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, a, bitOffset) (sub_8224EAE0): an entry of a pack written or read at a bit offset. (As in
// pinataactor_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);

// meNetPackSetValues(entry) (sub_8224EC30) and meNetPackRecalculateBitOffsets(pack) (sub_8224ECC0): a pack's entries
// given their sizes and masks, and their bit offsets. (As in avatar_pending.h, under platform::online there.)
void meNetPackSetValues(live::netPackEntry_s* entry);
void meNetPackRecalculateBitOffsets(live::netPackInst_s* pack);

}  // namespace detip::native::net

namespace detip::native::game {

// The game session's mode (the first word of the game session block at 0x83A5A880), read inline. The game profile
// workspace meGameProfileSetMode works on is game_profile_types.h's (gameProfileGetWorkspace, game_profile.h).
int32_t gameSessionGetMode();

// meGameSessionSetMode(mode) (sub_824DACE8). (As in entity_scenecontrol_pinata_frontend_pending.h.)
void meGameSessionSetMode(uint32_t mode);

// meGameProfileClearPlayerProfile() (sub_824DA8A0), meGameProfileSetupPlayerProfile(flag) (sub_824DA7C8) and
// meGameProfileSetupCheckDeviceValidityForProfileCheck() (sub_824DAA70): nonzero when the device is fine.
void meGameProfileClearPlayerProfile();
void meGameProfileSetupPlayerProfile(uint32_t flag);
int32_t meGameProfileSetupCheckDeviceValidityForProfileCheck();

// The game profile's popup callbacks: meGameProfileSelection (sub_824DA988), meGameProfileCreationConfirmation
// (sub_824DA9C8), meGameProfileOverwriteConfirmation (sub_824DAA30), meGameProfileCreationWarnWrong (sub_824DAA58) and
// meGameProfileSelectionDone (sub_824DA9A0), as game_profile.h declares them: the answers to a choice take the pip's
// result and choice as well.
void meGameProfileSelection(void* context);
void meGameProfileCreationConfirmation(void* context, uint32_t result, uint32_t choice);
void meGameProfileOverwriteConfirmation(void* context, uint32_t result, uint32_t choice);
void meGameProfileCreationWarnWrong(void* context);
void meGameProfileSelectionDone(void* context, uint32_t result, uint32_t choice);

// gameEventCreateButtonsAndPopup(handle, pip, owner, event, callback, context) (sub_824CC290) and
// gameEventDestroyButtonsAndPopup(handle, pip, a) (sub_824CC3B8): a popup and its buttons shown and taken down. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uint32_t gameEventCreateButtonsAndPopup(uint32_t* handle, uint32_t* pip, void* owner, uint32_t event, gameEventPopupFunc callback, void* context);
void gameEventDestroyButtonsAndPopup(uint32_t* handle, uint32_t* pip, uint32_t a);

// gameAssetRefGetAid(label, aid) (sub_822215D8): the aid an asset label names. (As in entity_strategy_pending_id03.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the object of a game id, null when it is not known here. (As in
// entity_strategy_pending_id03.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameEventSendCharacter(character, aid, avatar, params, subject, args, c, d, e, f, g) (sub_824CB2B8): a character's line about
// an avatar, and gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a line of the
// character's table. (As in entity_strategy_pending_id01.h and ui_xui_ingame_avatar_pending.h.)
uint32_t gameEventSendCharacter(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* avatar, gameEventCharacterParams_s* params, void* subject, ui::uiLocTextArgList_s* args, uint32_t c, int32_t d, uint32_t e, int32_t f, uint32_t g);
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::support {

// g_happy_meter_events_frozen_flag (0x83DC25EC): nonzero while the happy meter's events are frozen. Read inline. (As in
// player_pending.h.)
int32_t supportPinataGetHappyMeterEventsFrozen();

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in ui_xui_ingame_avatar_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::entity {

// g_happy_meter_events_held_flag (0x83DC25F0): nonzero while happy meter events are held back; stage 1's avatar ui reads
// the same word as MeUiSystemInst +20784, the displays' suspension. Read inline. (As in player_pending.h.)
int32_t entityBodyPinataGetHappyMeterEventsHeld();

}  // namespace detip::native::entity

namespace detip::native::stats {

// statsActorMovementGetAnimAid0(stats, aid) (sub_8254AB50): the aid of an actor's first movement animation.
int32_t statsActorMovementGetAnimAid0(const statsCommon_s* stats, uint8_t* aid);

}  // namespace detip::native::stats

namespace detip::native::pinatascript {

// pinatascriptPlayerStatInstGetStat(stats, stat) (sub_8252A020) and pinatascriptPlayerStatInstGetAutoStat(stat, tag)
// (sub_8252A0E0). (As in player_pending.h.)
uint32_t pinatascriptPlayerStatInstGetStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat);
uint32_t pinatascriptPlayerStatInstGetAutoStat(uint32_t stat, int32_t tag);

}  // namespace detip::native::pinatascript

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38) and pinataobjGetLocNameOfStats(stats) (sub_82523B88): a tag's localised name
// and a species' name. (As in ui_xui_ingame_avatar_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);
const char16_t* pinataobjGetLocNameOfStats(const stats::statsCommon_s* stats);

}  // namespace detip::native::pinataobj

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendRenamed(avatar, name) (sub_82521238) and pinatajuiceNetSyncSendRenameProposal(avatar, name)
// (sub_82521000): a rename told to the other boxes, or proposed to the host. (The first as in
// pinataactor_pending.h.)
void pinatajuiceNetSyncSendRenamed(avatar::avatarInst_s* avatar, const char16_t* name);
void pinatajuiceNetSyncSendRenameProposal(avatar::avatarInst_s* avatar, const char16_t* name);

}  // namespace detip::native::pinatajuice
