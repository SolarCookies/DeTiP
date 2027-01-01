#pragma once

// support pinata_msg group, native: what the group's files call that has no native version yet. Declared only, with the
// guest symbol each stands for; declarations other pending headers already have are repeated word for word.
//
// Fields the original reads inline from structures with no native layout yet (the garden, the cursors, the stats
// assets' records past statsCommon_s, the live session and user tables, the tinker controller, the hunt controller's
// parameters, the XUI boxes) are accessors naming the offset or address the original uses.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::bif {

struct bifSpecInst_s;
struct dbBifSpecItem_s;

}  // namespace detip::native::bif

namespace detip::native::cursor {

struct cursorMain_s;    // the scene's cursors (+2280 of the pinata workspace)
struct cursorMarker_s;  // a cursor's marker

}  // namespace detip::native::cursor

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::live {

struct liveSessionInst_s;

}  // namespace detip::native::live

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (As in avatar_pending.h.)
appScene_s* appSceneGetActiveScene();

// The scene of the scene workspace's really active unit (+0xC64 of g_appSceneWorkspace, 0x83D26F70), the drawn one;
// null without one. Read inline. (As in award_pending.h.)
appScene_s* appSceneGetReallyActiveScene();

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// id (appSceneId_e) at +16. Read inline. (As in avatar_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (As in
// bif_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The objects the avatar owns, told when it is killed (a dsList_s of instances at +384). Read inline. (As in
// pinataactor_pending.h.)
ds::dsList_s* avatarInstGetChildren(avatarInst_s* avatar);

// A pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in bif_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::bif {

}  // namespace detip::native::bif

namespace detip::native::cursor {

// cursorMainGetCursor(cursors, key) (sub_822CC598). (As in entity_scenecontrol_misc_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// A cursor's marker (+224) and whether it is driven remotely (+1280). Read inline. (As in other pending headers.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);

// cursorMarkerSetWaitingForLiveReply(marker, waiting, a) (sub_822E05D0). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// The tinker controller's last upgrade handed out (entitySceneControlPinataTinkerInst_s.lastDinoBoneTinkered, +0x5BC,
// a tag of 723 to 725). The field is native (entity_scenecontrol_pinata_tinker_types.h), but that header brings the
// entity scene control pending declarations, which clash with this group's; read through this until they agree.
int32_t entitySceneControlPinataTinkerGetLastDinoBoneTinkered(const scene::sceneControlObjInst_s* tinker);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s a label stands for. (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameEventCreateButtonsAndPopup(handle, pip, owner, event, callback, context) (sub_824CC290). (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
uint32_t gameEventCreateButtonsAndPopup(uint32_t* handle, uint32_t* pip, void* owner, uint32_t event, gameEventPopupFunc callback, void* context);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);


// The live session of game session 0 (gameLiveSessionInst_s at 0x83A5A7A8): its mode (+8, 4 while active) and its
// liveSessionInst_s (+4). Read inline.
int32_t gameLiveSessionGetMode();
live::liveSessionInst_s* gameLiveSessionGetSession();

// Whether the garden clock's time is kept from the other boxes (the word at 0x83DC23E0, which gameLiveSessionSetMode
// sets and clears). Read inline.
int32_t gameLiveSessionGetTimeSyncBlocked();

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's scene (its +0). Read inline. (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenMainGetTopMostGardenScene() (sub_824E1158). (As in entity_avatar_pinata_bifplant_pending.h.)
app::appScene_s* gardenMainGetTopMostGardenScene();

// The garden's clock (gardenMain_s +19204). Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
const pinata::pinataClockState_s* gardenMainGetClock(const gardenMain_s* garden);

// gardenHiddenItemsGenerateNewBatchOfItems(garden) (sub_824DF8B0): a new day's batch of hidden items.
void gardenHiddenItemsGenerateNewBatchOfItems(gardenMain_s* garden);

// The garden's value as supportPinataMsg_Send_CalculateValue caches it (+52) and the scene tick it was taken at (+56).
// Read and written inline.
int32_t* gardenMainGetCachedValue(gardenMain_s* garden);
uint32_t* gardenMainGetCachedValueTick(gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// A model's asset id (its +0). Read inline. (As in avatar_pending.h.)
const uint8_t* glModelGetAid(const model::modelInst_s* model);

// glStringSearchForLastString(text, find) (sub_82227730). (As in asset_pending.h.)
const char* glStringSearchForLastString(const char* text, const char* find);

// glStringCompare(a, b) (sub_822276D0). (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

// glStringIndexOfStringI(count, table, string) (sub_822275F8): the index of the table's string that matches string
// ignoring case, -1 for none.
int32_t glStringIndexOfStringI(uint32_t count, const char* const* table, const char* string);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// The guest CRT's string functions. (As in actor_mind_pending.h, asset_pending.h and bif_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t strncat_s(char* dst, uint32_t size, const char* src, uint32_t count);
const char* strstr(const char* haystack, const char* needle);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// A session's joined flag (+12) and hosting flag (+484). Read inline.
int32_t liveSessionInstGetJoined(const liveSessionInst_s* session);
int32_t liveSessionInstGetHosting(const liveSessionInst_s* session);

// liveSessionGetNatType() (sub_8223A430): the NAT type (1 moderate, 2 strict).
int32_t liveSessionGetNatType();

// The current session (g_liveSessions +20, 0x82C4A4EC; read inline). (As in entity_strategy_pending_id01.h.)
liveSessionInst_s* liveSessionsGetCurrent();

// liveSessionGroupSendMessage(session, mode, target, a, msgId, channel, header, buffer, bits, b) (sub_82234160), with
// the header and the buffer as pointers. (As in support_pinata_label_pending.h.)
uint32_t liveSessionGroupSendMessage(liveSessionInst_s* session, uint32_t mode, uint32_t target, uint32_t a, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, uint32_t b);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40) and the buffer given back to the outbox. (As in asset_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30). (As in asset_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// The default user (the word at 0x83DBD4EC) and whether a user is signed in (g_meLiveUserGroup 0x82C4AC70 +16, 72
// bytes a user). Read inline.
uint32_t liveGetDefaultUser();
int32_t liveUserGroupIsSignedIn(uint32_t user);

// The session key of each of the nine player slots (g_pinataGiftSlotKeys, 0x83DC1F70, a byte each). Read inline.
const int8_t* liveGetPlayerSlotKeys();

}  // namespace detip::native::live

namespace detip::native::net {

// netPackPinataCompressBoolTo(buffer, value, bit) (sub_824F9E18). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
uint32_t netPackPinataCompressBoolTo(uint8_t* buffer, uint32_t value, uint32_t bit);

}  // namespace detip::native::net

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8). (As in actor_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinataactor {

// pinataactorNetSyncSendResidency(actor, resident) (sub_8250E918): a local actor's residency sent to the other boxes.
void pinataactorNetSyncSendResidency(avatar::avatarInst_s* actor, uint32_t resident);

}  // namespace detip::native::pinataactor

namespace detip::native::player {

// The player workspace at 0x83DBED4C: the local player (+4), the tutorial player (+24), the tutorial flag (+48) and the
// just for fun flag (+52). Read inline. (As in diggablesurface_pending.h and stats_pending.h.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// playerInstSendMessage(player, msg) (sub_8252C6B8). (As in award_pending.h.)
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

}  // namespace detip::native::player

namespace detip::native::support {

// Other support groups (merged at the end). supportPinataAnimalGetBaseTag (support_pinata_animal.h),
// supportPinataAStarNodeAdjustWp (support_pinata_world.h) and supportPinataSceneGetTinkerController are native; the
// files that call the first two include their headers.

// supportPinataSceneGetTinkerController() (sub_82592A50, native in support_pinata_scene.cpp): the garden's tinker
// controller, null without one. Its signature is copied from support_pinata_garden.h, which cannot be included beside
// the actor pending headers this group's support header reaches.
scene::sceneControlObjInst_s* supportPinataSceneGetTinkerController();

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8): a player's stat asked for.
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// uiLocTextGetTextById(locText, tag, name) (sub_8228DA40). (As in entity_scenecontrol_pinata_mateminigame_pending.h.)
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* tag, const char* name);

// uiXuiIngameJournalGetSectionForTag(tag, tagClass) (sub_8261B318) and uiXuiIngameJournalGetSectionParent(section)
// (sub_8261B700): the journal section of a tag, and a section's parent (63, the section count, past the root).
int32_t uiXuiIngameJournalGetSectionForTag(int32_t tag, int32_t tagClass);
int32_t uiXuiIngameJournalGetSectionParent(int32_t section);

// uiXuiSystemImageElementSetTexture(element, texture) (sub_82298600): the image element shown the texture asset's data.
// (As game/ui/ui_xui/ui_xui_system.h has it; an element is a handle, as in ui_xui_pending.h.)
using uiXuiHandle = uint32_t;
void uiXuiSystemImageElementSetTexture(uiXuiHandle element, const void* texture);

// The shared wide text buffer the XUI setters print into (0x83E9F4B0, 2048 characters).
char16_t* uiGetSharedTextBuffer();

// The guest word at 0x83DC25EC, set while the front end's, the credits' or the intro video's scene control is up: a
// live error then shows as a popup with buttons rather than a character's line. (As in entity_body_pinata_pending.h.)
uint32_t uiTutorialGetFrozen();

}  // namespace detip::native::ui
