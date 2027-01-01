#pragma once

// entity_avatar_pinata_slotmachine, native: what the slot machine's files call that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
// Declarations other pending headers already have are repeated word for word (each names where from);
// entity_avatar_pending.h is not included, since game/avatar/avatar_pending.h (which it brings in) disagrees with the
// native support_pinata_msg.h the machine calls and with game/scene/scene_types.h.
//
// Fields the original reads or writes inline in structures of modules that are not native (the xui objects, the
// crates, the live sessions, the player workspace, the gl model and its texture overrides) are declared as accessors
// with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::garden {

struct gardenMain_s;  // the garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::live {

struct liveConnection_s;    // a member's connection
struct liveSessionGroup_s;  // a session's members
struct liveSessionInst_s;   // a live session

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

struct scenegraphInst_s;

}  // namespace detip::native::scenegraph

namespace detip::native::support {

struct supportPinataCrate_s;  // a crate of the crate table (g_pinataCrateTable)

}  // namespace detip::native::support

namespace detip::native::ui {

using uiXuiHandle = uint32_t;  // as ui_xui_pending.h

struct uiXuiClass_s;          // an XUI class
struct uiXuiHandleManager_s;  // an XUI system's handle manager
struct uiXuiSystem_s;         // the XUI system

}  // namespace detip::native::ui

namespace detip::native::app {

// appSceneSendMsgToAllSceneControllersInAllScenes(msg) (sub_821CB878): msg sent to the controllers of every scene. (As
// in scene_obj_pending.h.)
void appSceneSendMsgToAllSceneControllersInAllScenes(obj::objMsg_s* msg);

}  // namespace detip::native::app

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in entity_body_pinata_animal_pending.h.)
gardenMain_s* gardenMainGetGarden();

// gardenMainGetTopMostGardenScene() (sub_824E1158). (As in entity_avatar_pinata_bifplant_pending.h.)
app::appScene_s* gardenMainGetTopMostGardenScene();

// The garden's scene (+0). Read inline. (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The players' session keys (0x83DC1F70, 13 bytes, 0xFE for none). Read inline. (As in
// entity_avatar_pinata_houseblock_pending.h.)
uint8_t* gardenMainGetPlayerKeys();

// gardenBudgetGetCanBuyFromShop(tag) (sub_824DD5D8). (As in entity_scenecontrol_pinata_slotmachine_pending.h.)
int32_t gardenBudgetGetCanBuyFromShop(int32_t tag);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden budget takes one more of tag.
// (As in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// gardenTotemPoleGetHeadFromTag(garden, tag) (sub_824E90D8). (As in pinataactor_accessory_pending.h.)
avatar::avatarInst_s* gardenTotemPoleGetHeadFromTag(gardenMain_s* garden, int32_t tag);

// gardenTotemPoleTryAddHead(garden, tag, a, b, c) (sub_824E8D58): a head put on the totem pole. (As in
// support_pinata_shop_pending.h.)
avatar::avatarInst_s* gardenTotemPoleTryAddHead(gardenMain_s* garden, int32_t tag, avatar::avatarInst_s* head, int32_t sayIt, int32_t setStat);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelTexOverrideAlloc(model, name) (sub_822241E0), glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328) and glModelTexOverrideUpdate(override, time) (sub_82224268). (As in
// entity_avatar_pinata_houseblock_pending.h.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

// glStringCompareI(str1, str2) (sub_822271E0): strcmp ignoring case. (As in asset_pending.h.)
int32_t glStringCompareI(const char* str1, const char* str2);

// glModelKill(model) (sub_82224F30). (As in avatar_pending.h.)
void glModelKill(model::modelInst_s* model);

// glModelGetDoesColourDisplacementNameExist(model, name) (sub_822262B0): nonzero when the model has the colour
// displacement.
int32_t glModelGetDoesColourDisplacementNameExist(model::modelInst_s* model, const char* name);

// A model's colour displacements: their count (+624) and the name of each (136 bytes each from the pointer at +620,
// the name first). (Native in gl_model_fields.h.)
uint32_t glModelGetColourDisplacementCount(const model::modelInst_s* model);
const char* glModelGetColourDisplacementName(const model::modelInst_s* model, uint32_t index);

// A model's scenegraph and a texture override's mapping index, model and name. Read inline. (As in
// support_pinata_garden_pending.h.)
scenegraph::scenegraphInst_s* glModelGetScenegraph(model::modelInst_s* model);
int32_t* glModelTexOverrideGetMappingIndex(glModelTexOverride_s* override);
model::modelInst_s* glModelTexOverrideGetModel(glModelTexOverride_s* override);
const char* glModelTexOverrideGetName(glModelTexOverride_s* override);

// glModelTexOverrideClearTexture(override): the override's texture cleared. glModelRestoreMappingTexture(model, index):
// a mapping given back its own texture. (As in support_pinata_garden_pending.h.)
void glModelTexOverrideClearTexture(glModelTexOverride_s* override);
void glModelRestoreMappingTexture(model::modelInst_s* model, int32_t index);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in
// avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in entity_scenecontrol_misc_pending.h.)
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// liveUserGroupIsDefaultUserSignedInLive() (sub_8223EB58). (As in entity_scenecontrol_misc_pending.h.)
int32_t liveUserGroupIsDefaultUserSignedInLive();

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16). (As in
// entity_scenecontrol_pinata_competition_pending.h.) And its session key byte (+76), read inline.
uint32_t liveUserGroupGetMember(uint32_t user);
uint8_t liveUserGroupGetSessionKeyByte(uint32_t user);

// The running session (the word at 0x82C4A4EC) and a live session's fields read inline: its state (+12), its members
// (+176, 68 bytes each), its results flag (+484); a member's connection (+4, null for none) and its flags (+12). (As in
// entity_scenecontrol_pinata_competition_pending.h.)
liveSessionInst_s* liveSessionsGetCurrent();
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetResultsReady(const liveSessionInst_s* session);
const liveConnection_s* liveSessionGroupGetConnection(liveSessionGroup_s* members, int8_t member);
uint32_t liveConnectionGetFlags(const liveConnection_s* connection);

}  // namespace detip::native::live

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

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// A player's stage (+28: 1 in the starter stage, 2 with full permissions). Read inline. (As in
// support_pinata_shop_pending.h.)
int32_t playerInstGetStage(const playerInst_s* player);

// playerInstGetFromKey(key) (sub_8223C0F8). (As in avatar_pending.h.)
playerInst_s* playerInstGetFromKey(uint32_t key);

// The player workspace's just for fun flag (0x83DBED4C +52). Read inline. (As in
// entity_avatar_pinata_bifplant_pending.h.) Its tutorial player (+24) and local player (+4), read inline.
int32_t playerInstGetJustForFunFlag();
playerInst_s* playerWorkspaceGetTutorialPlayer();
playerInst_s* playerWorkspaceGetLocalPlayer();

}  // namespace detip::native::player

namespace detip::native::support {

// The crate table (g_pinataCrateTable, 0x83A58FA0, a dsList2_s of crates): a crate by index and its flags (+40). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.) The table's count (its +16) and a crate's unlocked word (+676),
// read inline.
supportPinataCrate_s* supportPinataCrateTableGetCrate(int32_t index);
uint32_t supportPinataCrateGetFlags(const supportPinataCrate_s* crate);
uint32_t supportPinataCrateTableGetCount();
uint32_t supportPinataCrateGetUnlocked(const supportPinataCrate_s* crate);

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in
// entity_avatar_pinata_signpost_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataShopNetSyncSendBoughtTotemPiece(tag) (sub_8259BCB8): a client's bought totem piece sent to the host.
void supportPinataShopNetSyncSendBoughtTotemPiece(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::ui {

// The UI system's XUI system and the user it shows to (the pinata net workspace's +40 and +44). (As in
// entity_avatar_pinata_houseblock_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8), an XUI system's handle
// manager (+84) and XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8). (As in
// entity_avatar_pinata_houseblock_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// XuiFindClass(name) (sub_826A7A08), XuiObjectFromHandle(handle, object) (sub_826A9758) and
// XuiTextElementSetText(element, text) (sub_82296100). (As in entity_avatar_pinata_houseblock_pending.h.)
uiXuiClass_s* uiXuiFindClass(const char16_t* name);
int32_t uiXuiObjectFromHandle(uint32_t handle, void** object);
void XuiTextElementSetText(uiXuiHandle* element, const char16_t* text);

// XuiSendMessage(handle, msg) (sub_826AA500), XuiElementSetShow::SetShow(handle, show) (sub_825C4018) and an XUI
// object's handle (its +4). (As in entity_scenecontrol_pinata_mateminigame_pending.h.) XuiMessageExtra4(msg, data,
// size) (sub_825C7748): the data of a message set.
int32_t uiXuiSendMessage(uint32_t handle, void* msg);
void uiXuiElementSetShow(uint32_t handle, uint32_t show);
uint32_t uiXuiObjectGetHandle(const void* object);
void uiXuiMessageExtra4(void* msg, void* data, uint32_t size);

// JournalCursor::SetWantedOnControl(this, state, control, a, c, scale) (sub_8260BC10): a journal cursor wanted over a
// control. (As in ui_xui_ingame_journal.h.)
struct JournalCursor_s;
void JournalCursor__SetWantedOnControl(JournalCursor_s* self, uint32_t state, uiXuiHandle control, uint32_t a, uint32_t c, double scale);

// The scenes' fields the slot machine avatar reads inline: any of them's render texture (+392), a title, section or
// item description panel's text (+472), the sale panel's variation (+472) and the item price panel's text (+476); the
// cursor's JournalCursor (+472), its reel per column (+480) and its column (+496). (As in ui_xui_ingame_slotmachine.h.)
void* uiSlotMachineSceneGetTexture(const void* scene);
uiXuiHandle* uiSlotMachineTitleGetText(void* panel);
uiXuiHandle* uiSlotMachineSaleGetVariation(void* panel);
uiXuiHandle* uiSlotMachineItemPriceGetText(void* panel);
JournalCursor_s* uiSlotMachineCursorGetJournalCursor(const void* cursor);
uiXuiHandle uiSlotMachineCursorGetReel(const void* cursor, uint32_t column);
uint32_t* uiSlotMachineCursorGetColumn(void* cursor);

// The names the icons' asset ids come from (the shop services' tables at 0x83D1E0A0: the text at a byte offset). Read
// inline. (Kind 12's name is an obstacle removal's reel picture, support_pinata_msg.h.)
const char* uiGameShopGetIconTableText(uint32_t offset);

// uiGameGetIngameAllsObj() (sub_825B4C30): the in game ui's object. (As in entity_scenecontrol_pinata_store_pending.h.)
void* uiGameGetIngameAllsObj();

// uiGameGetImageFromTag(tag, image) (sub_825B4698). (As in entity_scenecontrol_pinata_slotmachine_pending.h.)
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);

// uiGameShopHunterGetFetchedAnimal(animal, service) (sub_825B0EA0): nonzero when the hunter has fetched an animal. (The
// original tests its answer; entity_scenecontrol_pinata_slotmachine_pending.h declares it void.)
int32_t uiGameShopHunterGetFetchedAnimal(int32_t* animal, uint32_t* service);

// uiSystemGetDefaultUserSessionKey(a) (sub_8228E318). (As in entity_scenecontrol_pinata_competition_pending.h.)
uint32_t uiSystemGetDefaultUserSessionKey(uint32_t a);

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui
