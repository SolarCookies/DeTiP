#pragma once

// ui_xui_frontend_starmenu, native: what the star menu's front end part (stage 1 ui_xui_frontend_starmenu.cpp) calls
// that has no native version yet, beside what ui_xui_frontend_pending.h already declares. Declared only, with the guest
// symbol each stands for; a declaration another pending header already has is copied word for word (named in its
// comment).
//
// A few declarations are not guest functions but fields the original reads inline from structures with no native
// layout yet. They are accessors, with the address or offset the original reads.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_game_state_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::ui {

struct uiLocTextArgList_s;

}  // namespace detip::native::ui

namespace detip::native::app {

// appGetDeltaTick() (the ticker's DeltaTick, glTickerWorkspace +20): the frame's length. (As in ui_xui_module_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::entity {

// g_happy_meter_events_held_flag (0x83DC25F0): nonzero while happy meter events are held back. Read inline. (As in
// ui_game_pending.h.)
int32_t entityBodyPinataGetHappyMeterEventsHeld();

}  // namespace detip::native::entity

namespace detip::native::game {

// gameProfileIsAvailableForSave() (sub_824D9ED8). (As in entity_scenecontrol_pinata_frontend_pending.h.)
int32_t gameProfileIsAvailableForSave();

// gameEventSendCharacterFromTableEx(character, line, a, b, avatar, c, callback, context, args, d .. j) (sub_824CB760),
// told (context, result) when the line closes. (As in ui_xui_ingame_starmenu_pending.h; the other pending headers type
// the callback and its context as words, cut short in 64 bit.)
using gameEventResultFunc = void (*)(void* context, uint32_t result);
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, avatar::avatarInst_s* avatar, uint32_t c, gameEventResultFunc callback, void* context, ui::uiLocTextArgList_s* args, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h, uint32_t i, uint32_t j);

}  // namespace detip::native::game

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's. (As in avatar_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

struct liveSearchResult_s;
struct liveSessionInst_s;
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
struct liveSessionUser_s;

// The system link's mode (meLiveSystemLinkInst_s, the word at 0x82C4AC44): 2 while the network is linked. Read inline.
// (As in entity_scenecontrol_pinata_frontend_pending.h.)
int32_t liveSystemLinkGetMode();

// liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsClient(session) (sub_821C21A8). (As in
// ui_xui_ingame_starmenu_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);
uint32_t liveSessionInstIsClient(uint32_t session);

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own), a
// member of its member table (+176, liveSessionInstGetMembers of ui_game_pending.h; 68 bytes a member, the member's user
// at +4) and a user's flags (+12: bit 0 joined, bit 1 leaving). Read inline. (As in ui_game_shop_pending.h, which
// declares them in namespace platform::online.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
liveSessionUser_s* liveSessionGroupGetUser(liveSessionGroup_s* group, int32_t member);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);

// A session's openForJoining word (+0x1F0) and its update timer (+0x1F8, seconds). Written inline.
int32_t* liveSessionInstGetOpenForJoining(liveSessionInst_s* session);
float* liveSessionInstGetUpdateTimer(liveSessionInst_s* session);

// liveSessionGroupRemove(group, key, reason) (sub_82234920, stage 1 game/live/live_session/live_session_group.cpp): the
// member of key taken out of the session's member table.
uint32_t liveSessionGroupRemove(liveSessionGroup_s* group, uint32_t key, uint32_t reason);

// A quick search result's +56 word, the value the quick search holds against the player's level (the result's +52 is
// liveSearchResultGetSession of ui_xui_frontend_pending.h). Read inline.

}  // namespace detip::native::live

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in ui_game_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiStarMenuSaveThumbnail_s;
struct uiStarMenuSaveTexture_s;
struct uiXuiButton_s;

// The subject line's delays (0x83D1F944): [0] how long a subject shows while more wait, [1] how long it shows. Read
// inline. (As in ui_xui_ingame_journal_alerts_pending.h.)
const float* uiGetSubjectLineDelays();

// The XUI class whose objects hold a scene's hand over (its static at 0x83E9D2A0, null before it is known), and such an
// object's words: the menu handing over to a nested scene or a pip (+72) and held by the pause scene (+76). Read and
// written inline. (As in ui_xui_ingame_starmenu_pending.h.)
uiXuiClass_s* uiXuiPauseSceneClass();
void uiXuiPauseSceneSetWord(void* object, uint32_t offset, uint32_t value);

// A button's parameter word (uiXuiButton_s.unknown_250, its +592) as the pause menu uses it: a heap copy of the leaf's
// description. (As in ui_xui_ingame_starmenu_pending.h.)
Ptr<char16_t>* uiXuiButtonGetDescription(uiXuiButton_s* button);

// The bad profile state beside the ui game's hold count (the word at 0x83DC25E4). Written inline. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uint32_t* uiGameGetBadProfile();

uiPauseMenuFlags_s* uiGameGetPauseMenuFlags();

// The count of the save games the front end listed last (the word at 0x83DC35C0). Written inline.
uint32_t* uiStarMenuGetSaveGameCount();

// The two objects a save game slot holds, let go as the slot list is freed: the thumbnail's use count (+980) and its
// free flag (+964, set when the count reaches 0), and the texture's free flag (+1072). Written inline.
uint32_t* uiStarMenuSaveThumbnailGetUseCount(uiStarMenuSaveThumbnail_s* thumbnail);
uint32_t* uiStarMenuSaveThumbnailGetFreeFlag(uiStarMenuSaveThumbnail_s* thumbnail);
uint32_t* uiStarMenuSaveTextureGetFreeFlag(uiStarMenuSaveTexture_s* texture);

}  // namespace detip::native::ui
