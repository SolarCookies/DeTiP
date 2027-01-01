#pragma once

// entity_avatar_pinata_crate, native: what the crate's files call that has no native version yet. Declared only, with
// the guest symbol each stands for; they get their definitions when their modules go native. Declarations other pending
// headers already have are repeated word for word (the header each is copied from is named), and the pinata avatar's
// from entity_avatar_pending.h. This header does not include game/avatar/avatar_pending.h (through
// entity_avatar_pending.h), which clashes with the scene headers and with game/support/support_pinata_msg.h; what the
// crate needs of it is repeated here.
//
// Fields the original reads inline from structures of modules that are not native (the cursors, the garden and its
// budget, the guide, the live module's tables) are declared as accessors with the offset they stand for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers_ida.h"
#include "game/fx/fx_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/game_event/game_event_netsync.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataactor/pinataactor_types_pending.h"
#include "game/player/player.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorDisplay_s;  // a cursor's target info (+220 of a cursor)
struct cursorInst_s;     // a player's cursor (stage 1 game/cursor)
struct cursorMain_s;     // the scene's cursors (+2280 of the pinata workspace)
struct cursorMarker_s;   // a cursor's marker (+224 of a cursor)

}  // namespace detip::native::cursor

namespace detip::native::garden {

struct gardenBudgetWorkspace_s;  // the garden budget (0x83A5A8A8)
using gardenBudget_s = gardenBudgetWorkspace_s;
struct gardenBudgetLimits_s;  // the budget's limits (its +27192)
struct gardenMain_s;          // a garden's main workspace

}  // namespace detip::native::garden

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::ui {

struct uiLocTextArgList_s;  // a localised text's arguments

}  // namespace detip::native::ui

namespace detip::native::support {

struct supportPinataLabelWorkspace_s;  // the labels (game/support/support_pinata_label_types.h)

}  // namespace detip::native::support

namespace detip::native::entity {

struct entityAvatarFxExplodePartsParams_s;  // what an explode parts effect is made from
struct entityStrategyPinataAnimalInst_s;    // an animal's strategy (game/entity/entity_strategy)
struct entityStrategyPinataSelector_s;

// entityAvatarFxExplodePartsParamsInit(params, avatar) (sub_8220D388), the size of its params and the fields the
// original writes inline: the kind (+460), speed (+464), unit (+468), the word at +472, the spin (+476), the spread
// (+480) and the scale (+212). (As in support_pinata_actor_pending.h.)
void entityAvatarFxExplodePartsParamsInit(entityAvatarFxExplodePartsParams_s* params, avatar::avatarInst_s* avatar);
uint32_t entityAvatarFxExplodePartsParamsSize();
float* entityAvatarFxExplodePartsParamsGetScale(entityAvatarFxExplodePartsParams_s* params);
uint32_t* entityAvatarFxExplodePartsParamsGetKind(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpeed(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetUnit(entityAvatarFxExplodePartsParams_s* params);
uint32_t* entityAvatarFxExplodePartsParamsGetWord472(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpin(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpread(entityAvatarFxExplodePartsParams_s* params);

// entityStrategyPinataSelectorTryToDo(strategy, strategyId, selector) (native in game/entity/entity_strategy; as
// entity_strategy_decl_animal.h declares it, which brings in the strategy's whole tree of headers).
int32_t entityStrategyPinataSelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, entityStrategyPinataSelector_s* selector);

}  // namespace detip::native::entity

namespace detip::native::pinataavatar {

// The pinata avatar class's functions the crate passes on to. (As in entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);
obj::objInst_s* _pinataavatarNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::pinataavatar

namespace detip::native::scene {

// meRecursiveRemove(node, avatar), meRemoveInst(avatar) and sceneAvatarRemoveInstX(avatar): native in game/scene,
// declared as game/scene/scene_obj.h has them, since the crate's net sync files cannot include the scene's headers.
void meRecursiveRemove(ds::dsTreeNode_s* node, avatar::avatarInst_s* parent);
void meRemoveInst(avatar::avatarInst_s* avatar);
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08). (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (As in asset_pending.h.)
appScene_s* appSceneGetActiveScene();

// appSceneGetActiveSceneId() (sub_821C9FA0). (As in entity_scenecontrol_pinata_store_pending.h.)
uint32_t appSceneGetActiveSceneId();

// The guide's active blades (g_appMainGuideInst +4, 0x82C33E5C): bit 1 (2) while its keyboard is up. Read inline. (As
// in entity_scenecontrol_pinata_frontend_pending.h.)
uint32_t appMainGuideGetActiveBlades();

// The guide keyboard's completion callback and its data (g_appMainGuideInst +1596 and +1600), cleared when a crate
// waiting on the keyboard (mode 3) goes. Written inline; natively app_main_guide.cpp's. (As in app.h.)
void appMainGuideClearKeyboardDone();

// appMainGuideRunKeyboard(a, b, defaultText, title, description, result, length, callback, data, c) (sub_821C7C40):
// the guide's keyboard run into result; callback(data) runs when it closes. The callback and its data are addresses
// (entity_scenecontrol_pinata_frontend_pending.h declares them as words, which only holds in 32 bit pointer mode).
using appMainGuideKeyboardDoneFunc = void (*)(void* data);
void appMainGuideRunKeyboard(uint32_t a, uint32_t b, const char16_t* defaultText, const char16_t* title, const char16_t* description, char16_t* result, uint32_t length, appMainGuideKeyboardDoneFunc callback, void* data, uint32_t c);

}  // namespace detip::native::app

namespace detip::native::cursor {

// cursorMainGetWorkspace(scene) (sub_821F6840): the scene's cursors. (As in
// entity_scenecontrol_pinata_garden_pending.h.)
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);

// The two players' cursors of the cursors' workspace (+20 the first, +24 the second). Read inline. (As in
// entity_scenecontrol_pinata_garden_pending.h.)
cursorInst_s* cursorMainGetPlayerCursor(cursorMain_s* cursors, uint32_t player);

// A cursor's marker (+224) and whether it is driven remotely (+1280). Read inline. (As in
// entity_body_pincam_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
int32_t cursorInstGetRemote(const cursorInst_s* cursor);

// A cursor's player key (+172, a byte). Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t cursorInstGetKey(const cursorInst_s* cursor);

// A cursor's target info (+220). Read inline. (As in other pending headers.)
cursorDisplay_s* cursorInstGetDisplay(const cursorInst_s* cursor);

// A cursor's game id (it is an object: its key at +22, its save at +24), the crate it works with (+4164), and its
// target info's crate group (+76, the word after it at +80 cleared with it). Read and written inline.
const obj::gameIdComplete_s* cursorInstGetGameId(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetCrate(const cursorInst_s* cursor);
void cursorDisplaySetCrateGroup(cursorDisplay_s* display, int32_t group);

// cursorMarkerGetPickedUp(marker) (sub_822DF9D0). (As in entity_strategy_pending_id11.h.)
avatar::avatarInst_s* cursorMarkerGetPickedUp(cursorMarker_s* marker);

// cursorMarkerRecoil(marker, a, b) (sub_822DDD20). (As in entity_scenecontrol_misc_pending.h.)
void cursorMarkerRecoil(cursorMarker_s* marker, uint32_t a, uint32_t b);

// cursorMarkerGetActiveToken(marker) (sub_822DF958). (As in entity_mind_pincam_pending.h.)
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);

// cursorMarkerNetSyncSendRecoil(marker, recoil) (sub_822D1DA8) and cursorMarkerCrateShowTargetInfo(marker, target)
// (sub_822CD620).
void cursorMarkerNetSyncSendRecoil(cursorMarker_s* marker, uint32_t recoil);
uint32_t cursorMarkerCrateShowTargetInfo(cursorMarker_s* marker, avatar::avatarInst_s* target);

}  // namespace detip::native::cursor

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameEventSendCharacterFromTableEx(character, line, ...) (sub_824CB760): a character's line, about an avatar (the
// fifth argument). (As in the other pending headers that pass the avatar there.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

// gameIdFindOwner(id, a, b) (sub_82221FE8). (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameDigitalObjectsSend(obj, user, xuid, name, queue, flags) (sub_824C8980): an object sent to a player as a digital
// object with its description and flags.
void gameDigitalObjectsSend(avatar::avatarInst_s* obj, uint32_t user, uint64_t xuid, const char16_t* name, uint32_t queue, uint32_t flags);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8), gardenMainGetTopMostGardenScene() (sub_824E1158) and gardenMainGetGardenScene()
// (rex_gardenMainGetGardenScene_824E1120). (As in avatar_pending.h, entity_avatar_pinata_bifplant_pending.h and
// entity_scenecontrol_pinata_garden_pending.h.)
gardenMain_s* gardenMainGetGarden();
app::appScene_s* gardenMainGetTopMostGardenScene();
app::appScene_s* gardenMainGetGardenScene();

// The garden's labels (+19208) and its challenges controller (+19400). Read inline. (As in scene_pinata_pending.h and
// entity_strategy_pending_id09.h.)
support::supportPinataLabelWorkspace_s* gardenMainGetLabels(const gardenMain_s* garden);
Ptr<void>& gardenMainChallenges(gardenMain_s* garden);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8), gardenBudgetAddTag(tag, tagClass) (sub_824DCCA8),
// gardenBudgetRemoveTag(tag, tagClass) (sub_824DCEE8), gardenBudgetIsSubGardenOrLangstonShowing() (sub_824DC0E8) and
// SpaceCheck2(kind) (sub_824DD508): nonzero when the garden has no room for the kind. (As in bif_pending.h,
// generator2_pending.h and entity_scenecontrol_pinata_store_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);
void gardenBudgetAddTag(int32_t tag, int32_t tagClass);
void gardenBudgetRemoveTag(int32_t tag, int32_t tagClass);
int32_t gardenBudgetIsSubGardenOrLangstonShowing();
int32_t SpaceCheck2(uint32_t kind);

// The garden budget (0x83A5A8A8) and its fields gardenBudgetGetIsTagAvailable reads, which the crate's accessory check
// inlines (as entity_scenecontrol_pinata_store_pending.h has them): the size used (+8), the item count (+12) and limit
// (+32), the memory in use and reserved (+36, +40), the kind count (+27556), the scene entries (+27604), the exception
// state (+27996), the share of the garden in use (+28028), the limits (+27192), and what it writes: a refusal (+28000
// the tag, +28004 the kind, +28008 the reason), the reason cleared, and the accepted object (+27596 the tag, +27600 the
// kind).
gardenBudget_s* gardenBudgetGet();
uint32_t gardenBudgetGetMemoryUsed(const gardenBudget_s* budget);
uint32_t gardenBudgetGetMemoryReserved(const gardenBudget_s* budget);
uint32_t gardenBudgetGetLoadedMemory(const gardenBudget_s* budget);
uint32_t gardenBudgetGetItemCount(const gardenBudget_s* budget);
uint32_t gardenBudgetGetItemLimit(const gardenBudget_s* budget);
gardenBudgetLimits_s* gardenBudgetGetLimits(gardenBudget_s* budget);
uint32_t gardenBudgetGetKindCount(const gardenBudget_s* budget);
int32_t gardenBudgetGetSceneEntry(const gardenBudget_s* budget, uint32_t sceneId);
int32_t gardenBudgetGetExceptionState(const gardenBudget_s* budget);
float gardenBudgetGetFullShare(const gardenBudget_s* budget);
void gardenBudgetSetRefusal(gardenBudget_s* budget, int32_t tag, uint32_t kind, uint32_t reason);
void gardenBudgetClearRefusalReason(gardenBudget_s* budget);
void gardenBudgetSetPending(gardenBudget_s* budget, int32_t tag, uint32_t kind);

// The budget's exception state (+27996), which the crate's send sets to 1 while it makes its stored avatars. Written
// inline.
void gardenBudgetSetExceptionState(gardenBudget_s* budget, int32_t state);

// More of the budget the accessory check reads: the items per tag (the array at +68, a word per tag), whether a tag's
// stats memory is known (+72, a word per tag), the objects of a tag class (+27196, a word per class), the gates
// (+27560), the tags 757 (+27564), the lamps (+27568), the tags 767 (+27572), 2221 (+27576) and 798 (+27580), and of
// the limits a class's most objects, size and memory (+0, +4 and +8 of the class's 12 bytes).
uint32_t gardenBudgetGetTagItems(const gardenBudget_s* budget, int32_t tag);
uint32_t gardenBudgetGetStatsKnown(const gardenBudget_s* budget, int32_t tag);
uint32_t gardenBudgetGetClassCount(const gardenBudget_s* budget, uint32_t tagClass);
uint32_t gardenBudgetGetGateCount(const gardenBudget_s* budget);
uint32_t gardenBudgetGetTag757Count(const gardenBudget_s* budget);
uint32_t gardenBudgetGetLampCount(const gardenBudget_s* budget);
uint32_t gardenBudgetGetTag767Count(const gardenBudget_s* budget);
uint32_t gardenBudgetGetTag2221Count(const gardenBudget_s* budget);
uint32_t gardenBudgetGetTag798Count(const gardenBudget_s* budget);
uint32_t gardenBudgetLimitsGetClassMost(const gardenBudgetLimits_s* limits, uint32_t tagClass);
uint32_t gardenBudgetLimitsGetClassSize(const gardenBudgetLimits_s* limits, uint32_t tagClass);
uint32_t gardenBudgetLimitsGetClassMemory(const gardenBudgetLimits_s* limits, uint32_t tagClass);

}  // namespace detip::native::garden

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8) and liveSessionInstIsHosting(session) (sub_821C2158). (As in
// avatar_pending.h and bif_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionInstIsUserLocal(session, key) (sub_821C2210). (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// The signed in user of the ui system (MeUiSystemInst +44, the word at 0x83DBD4EC), and whether a user of the user
// groups (0x82C4AC80, 72 bytes a user) is signed in (its first word nonzero). Read inline. (As in
// entity_scenecontrol_pending.h.)
uint32_t liveUiSystemGetUser();
int32_t liveUserGroupIsSignedIn(uint32_t user);

// The name of a user of the user groups (+12 of the user, 0x82C4AC80 + user * 72; 16 wide characters). Read inline.
// (As in entity_scenecontrol_pinata_garden_pending.h.)
const char16_t* liveUserGroupGetUserName(uint32_t user);

// The xuid of a user of the user groups (+48 of the user, 0x82C4AC80 + user * 72). Read inline.
uint64_t liveUserGroupGetUserXuid(uint32_t user);

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30). (As in asset_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// The live net workspace's state (the word at 0x83D3C8A0; 2 while signed in to Live, when strings are verified at
// once). Read inline. (As in pinataactor_accessory_pending.h.)
int32_t liveNetGetStringVerifyMode();

// The string verify (stage 1 game/live/live_support/live_support_string.cpp): liveSupportStringVerifyInitData(verify,
// count) (sub_8223E1D8), liveSupportStringVerifyAddString(verify, text) (sub_8223E2E8: the string's index in the
// verify), liveSupportStringVerifyHasFinishedProcessing(verify, done) (sub_8223E348), meExecuteStringVerify(verify)
// (sub_8223E420: the task, nonzero while it runs) and liveSupportStringVerifyReleaseData(verify) (sub_8223E230).
// pinataactor_accessory_pending.h declares AddString and meExecuteStringVerify returning nothing; stage 1 returns the
// index and the task, which the crate keeps.
void liveSupportStringVerifyInitData(liveSupportStringVerify_s* verify, uint32_t count);
uint32_t liveSupportStringVerifyAddString(liveSupportStringVerify_s* verify, const char16_t* text);
uint32_t liveSupportStringVerifyHasFinishedProcessing(liveSupportStringVerify_s* verify, uint32_t* done);
uint32_t meExecuteStringVerify(liveSupportStringVerify_s* verify);
void liveSupportStringVerifyReleaseData(liveSupportStringVerify_s* verify);

// The service's answer for the string at `index` of a verify's reply, nonzero when the string was rejected (the
// original reads it inline through the address at the reply's +2; natively live_support_string.cpp reads the native
// reply, live_online_pending.h kStringVerifyReplyResults).
int32_t liveSupportStringVerifyReplyGetResultAt(const void* reply, uint32_t index);

}  // namespace detip::native::live

namespace detip::native::libcmt {

// wcsncpy_s(dst, size, src, count) (the guest's CRT). (As in entity_scenecontrol_pinata_competition_pending.h.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::xapi {

// lstrlenW(text) (the guest's kernel). (As in bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in actor_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

// objNetSyncUnpackDOV1CreateSLAVEParams(data, pos, dest) (sub_82250B50) and objNetSyncUnpackDOV2CreateParams(data,
// pos, dest) (sub_82250E30): a stored object's create params read from data at *pos into dest (new memory without
// one). entity_scenecontrol_pinata_store_pending.h declares the second with the destination as a word.
objNetSyncCreateParams_s* objNetSyncUnpackDOV1CreateSLAVEParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest);
objNetSyncCreateParams_s* objNetSyncUnpackDOV2CreateParams(const uint8_t* data, uint32_t* pos, objNetSyncCreateParams_s* dest);

}  // namespace detip::native::obj

namespace detip::native::pinatajuice {

// What the juice calls to check a place (+0x1A8, inside unknown_1A4 of the native struct) and to read its meter (+448),
// and its second impact callback (+0x1B0, beside onImpact). Written through accessors. (The first two as in
// entity_scenecontrol_pinata_gardenparts_pending.h and pinataactor_pending.h.)
using pinatajuicePlaceCheckFunc = uint32_t (*)(avatar::avatarInst_s* object, const ml::mlVec* pos, const ml::mlRot_s* rot);
using pinatajuiceGetMeterValueFunc = uint32_t (*)(avatar::avatarInst_s* avatar);
void pinatajuiceInstSetPlaceCheck(pinatajuiceInst_s* juice, pinatajuicePlaceCheckFunc func);
void pinatajuiceInstSetGetMeterValue(pinatajuiceInst_s* juice, pinatajuiceGetMeterValueFunc function);
void pinatajuiceInstSetOnImpactSecond(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc function);

// pinatajuiceGetPickedUp(juice) (native in game/entity/entity_strategy; as entity_strategy_decl_animal.h declares it).
avatar::avatarInst_s* pinatajuiceGetPickedUp(pinatajuiceInst_s* juice);

// The juice's net sync sends: pinatajuiceNetSyncSendInteractionPossible(avatar, possible, a) (sub_82520A68),
// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588) and pinatajuiceNetSyncSendInteraction(avatar)
// (sub_82565130). (The first two as in entity_scenecontrol_pinata_mate_pending.h and pinatajuice_pending.h.)
void pinatajuiceNetSyncSendInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible, uint32_t a);
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);
void pinatajuiceNetSyncSendInteraction(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinatajuice

namespace detip::native::pinataobj {

// pinataobjGetInteractionPossible(avatar) (sub_825236F0), pinataobjSetInteractionPossible(avatar, possible)
// (sub_82523790) and pinataobjGetLocName(tag) (sub_82523B38). (As in pinataactor_body_pending.h,
// entity_scenecontrol_pinata_store_pending.h and entity_scenecontrol_pinata_slotmachine_pending.h.)
uint32_t pinataobjGetInteractionPossible(avatar::avatarInst_s* avatar);
void pinataobjSetInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible);
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::player {

// The player workspace at 0x83DBED4C: the local player (+4), the tutorial player (+24), the tutorial flag (+48) and the
// just for fun flag (+52). (As in entity_scenecontrol_pending.h.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// playerMainGetHost() (sub_8252ECD0) and playerCreditsCredit(player, amount, a) (sub_8252B960). (As in
// entity_scenecontrol_pinata_dastardos_pending.h and entity_scenecontrol_pinata_mateminigame_pending.h.)
playerInst_s* playerMainGetHost();
void playerCreditsCredit(playerInst_s* player, uint32_t amount);

}  // namespace detip::native::player

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags)
// (rex_spawn_supportPinataCreateGeneral_82575AB8). (As in bif_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::support {

// The pinata tags' tables: supportPinataTagClassify(tag) (sub_825A0818), supportPinataTagGetShortestName(tag)
// (sub_825A1B58), supportPinataTagGetNumberOfLamps(tag) (sub_825A1DE0), supportPinataTagIsGate(tag) (sub_825A24D8),
// supportPinataTagIsHiredHelp(tag) (sub_825A1CF8), supportPinataTagIsPest(tag) (sub_825A1CA8) and
// supportPinataTag_meCountsTowardsTagLimit(tag) (sub_825A2778). (As in bif_pending.h, diggablesurface_pending.h,
// support_pinata_msg.h, entity_body_pinata_pending.h, actor_pending.h and
// entity_scenecontrol_pinata_slotmachine_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);
const char* supportPinataTagGetShortestName(int32_t tag);
uint32_t supportPinataTagGetNumberOfLamps(int32_t tag);
uint32_t supportPinataTagIsGate(int32_t tag);
uint32_t supportPinataTagIsHiredHelp(int32_t tag);
int32_t supportPinataTagIsPest(int32_t tag);
uint32_t supportPinataTag_meCountsTowardsTagLimit(int32_t tag);

// The crates' support (stage 1 support_pinata_crate.cpp) and the booty: supportPinataCrateCashInCredits(crate, parent)
// (sub_82574B70), supportPinataCrateUpdateLog(title, text) (sub_82574FF0), meGetCrateContentTag(crate) (sub_825751D8)
// and meCreateBootyAtPos(scene, pos, radius, tags, count, perItem, launch) (sub_82572F88). (As in
// support_pinata_sweet.h.)
void supportPinataCrateCashInCredits(avatar::avatarInst_s* crate, void* parent);
void supportPinataCrateUpdateLog(const char16_t* title, const char16_t* text);
int32_t meGetCrateContentTag(avatar::avatarInst_s* crate);
uint32_t meCreateBootyAtPos(app::appScene_s* scene, const ml::mlVec* pos, float radius, const int32_t* tags, uint32_t count, uint32_t perItem, uint32_t launch);

// supportPinataAvatarHideRemove(avatar, flags) (sub_82564210) and meSupportPinataAvatarHideSendMessage(avatar, other,
// toParty, flags) (sub_825644E8). (As in support_pinata_avatar.h.)
void supportPinataAvatarHideRemove(avatar::avatarInst_s* avatar, uint32_t flags);
void meSupportPinataAvatarHideSendMessage(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t toParty, uint32_t flags);

// supportPinataAvatarHideRemoveToParty(avatar, other, effect, callback, callbackAvatar, callbackData) (native in
// game/support; declared as game/support/support_pinata_avatar.h has it, which clashes with the crate's other headers):
// the avatar leaves for the party with its effect; callback(callbackAvatar, callbackData) runs when the effect ends.
void supportPinataAvatarHideRemoveToParty(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, uint32_t effect, fx::effectDisintegrateCallback callback, avatar::avatarInst_s* callbackAvatar, void* callbackData);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAvatarRefreshDisplay(avatar) (sub_825AE088): the avatar's name display refreshed.
void uiGameAvatarRefreshDisplay(avatar::avatarInst_s* avatar);

// uiGameAvatarGetDefaultNameForAvatar(avatar, a) (sub_825AEBA8). (As in entity_state_pinata_anim2stand_pending.h.)
const char16_t* uiGameAvatarGetDefaultNameForAvatar(avatar::avatarInst_s* avatar, uint32_t a);

// uiLocTextGetTextById(locText, group, name) (sub_8228DA40). (As in entity_scenecontrol_pinata_mateminigame_pending.h.)
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* tag, const char* name);

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// The ui's wide text buffer (g_uiTextBuffer, 0x83E9F4B0, 2048 characters). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
char16_t* uiGetTextBuffer();

// uiXuiIngameStarmenuHandleCrateMessageCompleted(menu) (sub_8263C390): the star menu's crate sends its message.
void uiXuiIngameStarmenuHandleCrateMessageCompleted(void* menu);

// uiGameShopUnlockablesManagerInstHasUnlockedEntry(manager, tag) (native only, the scan of the player's unlocked list
// the original inlines; as in ui_game_shop.h).
struct uiGameShopUnlockablesManagerInst_s;
int32_t uiGameShopUnlockablesManagerInstHasUnlockedEntry(const uiGameShopUnlockablesManagerInst_s* manager, int32_t tag);

}  // namespace detip::native::ui

