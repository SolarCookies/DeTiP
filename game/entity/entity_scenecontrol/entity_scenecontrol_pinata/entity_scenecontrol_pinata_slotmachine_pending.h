#pragma once

// entity_scenecontrol_pinata_slotmachine, native: what the slot machine shop calls that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the slot machine and shopkeeper
// avatars of the entity avatar classes, the cursor and its marker, the garden and its shops, the XUI scenes of the
// game's ui classes, the pad) and guest globals other modules own are declared as accessors with the offset or address
// the original uses. Declarations other pending headers already have are repeated word for word. The structures the
// original fills on its stack for a ui or cursor call (a scene's init block, a cursor tool's parameters) are laid out
// here from the stage 1 writes, for their modules to take over.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers_ida.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::live {

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
const char16_t* liveSessionGroupUserGetTag(uint32_t sessionKey, uint32_t userKey);

}  // namespace detip::native::live

namespace detip::native::asset {

struct assetIdArray_s;  // an array of aid strings (game/asset)

}  // namespace detip::native::asset

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMarker_s;  // a cursor's marker (+224 of the cursor)
struct cursorTool_s;    // a cursor's tool (+4040 of the cursor)

}  // namespace detip::native::cursor

namespace detip::native::ds {

struct dsList2_s;  // a list of blocks (game/ds)

}  // namespace detip::native::ds

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl/gl_model)

}  // namespace detip::native::gl

namespace detip::native::garden {

struct gardenMain_s;       // a garden (stage 1 game/garden)
struct gardenShopItems_s;  // a garden shop's item list (the gardenShopUnit_s the garden's accessor hands out)
struct gardenShopUnit_s;   // a garden shop (game/garden/garden_types.h)
struct gardenShopBorder_s;  // the shop border the garden shows while shopping (a ui ShopBorder)

}  // namespace detip::native::garden

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::pinataactor {

struct pinataactorSpeechPhrase_s;  // a phrase being spoken (game/pinataactor)

}  // namespace detip::native::pinataactor

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneStreamStack_s;  // a stack of the scene's streams (scene_sfx_types.h)

}  // namespace detip::native::scene

namespace detip::native::support {

struct supportPinataCrate_s;  // a crate of the crate table (stage 1 game/support)

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiXuiSpeechBubble_s;       // an XuiClass_SpeechBubble (+472 of a speech bubble or message box scene)


using uiXuiHandle = uint32_t;  // as ui_xui_pending.h
struct uiXuiScenePinata_s;

struct uiXuiScene_s;              // an XUI scene object of the game's ui classes
struct uiXuiObject_s;             // any XUI object
struct uiXuiSystem_s;             // the XUI system the ui draws its scenes with
struct uiAccessoryAvatarViewer_s;  // the accessoriser's avatar viewer (+472 of the ShopAccessoriser)

}  // namespace detip::native::ui

namespace detip::native::app {

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// app scene id at +16. Read inline. (As in scene_control_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The count of holds on pausing (appMainPauseDisable, the word at 0x83D26F60) and on the no controller test (the word
// at +16 of appMainNoControllerInst, 0x82C344F8). Written inline. (As in scene_control_pending.h.)
int32_t* appMainGetPauseDisable();
int32_t* appMainGetNoControllerTestDisable();

// appSceneSwitchToThread(sceneState) (sub_821CABE0).
int32_t appSceneSwitchToThread(int32_t id);

// The scene's streams (+3832, sceneStreamWorkspace_s) and the function its draw mode comes from (+17072, its
// doneCallback). Read and written inline. (As in app_access.h.)
scene::sceneStreamWorkspace_s* appSceneGetStreams(appScene_s* scene);
void appSceneSetDoneCallback(appScene_s* scene, void (*callback)(appScene_s* scene, uint32_t* mode));

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): a cue's token. (As in actor_body_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::cursor {

// cursorInstClampToGarden(cursor, a) (sub_822C79C8), cursorInstOpenToolEx(cursor, toolClass, level, a, params,
// paramsSize) (sub_822C9CE0), cursor_meSetCursorMode(cursor, mode, a) (sub_822CA210), cursorToolKill(slot, a)
// (sub_822EE198) and cursorMarkerRecoil(marker, a, b) (sub_822DDD20).
void cursorInstClampToGarden(cursorInst_s* cursor, uint32_t a);
uint32_t cursorInstOpenToolEx(cursorInst_s* cursor, uint32_t kind, uint32_t sub, uint32_t a, const void* data, uint32_t size);
void cursor_meSetCursorMode(cursorInst_s* cursor, uint32_t mode, uint32_t a);
void cursorToolKill(Ptr<cursorTool_s>* slot, uint32_t a);
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);

// cursorMarker_meLoadBundlesForPlacingItem(marker, owner, a, tag, b, c, d, e, f, g) (sub_822DE4B0).
void cursorMarker_meLoadBundlesForPlacingItem(cursorMarker_s* marker, void* owner, uint32_t a, int32_t tag, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g);

// A cursor's fields: its tool slot (+4040; a tool's kind at +4, its extra at +72), its marker (+224), the avatar it
// holds (+220, that one's +12; null without either), whether it was counted as returned from a shop (+3780) and the
// count of such returns (+3832). Read and written inline.
Ptr<cursorTool_s>* cursorInstGetToolSlot(cursorInst_s* cursor);
int32_t cursorToolGetKind(const cursorTool_s* tool);
uint32_t cursorToolGetExtra(const cursorTool_s* tool);
cursorMarker_s* cursorInstGetMarker(cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetHeldAvatar(const cursorInst_s* cursor);
uint32_t* cursorInstGetShopReturned(cursorInst_s* cursor);
uint32_t* cursorInstGetShopReturnCount(cursorInst_s* cursor);

// A marker's fields: its placed counts (+332 and +340, cleared by the inlined cursorMarkerResetPlacedCount), its shop
// (+308, cleared through cursorMarkerSetShopOwner; as in cursor_tool_bag_pending.h), whether what it places came from
// the slot machine (+348) and whether the shop was entered by a shortcut (+840; these two native in
// cursor_marker_shop.h).
void cursorMarkerResetPlacedCount(cursorMarker_s* marker);
void cursorMarkerSetShopOwner(cursorMarker_s* marker, void* owner);
uint32_t* cursorMarkerGetHuntedItem(cursorMarker_s* marker);
uint32_t* cursorMarkerGetShopShortcut(cursorMarker_s* marker);

// A cursor tool's parameters (40 bytes), as the shop fills them on its stack for cursorInstOpenToolEx.
struct cursorToolParams_s {
  uint32_t kind;         // +0x00
  int32_t tag;           // +0x04
  int32_t price;         // +0x08
  Ptr<player::playerInst_s> player;  // +0x0C
  Ptr<void> owner;       // +0x10 the slot machine
  uint32_t count;        // +0x14 how many may be placed
  Ptr<void> image;       // +0x18 a callout's image
  uint32_t imageSize;    // +0x1C
  Ptr<uint32_t> look;    // +0x20 a callout's look (three words)
  uint32_t extra;        // +0x24
};

// A fertiliser tool's parameters (16 bytes).
struct cursorToolFertiliserParams_s {
  int32_t price;
  Ptr<player::playerInst_s> player;
  Ptr<void> owner;
  uint32_t unknown_0C;
};

// The shop lists (0x83DC1FA8, a dsList2_s of 20 bytes per shop kind) of the marker's shop checkout. (Native in
// cursor_marker_shop.h.)
ds::dsList2_s* cursorMarkerShopGetList(int32_t shop);

}  // namespace detip::native::cursor

namespace detip::native::scene {

// scenePinataGetUiGameCursor(pinata, slot), native in scene_pinata_access.cpp: slot 0 the cursor at +20 of the ui game
// block (+0x8E8 of the pinata workspace). (scene_pinata.h declares it too, but brings in scene_types.h.)
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

}  // namespace detip::native::scene

namespace detip::native::entity {

struct entityAvatarPinataSlotMachineAbilityTable_s;
struct entityAvatarPinataSlotMachineItem_s;

// The slot machine's own functions (entity avatar pinata slot machine, the entity avatar agent's): its abilities
// (sub_82363860), the items it shows (entityAvatarPinataSlotMachineSetItems, sub_82365FE8), the selection
// (sub_823670F8, sub_823662A8), the accessory and crate pages (sub_82367090, sub_82367668, sub_823678A0, sub_82366758),
// navigation (sub_82367728, sub_82367268, sub_82367158), the questions (sub_82362FD0), its mode (sub_82364098), its
// item states (sub_82364998), the price shown (sub_82367CC0) and its abilities after an event (sub_82363F00).
void _entityAvatarPinataSlotMachineSetSlotMachineAbilities(avatar::avatarInst_s* machine, uint32_t on);
void entityAvatarPinataSlotMachineSetItems(avatar::avatarInst_s* machine, ds::dsList2_s* source, uint32_t classesBack, uint32_t canGoBack, uint32_t keepsClass, uint32_t classArg);
entityAvatarPinataSlotMachineItem_s* entityAvatarPinataSlotMachineGetSelectedItem(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachine_meSelectionChangedHandler(avatar::avatarInst_s* machine, uint32_t a);
uint32_t entityAvatarPinataSlotMachineHasLoadedAccessory(avatar::avatarInst_s* machine, const entityAvatarPinataSlotMachineItem_s* accessory);
void entityAvatarPinataSlotMachineInitAccessoryList(avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachineListAccessories(avatar::avatarInst_s* machine, int32_t tag);
void entityAvatarPinataSlotMachine_meDisplayReceivedCrates(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachineNavigateBack(avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachineNavigateNext(avatar::avatarInst_s* machine, uint32_t forward);
uint32_t entityAvatarPinataSlotMachineShuntReels(avatar::avatarInst_s* machine, uint32_t down);
void entityAvatarPinataSlotMachine_meAskUserToConfirm(avatar::avatarInst_s* machine, uint32_t question, uint32_t yes, uint32_t no);
void entityAvatarPinataSlotMachine_meSetSlotMachineMode(avatar::avatarInst_s* machine, uint32_t mode);
void entityAvatarPinataSlotMachineUpdateItemStates(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachineSetItemPrice(avatar::avatarInst_s* machine, int32_t price);
void entityAvatarPinataSlotMachine_meUpdateSlotMachineAbilities(avatar::avatarInst_s* machine, uint32_t enable, const entityAvatarPinataSlotMachineAbilityTable_s* table);

// The callback a slot machine calls with its actions (+5928) and the owner it passes back (+5932).
using entityAvatarPinataSlotMachineCallBack = int32_t (*)(avatar::avatarInst_s* machine, uint32_t action, void* data, void* owner);

// The shop keeper's (Lottie's) mode (+3776, kShopKeeperMode*) and the avatar that plays her anims with her (+3788, the
// shop's prop). Native in entity_avatar_pinata_shopkeeper.cpp.
int32_t* entityAvatarPinataShopKeeperGetMode(avatar::avatarInst_s* keeper);
Ptr<avatar::avatarInst_s>* entityAvatarPinataShopKeeperGetPartner(avatar::avatarInst_s* keeper);

// The slot machine's fields, native in entity_avatar_pinata_slotmachine_access.cpp: whether its abilities are on
// (+3784), whether it waits for the player to confirm (+5984), its callback and owner (+5928, +5932), the shopkeeper's
// tag (+5936), the ability update its owner held back with its enable and table (+3856, +3860, +6056), its mode
// (+3776), the selection's row and column of four (+3864, +3868), whether it waits for the host (+6060), its display's
// text elements (+5996 the shop's name, +6004 the sale, +6012 the top line, +6020 the bottom line; each element's text
// at its +472), the price element's handle (+6028, its +4), the icon's texture (+5488) and the icon's texture override
// (+3884). Read and written inline.
uint32_t* entityAvatarPinataSlotMachineGetAbilities(avatar::avatarInst_s* machine);
uint32_t* entityAvatarPinataSlotMachineGetConfirming(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachineSetCallBack(avatar::avatarInst_s* machine, entityAvatarPinataSlotMachineCallBack callBack, void* owner);
entityAvatarPinataSlotMachineCallBack entityAvatarPinataSlotMachineGetCallBack(const avatar::avatarInst_s* machine);
void* entityAvatarPinataSlotMachineGetCallBackOwner(const avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachineSetShopkeeperTag(avatar::avatarInst_s* machine, int32_t tag);
uint32_t entityAvatarPinataSlotMachineGetAbilitiesHeld(const avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachineGetHeldEnable(const avatar::avatarInst_s* machine);
const entityAvatarPinataSlotMachineAbilityTable_s* entityAvatarPinataSlotMachineGetHeldAbilityTable(const avatar::avatarInst_s* machine);
int32_t entityAvatarPinataSlotMachineGetMode(const avatar::avatarInst_s* machine);
uint32_t* entityAvatarPinataSlotMachineGetRow(avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachineGetColumn(const avatar::avatarInst_s* machine);
uint32_t* entityAvatarPinataSlotMachineGetAwaitingHost(avatar::avatarInst_s* machine);
ui::uiXuiHandle* entityAvatarPinataSlotMachineGetShopNameText(avatar::avatarInst_s* machine);
ui::uiXuiHandle* entityAvatarPinataSlotMachineGetSaleText(avatar::avatarInst_s* machine);
ui::uiXuiHandle* entityAvatarPinataSlotMachineGetTopLineText(avatar::avatarInst_s* machine);
ui::uiXuiHandle* entityAvatarPinataSlotMachineGetBottomLineText(avatar::avatarInst_s* machine);
uint32_t entityAvatarPinataSlotMachineGetPriceHandle(avatar::avatarInst_s* machine);
void entityAvatarPinataSlotMachineSetIconTexture(avatar::avatarInst_s* machine, void* texture);
gl::glModelTexOverride_s* entityAvatarPinataSlotMachineGetIconOverride(avatar::avatarInst_s* machine);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string label stands for, copied to aidText (128
// bytes). (As in scene_region_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

// gameDigitalObjectsForward(index, xuid) (sub_824C8A88) and gameDigitalObjectsReturnToSender(index) (sub_824C8B78),
// native in game_digitalobjects.cpp: a received crate passed on to a friend, or sent back.
void gameDigitalObjectsForward(uint32_t index, uint64_t xuid);
void gameDigitalObjectsReturnToSender(uint32_t index);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetTopMostGardenScene() (sub_824E1158). (As in pinataactor_accessory_pending.h.)
app::appScene_s* gardenMainGetTopMostGardenScene();

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's scene (+0) and its time in seconds (the float at +4 of the block whose address is at +19204). (As in
// avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);
float gardenMainGetTimeSecs(const gardenMain_s* garden);

// gardenShopExitShopping(garden, cursor, how, a) (sub_824E8888), gardenShopGetShopBorder(garden) (sub_824E8AB0) and
// gardenBudgetGetCanBuyFromShop(tag) (sub_824DD5D8).
void gardenShopExitShopping(gardenMain_s* garden, cursor::cursorInst_s* cursor, uint32_t how, uint32_t a);
gardenShopBorder_s* gardenShopGetShopBorder(gardenMain_s* garden);
int32_t gardenBudgetGetCanBuyFromShop(int32_t tag);

// A garden shop (40 bytes a shop from the garden's +19468): its items (+19468), its model flags (+19492), its price
// rate (+19496), what it pays (+19500) and its budget entry (+19504). Read and written inline.
gardenShopItems_s* gardenMainGetShopItems(gardenMain_s* garden, int32_t shop);
uint32_t gardenMainGetShopFlags(const gardenMain_s* garden, int32_t shop);
float gardenMainGetShopRate(const gardenMain_s* garden, int32_t shop);
float gardenMainGetShopSellRate(const gardenMain_s* garden, int32_t shop);
int32_t* gardenMainGetShopBudgetEntry(gardenMain_s* garden, int32_t shop);

// The garden budget's count of the tags that count towards the tag limit (+27556 of the budget at 0x83A5A8A8).
uint32_t gardenBudgetGetLimitedTagCount();

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelSetColourDisplacementInBaseTargetFormat(model, origin, target, blend) (sub_82226320). (As in
// avatar_pending.h.)
void glModelSetColourDisplacementInBaseTargetFormat(model::modelInst_s* model, uint32_t origin, uint32_t target, float blend);

// glModelTexOverrideReplaceTexture(override, texture, frame) (sub_82224328). (As in asset_pending.h.)
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);

// A model's switch states (+212, two bits a switch). (As in avatar_pending.h.)
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes. (As in
// asset_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

// wcsncpy_s(dst, size, src, count) (sub_82ADE758). (As in generator2_pending.h.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::pad {

// padInfoInit(slot, kind, flags) (sub_82254150), padInfoRelease(pad) (sub_82254400), padManagerPush(pad, name)
// (sub_82254690) and padManagerPop(pad) (sub_82254720). (As in actor_pending.h.)
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);
void padManagerPush(padInfo_s* pad, const char* name);
void padManagerPop(padInfo_s* pad);

// padManagerIsActive(pad) (sub_822547F8).
int32_t padManagerIsActive(padInfo_s* pad);

// The pad's user set through its function at +264. Called inline.
void padInfoSetUser(padInfo_s* pad, uint32_t user);

// The pad's current frame (the frames from +0x14, 40 bytes each, indexed by the word at +0x14): its two sticks (four
// floats from its +20) and its buttons (its +12). (The sticks as in actor_pending.h.)
float* padInfoGetCurrentFrameSticks(padInfo_s* pad);
uint32_t padInfoGetCurrentFrameButtons(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::player {

// playerCreditsCredit(player, amount, a) (sub_8252B960), playerCreditsDebit(player, amount, a) (sub_8252B9C0),
// playerCreditsGetCanAfford(player, amount) (sub_8252BAC0) and playerCreditsSetBalance(player, balance, flags)
// (sub_8252BA50).
void playerCreditsCredit(playerInst_s* player, uint32_t amount);
void playerCreditsDebit(playerInst_s* player, uint32_t amount);
int32_t playerCreditsGetCanAfford(playerInst_s* player, uint32_t cost);
void playerCreditsSetBalance(playerInst_s* player, uint32_t balance);

// The player's credits (+4). Read inline. (As in requirements_pending.h.)
uint32_t playerInstGetCredits(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::scene {

// scenePinataLightingDirectionalShadowingPreTilingPass(scene) (sub_82542908). (As in scene_pinata.h, native in
// scene_pinata_lighting.cpp.)
void scenePinataLightingDirectionalShadowingPreTilingPass(app::appScene_s* scene);

// sceneSfxOneShotHash(scene, token, position, direction, volume) (sub_8226CA28). (As in avatar_pending.h.)
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* position, const ml::mlVec* direction, float volume);

// The scene's tune stack, native in scene_sfx.cpp (scene_sfx.h declares them too, beside types that clash with the
// avatar types): sceneStreamStackPushTune (sub_8226E530), mePopRefAtHeadOfStack (sub_8226E958) and
// sceneStreamStackFadeToVolume (sub_8226EC50).
int32_t sceneStreamStackPushTune(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume, int32_t muteAmbient);
int32_t mePopRefAtHeadOfStack(sceneStreamWorkspace_s* streams, sceneStreamStack_s* stack);
void sceneStreamStackFadeToVolume(sceneStreamWorkspace_s* streams, int32_t streamRef, float volume, float time);

// The tune stack of the scene's streams (+612), its count (+644) and the ref on its top. Read inline. (As in
// scene_sfx.h.)
sceneStreamStack_s* sceneStreamGetTuneStack(sceneStreamWorkspace_s* streams);
uint32_t sceneStreamGetTuneCount(const sceneStreamWorkspace_s* streams);
int32_t sceneStreamGetTopTuneRef(const sceneStreamWorkspace_s* streams);

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in generator2_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::stats {

struct statsCommon_s;  // a stats asset's common part (game/stats)

}  // namespace detip::native::stats

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8), supportPinataMsg_Send_SetClearPlayerStat
// (stat, set) (sub_8258ADC8), supportPinataMsg_Send_CheekilySetPlayerStat(stat, value) (sub_8258AE40) and
// supportPinataMsg_Send_JournalEntryUnlock(tag) (sub_8258B240). (The first two as in pinatajuice_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);
void supportPinataMsg_Send_CheekilySetPlayerStat(uint32_t stat, uint32_t value);
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);

// supportPinataMsg_Send_AddColouredAccessory(actor, tag, colour) (sub_8258A388), supportPinataMsg_Send_RemoveAccessory
// (avatar, tag) (sub_8258A3E0) and supportPinataMsg_Send_CanHunterFetchDragon(avatar) (sub_82589DA8).
uint32_t supportPinataMsg_Send_AddColouredAccessory(avatar::avatarInst_s* actor, int32_t tag, uint32_t colour);
uint32_t supportPinataMsg_Send_RemoveAccessory(avatar::avatarInst_s* avatar, int32_t tag);
int32_t supportPinataMsg_Send_CanHunterFetchDragon(avatar::avatarInst_s* avatar);

// The pet shop's requests to the host: buy (sub_82596E98), sell (sub_825974B0) and swap (sub_82597AA0) an accessory;
// a totem piece bought (supportPinataShopNetSync_meSendTotemPiece, sub_8259BDC0); a shop left
// (supportPinataServiceLeavingShop, sub_82596490).
void supportPinataShopNetSyncPetShopSendBuyAccessoryRequest(avatar::avatarInst_s* avatar, int32_t tag, uint32_t colour);
void supportPinataShopNetSyncPetShopSendSellAccessoryRequest(avatar::avatarInst_s* avatar, int32_t tag, int32_t refund);
void supportPinataShopNetSyncPetShopSendSwapAccessoryRequest(avatar::avatarInst_s* avatar, int32_t oldTag, int32_t tag, uint32_t refund);
void supportPinataShopNetSync_meSendTotemPiece(uint32_t piece, uint32_t slot);
void supportPinataServiceLeavingShop(uint32_t service, uint32_t key, uint32_t user);

// supportPinataTagClassify(tag) (sub_825A0818), supportPinataTagClassifyGetLocName(tagClass) (sub_825A0A28),
// supportPinataTagIsUsable(tag) (sub_825A2168) and supportPinataTag_meCountsTowardsTagLimit(tag) (sub_825A2778).
// (Classify and IsUsable as in bif_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);
const char16_t* supportPinataTagClassifyGetLocName(int32_t tagClass);
int32_t supportPinataTagIsUsable(int32_t tag);
uint32_t supportPinataTag_meCountsTowardsTagLimit(int32_t tag);

// The first tag of a pinata class (the table at 0x820D3538 the original indexes by class). Read inline. (Native, as in
// support_pinata_msg.h.)
int32_t supportPinataTagClassFirstTag(int32_t tagClass);

// supportPinataSpeechphraseListInitShopkeeperList(tag) (sub_8259E398), supportPinataSpeechphraseListRelease(tag)
// (sub_8259E308, as in pinatajuice_pending.h) and supportPinataSpeechphraseListGetPhrase(tag, index) (sub_8259E400).
void supportPinataSpeechphraseListInitShopkeeperList(int32_t tag);
void supportPinataSpeechphraseListRelease(int32_t tag);
const char* supportPinataSpeechphraseListGetPhrase(int32_t tag, uint32_t index);

// The phrase lists: the shopkeepers' (tags 1830 to 1839, the word at 0x83D1DCF0) and the helpers' (tags 398 and 399,
// 0x83D1DCFC), each an array of phrase aids. Read inline.
asset::assetIdArray_s* supportPinataSpeechphraseListGetShopkeeperList();
asset::assetIdArray_s* supportPinataSpeechphraseListGetHelperList();

// supportPinataContractGetContractForHelper(tag) (sub_825749D8).
int32_t supportPinataContractGetContractForHelper(int32_t tag);

// supportPinataSceneGetHunterController() (sub_82592970).
scene::sceneControlObjInst_s* supportPinataSceneGetHunterController();

// The crates: supportPinataCrateUpdateLog(name, a) (sub_82574FF0), supportPinataCrateIsCrateInGarden(tag, scene)
// (sub_825750B0), meIsAnyCrateInGarden(scene) (sub_82575140) and supportPinataCrateSendInstantly (sub_82574E28, its
// arguments in the original's order: eight in registers, nine on the stack).
void supportPinataCrateUpdateLog(const char16_t* title, const char16_t* text);
uint32_t supportPinataCrateIsCrateInGarden(int32_t tag, int32_t sceneId);
uint32_t meIsAnyCrateInGarden(int32_t sceneId);
void supportPinataCrateSendInstantly(app::appScene_s* scene, uint32_t a, uint32_t b, uint32_t sceneId, uint32_t crateTag, int32_t content, uint32_t count, int32_t accessoryTag, uint32_t accessoryColour, int32_t transmutedFrom, const char16_t* note, uint64_t receiver, const char16_t* receiverName, uint32_t unused, uint32_t surpriseType, uint32_t resident, uint32_t gift);

// The crate table (g_pinataCrateTable, 0x83A58FA0, a dsList2_s of crates): a crate by index, and its flags (+40),
// name (+72), contents (+128) and text (+164). Read inline.
supportPinataCrate_s* supportPinataCrateTableGetCrate(int32_t index);
uint32_t supportPinataCrateGetFlags(const supportPinataCrate_s* crate);
const char16_t* supportPinataCrateGetName(const supportPinataCrate_s* crate);
uint32_t supportPinataCrateGetContents(const supportPinataCrate_s* crate);
const char16_t* supportPinataCrateGetText(const supportPinataCrate_s* crate);

}  // namespace detip::native::support

namespace detip::native::traps {

// trapsManagerGetNumberOfTrapsThatCanBeCreated(sceneId) (sub_825ABF58).
uint32_t trapsManagerGetNumberOfTrapsThatCanBeCreated(uint32_t sceneId);

}  // namespace detip::native::traps

namespace detip::native::ui {

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8) and the index of the signed in user (+0x2C,
// 0x83DBD4EC). Read inline. (As in scene_pinata_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8): a ui scene opened. (As in
// scene_pinata_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// XuiSystem_c::CreateScene(system, scene, created, init, a, b) (sub_82299D58).
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t scene, uint32_t* created, const void* init, uint32_t a, uint32_t b);

// XuiHandleManager_c_GetObj (sub_82297CC8) on the XUI system's handle manager (its +84): the object of a handle.
uiXuiObject_s* uiXuiSystemGetObj(uiXuiSystem_s* system, uint32_t handle);

// The XUI system's root (+8, the parent scenes navigate from), its in game scene (+100, as in scene_pinata_pending.h)
// and the handle of the scene at the top of its scene stack (the list whose address is at +88: its last block's first
// word, -1 for an empty stack). Read inline.
uint32_t uiXuiSystemGetRoot(const uiXuiSystem_s* system);
app::appScene_s* uiXuiSystemGetIngameScene(const uiXuiSystem_s* system);
uint32_t uiXuiSystemGetTopSceneHandle(const uiXuiSystem_s* system);

// The XUI calls on objects and handles: XuiDestroyObject (sub_826A9990), XuiSceneInterruptTransitions (sub_826B36E0),
// XuiSceneNavigateFirst(parent, scene, user) (sub_826B35A8), XuiElementSetPosition (sub_826B42E8; as in
// ui_xui_pending.h), XuiElementGetBounds (Xui::XuiElementGetBounds, sub_823F1958), XuiElementSetShow::SetShow
// (sub_825C4018), XuiTextElementSetText (sub_82296100) and XuiControlPlayVisualRangeEx (sub_826B3030, the UI runtime's
// uiXuiControlPlayVisualRangeEx, as in ui_xui_pending.h).
void XuiDestroyObject(uiXuiObject_s* object);
void XuiSceneInterruptTransitions(uiXuiObject_s* scene);
void uiXuiSceneNavigateFirst(uint32_t parent, uint32_t scene, uint32_t user);
void uiXuiElementSetPosition(uiXuiHandle element, const ml::mlVec* position);
int32_t XuiElementGetBounds(uiXuiHandle element, float* width, float* height);
void XuiElementSetShow(uiXuiHandle element, uint32_t show);
void XuiTextElementSetText(uiXuiHandle* element, const char16_t* text);
int32_t uiXuiControlPlayVisualRangeEx(uiXuiHandle control, const char16_t* start, const char16_t* initial, const char16_t* end, uint32_t recurse);

// A scene object of the game's ui classes: its handle (+4), its XUI system (+32) and its state (+28, below 3 while it
// shows, 3 to 5 while it closes); its virtual functions at +116 (close it) and +120 (hide it). Read and called inline.
uint32_t uiXuiSceneGetHandle(const uiXuiScene_s* scene);
uiXuiSystem_s* uiXuiSceneGetSystem(const uiXuiScene_s* scene);
int32_t uiXuiSceneGetState(const uiXuiScene_s* scene);
void uiXuiSceneCloseVirtual(uiXuiScene_s* scene);
void uiXuiSceneHideVirtual(uiXuiScene_s* scene);

// XuiClass_Scene::Close(scene) (sub_82293290), XuiClass_Scene::OnOpenShow(scene) (sub_82292D50),
// XuiClass_Scene::_MeSetProperty(scene, handle, name, value) (sub_82293928) and XuiClass_Scene_Pinata::ModifyAbility
// (scene, ability, enable) (sub_825C5838).
uint32_t XuiClass_Scene__Close(uiXuiScene_s* self);
void XuiClass_Scene__OnOpenShow(uiXuiScene_s* scene);
void XuiClass_Scene___MeSetProperty(uiXuiScene_s* self, uiXuiHandle object, const char16_t* name, const char16_t* value);
void XuiClass_Scene_Pinata__ModifyAbility(uiXuiScenePinata_s* self, uint32_t ability, uint32_t value);

// The objects of the scenes' handles: an XUI system's handle manager (+84) and XuiHandleManager_c_GetObj(manager,
// handle) (sub_82297CC8; as in entity_avatar_pinata_slotmachine_pending.h), then the object of the class the shop
// opened, the ShopAccessoriser's and the ShopMessageBox's looked up by name once (the inlined GetObjectFromHandle, its
// statics at 0x83D21610 and 0x83D21630; as in ui_xui_pending.h).
struct uiXuiHandleManager_s;
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);
uiXuiObject_s* uiXuiObjectFromHandleOfClass(uiXuiHandle handle, const char16_t* className, const char16_t* baseClassName);

// The speech bubble scene's and the message box's own fields are read through their ui types
// (ui_xui_ingame_speechbubble.h, ui_xui_ingame_shop_messagebox_types.h). XuiClass_SpeechBubble::SetSpeechText(bubble,
// text) (sub_822946A8).
void XuiClass_SpeechBubble__SetSpeechText(uiXuiSpeechBubble_s* self, const char16_t* text);

// ShopBorder::_MeSetSubstate(border, substate) (sub_82631C60, native on the ShopBorder scene), and the shortcut the
// shop was entered by (the word at 0x83DBDC90 the border sets: 0 a visit, 1 and 2 straight to modes 19 and 6). Read
// and written inline.
struct uiShopBorder_s;
void ShopBorder___MeSetSubstate(uiShopBorder_s* self, uint32_t substate);
int32_t* uiShopBorderGetShortcut();

// The special offer (set by the ui's vision tick): the tag on offer (0x83DBDC94, 1 for all), its rate (0x82BD43C4),
// the class rate (0x82BD43C8) and the class on offer (0x82BD43CC, 46 for none). Read and written inline.
int32_t* uiGameShopGetOfferTag();
float* uiGameShopGetOfferRate();
float* uiGameShopGetOfferClassRate();
int32_t* uiGameShopGetOfferClass();

// uiGameShopHunterGetCost(service, tag) (sub_825B0E18), uiGameShopHunterGetFetchedAnimal(animal, service)
// (sub_825B0EA0), uiGameShopHunterClearFetchedAnimal() (sub_825B0DB0) and uiGameShopHunterHasFetchedAnimal()
// (sub_825B0F48).
int32_t uiGameShopHunterGetCost(uint32_t service, int32_t tag);
int32_t uiGameShopHunterGetFetchedAnimal(int32_t* animal, uint32_t* service);
void uiGameShopHunterClearFetchedAnimal();
int32_t uiGameShopHunterHasFetchedAnimal();

// The hunter's services (0x83D1E0A0, 508 bytes a service: its loc aid +256, its name +384) and the tinker's tickets
// (0x83D1F298, 440 bytes a ticket: its stats name +4, its loc aid +132, its name +388). Read inline.
const char* uiGameShopHunterGetServiceLocAid(uint32_t service);
const char* uiGameShopHunterGetServiceName(uint32_t service);
const char* uiGameShopTinkerGetTicketStatsName(uint32_t ticket);
const char* uiGameShopTinkerGetTicketLocAid(uint32_t ticket);
const char* uiGameShopTinkerGetTicketName(uint32_t ticket);

// meUpdateItems(list, shop) (sub_825B3688): a garden shop's items brought up to date. (Native in game/ui/ui_game.)
void meUpdateItems(garden::gardenShopUnit_s* list, int32_t shop);

// The inlined uiGameCanDoHoldCC: the current can do set's two counts (+204 and +244 of its 248 bytes, the set at +496
// of g_uiGameCanDoSets, 0x83DC23E8) raised for sets 0 and 1. uiGameCanDoReleaseCC() (sub_825AF2D0) undoes it.
void uiGameCanDoHoldCC();
void uiGameCanDoReleaseCC();

// uiGameShowCredits(a) (sub_825B43D8), uiGameCloseCredits() (sub_825B44D0) and uiGameGetImageFromTag(tag, image)
// (sub_825B4698, as in pinatajuice_pending.h).
void uiGameShowCredits(uint32_t a);
void uiGameCloseCredits();
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);

// UiSystemPinata::PlayShortDownSfx(scene) (sub_825B6DF8; native in ui_xui_ingame_journal_storymenu.cpp).
void uiSystemPinataPlayShortDownSfx(app::appScene_s* scene);

// uiLocTextGetText(aid, group, name) (sub_8228D9B8) and uiLocTextGetTextById(locText, group, name) (sub_8228DA40):
// a localised text, null when there is none.
const char16_t* uiLocTextGetText(const char* aid, const char* group, const char* name);
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* group, const char* name);

// The ui's text buffers: g_uiTextBuffer (0x83E9F4B0, 2048 wide characters) and the narrow one before it (0x83E9ECB0,
// 2048 bytes). Written inline.
char16_t* uiGetTextBuffer();
char* uiGetNarrowTextBuffer();

// The message the ui gives the focus with (objMsg 301, 28 bytes).
struct uiMsgGiveFocus_s {
  obj::objMsg_s header;
  uint32_t kind;                    // +0x04
  Ptr<avatar::avatarInst_s> object;  // +0x08
  Ptr<avatar::avatarInst_s> previous;  // +0x0C null
  uint32_t unknown_10;
  uint32_t unknown_14;              // +0x14 29
  uint32_t unknown_18;
};

// The friends menu's data (scene 78, 20 bytes): its callback when a friend is chosen, the owner, whether it is a gift
// and whether the crate holds something.
using uiFriendsMenuFinishedFunc = int32_t (*)(void* owner, uint64_t xuid, const char16_t* name, const char16_t* message, uint32_t value);
struct uiFriendsMenuData_s {
  uint32_t unknown_00;
  Fn<uiFriendsMenuFinishedFunc> finished;  // +0x04
  Ptr<void> owner;                          // +0x08
  uint32_t gift;                            // +0x0C
  uint32_t hasContents;                     // +0x10
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiMsgGiveFocus_s) == 28 && sizeof(uiFriendsMenuData_s) == 20);
#endif

}  // namespace detip::native::ui

namespace detip::native::cursor {

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorToolParams_s) == 40 && sizeof(cursorToolFertiliserParams_s) == 16);
#endif

}  // namespace detip::native::cursor

namespace detip::native::ui {

// XuiSystem_c::GetInstance(handle) (sub_82297D28, on the instance table at +0x54 of g_xuiSystem, the word at
// 0x83DBD4E8): the scene instance of a scene's handle, null when the XUI system does not know it. (As in
// entity_scenecontrol_pinata_store_pending.h.)
void* uiXuiSystemGetInstance(uiXuiSystem_s* system, uint32_t handle);

}  // namespace detip::native::ui

namespace detip::native::ui {

struct SpeechBubble_s;  // a SpeechBubble XUI scene object (ui_xui_ingame_speechbubble.h)

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol::mateminigame {

// SpeechBubble__GetObjectFromHandle(handle) (sub_823F1A70): the SpeechBubble object of an xui object's handle. (As in
// entity_scenecontrol_pinata_mateminigame.h, where it is native beside the mate mini game's, by the link order.)
ui::SpeechBubble_s* SpeechBubble__GetObjectFromHandle(uint32_t handle);

}  // namespace detip::native::entity::scenecontrol::mateminigame
