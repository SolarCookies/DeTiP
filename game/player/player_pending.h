#pragma once

// player, native: what the native player code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native. Where another pending header
// already declares one, the declaration here is the same.
//
// Many are not guest functions but fields the original reads inline from structures with no native layout yet (the
// live sessions, the ui's scenes, the presence queues, the pinata script's stats). They are declared as accessors with
// the address or offset each stands for, and become plain field reads once those structures are native.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/desc/desc_types.h"
#include "game/draw/draw.h"
#include "game/ds/ds_types.h"
#include "game/pinatascript/pinatascript_types.h"
#include "game/player/player_types.h"
#include "game/presence/presence.h"
#include "platform/platform_online.h"
#include "platform/platform_win32.h"

// ---------------------------------------------------------------------------------------------------------------------
// Layouts of other modules' structures the player reads and writes in place (no native header has them yet)
// ---------------------------------------------------------------------------------------------------------------------

// ---------------------------------------------------------------------------------------------------------------------
// Declarations
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::ui {

struct uiLocTextArgList_s;  // a list of text arguments (stage 1 game/ui)

}  // namespace detip::native::ui

namespace detip::native::cursor {

struct cursorMain_s;  // a scene's cursors (game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message, as the native live module names it

}  // namespace detip::native::platform::online

namespace detip::native::rendermanager {

// playerProfileWildcard_Serialise(stream, wildcards) (sub_82534068; stage 1 keeps it in game/rendermanager/
// rendermanager_system/rendermanager_system_pinata.cpp): the profile's 166 wildcard flags as a loop of bools.
int32_t playerProfileWildcard_Serialise(serialise::serialiseStream_s* stream, player::playerProfileWildcards_s* wildcards);

}  // namespace detip::native::rendermanager

namespace detip::native::scene {

struct sceneMainPinataWorkspace_s;  // a scene's pinata workspace (game/scene)

}  // namespace detip::native::scene

namespace detip::native::app {

// The demo build's flag (the word at 0x82C33D48 main sets; sceneMainInitGame and the screen saver read it). Read inline.
int32_t appMainGetDemoMode();

}  // namespace detip::native::app

namespace detip::native::avatar {

// The avatar's resident flag: the byte at +1120 of the block whose address is at +2416, null when it has none (a pinata
// body's active byte). Read inline. (As in garden_pending.h.)
const uint8_t* avatarInstGetResidentFlag(const avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::challenge {

// The challenge requirements' size (1904 bytes on the guest; stage 1 game/challenge_requirement_inst.cpp), for the
// player's allocation. Native only.
uint32_t challengeRequirementInstSize();

// meInitReqsInst(reqs, aid) (sub_822BEDD8), meReleaseReqsInst(reqs) (sub_822BF4B8) and meReqsInst_Serialise(stream,
// reqs) (sub_822BFA00). The requirements start with their own aid.
void meInitReqsInst(challengeRequirementInst_s* reqs, const uint8_t* aid);
void meReleaseReqsInst(challengeRequirementInst_s* reqs);
int32_t meReqsInst_Serialise(serialise::serialiseStream_s* stream, challengeRequirementInst_s* reqs);

}  // namespace detip::native::challenge

namespace detip::native::cursor {

struct cursorMarker_s;  // a cursor's marker (stage 1 game/cursor)

// cursorMarkerShopExit(marker, a) (sub_822D8658): the marker leaves its shop. (As in
// entity_scenecontrol_pinata_garden_pending.h.)
void cursorMarkerShopExit(cursorMarker_s* marker, uint32_t a);

}  // namespace detip::native::cursor

namespace detip::native::desc {

// descAddLabel(unit, a, desc) (sub_822EED48): a label added to the description. descAddPinatascriptAvatar(object, a,
// desc) (sub_822EEDC0): the object's script avatar.
void descAddLabel(const descSaveUnit_s* unit, uint32_t a, descList_s* desc);
void descAddPinatascriptAvatar(const void* object, uint32_t a, descList_s* desc);

// The saved category volumes (0x82BF73EC, four floats: +0 sound effects, +4 speech, +8 music, +12 a fourth), owned by
// the audio volumes description. Read inline. (As in ui_xui_pinata_pending.h.)
float* descAudioVolumesGet();

// descComAdd(list, type, version) (sub_822EEFB0): a description component of the type added to the list; its data
// starts kDescComData bytes in. Null when it could not be made.
uint8_t* descComAdd(descList_s* list, uint32_t type, uint32_t version);
inline constexpr uint32_t kDescComData = 68;

}  // namespace detip::native::desc

namespace detip::native::entity {

// g_happy_meter_events_held_flag (0x83DC25F0): nonzero while happy meter events are held back. Read inline. (As in
// entity_strategy_pending_id09.h.)
int32_t entityBodyPinataGetHappyMeterEventsHeld();

}  // namespace detip::native::entity

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in garden_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameGlobalIdAreEqual(a, b) (sub_822217A8) and gameGlobalId_Serialise(stream, id) (sub_82221828): a 16 byte global
// id compared and serialised.
int32_t gameGlobalIdAreEqual(const uint8_t* a, const uint8_t* b);
int32_t gameGlobalId_Serialise(serialise::serialiseStream_s* stream, uint8_t* id);

// gameIdComplete_Serialise(stream, id) (sub_822224D8). (As in entity_avatar_pinata_home_pending.h.)
int32_t gameIdComplete_Serialise(serialise::serialiseStream_s* stream, obj::gameIdComplete_s* id);

// The game session's mode (the word at 0x83A5A880): 2 while the garden is played. Read inline. (As in
// scene_pinata_saving_pending.h.)
int32_t gameSessionGetMode();

// gameDigitalObjectsClearList() (sub_824C8890).
void gameDigitalObjectsClearList();

// gameEventSendCharacterFromTableEx (sub_824CB760) and gameEventSendCharacterFromTable (sub_824CB440): a character's
// line. (As in garden_pending.h.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// gameEventSendCharacterFromTableArgList(character, line, avatar, ingame, subject, args, keepOpen) (sub_824CB508). (As
// in game_event_send.h.)
uint32_t gameEventSendCharacterFromTableArgList(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, void* ingame, void* subject, ui::uiLocTextArgList_s* args, uint32_t keepOpen);

// gameEventSendPinataScript(award, accepted, a) (sub_824CA9A0): an award's acceptance told to the game's events.
void gameEventSendPinataScript(const award::awardId_s* award, uint32_t accepted, uint32_t a);

// A word of the live game's main loop (0x83A59028, set while it waits; gameLiveMainSetWaitMode and the other
// gameLiveMain steps write it) that holds back the played time points. Read inline.
int32_t gameLiveMainGetWaiting();

}  // namespace detip::native::game

namespace detip::native::gl {

// glTickerWorkspace_s.secs (the float at 0x83D30254): the frame's length in seconds. Read inline. (As in
// asset_pending.h.)
float glTickerGetSecs();

// glStringGetStaticBuffer's buffer (0x83E9ECB0, 2048 bytes): the scratch text other callers format into. (As in
// entity_state_pinata_perch_pending.h.)
char* glStringGetStaticBuffer();

// glStringCompare(a, b) (sub_822276D0). (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// wcsncpy_s(dst, size, src, count) (sub_82ADE758). (As in entity_avatar_pinata_crate_pending.h.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in
// garden_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

struct liveSessionInst_s;  // a session of the session workspace (stage 1 game/live)
struct netPackInst_s;      // a net pack
struct liveSessionUser_s;  // a user of a session's group (stage 1 game/live)

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of group 0 at +20, null for none. (As in
// garden_pending.h.)
liveSessionInst_s* liveSessionsGetGroupZero();

// A session's state at +12 and its word at +484, set on the box that hosts it. (As in garden_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// A session's word at +492, set while it is a multiplayer game (as in entity_scenecontrol_misc_pending.h), and its word
// at +456, set while the session counts full garden time. Read inline.
int32_t liveSessionInstGetMultiplayer(const liveSessionInst_s* session);
int32_t liveSessionInstGetTimed(const liveSessionInst_s* session);

// The box's local user group (the word at 0x82C4AC70 +4, -1 for none; as in cursor_pending.h) and a user's sign in
// state (+56 of its 72 bytes from 0x82C4AC80; 2 signed in to Live; as in scene_pinata_saving_pending.h). Read inline.
int32_t liveGetLocalUserGroup();
int32_t liveUserGroupGetUserState(uint32_t user);

// liveSessionInstIsClient(session) (sub_821C21A8). (As in garden_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// liveSessionGroupUserIsSet(session, key) (sub_8223A208; as in entity_scenecontrol_pinata_competition_pending.h) and
// liveSessionGroupGetUser(session, key) (sub_8223A1B0), and whether a user is a guest (its word at +24). Read inline.
int32_t liveSessionGroupUserIsSet(uint32_t session, uint32_t key);
liveSessionUser_s* liveSessionGroupGetUser(uint32_t session, uint32_t key);
uint32_t liveSessionUserGetGuest(const liveSessionUser_s* user);

// The header pack of a live message (liveMsgsInst, 0x83D3C9B8), whose first field is the message id. (As in
// asset_pending.h.)
netPackInst_s* liveMsgsInstGetHeaderPack();

// A session's type (+0, 1 on the box that hosts it) and its own member's key (+508; as in avatar_pending.h), and
// whether the member of a key is connected (its connection at +4 of its 68 bytes from +176, bit 0 of that one's +12; as
// in garden_pending.h). Read inline.
int32_t liveSessionInstGetType(const liveSessionInst_s* session);
uint8_t liveSessionInstGetOwnMember(const liveSessionInst_s* session);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);

// A session's members (+176; as in garden_pending.h) and the 64 bit id of a member's user (the member's +4, its +16).
// Read inline.
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
uint64_t liveSessionInstGetMemberXuid(liveSessionInst_s* session, int32_t member);

// liveSessionInstIsInactive(session) (sub_8223A058), liveSessionInstIsUserLocal(session, key) (sub_821C2210; as in
// entity_avatar_pinata_bifplant_pending.h) and liveSessionInstIsHosting(session) (sub_821C2158; as in
// garden_pending.h).
uint32_t liveSessionInstIsInactive(uint32_t session);
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionGroupUserGetTag(session, key) (sub_8223A330): a member's gamertag. (As in
// entity_scenecontrol_pinata_competition_pending.h.)
const char16_t* liveSessionGroupUserGetTag(uint32_t session, uint32_t key);

// liveSessionKicked_s: an entry of the sessions' kicked list (16 bytes): the kicked member's id and the seconds before
// it may join again.
struct liveSessionKicked_s {
  uint64_t id;
  float wait;
  uint8_t unknown_0C[4];
};

// The sessions' kicked list (0x82C4A4B8, 0x20 before g_liveSessions: a dsList2_s of liveSessionKicked_s). Read and written
// inline.
ds::dsList2_s* liveSessionsGetKickedList();

// liveSessionGroupRemoveByKeyOrAddress(members, key, address, reason) (sub_82234858): a member removed from the session.
uint32_t liveSessionGroupRemoveByKeyOrAddress(liveSessionGroup_s* group, uint32_t key, const liveNetworkAddress_s* address, uint32_t reason);

// liveSessionInstIsActive(session) (sub_82239F10). (As in entity_scenecontrol_pinata_competition_pending.h.)
int32_t liveSessionInstIsActive(uint32_t session);

// liveSessionGroupSendMessage(session, mode, target, a, msgId, channel, header, buffer, bits, b) (sub_82234160). (As in
// garden_pending.h.)
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t mode, uint32_t target, uint32_t a, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, uint32_t b);

}  // namespace detip::native::live

namespace detip::native::net {

// A pack's size in bits (its word at +8). (As in asset_pending.h.)
uint32_t netPackInstGetBits(const live::netPackInst_s* pack);

// The common workspace's session key pack (0x83D3CC18), a session key byte. (As in
// entity_scenecontrol_pinata_store_pending.h.)
live::netPackInst_s* netPackGetCursorMemberPack();

// netPackCommonCompressSessionKeyFrom(buffer, key, bit) (sub_8224E8C8): a session key read; the bits read. (As in
// support_pinata_label_pending.h.)
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);

// netPackCommonStringFrom(text, size, buffer, bit) (sub_8224DF98): a string of at most size bytes read; the bits read.
// (As in support_pinata_label_pending.h.)
void netPackCommonStringFrom(char* text, uint32_t size, const uint8_t* buffer, uint32_t* bit);

// The award id's pack (0x83DBD554, a 64 bit id; its bits, the word at +8, set how many ids a startup packet holds).
// Read inline.
live::netPackInst_s* netPackGetAwardIdPack();

// netPackPinataCompressBoolTo(buffer, value, bit) (sub_824F9E18): a flag written; the bits written. (As in
// entity_avatar_pinata_biftree_pending.h.)
uint32_t netPackPinataCompressBoolTo(uint8_t* buffer, uint32_t value, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user, else
// key unchanged. (As in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinata {

struct pinataClockState_s;  // the garden clock (stage 1 game/pinata)

// The clock state's +12: the seconds the clock moved this frame. Read inline. (As in generator2_pending.h.)
float pinataClockStateGetSecondsDelta(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::pinatascript {

// pinatascriptPlayerStatInstInit() (sub_82529290), pinatascriptPlayerStatInstClear(stats, clearTools) (sub_825293B0)
// and pinatascriptPlayerStatInst_Serialise(stream, stats) (sub_8252A148).
pinatascriptPlayerStatInst_s* pinatascriptPlayerStatInstInit();
void pinatascriptPlayerStatInstClear(pinatascriptPlayerStatInst_s* stats, uint32_t clearTools);
int32_t pinatascriptPlayerStatInst_Serialise(serialise::serialiseStream_s* stream, pinatascriptPlayerStatInst_s* stats);

// pinatascriptPlayerStatInstGetStat(stats, stat) (sub_8252A020), ...SetStat(stats, stat, value, send, player)
// (sub_82529560), ...IncrementStat(stats, stat, player) (sub_82529FA8) and ...GetAutoStat(stat, tag) (sub_8252A0E0):
// the stat of an auto stat for a tag.
uint32_t pinatascriptPlayerStatInstGetStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat);
uint32_t pinatascriptPlayerStatInstSetStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat, uint32_t value, uint32_t send, player::playerInst_s* player);
uint32_t pinatascriptPlayerStatInstIncrementStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat, player::playerInst_s* player);
uint32_t pinatascriptPlayerStatInstGetAutoStat(uint32_t stat, int32_t tag);

// The stats a change is sent to the other boxes for (a byte per stat at 0x82BB9558, constant data of the original). Read
// inline. (support_pinata_msg.h names the same address the obstacle tags, supportPinataObstacleTags.)
inline constexpr uint32_t kPinataScriptPlayerStats = 9388;
const uint8_t* pinatascriptPlayerStatGetSendsNet();

// A stat's width in bits (the word per stat at 0x820DA940, constant data of the original). Read inline.
uint32_t pinatascriptPlayerStatGetWidth(uint32_t stat);

// pinatascriptPlayerActivityInstInit() (sub_82529218): a new activity tracker.
pinatascriptPlayerActivityInst_s* pinatascriptPlayerActivityInstInit();

}  // namespace detip::native::pinatascript

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38). (As in entity_avatar_pinata_bag_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::scene {

// The cursors of a scene's pinata workspace (its cursor targets, +2280). (As in entity_scenecontrol_misc_pending.h.)
cursor::cursorMain_s* scenePinataGetCursorMain(sceneMainPinataWorkspace_s* pinata);

}  // namespace detip::native::scene

namespace detip::native::serialise {

// The save and load manager's object just read (0x82C54BF8 +0xB0, loadedObject: what objFactoryLoadFromStream filed
// under its scene). Read inline.
const obj::objInst_s* serialiseManagerGetLoadedObject();

}  // namespace detip::native::serialise

namespace detip::native::support {

// The competition workspace (g_supportPinataCompetitionWorkspace, 0x83D1BE08): a word set while a competition runs
// (+12) and its stage (+16, nonzero for the final; as in ui_xui_ingame_competition_pending.h). Read inline.
int32_t supportPinataCompetitionIsRunning();
uint32_t supportPinataCompetitionGetStage();

// g_happy_meter_events_frozen_flag (0x83DC25EC, the ui can do sets' +516): nonzero while the happy meter's events are
// frozen. Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
int32_t supportPinataGetHappyMeterEventsFrozen();

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8): a player's stat asked for. (As in
// support_pinata_msg_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiXuiScene_s;  // an XUI scene (stage 1 game/ui)

// The experience bar's wedges per level (g_experienceBarWedgesPerLevel, the word at 0x83D1FB40), the divisor of the
// points per level past the points table. Read inline.
uint32_t uiGameGetExperienceBarWedgesPerLevel();

// The pads' huds (from 0x83E9A1BC) and their count (the byte at 0x83E9A1C0). Read inline. (As in
// support_pinata_shop_pending.h.)
uiXuiScene_s* uiGamePadHudGet(uint32_t pad);
uint8_t uiGamePadHudGetCount();

// XuiClassPinataGamerTag::SetRank(tag) (sub_825BCCA8): the tag's rank shown again. (As in
// ui_xui_class_pinata_views.h.)
struct uiXuiGamerTag_s;
void XuiClassPinataGamerTag__SetRank(uiXuiGamerTag_s* self);

// uiGameShopUnlockablesManagerInstInit() (sub_825B1190), ...Release(manager) (sub_825B1360) and ...Save(manager, a,
// desc) (sub_825B1F88): a profile's shop unlockables.
uiGameShopUnlockablesManagerInst_s* uiGameShopUnlockablesManagerInstInit();
void uiGameShopUnlockablesManagerInstRelease(uiGameShopUnlockablesManagerInst_s* manager);
void uiGameShopUnlockablesManagerInstSave(uiGameShopUnlockablesManagerInst_s* manager, uint32_t a, desc::descList_s* desc);

// uiGameShopUnlockablesNetSyncHandleUnlockSingleItem(msg, msgOffset) (sub_825B28E0): an item another machine unlocked.
// (As in ui_game_shop.h.)
void uiGameShopUnlockablesNetSyncHandleUnlockSingleItem(const platform::online::liveMsg_s* msg, uint32_t msgOffset);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg (sub_825B5128) and uiLocTextArgListRelease
// (sub_825B4F78). (As in garden_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// The signed in user of the ui system (MeUiSystemInst +0x2C, the word at 0x83DBD4EC); its low byte is the controller
// the presence is written for. Read inline. (As in asset_pending.h.)
uint32_t uiSystemInstGetUserIndex();


// HarvestMenu::MeUpdateAcceptAbility() (sub_826029D8). (As in ui_xui_ingame_experiencebar.h.)
void HarvestMenu__MeUpdateAcceptAbility();

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// A saved alert's kind (its first word; 5 the mail) and its size in bytes (its second word). Read inline.
int32_t uiGameAlertSavedGetKind(const uiGameAlertSaved_s* alert);
uint32_t uiGameAlertSavedGetSize(const uiGameAlertSaved_s* alert);

// uiGameAlertSavedDupe(alert) (sub_825AD5E0): a glMemAlloc'd copy of the alert.
uiGameAlertSaved_s* uiGameAlertSavedDupe(const uiGameAlertSaved_s* alert);

// PlayerConversationsItem::Serialise(stream, item) (sub_8261ADD8; stage 1 game/ui/ui_xui/ui_xui_ingame/
// ui_xui_ingame_journal/ui_xui_ingame_journal_villagegossip.cpp).
int32_t PlayerConversationsItem_Serialise(serialise::serialiseStream_s* stream, player::playerConversationsItem_s* item);

}  // namespace detip::native::ui

namespace detip::native::xnet {

// XNetRandom(buffer, size) (sub_82938670): size random bytes. (As in pinatajuice_pending.h.)
void XNetRandom(uint8_t* buffer, uint32_t size);

}  // namespace detip::native::xnet

namespace detip::native::requirements {

struct reqAnimal_Structure_s;  // a requirement's data (game/requirements)

}  // namespace detip::native::requirements
