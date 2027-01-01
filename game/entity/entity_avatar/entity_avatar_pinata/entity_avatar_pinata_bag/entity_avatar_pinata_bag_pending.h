#pragma once

// entity_avatar_pinata_bag, native: what the bag's files call that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native. Declarations other pending
// headers already have are repeated word for word; entity_avatar_pending.h is not included, since
// game/avatar/avatar_pending.h (which it brings in) clashes with the native support_pinata_msg.h the bag calls.
//
// Fields the original reads or writes inline in structures of modules that are not native (the cursor, its marker,
// target and tool, the bag display, the ui system, the player and its profile, a seed, a model) are declared as
// accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_bag_display.h"
#include "ml/ml_types.h"

namespace detip::native::garden {

struct gardenMain_s;  // the garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::player {

struct playerInst_s;   // a player (stage 1 game/player)
struct profileInst_s;  // a player's profile

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiBagDisplay_s;                       // the BagDisplay XUI scene a bag shows its items on
struct uiGameShopUnlockablesManagerInst_s;   // a profile's shop unlockables
struct uiXuiClass_s;                         // an XUI class
struct uiXuiHandleManager_s;                 // an XUI system's handle manager
struct uiXuiSystem_s;                        // the XUI system

}  // namespace detip::native::ui

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;            // a player's cursor (stage 1 game/cursor), an avatar
struct cursorMarker_s;          // a cursor's marker (+224)
struct cursorSurfaceMonitor_s;  // the cursor's watch on the ground (+1244)
struct cursorTarget_s;          // a cursor's target info (+220)
struct cursorTool_s;            // the tool a cursor holds (+4040)

// cursorNetSyncSendToolAction(cursor, action, target, pos, data, a, b) (sub_822E2F28): a tool action sent to the host.
// (As in entity_avatar_pinata_fertiliser_pending.h.)
void cursorNetSyncSendToolAction(cursorInst_s* cursor, int32_t action, avatar::avatarInst_s* target, const ml::mlVec* pos, const void* data, uint32_t a, uint32_t b);

// cursorTargetToolListAddAvatar(target, avatar) (sub_822E6EA8): the avatar joins the target info's tool list. (As in
// entity_avatar_pinata_trickstick_pending.h.)
void cursorTargetToolListAddAvatar(cursorTarget_s* target, avatar::avatarInst_s* avatar);

// cursorMarkerSetWaitingForLiveReply(marker, waiting, a) (sub_822E05D0). (As in
// entity_scenecontrol_pinata_garden_pending.h.)
void cursorMarkerSetWaitingForLiveReply(cursorMarker_s* marker, uint32_t waiting, uint32_t a);

// cursorMarkerAdjustAvatarColourAndTransparency(marker, avatar, a, b, c, d) (sub_822E0700): an avatar the marker
// covers tinted. cursorMarkerTickBlockedPlacementColours(marker) (sub_822E0D88): the tints of what blocks a placement.
// cursorMarkerNetSyncRequestBagUse(cursor, tag, fromShop, trapBait) (sub_822D6168): a client asks the host to place a
// bag item. cursorNetSyncSendBagCallout(cursor, callout, tag) (sub_822E3AE0): a bag's callout sent to the session.
// cursorSurfaceMonitorSurfaceTargeted(monitor, surface) (sub_822E47E0): nonzero when the cursor points at the surface.
void cursorMarkerAdjustAvatarColourAndTransparency(cursorMarker_s* marker, avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t c, uint32_t d);
void cursorMarkerTickBlockedPlacementColours(cursorMarker_s* marker);
void cursorMarkerNetSyncRequestBagUse(cursorInst_s* cursor, int32_t tag, uint32_t fromShop, uint32_t trapBait);
void cursorNetSyncSendBagCallout(cursorInst_s* cursor, int32_t callout, int32_t tag);
int32_t cursorSurfaceMonitorSurfaceTargeted(cursorSurfaceMonitor_s* monitor, uint32_t surface);

// cursorInstGetPos(cursor): the cursor's position (+3924). (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);

// A cursor's marker (+224) and whether it is driven remotely (+1280). Read inline. (As in entity_body_pincam_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);

// The cursor's target (+220) and the avatar a target holds (+12). Read inline. (As in
// entity_scenecontrol_pinata_frontend_pending.h.)
cursorTarget_s* cursorInstGetTarget(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorTargetGetAvatar(const cursorTarget_s* target);

// The count of holds on a cursor (+3832). (As in entity_scenecontrol_pinata_frontend_pending.h.)
int32_t* cursorInstGetHoldCount(cursorInst_s* cursor);

// The pad user of a cursor: its pad's (+212) instance (+8) asked through the function at +260 of that instance. Read
// inline. (As in entity_avatar_pinata_signpost_pending.h.)
uint32_t cursorInstGetPadUser(const cursorInst_s* cursor);

// A cursor's tool (+4040), the tool's cursor (its +0) and the avatar it holds (its +60), and its watch on the ground
// (+1244). Read inline. (As in entity_avatar_pinata_trickstick_pending.h and entity_avatar_pinata_spade_pending.h.)
cursorTool_s* cursorInstGetTool(const cursorInst_s* cursor);
cursorInst_s* cursorToolGetCursor(const cursorTool_s* tool);
avatar::avatarInst_s* cursorToolGetAvatar(const cursorTool_s* tool);
cursorSurfaceMonitor_s* cursorInstGetSurfaceMonitor(const cursorInst_s* cursor);

// Whether a cursor holds a bag (+3812, counted in its holds) and whether its marker is busy (+928). Read and written
// inline.
int32_t* cursorInstGetBagHeld(cursorInst_s* cursor);
int32_t cursorMarkerGetBusy(const cursorMarker_s* marker);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityAvatarPinataSeedBigBrotherSaysYes(seed, plantTag, a) (sub_8235F4E0): nonzero when the seed's plant may grow at
// once.
int32_t entityAvatarPinataSeedBigBrotherSaysYes(avatar::avatarInst_s* seed, int32_t plantTag, uint32_t a);

// A seed's mode (+3792), growth (+3796), from the shop flag (+3888) and seed hole (+5272). Written inline.
int32_t* entityAvatarPinataSeedGetMode(avatar::avatarInst_s* seed);
int32_t* entityAvatarPinataSeedGetGrowth(avatar::avatarInst_s* seed);
uint32_t* entityAvatarPinataSeedGetFromShop(avatar::avatarInst_s* seed);
Ptr<avatar::avatarInst_s>* entityAvatarPinataSeedGetHole(avatar::avatarInst_s* seed);

}  // namespace detip::native::entity

namespace detip::native::garden {

// gardenBudgetSetException(tag, tagClass) (sub_824DC068): the garden budget lifted for the tag's class while it is set.
// (As in marker_pending.h.)
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden budget takes one more of tag.
// (As in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// gardenBudgetGetIsTagAvailableEx(tag, limitTag) (rex_gardenBudgetGetIsTagAvailable_824DC840): nonzero when the garden
// takes one more of tag; otherwise *limitTag names the tag whose limit is reached.
int32_t gardenBudgetGetIsTagAvailableEx(int32_t tag, int32_t* limitTag);

}  // namespace detip::native::garden

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in avatar_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::model {

// The two words at +588 and +592 of a drawn model a lit paving slab (or a cursor marker's tint) sets, cleared. Written
// inline. (As in entity_avatar_pinata_paving_pending.h.)
void modelInstClearPavingLight(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::gl {

// A model's switch states (+212): two bits a switch. Written inline. (As in entity_avatar_pinata_fence_pending.h.)
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);

// glModelSetColourDisplacementInBaseTargetFormat(model, origin, target, blend) (sub_82226320). (As in avatar_pending.h.)
void glModelSetColourDisplacementInBaseTargetFormat(model::modelInst_s* model, uint32_t origin, uint32_t target, float blend);

// glModelTexOverrideAlloc(model, name) (sub_822241E0), glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328) and glModelTexOverrideUpdate(override, time) (sub_82224268). (As in
// entity_avatar_pinata_sweet_pending.h.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

}  // namespace detip::native::gl

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::ml {

// mlNetVecIsNear(a, b, scene) (mlNetVecIsNear_822481E0): nonzero when the two positions pack to the same net sync
// position in the scene. (As in avatar_pending.h.)
int32_t mlNetVecIsNear(const mlVec* a, const mlVec* b, const app::appScene_s* scene);

}  // namespace detip::native::ml

namespace detip::native::pinataavatar {

// pinataavatarClassFuncInit(funcs) (sub_82511E18), _pinataavatarMessageHandler(avatar, msg) (sub_82513A08),
// pinataavatarInstTick(avatar) (sub_82516080) and pinataavatarInstDraw(avatar, params) (sub_825131B0). (As in
// entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38): the tag's localised name. (As in entity_avatar_pinata_crate_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0): the hosting box's player. (As in entity_avatar_pinata_crate_pending.h.)
playerInst_s* playerMainGetHost();

// playerCreditsDebit(player, amount, a) (sub_8252B9C0) and playerCreditsGetCanAfford(player, amount) (sub_8252BAC0).
// (As in entity_scenecontrol_pinata_slotmachine_pending.h.)
void playerCreditsDebit(playerInst_s* player, uint32_t amount);
int32_t playerCreditsGetCanAfford(playerInst_s* player, uint32_t cost);

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// A player's stage (+28: 1 in the starter stage). Read inline. (As in support_pinata_shop_pending.h.)
int32_t playerInstGetStage(const playerInst_s* player);

// The player workspace's just for fun flag (+52). (As in stats_pending.h.)
int32_t playerInstGetJustForFunFlag();

// A player's profile at +7792, and a profile's shop unlockables manager at +724. (As in diggablesurface_pending.h.)
profileInst_s* playerInstGetProfile(const playerInst_s* player);
ui::uiGameShopUnlockablesManagerInst_s* profileInstGetUnlockablesManager(const profileInst_s* profile);

}  // namespace detip::native::player

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, unusedR6, tag, r8, r9, r10, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a pinata avatar of tag made. The guest reads the tag in r7 and
// passes r8 to r10 on (r6 is unread); the other pending headers' eight parameter declaration has the tag in r6 and no
// r9 and r10, which the bag's calls set (the hidden avatar passes 11 in r10).
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t unusedR6, int32_t tag, uint32_t r8, uint32_t r9, uint32_t r10, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in
// entity_avatar_pinata_signpost_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::traps {

// trapsManagerBaitTrap(trapAvatar, bait) (sub_825AB540): the trap baited. trapsManagerNetSendBaitRemoved(trapAvatar,
// bait) (sub_825AABA0). (The second as in entity_scenecontrol_pinata_gardenparts_pending.h.)
void trapsManagerBaitTrap(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* bait);
uint32_t trapsManagerNetSendBaitRemoved(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* bait);

}  // namespace detip::native::traps

namespace detip::native::ui {

// The UI system's XUI system (the pinata net workspace's +40), the cursor a new bag belongs to (+480) and the last bag
// item chosen in each bag shop, by the shop less 39 (+484 on; the bag display's selection writes it). (The first as in
// entity_avatar_pinata_slotmachine_pending.h, the last as in ui_xui_ingame_bag_display_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
cursor::cursorInst_s* uiSystemInstGetBagCursor();
int32_t* uiGameGetLastBagItem(uint32_t index);

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8), an XUI system's handle
// manager (+84) and XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8). (As in
// entity_avatar_pinata_houseblock_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// The bag display's own calls and fields (BagDisplay::ShowErrorText, RefreshItem, SetButtonsEnabled and
// _MeSetButtonPosition, its list, showButtons and targetScale) come from ui_xui_ingame_bag_display.h.

// A closed XUI scene's handle (+376). Read inline.
uint32_t uiXuiSceneGetHandle(const void* scene);

// uiGameGetImageFromTag(tag, image) (sub_825B4698). (As in entity_avatar_pinata_slotmachine_pending.h.)
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);

// uiGameShopUnlockablesManagerInstIsTagUnlocked(manager, tag) (sub_825B2508): nonzero when the tag is unlocked.
int32_t uiGameShopUnlockablesManagerInstIsTagUnlocked(uiGameShopUnlockablesManagerInst_s* manager, int32_t tag);

// The shop's discounts: the tag on offer (0x83DBDC94, 1 for every tag) and the discount rate, the class discount and
// its class (0x82BD43C4 +0, +4, +8). Read inline.
int32_t uiGameShopGetTagOnOffer();
float uiGameShopGetDiscountRate();
float uiGameShopGetClassDiscountRate();
int32_t uiGameShopGetDiscountClass();

}  // namespace detip::native::ui
