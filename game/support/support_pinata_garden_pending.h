#pragma once

// support_pinata_garden, native: what the garden support files (the clustered and diggable surfaces, the competition,
// entrance, flight target, hit, house, marker, scene and script files) call that has no native version yet. Declared
// only, with the guest symbol each stands for; they get their definitions when their modules go native. Declarations
// other pending headers already have are repeated here word for word.
//
// Fields the original reads inline from structures that have no native layout yet are declared as accessors with the
// offset they stand for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_pagelist.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/game_event/game_event_netsync.h"
#include "game/marker/marker_types.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_obj.h"
#include "game/scenegraph/scenegraph.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_world.h"
#include "game/traps_manager/traps_manager.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"
#include "ml/ml_yaw.h"
#include "platform/platform_win32.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::ds {

struct dsHandleUnit_s;
struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::game {

struct gameLiveSession_s;

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;
struct glModel_s;

}  // namespace detip::native::gl

namespace detip::native::live {

struct liveSearchResultsUnit_s;
struct liveSessionGroup_s;
struct liveSessionInst_s;
struct liveSessionUser_s;

}  // namespace detip::native::live

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneRegionWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::support {

struct supportPinataCompetitionWorkspace_s;
struct supportPinataTagGroup_Unit_s;

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiCompetitionLobbySlot_s;

}  // namespace detip::native::ui

namespace detip::native::pad {

// The second pad manager unit's lock count (0x83DBCCA8, its +8), which a competition holds while it has the pad
// (padLocked): native in pad_access.cpp. (As in entity_scenecontrol_pinata_competition_pending.h.)
uint32_t* padManagerGetPushCount();

}  // namespace detip::native::pad

namespace detip::native::app {

// appSceneWorkspaceGetUnitInUse. (As in entity_scenecontrol_pinata_mate_pending.h.)
int32_t appSceneWorkspaceGetUnitInUse(uint32_t unit);

// A scene unit's state (+16 is its type; the state is read as zero while the unit is live). Read inline.
int32_t appSceneWorkspaceGetUnitState(uint32_t unit);

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. The model init reads it inline. (As in asset_pending.h.)
appScene_s* appSceneGetActiveScene();

// appScenePop(scene, a) (sub_821C9C38): the scene popped off the app's scene stack. (As in entity_scenecontrol_pinata_garden_pending.h.)
uint32_t appScenePop(appScene_s* scene, uint32_t a);

// appScenePush(parent, label, id, startMode, load, makeActive, tickIfNotActive) (sub_821C9DC0): the next scene set up.
// (As in entity_scenecontrol_misc_pending.h.)
appScene_s* appScenePush(appScene_s* parent, const char* label, int32_t id, int32_t startMode, int32_t load, int32_t makeActive, int32_t tickIfNotActive);

// The scene of the scene workspace's really active unit (+0xC64 of g_appSceneWorkspace, 0x83D26F70), the drawn one;
// null without one. Read inline. (As in award_pending.h.)
appScene_s* appSceneGetReallyActiveScene();

// appSceneIsThreadId(scene, id) (sub_821CACD0): whether the scene's thread id is id. (As in pinataactor_accessory_pending.h.)
bool appSceneIsThreadId(const appScene_s* scene, int32_t id);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (Also in
// fx_pending.h.) (As in bif_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// appSceneGetSceneById(id), inlined: the scene of the scene stack's five units (504 bytes each from +0x90 of the
// workspace at 0x83D26F70: +16 the id, +4 the scene) with that id, null when none has it. (As in entity_scenecontrol_pending.h.)
appScene_s* appSceneGetSceneById(int32_t id);

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// scene type at +16. Read inline. (As in avatar_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);

// appSceneWorkspaceGetUnitType: (As in avatar_pending.h.)
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

}  // namespace detip::native::app

namespace detip::native::asset {

// assetIdGetNameCopy(name, aid) (sub_82241B20): the name of the asset aid names copied to name (128 bytes). (As in
// marker_pending.h.) (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
int32_t assetIdGetNameCopy(char* name, const uint8_t* aid);

}  // namespace detip::native::asset

namespace detip::native::avatar {

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

// avatarPosGet(avatar, pos) (sub_821EBC08), avatarRotGetPYR(avatar, rot) (sub_821EBFB0) and avatarRotSetPYR(avatar,
// rot) (sub_821EC198). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// What a cursor holds: the held item and the count of held items. Read inline.
uint32_t* cursorInstGetHeld(cursorInst_s* cursor);
uint32_t* cursorInstGetHeldCount(cursorInst_s* cursor);

// cursorInstClampToGarden(cursor, a) (sub_822C79C8).
void cursorInstClampToGarden(cursorInst_s* cursor, uint32_t a);

}  // namespace detip::native::cursor

namespace detip::native::game {

// gameLiveSessionShutdown(session) (sub_824D7120): a live session of the game shut down.
void gameLiveSessionShutdown(uint32_t session);

// gameLiveSessionIsActive: (As in entity_scenecontrol_pinata_competition_pending.h.)
int32_t gameLiveSessionIsActive(uint32_t session);

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said;
// returns the alert's handle. (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts. (As in entity_scenecontrol_pinata_competition_pending.h.)
void gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();

// gameLiveSessionGetFull(sessionKey) (sub_824D7E88; native in game_live_session.cpp): the game's live session of a key.
// (As in game_live.h.) Its join kind (+0x18), which the competition keeps its mode in, and its live session's update
// timer (+0x1F8 of the live session), the session timer a new mode restarts (native in game_live_session.cpp, read
// inline in the original).
gameLiveSession_s* gameLiveSessionGetFull(uint32_t sessionKey);
uint32_t* gameLiveSessionGetJoinKind(gameLiveSession_s* session);
float* gameLiveSessionGetUpdateTimer(gameLiveSession_s* session);

// gameEventSendMate(a, b, house, id, send, params) (sub_824CAC70): the mate game event sent, and meGameEventSendMateLocal(a,
// b, c, id, flag, params) (sub_824CC040) its local version. (As in game_event_send.h.)
void gameEventSendMate(avatar::avatarInst_s* a, avatar::avatarInst_s* b, avatar::avatarInst_s* house, const obj::gameIdComplete_s* id, uint32_t send, const void* params);
void meGameEventSendMateLocal(avatar::avatarInst_s* a, avatar::avatarInst_s* b, avatar::avatarInst_s* house, const obj::gameIdComplete_s* id, uint32_t flag, const void* params);

}  // namespace detip::native::game

namespace detip::native::garden {

// The garden's extent word (what the marker file sizes the moulds by). Read inline. (The ground height a sub garden's
// traps give is traps::trapsManagerIsTrapHere, game/traps_manager/traps_manager.h.)
int32_t gardenMainGetExtent(const gardenMain_s* garden);

// gardenMainGetTopMostGardenScene. (As in entity_avatar_pinata_bifplant_pending.h.)
app::appScene_s* gardenMainGetTopMostGardenScene();

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region. (Also in
// scene_pinata_foodsource_pending.h.) (As in entity_body_pinata_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// The garden's fields the join messages read inline: its scene (+0), time name (+4), hidden items (+2280), owner
// (+19112), time in seconds (the float at +4 of the block whose address is at +19204) and the list of avatars sent to
// joining boxes (the dsList2_s whose address is at +29016, null for none). (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenPavingGetPavingFactorAtPos(garden, pos) (sub_824E3BF0): how much the paving at pos raises what stands on it. (As in diggablesurface_pending.h.)
float gardenPavingGetPavingFactorAtPos(gardenMain_s* garden, const ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelReleaseTextureOverides(model) (sub_82226478): every texture override of a model released.
void glModelReleaseTextureOverides(model::modelInst_s* model);

// A model's scenegraph (its texture table is in gl_model_fields.h), and a texture override's mapping index, model and
// name. Read inline.
scenegraph::scenegraphInst_s* glModelGetScenegraph(model::modelInst_s* model);
int32_t* glModelTexOverrideGetMappingIndex(glModelTexOverride_s* override);
model::modelInst_s* glModelTexOverrideGetModel(glModelTexOverride_s* override);
const char* glModelTexOverrideGetName(glModelTexOverride_s* override);

// glModelTexOverrideClearTexture(override): the override's texture cleared. glModelRestoreMappingTexture(model, index): a
// mapping given back its own texture. glModelTexOverrideReplaceTexture(override, texture, a) (sub_82224328): the override's
// texture replaced.
void glModelTexOverrideClearTexture(glModelTexOverride_s* override);
void glModelRestoreMappingTexture(model::modelInst_s* model, int32_t index);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t a);

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelTexOverrideAlloc(model, name) (sub_822241E0): an override of the model's texture called name. (As in asset_pending.h.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstGetEnding. (As in entity_scenecontrol_pinata_garden_pending.h.)
uint32_t* liveSessionInstGetEnding(liveSessionInst_s* session);

// A session's fields: its key (+4), its state (+12), the host's address (+116), its member group (+176), the member
// count (+460) and the members' keys (+468, a byte each), and whether the member with a key is connected (it has a
// player, whose bit 0 at +12 is set). (As in asset_pending.h.)
uint32_t liveSessionInstGetKey(const liveSessionInst_s* session);

// A session's fields the pinata code reads inline: whether it plays (+492), whether it is ending (+484) and the host's
// member index (+508, a signed byte). (As in entity_scenecontrol_pinata_store_pending.h.)
int32_t liveSessionInstGetPlaying(const liveSessionInst_s* session);

// liveSessionInstGetState. (As in asset_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);

// liveSessionsGetByKey. (As in entity_body_pinata_animal_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);

// liveSessionsGetCurrentGroup. (As in diggablesurface_pending.h.)
liveSessionInst_s* liveSessionsGetCurrentGroup();

// A session's state, whether it is playing or ending, its members' users and the key of its first member, and whether a
// user is in the session. Read inline. (liveSessionsGetByKey as in entity_body_pinata_animal_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
liveSessionInst_s* liveSessionsGetCurrentGroup();
int32_t liveSessionInstGetEnding(const liveSessionInst_s* session);
liveSessionUser_s* liveSessionInstGetMemberUser(liveSessionInst_s* session, int32_t index);
uint32_t liveSessionInstGetFirstMemberKey(const liveSessionInst_s* session);
uint32_t liveSessionInstGetKey(const liveSessionInst_s* session);
uint32_t* liveSessionUserGetInSession(liveSessionUser_s* user, uint32_t key);

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30): the user's key in the session the key picks. (As in asset_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// liveUserGroupIsSignedIn. (As in entity_scenecontrol_pending.h.)
int32_t liveUserGroupIsSignedIn(uint32_t user);

// The live state (2 signed in), a session type's group, a group's user by index (sub_8223A1B0), a user's flags and seed key,
// and whether a session type is active (sub_82239F10); the user the ui system names. Read inline unless named.
int32_t liveGetState();
liveSessionGroup_s* liveSessionInstGetGroup(uint32_t session);
liveSessionUser_s* liveSessionGroupGetUser(liveSessionGroup_s* group, int32_t index);
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);
uint32_t liveSessionUserGetSeedKey(liveSessionUser_s* user);
uint32_t liveUiSystemGetUser();

// A session's group (+116), its members (+176), whether member `index` is connected (the member's +4 connection, bit 0
// of its +12), its member count (+460) and the member of each slot (the bytes from +468). Read inline. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);

// liveSessionInstIsActive. (As in entity_scenecontrol_pinata_competition_pending.h.)
int32_t liveSessionInstIsActive(uint32_t session);

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsClient(session) (sub_821C21A8). (Also in
// pinatajuice_pending.h.) (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in entity_scenecontrol_misc_pending.h.)
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// The search results (0x83D3CA3C), which the competition lobby joins by index: their count (+8), the first and a
// result's next. (As in live.h.)
int32_t* liveSearchResultsGetCount();
liveSearchResultsUnit_s* liveSearchResultsGetFirst();
liveSearchResultsUnit_s* liveSearchResultsUnitGetNext(const liveSearchResultsUnit_s* node);

}  // namespace detip::native::live

namespace detip::native::ml {

// The single precision helpers the support files reach as ml::MulAdd and the like (ml/ml_fpu.h keeps them in ml::fpu).
using fpu::ConvertToInt32TowardZero;
using fpu::ConvertToInt64;
using fpu::ConvertToInt64TowardZero;
using fpu::MulAdd;
using fpu::MulSub;
using fpu::NegMulSub;
using fpu::Select;

}  // namespace detip::native::ml

namespace detip::native::pinataavatar {

// Where a pinata avatar keeps its target group handle (+0x960): for a home, the group its entrance targets are in. Read
// inline. (Native in pinataavatar_inst.cpp, as pinataavatar.h declares it.)
scene::scenePinataTargetHandle_s* pinataavatarInstGetTargetGroup(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataavatar

namespace detip::native::player {

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// playerCreditsCredit(player, amount, a) (sub_8252B960) and playerCreditsDebit(player, amount, a) (sub_8252B9C0). (As in entity_scenecontrol_pinata_mateminigame_pending.h.)
void playerCreditsCredit(playerInst_s* player, uint32_t amount);

// playerInstSendMessage(player, msg) (sub_8252C6B8). (As in award_pending.h.)
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

// playerInstGetJustForFunFlag: (As in entity_scenecontrol_pending.h.)
int32_t playerInstGetJustForFunFlag();

// The player workspace (0x83DBED4C): the local player (+4), the tutorial's player (+24) and the tutorial flag (+48). (As in diggablesurface_pending.h.)
playerInst_s* playerInstGetLocalPlayer();

// playerInstGetTutorialFlag: (As in diggablesurface_pending.h.)
int32_t playerInstGetTutorialFlag();

// playerInstGetTutorialPlayer: (As in diggablesurface_pending.h.)
playerInst_s* playerInstGetTutorialPlayer();

}  // namespace detip::native::player

namespace detip::native::stats {

// A pinata's stats, read inline: the angry time (+1764), the flight target size and perch lookahead, and the aid of the
// group its hits name (+856).
const uint8_t* statsCommonGetHitGroupAid(const statsCommon_s* stats);

}  // namespace detip::native::stats

namespace detip::native::support {

// The gift slot keys (13 bytes from 0x83DC1F70). Read inline.
int8_t* supportPinataServiceGetSlotKeys();

// supportPinataMsg_Send_QueryPlayerStatForPlayer: (As in entity_scenecontrol_pinata_dastardos_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameCanDoRelease14() (as game/ui/ui_game.h has it): a hold of the can do counter at +0x14 released.
void uiGameCanDoRelease14();

// CompetitionLobby_meSetUserValue(lobby, user, seeds) (sub_825FB760): the seeds of a user set in the lobby;
// uiGameGotoFrontendEx(a) (sub_825B3CA0): back to the front end.
uint32_t CompetitionLobby_meSetUserValue(uiCompetitionLobby_s* self, uint32_t user, uint32_t value);
void uiGameGotoFrontendEx(uint32_t a);

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// uiGameClearCanDoSet. (As in support_pinata_shop_pending.h.)
void uiGameClearCanDoSet(uint32_t set);

// The ui hold count (g_uiGameHoldCount, 0x83DC25E0), native in ui_game.h, which cannot sit beside this header.
int32_t* uiGameGetHoldCount();

// The competition lobby's four slots (from +508 of the lobby) and what a slot holds: its tag (+268), avatar type, pad
// (+161), session key (+160) and value (+136). (Native in ui_xui_ingame_competition_lobby.h, which cannot sit beside
// this header.)
uiCompetitionLobbySlot_s* CompetitionLobbyGetSlot(uiCompetitionLobby_s* lobby, uint32_t index);
int32_t CompetitionLobbySlotGetTag(const uiCompetitionLobbySlot_s* slot);
int32_t XuiCompetitionLobbySlot__GetAvatarType(const uiCompetitionLobbySlot_s* self);
uint8_t CompetitionLobbySlotGetUser(const uiCompetitionLobbySlot_s* slot);
int8_t CompetitionLobbySlotGetPlayer(const uiCompetitionLobbySlot_s* slot);
uint32_t CompetitionLobbySlotGetValue(const uiCompetitionLobbySlot_s* slot);

// The can do sets (the mini game workspace at 0x83DC23E8, a 248 byte block per player and the running player at +496): the
// running set and a set's mating and hold counters and its mini game needs. uiGameGetCanDoMateMiniGame(secondPlayer)
// (sub_825B08F8), uiXuiSystemIsMatingAllowed() (sub_8229A5A8). Read inline unless named.
int32_t* uiGameCanDoGetCurrent();
int32_t* uiGameCanDoSetGetMatings(uint32_t set);
int32_t* uiGameCanDoSetGetHoldCount(uint32_t set);
int32_t* uiGameCanDoSetGetMinigameNeeded(uint32_t set);
int32_t* uiGameCanDoSetGetMinigameWanted(uint32_t set);
uint32_t uiGameGetCanDoMateMiniGame(uint32_t secondPlayer);
uint32_t uiXuiSystemIsMatingAllowed();

}  // namespace detip::native::ui

// ---------------------------------------------------------------------------------------------------------------------
// What the stage, fight, save game, cursor, cut scene and create files call (support_pinata_stage.cpp and on).
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::db {

struct dbModel_s;
// A model's volume list (dbModelGetVolumeList) is native in game/db/db.h.

}  // namespace detip::native::db

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

// uiLocTextArgListInit() (the glMemAlloc and dsList2ConstructX(list, 4, 3, 0) the callers inline),
// uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128), the tag's name added as an argument
// (uiLocTextArgListAddTagNameArg) and the list released (uiLocTextArgListRelease). (As in bif_pending.h and
// support_pinata_actor_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListAddTagNameArg(uiLocTextArgList_s* list, int32_t tag);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

}  // namespace detip::native::ui

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameEventSendCharacterFromTableEx(character, line, a, actor, ...) and gameEventNetSyncSendCharacterEvent(player,
// character, line, avatar, a, b). (As in support_pinata_actor_pending.h and other pending headers.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* actor, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::live {

struct liveMsg_s;      // a received live message
struct netPackInst_s;  // a net pack table

inline constexpr uint32_t kSessionKeyCurrent = 101;

// The session workspace's current session (g_liveSessions +20), and a session's members, their count, the key of each
// and whether a member is connected. (As in support_pinata_label_pending.h and asset_pending.h.)
liveSessionInst_s* liveSessionsGetCurrent();
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);

// liveSessionGroupGetAddress(members, member) (sub_82235540), liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel,
// header, buffer, bits, address, c, d, e, f) (sub_82230E28), meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40), the
// buffer let go (inlined) and liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset)
// (sub_822308F0). (As in support_pinata_label_pending.h.)
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998), the bits a pack's first entry takes,
// netPackPinataCompressBoolFrom(buffer, value, bit) (sub_824F9E78), netPackCommonAvatarFrom(buffer, id, bit, a)
// (sub_822228D0), netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8), mlNetPosCompressTo(buffer,
// pos, bit, scene, full) (sub_822482C8) and mlNetPosCompressFrom (sub_822483F0), and the pinata workspace's bool pack
// (0x83DBE370 + 80), read inline. (As in support_pinata_label_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
uint32_t netPackInstGetFirstEntryBits(const live::netPackInst_s* pack);
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit, uint32_t a);
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
live::netPackInst_s* netPackGetPinataBoolPack();

}  // namespace detip::native::net

namespace detip::native::cursor {

struct cursorCamera_s;  // a cursor's camera (stage 1 game/cursor)
struct cursorMarker_s;  // the marker the players' cursors share

// A cursor's fields, read inline: whether it is driven remotely (+1280), the cursor it then stands for
// (cursorInstGetPartnerCursor), its scene (+108), camera (+216), marker (+224), position (+3924) and reach (+4148); the
// marker's two players' cursors (+36 and +40). (As in the entity pincam and houseblock pending headers.)
int32_t cursorInstGetRemote(const cursorInst_s* cursor);
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);
app::appScene_s* cursorInstGetScene(const cursorInst_s* cursor);
cursorCamera_s* cursorInstGetCamera(const cursorInst_s* cursor);
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);
float cursorInstGetReach(const cursorInst_s* cursor);
cursorInst_s* cursorMarkerGetFirstCursor(const cursorMarker_s* marker);
cursorInst_s* cursorMarkerGetSecondCursor(const cursorMarker_s* marker);

// The avatar a cursor holds (its target info at +220, that one's +12; null without either), the XUI scene it shows
// (+3656, -1 for none) and cursorMarkerGetActiveToken(marker) (sub_822DF958): the avatar the marker holds. (As in the
// entity slot machine, pincam and crate pending headers.)
avatar::avatarInst_s* cursorInstGetHeldAvatar(const cursorInst_s* cursor);
int32_t* cursorInstGetXuiScene(cursorInst_s* cursor);
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);

// cursorInstSetPosAndRot(cursor, pos, rot, a) (sub_822C9F98). (As in other pending headers.)
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t a);

// A cursor camera's pitch (+88, as in entity_mind_pincam_pending.h), default distance (+56) and default height (+80),
// read inline, and cursorCameraSetTargetInfo(camera, pitch, distance, height, yaw, snap) (sub_822C2748): each value given
// by address kept and handed to the camera avatar.
float cursorCameraGetPitch(const cursorCamera_s* camera);
float cursorCameraGetDistanceDefault(const cursorCamera_s* camera);
float cursorCameraGetHeightDefault(const cursorCamera_s* camera);
void cursorCameraSetTargetInfo(cursorCamera_s* camera, const float* pitch, const float* distance, const float* height, const float* yaw, uint32_t snap);

}  // namespace detip::native::cursor

namespace detip::native::app {

// The cutscenes' flags (0x83D28CE8; 0x800 hides every avatar). Read inline. (As in pinataactor_pending.h.)
uint32_t appGetCutsceneFlags();

}  // namespace detip::native::app

namespace detip::native::garden {

// gardenRegionGetRegionIdFromPosition(garden, pos) (sub_824E7F70): the garden region pos lies in. (As in other pending
// headers.)
int32_t gardenRegionGetRegionIdFromPosition(gardenMain_s* garden, const ml::mlVec* pos);

// gardenRegionGetRandomPosInRegionExclusive(garden, region, pos) (sub_824E8000): a random position in the garden region.
int32_t gardenRegionGetRandomPosInRegionExclusive(gardenMain_s* garden, int32_t region, ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::traps {

// trapsManagerCanTrapBeBaited(trap) (sub_825AB618): whether bait can be put in the trap.
uint32_t trapsManagerCanTrapBeBaited(avatar::avatarInst_s* trap);

}  // namespace detip::native::traps

namespace detip::native::entity {

// A plant's attackAnim (entityAvatarPinataBifPlantInst_s, +0x113C), the locator id a throwing plant's projectile leaves
// from. Read inline; the plant's types header cannot be included beside the support avatar types yet (both define
// supportPinataAvatarEatData_s).
uint16_t entityAvatarPinataBifPlantGetAttackAnim(const avatar::avatarInst_s* plant);

// The cursor that holds an avatar of the held class (11; its +3780). Read inline.
cursor::cursorInst_s* entityAvatarPinataGetHolderCursor(const avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity

namespace detip::native::app {

struct appMainFileSubUnit_s;  // one file of a save content being read or written (stage 1 game/app/app_main)
struct appMainFileUnit_s;     // a save content package being worked on

// The title id (0x83D28F04, what a new save's content data starts with), the cutscenes allocated (0x83D28CE4, as in
// pinataactor_pending.h) and the save file system's enableSaving (+0 of appMainFileWorkspace_s at 0x82BF6130; saves may
// be written while it is set). Read inline.
uint32_t appGetTitleId();
uint32_t appGetAllocatedCutscenes();
int32_t appMainFileGetEnableSaving();

// appMainFileUnitInit(userIndex, driveName, data, creationFlags, cacheSize, maxFileSize, thumbnail, thumbnailSize)
// (sub_821C6830, as in scene_pinata_saving_pending.h), appMainFileSaveAddFile(unit, name, a, data, size, flags)
// (sub_821C5900): a file of the data added to a unit being saved, and appMainFileLoadOpenFile(unit, name, a, b)
// (sub_821C55C0, as in support_pinata_shop_pending.h).
appMainFileUnit_s* appMainFileUnitInit(uint32_t userIndex, const char* driveName, const platform::ContentData_s* data, uint32_t creationFlags, uint32_t cacheSize, uint32_t maxFileSize, const void* saveThumbnailContentData, uint32_t saveThumbnailContentDataSize);
appMainFileSubUnit_s* appMainFileSaveAddFile(appMainFileUnit_s* unit, const char* name, uint32_t a, const void* data, uint32_t size, uint32_t flags);
appMainFileSubUnit_s* appMainFileLoadOpenFile(appMainFileUnit_s* unit, const char* fileName);

}  // namespace detip::native::app

namespace detip::native::cutscene {

// How many cutscenes are blending in (the word at 0x83DC25E0). Read inline. (As in scene_control_pending.h.)
int32_t cutsceneMainGetBlendCount();

}  // namespace detip::native::cutscene

namespace detip::native::cursor {

struct cursorMain_s;  // a scene's cursors
struct cursorTool_s;  // a cursor's tool

// cursorMainGetWorkspace(scene) (sub_821F6840), cursorMainGetCursor(cursors, key) (sub_822CC598) and the two cursors of
// a scene's cursors (+20 the local one, +24 the second player's), read inline. (As in support_pinata_shop_pending.h.)
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);
cursorInst_s* cursorMainGetLocalCursor(const cursorMain_s* cursors);
cursorInst_s* cursorMainGetSecondCursor(const cursorMain_s* cursors);

// A marker's mode (its first word; 1 and 4 leave a save alone), read inline, and cursorMarkerIsCarrying(marker)
// (sub_822E0938).
int32_t cursorMarkerGetMode(const cursorMarker_s* marker);
uint32_t cursorMarkerIsCarrying(cursorMarker_s* marker);

// A cursor's tool slot (+4040, as in entity_scenecontrol_pinata_slotmachine_pending.h), read inline, and
// cursorToolCameraGetShotSummary(tool, value) (sub_822E90C8): the camera tool's shot handed the value.
Ptr<cursorTool_s>* cursorInstGetToolSlot(cursorInst_s* cursor);
void cursorToolCameraGetShotSummary(cursorTool_s* tool, support::supportPinataPhotoCapture_s* summary);

}  // namespace detip::native::cursor

namespace detip::native::fs {

struct FSObject_s;

}  // namespace detip::native::fs

namespace detip::native::game {

// meGameProfileBuildSaveData() (sub_824D9F48): the profile's save data, a block starting with its size.
void* meGameProfileBuildSaveData();

// The word beside the cutscene blend count (0x83DC25EC, two words; read as uiTutorialGetFrozen and the couch's join
// state elsewhere, which a save waits on) and the digital objects' running flag (0x83A58970). Read inline. (As in
// entity_scenecontrol_misc_pending.h.)
int32_t* gameCutsceneBlendCountMirror();
int32_t* gameDigitalObjectsGetRunning();

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() and gardenMainGetGardenScene() (rex_gardenMainGetGardenScene_824E1120), the garden's active for
// save flag (+68), its name id (+19960, -1 for none) and its time name word (+4, the id a save header keeps). Read
// inline. (As in the scene saving, avatar and other pending headers.)
gardenMain_s* gardenMainGetGarden();
app::appScene_s* gardenMainGetGardenScene();
int32_t& gardenMainActiveForSave(gardenMain_s* garden);
int32_t gardenMainGetNameId(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. (As in support_pinata_label_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl

namespace detip::native::live {

// The live user group's save block countdown (the float at +324 of g_meLiveUserGroup, 0x82C4AC70; saving waits while
// it is above 0), the session of the default key (g_liveSessions +28, as in support_pinata_label_pending.h) and the
// session workspace's word at +24 (a session being made or joined; a save waits while it is set). Read inline.
float liveUserGroupGetSaveBlockTimer();
liveSessionInst_s* liveSessionsGetDefault();
liveSessionInst_s* liveSessionsGetJoining();

}  // namespace detip::native::live

namespace detip::native::platform::online {

// XTS_PhotoSubmit(user, stats, size, data, result, timeout, task) (sub_82A74F58): a photo and its stats submitted, the
// online task started; XTS_TaskContinue(task) (sub_82A74810): 2 while it runs, 0 or more once done, an error below 0;
// and XTS_TaskClose(task) (sub_82A74888, as in support_pinata_shop_pending.h).
int32_t PhotoSubmit(uint32_t user, const void* stats, uint32_t size, const void* data, uint32_t* result, uint32_t timeout, uint32_t* task);
int32_t TaskContinue(uint32_t task);
uint32_t TaskClose(uint32_t task);

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct profileInst_s;  // a player's profile

// A player's profile (+7792) and its 64 bit id (the profile's first 8 bytes, high word first), read inline, and
// playerProfileGetToolIsUseable(profile, player, a, b) (sub_82532500). (The first two as in other pending headers.)
profileInst_s* playerInstGetProfile(const playerInst_s* player);
const uint32_t* playerInstGetProfileId(const playerInst_s* player);
uint32_t playerProfileGetToolIsUseable(profileInst_s* profile, playerInst_s* player, uint32_t a, uint32_t b);

}  // namespace detip::native::player

namespace detip::native::thread {

struct threadMsg_s;  // a message between game threads: a 16 byte header, then its payload

// threadMsgCreate(msgId, destination, msgPtr) (sub_8228D690), threadMsgSend(msg) (sub_8228D748, which the original
// also inlines) and the payload after the header (+16). (As in scene_pinata_pending.h.)
void threadMsgCreate(uint32_t msgId, uint32_t destination, threadMsg_s** msg);
void threadMsgSend(threadMsg_s* msg);
void* threadMsgGetPayload(threadMsg_s* msg);

}  // namespace detip::native::thread

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8), its in game scene (+100) and whether it shows
// a scene (the list whose address is at +88 has its word at +4 set). Read inline. (The first two as in other pending
// headers.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
app::appScene_s* uiXuiSystemGetIngameScene(const uiXuiSystem_s* system);
int32_t uiXuiSystemIsShowingScene(const uiXuiSystem_s* system);

// uiLocTextGetTextById(locText, tag, name) (sub_8228DA40): a localised text, null when there is none.
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* tag, const char* name);

}  // namespace detip::native::ui

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when this box owns the object of the game id (the original tests
// the low byte). (As in other pending headers.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::support {

struct supportPinataPhotoCapture_s;          // a captured photo (support A's support_pinata_shop_types.h)
struct supportPinataPhotoThumbnailLayout_s;  // a thumbnail block as the photo code lays it out (the save game's
                                             // supportPinataPhotoThumbnail_s, support_core_types.h)

// supportPinataServiceIsAnyPlayerInShop() (support_pinata_service.cpp) and supportPinataPhoto_meSetupThumbnail(thumbnail,
// capture, sizeA, sizeB) (support_pinata_permissions.cpp), as in support_pinata_shop.h.
uint32_t supportPinataServiceIsAnyPlayerInShop();
uint32_t supportPinataPhoto_meSetupThumbnail(supportPinataPhotoThumbnailLayout_s* thumbnail, const supportPinataPhotoCapture_s* capture, uint32_t sizeA, uint32_t sizeB);

}  // namespace detip::native::support
