#pragma once

// support_pinata_shop, native: what the shop, service, permissions, xui, challenges and contract files call that has no
// native version yet. Declared only, with the guest symbol each stands for; they get their definitions when their
// modules go native. Fields the original reads inline from structures with no native layout yet (cursors and their
// markers, players, live sessions, the garden, the content files, the XUI objects) are declared as accessors with the
// offset or address the original uses. Declarations other pending headers already have are repeated word for word.
//
// The network messages go through the game's live and net modules (as in asset_pending.h and pinataactor_pending.h):
// their packs decide the bits on the wire, and a value handed to a pack is a host number where the guest's was a big
// endian word.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers_ida.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/traps_manager/traps_manager.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;     // a player's cursor (stage 1 game/cursor)
struct cursorMain_s;     // a scene's cursors (the pinata workspace's +2280)
struct cursorMarker_s;   // a cursor's marker, the token the cursor carries (the cursor's +224)
struct cursorDisplay_s;  // the avatar display a cursor opens

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbTexture_s;

}  // namespace detip::native::db

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataHunterInst_s;       // the hunter's controller
struct entitySceneControlPinataSlotMachineInst_s;  // the slot machine shop's controller

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::fs {

struct FSObject_s;

}  // namespace detip::native::fs

namespace detip::native::game {

struct gameIdPatchupTask_s;  // a task run once a game id's object is known here

}  // namespace detip::native::game

namespace detip::native::pinata {

struct pinataClockState_s;  // a garden's clock

}  // namespace detip::native::pinata

namespace detip::native::pinataactor {

struct pinataactorSpeechPhrase_s;  // a phrase being spoken (game/pinataactor)

}  // namespace detip::native::pinataactor

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

struct playerInst_s;  // a player

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneControlObjInst_s;
using sceneControl_s = sceneControlObjInst_s;
struct sceneMainPinataWorkspace_s;
using scenePinata_s = sceneMainPinataWorkspace_s;
struct scenePinataFoodSource_s;
struct sceneSfxUnit_s;

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;
struct statsManagerUnit_s;

}  // namespace detip::native::stats

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with
struct uiXuiSystem_s;       // the XUI system
struct uiXuiObject_s;       // any XUI object
struct uiXuiScene_s;        // an XUI scene of the game's ui classes
struct uiXuiClass_s;        // an XUI class
struct uiShopDisplayBox_s;  // a shop's display box (ShopDisplayBox)
struct uiXuiHtmlText_s;     // the html a text element shows

}  // namespace detip::native::ui

namespace detip::native::app {

// The scene workspace's units (0x83D26F70, five of 504 bytes from +144): a unit's scene (+4) and its scene type
// (appSceneId_e, +16). Read inline. (As in pinataactor_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The scene workspace's flags a kick from a trap garden sets: the garden is to be refreshed (+3280) and the menu closed
// (+3256). Written inline.
uint32_t* appSceneWorkspaceGetRefreshFlag();
uint32_t* appSceneWorkspaceGetMenuFlag();

// appScenePop(scene, a) (sub_821C9C38): the scene asked to leave the stack.
uint32_t appScenePop(appScene_s* scene, uint32_t keepJobs);

// appMainFileUnitInit(userIndex, driveName, data, creationFlags, cacheSize, maxFileSize, saveThumbnailContentData,
// saveThumbnailContentDataSize) (sub_821C6830). (As in scene_pinata_saving_pending.h.)
appMainFileUnit_s* appMainFileUnitInit(uint32_t userIndex, const char* driveName, const platform::ContentData_s* data, uint32_t creationFlags, uint32_t cacheSize, uint32_t maxFileSize, const void* saveThumbnailContentData, uint32_t saveThumbnailContentDataSize);

// appMainFileLoadOpenFile(unit, name, a, b) (sub_821C55C0): a file of the package opened to be read.
appMainFileSubUnit_s* appMainFileLoadOpenFile(appMainFileUnit_s* unit, const char* fileName);

// A file unit's mode (+0x3B8, 29 when the device is full), its close flag (+0x3C4) and its users (+0x3D4); a sub unit's
// mode (+0x0C) and close flag (+0x430). Read and written inline. (As in scene_pinata_saving_pending.h.)
int32_t appMainFileUnitGetMode(const appMainFileUnit_s* unit);
int32_t& appMainFileUnitFlagForClose(appMainFileUnit_s* unit);
uint32_t& appMainFileUnitCounter(appMainFileUnit_s* unit);
int32_t appMainFileSubUnitGetMode(const appMainFileSubUnit_s* subUnit);
int32_t& appMainFileSubUnitFlagForClose(appMainFileSubUnit_s* subUnit);

}  // namespace detip::native::app

namespace detip::native::platform::online {

// XTS_TaskClose(task) (sub_82A74888): an online task let go.
uint32_t TaskClose(uint32_t task);

}  // namespace detip::native::platform::online

namespace detip::native::cursor {

// cursorMainGetCursor(cursors, key) (sub_822CC598). (As in pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// cursorMainGetWorkspace(scene) (sub_821F6840): the scene's cursors; and their two cursors (+20 the local one, +24 the
// second player's). Read inline.
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);
cursorInst_s* cursorMainGetLocalCursor(const cursorMain_s* cursors);
cursorInst_s* cursorMainGetSecondCursor(const cursorMain_s* cursors);

// A cursor's fields: its scene (+108), the session key byte of its player (+172), its marker (+224), its display
// (+220, the avatar it points at its +12) and its position (+3924). Read inline. (All but the scene as in the
// entity and pinataactor pending headers.)
app::appScene_s* cursorInstGetScene(const cursorInst_s* cursor);
uint8_t cursorInstGetBox(const cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
cursorDisplay_s* cursorInstGetDisplay(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorDisplayGetAvatar(const cursorDisplay_s* display);
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);

// cursorMarker_s fields read inline: its cursor (+8). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
cursorInst_s* cursorMarkerGetCursor(const cursorMarker_s* marker);

// cursorMarkerGetActiveToken(marker) (sub_822DF958), cursorMarkerSetWaitingForLiveReply(marker, waiting, a)
// (sub_822E05D0) and cursorMarkerRecoil(marker, a, b) (sub_822DDD20). (As in
// entity_scenecontrol_pinata_gardenparts_pending.h.)
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);

// cursorInstSetPosAndRot(cursor, pos, rot, a) (sub_822C9F98). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t a);

// cursorMarkerGetPickedUp(marker) (sub_822DF9D0): the avatar the marker holds; cursorMarkerHandleProcessingReply(marker,
// granted) (sub_822DFA20); cursorMarkerInitShopDisplayBox(marker) (sub_822E0030); cursorMarkerCloseStarMenu(marker)
// (sub_822E09B8); cursorMarkerNetSyncSendAck(cursor) (sub_822D67C0); cursorOpenTool(cursor, a, b) (sub_822CC638).
avatar::avatarInst_s* cursorMarkerGetPickedUp(cursorMarker_s* marker);
void cursorMarkerHandleProcessingReply(cursorMarker_s* marker, uint32_t granted);
void cursorMarkerInitShopDisplayBox(cursorMarker_s* marker);
void cursorMarkerCloseStarMenu(cursorMarker_s* marker);
void cursorMarkerNetSyncSendAck(cursorInst_s* cursor);
uint32_t cursorOpenTool(cursorInst_s* cursor, uint32_t type);

// The marker's shop calls: cursorMarkerShopUnBillAll (sub_822D9D90), ...PerformMarkupInterfaceActions(marker, avatar,
// a, b, first) (sub_822D77D0), ...UpdateCheckOutButton(marker, avatar, mode) (sub_822D8BA8),
// ...UpdateUIForCalloutMarkup(marker, avatar) (sub_822D8588), ...ShowUnmarkSpeech (sub_822D90C8),
// ...DebugOrHunterPlacementComplete (sub_822D9AA8), ...HandleItemOnListBeingRemoved(marker, data, avatar, service)
// (sub_822D9B30), ...BillPlayerForSelectedItem (sub_822D9890), ...PerformSpecialPostPlacementAction (sub_822D6D50) and
// ...UnMarkItemForDoctorOrTinker(marker, avatar, a) (sub_822D82D0).
void cursorMarkerShopUnBillAll(cursorMarker_s* marker);
void cursorMarkerShopPerformMarkupInterfaceActions(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t first);
void cursorMarkerShopUpdateCheckOutButton(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t mode);
void cursorMarkerShopUpdateUIForCalloutMarkup(cursorMarker_s* marker, avatar::avatarInst_s* avatar);
void cursorMarkerShopShowUnmarkSpeech(cursorMarker_s* marker);
void cursorMarkerShopDebugOrHunterPlacementComplete(cursorMarker_s* marker);
void cursorMarkerShopHandleItemOnListBeingRemoved(cursorMarker_s* marker, int32_t data, avatar::avatarInst_s* avatar, uint32_t service);
void cursorMarkerShopBillPlayerForSelectedItem(cursorMarker_s* marker);
void cursorMarkerShopPerformSpecialPostPlacementAction(cursorMarker_s* marker);
int32_t cursorMarkerShopUnMarkItemForDoctorOrTinker(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t remote);

}  // namespace detip::native::cursor

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataTinker_meRemoveFromTinkerList(tinker, avatar) (sub_8240F5D0): the avatar off the tinker's
// list; native in entity_scenecontrol_pinata_tinker.cpp, declared with its definition's signature (the tinker's
// controller, whose first part is the scene control). (The slot machine's
// entitySceneControlPinataSlotMachineHandleAccessoryReply and meGetDisplayBoxSpeechForShortcutted are native in
// entity_scenecontrol_pinata_slotmachine.h.)
struct entitySceneControlPinataTinkerInst_s;
void entitySceneControlPinataTinker_meRemoveFromTinkerList(entitySceneControlPinataTinkerInst_s* inst, avatar::avatarInst_s* avatar);

// entitySceneControlDoctorRemoveFromHealList(avatar) (sub_823C6930): native in entity_scenecontrol_pinata_doctor.h, whose
// headers clash with the scene types this module includes; declared here with its definition's signature until the
// consolidation lets that header be included.
void entitySceneControlDoctorRemoveFromHealList(avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// entityAvatarPinataSeedHoleSetShopSeed(hole, seed) (sub_82360778): a bought seed given the seed hole it goes in.
// entityAvatarPinataSignpost_meSwitchGardenScene(signpost) (sub_82361D88): the garden scene the signpost leads to
// switched to. entityAvatarPinataSlotMachineInitAccessoryList(machine) (sub_82367668) and
// _entityAvatarPinataSlotMachineSetSlotMachineAbilities(machine, a) (sub_82363860).
void entityAvatarPinataSeedHoleSetShopSeed(avatar::avatarInst_s* hole, avatar::avatarInst_s* seed);
void entityAvatarPinataSignpost_meSwitchGardenScene(avatar::avatarInst_s* signpost);
void entityAvatarPinataSlotMachineInitAccessoryList(avatar::avatarInst_s* machine);
void _entityAvatarPinataSlotMachineSetSlotMachineAbilities(avatar::avatarInst_s* machine, uint32_t a);

// The slot machine's wait for the host (+6060). Written inline. (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
uint32_t* entityAvatarPinataSlotMachineGetAwaitingHost(avatar::avatarInst_s* machine);

}  // namespace detip::native::entity

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// avatarInstGetJuice(obj): the avatar's juice (+120). (As in actor_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);

// A byte of the block at +2416 of a pinata avatar (its body), and its resident flag (the byte at +1120 of that block,
// null when there is none). Read inline. (As in avatar_pending.h.)
uint8_t avatarInstGetBodyByte(const avatarInst_s* avatar, uint32_t offset);
const uint8_t* avatarInstGetResidentFlag(const avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendBatchOwnerChangeToGarden(buffer, bits) (sub_825216F8): the owner change of a packed batch of
// avatars sent. pinatajuiceStatusGetUserDefinedNameAndStatus(juice) (sub_82523648): the name the player gave, null
// for none.
void pinatajuiceNetSyncSendBatchOwnerChangeToGarden(const uint8_t* buffer, uint32_t bits);
const char16_t* pinatajuiceStatusGetUserDefinedNameAndStatus(const pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

namespace detip::native::action {

// actionNetSyncSendAbility(avatar, ability, on) (sub_822AF288): an avatar's ability sent to the other boxes.
void actionNetSyncSendAbility(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t on);

}  // namespace detip::native::action

namespace detip::native::garden {

struct gardenMain_s;        // a garden
struct gardenShopBorder_s;  // the shop's border, a ShopBorder XUI scene (game/garden/garden.h)

// gardenMainGetGarden() (sub_824E10D8), gardenMainGetGardenScene() (rex_gardenMainGetGardenScene_824E1120),
// gardenMainGetTopMostGardenScene() (sub_824E1158) and a garden's scene (+0). (As in the avatar, scene and pinatajuice
// pending headers.)
gardenMain_s* gardenMainGetGarden();
app::appScene_s* gardenMainGetGardenScene();
app::appScene_s* gardenMainGetTopMostGardenScene();
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's budget: gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8), gardenBudgetAddTag (sub_824DCCA8),
// gardenBudgetRemoveTag (sub_824DCEE8) and gardenBudgetGetCanBuyFromShop(tag) (sub_824DD5D8). (The first three as in
// bif_pending.h and pinatajuice_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);
void gardenBudgetAddTag(int32_t tag, int32_t tagClass);
void gardenBudgetRemoveTag(int32_t tag, int32_t tagClass);
int32_t gardenBudgetGetCanBuyFromShop(int32_t tag);

// The garden's doctor (+19408) and tinker (+19416) controllers. Read inline. (The doctor's as in
// entity_scenecontrol_pinata_dastardos_pending.h.)
scene::sceneControl_s* gardenMainGetDoctorController(const gardenMain_s* garden);
scene::sceneControl_s* gardenMainGetTinkerController(const gardenMain_s* garden);

// A garden shop's budget entry (+19504, 40 bytes a shop), which the totem piece bought clears. Written inline. (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
int32_t* gardenMainGetShopBudgetEntry(gardenMain_s* garden, int32_t shop);

// The garden's clock state (+19204), for supportPinataTimeIsBetweenHours. Read inline.
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);

// gardenShopExitShopping(garden, cursor, how, a) (sub_824E8888) and gardenShopGetShopBorder(garden) (sub_824E8AB0). (As
// in entity_scenecontrol_pinata_slotmachine_pending.h.)
void gardenShopExitShopping(gardenMain_s* garden, cursor::cursorInst_s* cursor, uint32_t how, uint32_t a);
gardenShopBorder_s* gardenShopGetShopBorder(gardenMain_s* garden);

// gardenTotemPoleTryAddHead(garden, tag, a, b, c) (sub_824E8D58): a head put on the totem pole.
avatar::avatarInst_s* gardenTotemPoleTryAddHead(gardenMain_s* garden, int32_t tag, avatar::avatarInst_s* head, int32_t sayIt, int32_t setStat);

}  // namespace detip::native::garden

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8). (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameIdPatchupAddTask(id, slot, callback, userData) (sub_82221B28; native in game/game_id/game_id_patchup.cpp): the
// callback run once the id's object is known here. The shop's callback is meBuyItemPatchupCallback (the avatar, the
// id, the cursor it was given as the user data).
using gameIdPatchupCallback = void (*)(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData);

// gameEventSendCharacterFromTableEx(character, line, a, avatar, allsObj, b, callback, context, args, c, d, e, f, g, h,
// i) (sub_824CB760): a character's line from its table as a picture in picture question, the callback told when it is
// answered, with its context.
using gameEventPipFinishedFunc = void (*)(const uint32_t* context);
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint64_t a, avatar::avatarInst_s* avatar, void* allsObj, uint32_t b, gameEventPipFinishedFunc callback, const uint32_t* context, ui::uiLocTextArgList_s* args, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint64_t g, uint32_t h, uint64_t i);

// gameProfileIsAvailableForSave() (sub_824D9ED8). (As in the entity pending headers.)
int32_t gameProfileIsAvailableForSave();

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::live {

struct liveSessionInst_s;  // a session of the session workspace (stage 1 game/live)
struct liveMsgAddress_s;   // a machine's address
struct liveMsg_s;          // a received live message
struct netPackInst_s;      // a net pack table

// The session instance of a session key (the current one for 101), null for none, and its fields. (As in
// asset_pending.h.)
liveSessionInst_s* liveSessionsGetInstance(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveMsgAddress_s* liveSessionInstGetHostAddress(liveSessionInst_s* session);
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);


// A session's shop flag (+484): set while the shop runs only on this box. Read inline.
int32_t liveSessionGetShopLocal(const liveSessionInst_s* session);

// A live user's session key byte (+56104 of the user a message handler is given). Read inline.
uint8_t liveUserGetSessionKey(const void* user);

// liveSessionGroupGetAddress(members, member) (sub_82235540). (As in asset_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId, channel, data, buffer, bits, e) (sub_822342A0): a
// message with its fixed data and its packed buffer sent to one box.
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, void* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* data, const void* buffer, uint32_t bits, uint32_t e);

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28). (As
// in asset_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// liveSessionSendMessage(a, group, member, b, msgId, channel, data, buffer, size) (sub_822340F8): a message with its
// fixed data sent to a member.
void liveSessionSendMessage(uint32_t a, uint32_t group, uint32_t member, uint32_t b, uint32_t msgId, uint32_t channel, const void* data, const void* buffer, uint32_t size);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40) and the buffer let go (inlined). (As in asset_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

// liveMsgsInstUnpackUsingStaticBufferForEx(src, data, extra, extraBitsPtr, bitOffset) (sub_822308F0; native in
// game/live): a message's bytes unpacked, its fixed data into data, the rest of its bits into extra and the count of
// those into extraBitsPtr when they are given.
void liveMsgsInstUnpackUsingStaticBufferForEx(const uint8_t* src, void* data, uint8_t* extra, uint32_t* extraBitsPtr, uint32_t bitOffset);

// The header pack of a live message (0x83D3C9B8), whose first field is the message id. (As in asset_pending.h.)
netPackInst_s* liveMsgsInstGetHeaderPack();

// liveSessionInstIsHosting(session) (sub_821C2158), liveSessionInstIsClient(session) (sub_821C21A8) and
// liveSessionInstIsUserLocal(session, key) (sub_821C2210). (As in the pinataactor, avatar and pinatajuice pending
// headers.)
uint32_t liveSessionInstIsHosting(uint32_t session);
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// Whether the user group's slot of a user holds a user, and liveUserGroupGetSessionKey(user, sessionKey)
// (sub_8223EA30). (As in pinataactor_pending.h.)
int32_t liveUserGroupIsUserSet(uint32_t user);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// liveUserGroupIsDefaultUserSignedInLive() (sub_8223EB58), the user group's signed in user (g_meLiveUserGroup +4, -1
// for none) and a user's sign in state (+72 + user * 72; 2 signed in to Live). Read inline.
int32_t liveUserGroupIsDefaultUserSignedInLive();
int32_t liveUserGroupGetSignedInUser();
int32_t liveUserGroupGetUserState(uint32_t user);

// liveSessionGroupUserGetTag(session, key) (sub_8223A330): a member's gamer tag. (Declared under ui in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
const char16_t* liveSessionGroupUserGetTag(uint32_t session, uint32_t key);


}  // namespace detip::native::live

namespace detip::native::net {

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998), netPackInstCompressFrom (sub_8224EAE0) and a
// pack's size in bits (its +8). (As in asset_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);
uint32_t netPackInstGetBits(const live::netPackInst_s* pack);

// The bits a pack's first entry takes (its netPackEntry_s +4). Read inline.
uint32_t netPackInstGetFirstEntryBits(const live::netPackInst_s* pack);

// netPackPinataCompressBoolTo(buffer, value, bit) (sub_824F9E18) and ...From (sub_824F9E78): a flag; the bits written or
// read. (The second as in pinataactor_pending.h.)
uint32_t netPackPinataCompressBoolTo(uint8_t* buffer, uint32_t value, uint32_t bit);
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);

// netPackCommonCompressSessionKeyFrom(buffer, key, bit) (sub_8224E8C8) and netPackCommonCompressLocalSessionKeyTo
// (buffer, bit) (sub_8224E7C8): a session key, the local user's when written; the bits. (The first as in
// pinataactor_pending.h.)
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);
uint32_t netPackCommonCompressLocalSessionKeyTo(uint8_t* buffer, uint32_t bit);

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8) and netPackCommonAvatarFrom(buffer, id, bit, a)
// (sub_822228D0): an object's game id; the bits. (As in avatar_pending.h and pinataactor_pending.h.)
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit, uint32_t a);

// The pinata net workspace's packs (g_netPackPinataWorkspace, 0x83DBE370): the flag (+80), a service (+112), a
// service's user key (+128), a tag (+272), a user (+320), an accessory's colour (+416), the 32 bit value (+432) and the
// count (+464). (The tag, value and count ones as in the pinataactor and asset pending headers.)
live::netPackInst_s* netPackGetPinataBoolPack();
live::netPackInst_s* netPackGetPinataServicePack();
live::netPackInst_s* netPackGetPinataServiceKeyPack();
live::netPackInst_s* netPackGetPinataTagPack();
live::netPackInst_s* netPackGetPinataUserPack();
live::netPackInst_s* netPackGetPinataColourPack();
live::netPackInst_s* netPackPinataGetValuePack();
live::netPackInst_s* netPackGetPinataRequirementsPack();

// The session key pack (0x83D3CC18), the maths library's pack a shop item's x and z go through (0x82C4DC50 + 1888) and
// the shop's own packs (support's statics at 0x83DC1F80: a rotation angle at +0, a callout's properties at +16), set up
// with the other packs outside the support files.
live::netPackInst_s* netPackGetSessionKeyPack();
live::netPackInst_s* mlNetGetPosXZPack();
live::netPackInst_s* netPackGetShopAnglePack();
live::netPackInst_s* netPackGetShopPropertiesPack();

}  // namespace detip::native::net

namespace detip::native::ml {

// mlNetPosXZCompressTo(buffer, pos, bit, scene, full) (sub_822489B0) and ...From (sub_82248AA8): a position's x and z
// for the scene; the bits. mlNetRotCompressTo(buffer, rot, bit) (sub_82248DA8): a rotation; the bits.
uint32_t mlNetPosXZCompressTo(uint8_t* buffer, const mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);
uint32_t mlNetPosXZCompressFrom(const uint8_t* buffer, mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);
uint32_t mlNetRotCompressTo(uint8_t* buffer, const mlRot_s* rot, uint32_t bit);

}  // namespace detip::native::ml

namespace detip::native::player {

// The player the pinata code talks to, and the player workspace's local player (+4), tutorial player (+24), tutorial
// flag (+48) and just for fun flag (+52). (As in entity_scenecontrol_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// playerInstGetFromKey(key) (sub_8223C0F8), playerMainGetHost() (sub_8252ECD0) and playerInstSendMessage(player, msg)
// (sub_8252C6B8). (As in the avatar, scene and award pending headers.)
playerInst_s* playerInstGetFromKey(uint32_t key);
playerInst_s* playerMainGetHost();
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

// The player's credits: playerCreditsCredit(player, amount, a) (sub_8252B960), playerCreditsDebit (sub_8252B9C0) and
// playerCreditsGetCanAfford(player, amount) (sub_8252BAC0).
void playerCreditsCredit(playerInst_s* player, uint32_t amount);
void playerCreditsDebit(playerInst_s* player, uint32_t amount);
int32_t playerCreditsGetCanAfford(playerInst_s* player, uint32_t cost);

// A player's fields: its score (+20), its stage (+28: 1 in the starter stage, nonzero once it has a game), its profile's
// 64 bit id (the first 8 bytes of the profile at +7792, high word first), the profile's ui (+728 of the profile) and
// its level (+7796). Read inline.
uint32_t playerInstGetScore(const playerInst_s* player);
int32_t playerInstGetStage(const playerInst_s* player);
const uint32_t* playerInstGetProfileId(const playerInst_s* player);
void* playerInstGetProfileUi(const playerInst_s* player);
uint32_t playerInstGetLevel(const playerInst_s* player);

// mePlayAccessDeniedSound() (sub_82532030). (Declared under support in entity_scenecontrol_pinata_gardenparts_pending.h.)
void mePlayAccessDeniedSound();

// playerTitleGetTextForCategory(category, text, size) (sub_825332B0): the title of a category, as text.
int32_t playerTitleGetTextForCategory(uint32_t category, char16_t* text, uint32_t size);

}  // namespace detip::native::player

namespace detip::native::scene {

// sceneAvatarRemoveInstX(avatar) (sub_8225D888), meRecursiveRemove(child, avatar) (sub_8225D9A8) and
// meRemoveInst(avatar) (sub_8225D8D0). (As in avatar_pending.h.)
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);
void meRecursiveRemove(ds::dsTreeNode_s* child, avatar::avatarInst_s* avatar);
void meRemoveInst(avatar::avatarInst_s* avatar);

// The pinata workspace's cursors (+2280). (As in pinataactor_accessory_pending.h.)
cursor::cursorMain_s* scenePinataGetCursorMain(scenePinata_s* pinata);

}  // namespace detip::native::scene

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// The ui system instance's XUI system (MeUiSystemInst +0x28) and the index of its signed in user (+0x2C). (As in
// entity_scenecontrol_misc_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8) and
// XuiSystem_c::meGetSceneWorkspace(system, a) (sub_8229A530). (As in the entity pending headers.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);

// XuiHandleManager_c_GetObj (sub_82297CC8) on the XUI system's handle manager (its +84): the object of a handle; and
// XuiSceneInterruptTransitions (sub_826B36E0). (As in entity_scenecontrol_pinata_slotmachine_pending.h.)
uiXuiObject_s* uiXuiSystemGetObj(uiXuiSystem_s* system, uint32_t handle);
void XuiSceneInterruptTransitions(uiXuiObject_s* scene);

// XuiScenePlayBackFromTransition(scene) (sub_826B5820), XuiClass_Scene__Close(scene) (sub_82293290) and
// XuiElementSetShow::SetShow(handle, show) (sub_825C4018; as in entity_scenecontrol_pinata_mateminigame_pending.h).
void XuiScenePlayBackFromTransition(uiXuiObject_s* scene);
uint32_t XuiClass_Scene__Close(uiXuiScene_s* self);
void uiXuiElementSetShow(uint32_t handle, uint32_t show);

// The XUI element calls of the image helpers: XuiCreateObject(className, handle) (sub_826A9920), XuiObjectFromHandle
// (handle, object) (sub_826A9758), XuiDynamicCast(handle, class) (sub_826AA200), the element class (g_xuiElementClass,
// 0x83E9D28C), an element object's handle (its +0), Xui::XuiElement::NotifySizeChanging(element, width, height, a)
// (sub_826A04C0), XuiImageElementSetImagePath(handle, path) (sub_826B5A18), XuiElementGetPosition (sub_826B4550; as in
// entity_scenecontrol_pinata_mateminigame_pending.h), XuiElementSetPosition (sub_826B42E8), XuiElementSetPivot
// (sub_826B44E8), XuiElementSetRotation (sub_826B4478), CXuiElement::SetScale(element, scale) (sub_822906C8) and
// CXuiElement::AddChild(parent, handle) (sub_82294100). Those of ui (ui_elements.cpp, ui_objects.cpp) take the
// element's handle, as ui declares them.
int32_t uiXuiCreateObject(const char16_t* className, uint32_t* handle);
int32_t uiXuiObjectFromHandle(uint32_t handle, void** object);
uint32_t uiXuiDynamicCast(uint32_t handle, const uiXuiClass_s* elementClass);
const uiXuiClass_s* uiXuiGetElementClass();
uint32_t uiXuiObjectGetHandle(const uiXuiObject_s* object);
void uiXuiElementNotifySizeChanging(uint32_t element, float width, float height, uint32_t flags);
void uiXuiImageElementSetImagePath(uint32_t element, const char16_t* path);
void uiXuiElementGetPosition(uint32_t handle, ml::mlVec* position);
void uiXuiElementSetPosition(uint32_t element, const ml::mlVec* position);
int32_t uiXuiElementSetPivot(uint32_t handle, const ml::mlVec* pivot);
void uiXuiElementSetRotation(uint32_t element, const ml::mlQuat* rotation);
int32_t uiXuiElementSetScale(uint32_t element, const ml::mlVec* scale);
int32_t uiXuiElementAddChild(uint32_t element, uint32_t child);

// operator new(4124) and XuiHTMLText's constructor on it (sub_825BD070): a list item's text, null when it could not be
// made; uiTextExpandIconTokens(text, source, a, b, flags, c) (sub_825BD148): the text filled.
uiXuiHtmlText_s* uiXuiHtmlTextCreate();
uint32_t uiTextExpandIconTokens(uiXuiHtmlText_s* html, const char16_t* text, uint32_t a, uint32_t b, uint32_t iconSize, uint32_t d);

// The localised text arguments: uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length)
// (sub_825B5128) and uiLocTextArgListRelease(list) (sub_825B4F78). (As in pinatajuice_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiGameAvatarNewResident(avatar, how) (sub_825AE360), uiGameAvatarGetDefaultNameForAvatar(avatar, a) (sub_825AEBA8;
// as in pinataactor_accessory_pending.h), uiGameShopTinkerGetTinkeredTag(avatar) (sub_825B1050) and
// uiGameClearCanDoSet(set) (sub_825B06A8).
void uiGameAvatarNewResident(avatar::avatarInst_s* avatar, uint32_t how);
const char16_t* uiGameAvatarGetDefaultNameForAvatar(avatar::avatarInst_s* avatar, uint32_t a);
int32_t uiGameShopTinkerGetTinkeredTag(avatar::avatarInst_s* avatar);
void uiGameClearCanDoSet(uint32_t set);

// uiGameGetIngameAllsObj() (sub_825B4C30), uiGameShowSaving(owner) (sub_825B4118) and uiGameCloseSaving(handle)
// (sub_825B4170). (As in scene_pinata_pending.h and scene_pinata_saving_pending.h.)
void* uiGameGetIngameAllsObj();
uint32_t uiGameShowSaving(void* owner);
void uiGameCloseSaving(uint32_t handle);

// uiGameShowPipEx(allsObj, scene, a, b, aid, args, closeCallback, context, c, d, e, f, g) (sub_825B4268): a picture in
// picture shown; its handle. The callback is told the context when the pip closes.
using uiGamePipClosedFunc = void (*)(void* context);
uint32_t uiGameShowPipEx(void* allsObj, uint32_t scene, uint32_t a, uint32_t b, const uint8_t* aid, uiLocTextArgList_s* args, uiGamePipClosedFunc closeCallback, void* context, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g);

// uiSceneRenderToTexture(scene) (sub_82293698): a scene drawn into its texture.
void uiSceneRenderToTexture(uiXuiScene_s* scene);

// The tutorial's state (g_uiGameCanDoSets, 0x83DC23E8): the current set (+496), and per set (248 bytes) the counts a
// local player in a shop holds (+180 and +244). Read and written inline.
int32_t& uiGameCanDoSetCurrent();
int32_t& uiGameCanDoSetShopCount(uint32_t set);
int32_t& uiGameCanDoSetShopCountToo(uint32_t set);

// The pads' huds (from 0x83E9A1BC) and their count (the byte at 0x83E9A1C0). Read inline.
uiXuiScene_s* uiGamePadHudGet(uint32_t pad);
uint8_t uiGamePadHudGetCount();

// CoOpHud::Deactivate(hud) (sub_8261CE20; native in ui_xui_ingame_live_coop_hud.cpp on the hud, whose first part is
// its scene), JournalBorder::CloseOpenJournal() (sub_82606130) and IngameAlertMail_meCrateTakenCallback(granted)
// (sub_825D1408).
struct uiCoOpHud_s;
void CoOpHud__Deactivate(uiCoOpHud_s* self);
void JournalBorder__CloseOpenJournal();
void IngameAlertMail_meCrateTakenCallback(uint32_t granted);

// ShopDisplayBox::SetAndShowSpeech(box, speech) (sub_82632938): a shop display box's speech, the phrase
// meGetDisplayBoxSpeechForShortcutted gives. (supportPinataXuiTextSetFormatted, the box's number, is native in
// support_pinata_msg.h.)
void ShopDisplayBox__SetAndShowSpeech(uiShopDisplayBox_s* box, pinataactor::pinataactorSpeechPhrase_s* speech);

// The ui's wide text buffer (g_uiTextBuffer, 0x83E9F4B0, 2048 characters). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
char16_t* uiGetTextBuffer();

// The PhotosVisioncard scene (0x83E9A1E4): PhotosVisioncard::SetCaption(caption) (sub_8262B450) and SetCard(card)
// (sub_8262B348), the element shown while it renders (+480) and its render texture (+392). Read inline.
uiXuiScene_s* uiGetPhotosVisionCard();
void PhotosVisioncard__SetCaption(const char16_t* caption);
void PhotosVisioncard__SetCard(const support::supportPinataPhotoCard_s* card);
uint32_t PhotosVisioncardGetRenderElement(const uiXuiScene_s* card);
db::dbTexture_s* PhotosVisioncardGetTexture(const uiXuiScene_s* card);

}  // namespace detip::native::ui

namespace detip::native::db {

// dbTextureGetCurrentFrameHeader(texture) (sub_821FC728), as the photo write takes it: the frame's header. (db.h has
// it returning the renderer's texture reference.)
const void* dbTextureGetCurrentFrameHeaderData(dbTexture_s* texture);

}  // namespace detip::native::db

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8). (As in avatar_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::thread {

struct threadMsg_s;  // a message between game threads

// threadMsgCreate(msgId, destination, msgPtr) (sub_8228D690), threadMsgSend(msg) (inlined) and the payload after the
// header (+16). (As in scene_pinata_pending.h.)
void threadMsgCreate(uint32_t msgId, uint32_t destination, threadMsg_s** msg);
void threadMsgSend(threadMsg_s* msg);
void* threadMsgGetPayload(threadMsg_s* msg);

}  // namespace detip::native::thread

namespace detip::native::challenge {

// challengeRequirementInstOpenEntry(reqs, index) (sub_822BF970) and challengeRequirementCountryOpen(index, country)
// (sub_822BF648), native in challenge_requirement_inst.cpp. (meGetChallengeReqs, sub_823AC7A0, is native in
// entity::scenecontrol.)
struct challengeRequirementInst_s;
struct challengeRequirementCountry_s;
void challengeRequirementInstOpenEntry(challengeRequirementInst_s* reqs, uint32_t index);
void challengeRequirementCountryOpen(uint32_t index, challengeRequirementCountry_s* country);

}  // namespace detip::native::challenge

namespace detip::native::libcmt {

// strncpy_s (sub_82ADE340), wcsncpy_s (sub_82ADE758) and sscanf_s (sub_82ADEB78). (The first two as in
// pinataactor_pending.h and pinatajuice_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
int32_t sscanf_s(const char* text, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598). (As in pinatajuice_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi

namespace detip::native::support {

// Other support groups (merged at the end).

// support_pinata_tag: supportPinataTagClassify(tag) (sub_825A0818), supportPinataTagIsUsable(tag) (sub_825A2168),
// supportPinataTagIsPest(tag) (sub_825A1CA8) and supportPinataTagGetFromName(name) (sub_825A1BD8).
int32_t supportPinataTagClassify(int32_t tag);
int32_t supportPinataTagIsUsable(int32_t tag);
int32_t supportPinataTagIsPest(int32_t tag);
int32_t supportPinataTagGetFromName(char* name);

// support_pinata_msg: the messages the shop and service send.
uint32_t supportPinataMsg_Send_SetOwner(avatar::avatarInst_s* avatar, int32_t owner);                               // sub_825885B0
uint32_t supportPinataMsg_Send_TrapBought(avatar::avatarInst_s* avatar);                                            // sub_8258C278
uint32_t supportPinataMsg_Send_HouseBlockBought(avatar::avatarInst_s* avatar);                                      // sub_8258C138
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);              // sub_8258ABE8
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);      // sub_8258ACE8
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);        // sub_82588BF8
uint32_t supportPinataMsg_Send_QueryCanCancelCallout(avatar::avatarInst_s* helper, avatar::avatarInst_s* avatar);  // sub_82587970
scene::scenePinataFoodSource_s* supportPinataMsg_Send_GetFoodSource(avatar::avatarInst_s* avatar);                 // sub_82588748
int32_t supportPinataMsg_Send_CalculateValue(avatar::avatarInst_s* avatar, uint32_t a, uint32_t b);                // sub_8258A1C0
uint32_t supportPinataMsg_Send_AddColouredAccessory(avatar::avatarInst_s* actor, int32_t tag, uint32_t colour);   // sub_8258A388
uint32_t supportPinataMsg_Send_RemoveAccessory(avatar::avatarInst_s* actor, int32_t tag);                          // sub_8258A3E0
uint32_t supportPinataMsg_Send_SendHelperFromShopToGarden(uint32_t service, uint32_t key);                         // sub_8258C1B0
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);                                       // sub_8258ADC8

// support_pinata_avatar: supportPinataAvatarGetInteractPosAndRadius(avatar, pos, radius, a) (sub_8256FCF8) and
// supportPinataAvatarPlace(avatar, pos) (sub_82565BA8): the avatar placed in the garden, the placed one returned (native
// in support_pinata_avatar.h; copied from its definition).
int32_t supportPinataAvatarGetInteractPosAndRadius(avatar::avatarInst_s* avatar, ml::mlVec* pos, float* radius, uint32_t a);
avatar::avatarInst_s* supportPinataAvatarPlace(avatar::avatarInst_s* avatar, const ml::mlVec* pos);

// support_scene: supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0).
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// support_pinata_script: supportPinataScriptStoryPreventsTag(tag, scene) (sub_82593B90).
int32_t supportPinataScriptStoryPreventsTag(int32_t tag, app::appScene_s* scene);

// support_pinata_msg: supportPinataXuiTextSetFormatted(box, value) (sub_82632810), a shop display box's number. (As
// support_pinata_msg.h defines it.)
void supportPinataXuiTextSetFormatted(ui::uiShopDisplayBox_s* box, int32_t value);

// support_pinata_scene: supportPinataSceneGetHunterController() (sub_82592970) and
// supportPinataSceneGetSlotMachineController() (sub_825928F8): native in support_pinata_garden.h, copied from their
// definitions; the callers turn the scene control into the controller it is.
scene::sceneControlObjInst_s* supportPinataSceneGetHunterController();
scene::sceneControlObjInst_s* supportPinataSceneGetSlotMachineController();

// support_pinata_time: supportPinataTimeIsBetweenHours(state, from, to) (sub_825A4870). (As in generator2_pending.h.)
int32_t supportPinataTimeIsBetweenHours(const pinata::pinataClockState_s* state, float from, float to);

// support_pinata_savegame: supportPinataSaveGame_meCreateContent(data, size, content, outUnit, outFile, flags)
// (sub_825908E8, as support_pinata_garden.h has it: the content data a photo file starts with): a block written as a
// content file; supportPinataSaveGamePhotoSubmitTick(seconds) (sub_8258F4B8).
uint32_t supportPinataSaveGame_meCreateContent(const void* data, uint32_t size, const platform::ContentData_s* content, Ptr<app::appMainFileUnit_s>* outUnit, Ptr<app::appMainFileSubUnit_s>* outFile, uint32_t flags);
void supportPinataSaveGamePhotoSubmitTick(float seconds);

// support_pinata_savegame's content record (0x82BA4C30, a save slot's layout: supportPinataSaveGameSlot_s) as the photo
// code reaches it: its device (+12), file name (+16), prefix (+20), whether it is tied to the
// player (+28), path (+32), thumbnail path (+36), thumbnail data (+40), thumbnail read flag (+48) and error (+52), and
// past the slot the value to open (+60) and the open slot in use (+64). Read and written inline.
const char* supportPinataSaveGameContentGetDevice();
const char* supportPinataSaveGameContentGetFileName();
const char* supportPinataSaveGameContentGetPrefix();
int32_t supportPinataSaveGameContentGetTiedToPlayer();
const char* supportPinataSaveGameContentGetPath();
Ptr<void>& supportPinataSaveGameContentThumbnailData();
int32_t& supportPinataSaveGameContentThumbnailRead();
int32_t supportPinataSaveGameContentGetThumbnailError();
uint32_t supportPinataSaveGameContentGetOpenValue();
Ptr<supportPinataContentOpenSlot_s>& supportPinataSaveGameContentCurrentOpen();

// supportPinataSaveGameLoadThumbnail(thumbnail) (native only). (As in scene_pinata_saving_pending.h.)
void supportPinataSaveGameLoadThumbnail(void* thumbnail);

}  // namespace detip::native::support
