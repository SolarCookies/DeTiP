#pragma once

// entity scenecontrol pinata frontend, native: what the frontend and the title garden (entity_scenecontrol_pinata_
// frontend.cpp, entity_scenecontrol_pinata_titlegarden.cpp) call that has no native version yet, beyond the base
// entity_scenecontrol_pending.h. Declared only, with the guest symbol each stands for; they get their definitions when
// their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the ui's XUI scenes and menus, the
// cursor and its ui, the entity avatars, bodies and minds the entity agents convert, the game session and profile, the
// ui game's can do sets, the live users) and guest globals other modules own are declared as accessors with the offset
// or address the original uses. Declarations other pending headers already have are repeated word for word.

#include <cstdint>

#include "game/game/game.h"
#include "game/game_live/game_live_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_animal.h"
#include "game/ui/ui_game_state_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorBodyInst_s;      // an actor's body (game/actor)
struct actorMindInst_s;      // an actor's mind (game/actor)

}  // namespace detip::native::actor

namespace detip::native::app {

using appMainGuideKeyboardDoneFunc = void (*)(void* data);  // as app_types.h

struct appMainFileReservedDevice_s;  // a drive the auto save holds on to (stage 1 game/app)

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMain_s;    // the scene's cursors (+2280 of the pinata workspace)
struct cursorTarget_s;  // what a cursor points at (its +220)
struct cursorUi_s;      // a cursor's ui (its +224)
struct cursorUiTask_s;  // the task the ui's garden runs (its garden's +4040)

}  // namespace detip::native::cursor

namespace detip::native::ds {

struct dsHandleUnit_s;           // a handle's unit (game/ds)
struct dsLinkedListNode_s;       // a node of a linked list (game/ds)

}  // namespace detip::native::ds

namespace detip::native::entity {

struct entityBodyPincamInst_s;            // the pinata camera's body (entity_pincam_types.h, the entity agents')
struct entityStrategyPinataAnimalInst_s;  // an animal's strategy (entity_strategy_types.h)
struct entityStrategyPinataAnimalMoveContext_s;
struct entityStrategyPinataAnimalIdParams_s;
struct entityStrategyPinataSelector_s;
struct interruptMask_s;

}  // namespace detip::native::entity

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneRegion_s;           // a region of the scene (scene_region_types.h)
struct sceneRegionWorkspace_s;  // the scene's regions
struct scenePinataTarget_s;     // a target of a target group (stage 1 game/scene/scene_pinata)

}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiLocTextArgList_s;    // the arguments a localised text is filled with
struct uiXuiSystem_s;         // the XUI system the ui draws its scenes with
struct uiXuiHandleManager_s;  // an XUI system's handles (its +84)
struct uiXuiScene_s;          // an XuiClass_Scene instance
struct uiXuiClass_s;          // an XUI class (XuiFindClass)
struct uiButtonMenu_s;        // a ButtonMenu instance
struct uiStarMenu_s;          // a StarMenu instance

}  // namespace detip::native::ui

namespace detip::native::game {

struct gameNotifyNode_s;  // a node of the game's notify callbacks (gameNotifyCallbackInit)

// What a popup or a character's line calls when it is done, with the context it was given.
using gameEventPopupFunc = void (*)(void* context);


}  // namespace detip::native::game

// ---------------------------------------------------------------------------------------------------------------------
// Declarations
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (As in asset_pending.h.)
appScene_s* appSceneGetActiveScene();

// appMainGuideRunKeyboard(a, b, defaultText, title, description, result, length, callback, data, c) (sub_821C7C40):
// the guide's keyboard run into result.
void appMainGuideRunKeyboard(uint32_t a, uint32_t b, const char16_t* defaultText, const char16_t* title, const char16_t* description, char16_t* result, uint32_t length, appMainGuideKeyboardDoneFunc callback, void* data, uint32_t c);

// The guide's active blades (g_appMainGuideInst +4, 0x82C33E5C): bit 1 (2) while its keyboard is up. Read inline.
uint32_t appMainGuideGetActiveBlades();

// The two words of a drive the auto save holds on to (+0, +4) cleared. Written inline.
void appMainFileReservedDeviceClear(appMainFileReservedDevice_s* device);

// The scene's mode (+0x84). Read inline.
int32_t appSceneGetMode(const appScene_s* scene);

// The scene's region workspace (+2824). (As in actor_pending.h.)
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarExtentUpdateProximitySphereScale(inst), native in avatar_extent.cpp (avatar.h clashes with the actor pending
// headers the actor support brings in). (As in avatar.h.)
void avatarExtentUpdateProximitySphereScale(avatarInst_s* inst);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// cursorInstSetPosAndRot(cursor, pos, rot, a) (sub_822C9F98).
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t a);

// cursorInstIsBusy(cursor) (sub_822CB160).
uint32_t cursorInstIsBusy(cursorInst_s* cursor);

// cursorMarkerRecoil(ui, a, b) (sub_822DDD20): the cursor's marker springs back.
void cursorMarkerRecoil(cursorUi_s* ui, uint32_t a, uint32_t b);

// cursorToolBagTickTargets(target) (sub_822E7680).
void cursorToolBagTickTargets(cursorTarget_s* target);

// meFillTargetInfoStructureEx(target, a, b, c, d) (sub_822E60A0): the target's info filled again.
uint32_t meFillTargetInfoStructureEx(cursorTarget_s* targets, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t suckMarker, uint32_t force);

// A cursor's fields the frontend reads and writes inline: its target (+220), its ui (+224), whether it is ready (+4040),
// the copy of its position (+3936), and the frontend's hold on it (+3752) with its count of holds (+3832).
cursorTarget_s* cursorInstGetTarget(const cursorInst_s* cursor);
cursorUi_s* cursorInstGetUi(const cursorInst_s* cursor);
int32_t cursorInstGetReady(const cursorInst_s* cursor);
ml::mlVec* cursorInstGetPosCopy(cursorInst_s* cursor);
int32_t* cursorInstGetFrontendHeld(cursorInst_s* cursor);
int32_t* cursorInstGetHoldCount(cursorInst_s* cursor);

// The avatar a cursor's target is (+12).
avatar::avatarInst_s* cursorTargetGetAvatar(const cursorTarget_s* target);

// A cursor ui's fields: its garden's task (the garden +8, its +4040) and that task's kind (+4), its garden's scene
// (+108 of the garden), whether it is taken (+16) and its second flag (+28), its two pips (+36, +40, entity pinata
// cursor avatars) and the frontend that holds it (+1404).
cursorUiTask_s* cursorUiGetTask(const cursorUi_s* ui);
int32_t cursorUiTaskGetKind(const cursorUiTask_s* task);
app::appScene_s* cursorUiGetScene(const cursorUi_s* ui);
int32_t* cursorUiGetTaken(cursorUi_s* ui);
int32_t* cursorUiGetTakenToo(cursorUi_s* ui);
avatar::avatarInst_s* cursorUiGetPip(const cursorUi_s* ui, uint32_t index);
void cursorUiSetFrontend(cursorUi_s* ui, void* frontend);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityAvatarPinataSignpostShowOwnTexture(signpost) (sub_82361AE8) and entityAvatarPinataSignpostShowAssetTexture
// (signpost, aid) (sub_82361A18): a signpost shows its own texture, or the asset texture of an aid string.
void entityAvatarPinataSignpostShowOwnTexture(avatar::avatarInst_s* signpost);
void entityAvatarPinataSignpostShowAssetTexture(avatar::avatarInst_s* signpost, const char* aid);

// A signpost lit (its team data +120, that block's +664 set to 1). Written inline.
void entityAvatarPinataSignpostSetLit(avatar::avatarInst_s* signpost);

// entityAvatarPinataCursor_meStopFx(cursor) (sub_8232FCF0) and entityAvatarPinataCursor_meStartFx(cursor)
// (sub_8232FB18): a pip cursor's effect stopped or started.
void entityAvatarPinataCursor_meStopFx(avatar::avatarInst_s* cursor);
void entityAvatarPinataCursor_meStartFx(avatar::avatarInst_s* cursor);

// A pip cursor's fields: its token's shown word (the token +3784, its +8), its own shown word (+3804) and its effect
// (+4140, null for none). Written and read inline.
void entityAvatarPinataCursorSetTokenShown(avatar::avatarInst_s* cursor, uint32_t shown);
void entityAvatarPinataCursorSetShown(avatar::avatarInst_s* cursor, uint32_t shown);
const void* entityAvatarPinataCursorGetEffect(const avatar::avatarInst_s* cursor);

// entityBodyPincamInstUpdateCamPosRot(body) (sub_8238E2E0): the virtual camera placed and turned as the pincam's body.
// (As in entity_body_pincam_pending.h.)
void entityBodyPincamInstUpdateCamPosRot(entityBodyPincamInst_s* body);

// The pincam body's blending (+0x654, nonzero while the camera is on its way) and the line of sight's first word
// (+0x678). Read and written inline.
uint32_t entityBodyPincamGetBlending(const entityBodyPincamInst_s* body);
void entityBodyPincamSetLineOfSightUnknown678(entityBodyPincamInst_s* body, uint32_t value);

// The strategy functions the title garden calls (native in entity_strategy: entity_strategy_decl_*.h, repeated here
// word for word): entityStrategyPinataSelectorTryToDo (sub_824C0288), entityStrategyPinataAnimalControllerSet
// (sub_82436E60), entityStrategyPinataAnimalInterruptHandleMask (sub_824A7720), entityStrategyPinataAnimalMoveTickX
// (sub_824ABFC8), meMoveToPosition (sub_824AD620), entityStrategyPinataAnimalMoveToAvatarX (sub_824ABAB0),
// entityStrategyPinataAnimalMoveMeanderToDestination (sub_824AB860), entityStrategyPinataAnimalIdParamsGet
// (sub_82473850).
int32_t entityStrategyPinataSelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, entityStrategyPinataSelector_s* selector);
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask);
int32_t entityStrategyPinataAnimalMoveTickX(entityStrategyPinataAnimalInst_s* strategy, uint32_t* out);
int32_t meMoveToPosition(entityStrategyPinataAnimalMoveContext_s* context, const ml::mlVec* pos);
int32_t entityStrategyPinataAnimalMoveToAvatarX(entityStrategyPinataAnimalMoveContext_s* context, avatar::avatarInst_s* avatar);
uint32_t entityStrategyPinataAnimalMoveMeanderToDestination(entityStrategyPinataAnimalInst_s* strategy, const ml::mlVec* dest, float speed, float deviation, uint32_t unused, int32_t useBody, uint32_t walkFlag);
const entityStrategyPinataAnimalIdParams_s* entityStrategyPinataAnimalIdParamsGet(entityStrategyPinataAnimalInst_s* strategy, uint32_t id);

// entityStrategyPinataAnimalIdRoamSubGarden_meFindSafePointNear(strategy, out) (sub_8248C3E0): a safe point near the
// animal, 0 when there is none.
int32_t entityStrategyPinataAnimalIdRoamSubGarden_meFindSafePointNear(entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameEventCreateButtonsAndPopup(handle, pip, owner, event, callback, context) (sub_824CC290): a popup (and its
// buttons) shown, its handle and pip stored where given (either may be null).
uint32_t gameEventCreateButtonsAndPopup(uint32_t* handle, uint32_t* pip, void* owner, uint32_t event, gameEventPopupFunc callback, void* context);

// gameEventDestroyButtonsAndPopup(handle, pip, a) (sub_824CC3B8).
void gameEventDestroyButtonsAndPopup(uint32_t* handle, uint32_t* pip, uint32_t a);

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line said with text arguments (the ninth argument). The frontend passes its owner in r7 and its done callback and
// context in r9 and r10, so they are typed here; bif_pending.h has the all word form.
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, void* owner, uint32_t c, gameEventPopupFunc callback, void* context, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

// gameNotifyCallbackInit (sub_82222BD8) is native in game/game/game.h. A notify node's link (+0, the previous and next
// nodes) and the context a notification brings (+8). Read inline.
ds::dsLinkedListNode_s* gameNotifyNodeGetLink(gameNotifyNode_s* node);
void* gameNotifyDataGetContext(const gameNotifyData_s* data);

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string label stands for, copied to aidText (128
// bytes). (As in entity_state_pinata_perch_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

// gameProfileIsAvailableForSave() (sub_824D9ED8) and meGameProfileSetMode(mode) (sub_824DA050).
int32_t gameProfileIsAvailableForSave();
void meGameProfileSetMode(uint32_t mode);

// Whether a profile is signed in (g_gameProfileWorkspace, the word at 0x83A5A820). Read inline.
int32_t gameProfileGetSignedIn();

// The +44 word of a user's 56 byte state (0x83A5A7A8), cleared for users 0 and 1 by the frontend. Written inline.
void gameUserStateClearWord2C(uint32_t user);

// meGameSessionSetMode(mode) (sub_824DACE8) and the game session block (0x83A5A880).
void meGameSessionSetMode(uint32_t mode);
gameSession_s* gameSessionGetWorkspace();

// gameLiveSessionPropertiesSetMode(mode) (sub_824CF4E8) and whether the live session's properties are in use (the
// word at 0x83A59068, read inline).
void gameLiveSessionPropertiesSetMode(uint32_t mode);
int32_t gameLiveSessionPropertiesInUse();

// gameLiveSessionIsActive(session) (sub_824D7190) and gameLiveSessionIsInactive(session) (sub_824D7200).
int32_t gameLiveSessionIsActive(uint32_t session);
uint32_t gameLiveSessionIsInactive(uint32_t session);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8).
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// gardenMainGetGarden() (sub_824E10D8) and the garden's scene (+0). (As in bif_pending.h.)
gardenMain_s* gardenMainGetGarden();
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340) and wcsncpy_s(dst, size, src, count) (sub_82ADE758). (As in
// pinatajuice_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

// swscanf_s(string, format, ...) (sub_82AE0FE8) and _wcsicoll(a, b) (sub_82AE5800): the guest C runtime's.
int32_t swscanf_s(const char16_t* string, const char16_t* format, ...);
int32_t wcsicoll(const char16_t* a, const char16_t* b);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsMultiplayerGame(session) (sub_8223A0D0). (As in bif_pending.h.)
int32_t liveSessionInstIsMultiplayerGame(uint32_t session);

// The system link's mode (meLiveSystemLinkInst_s, the word at 0x82C4AC44): 2 while the network is linked. Read inline.
int32_t liveSystemLinkGetMode();

// The live users (g_meLiveUserGroup at 0x82C4AC70): the first one (+4), and of a user's 72 byte entry from +16 its
// +4 word and its name (+12, 16 wide characters). Read inline.
uint32_t liveUserGroupGetFirstUser();
uint32_t liveUserGroupGetUserWord4(uint32_t user);
const char16_t* liveUserGroupGetName(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::pinataobj {

// pinataobjAffectAStar(avatar, affect) (sub_82523990). (As in other pending headers.)
void pinataobjAffectAStar(avatar::avatarInst_s* avatar, uint32_t affect);

}  // namespace detip::native::pinataobj

namespace detip::native::player {

// playerInstReset_8252C200(player, a) (sub_8252C200), playerInstReset_82593398() (sub_82593398),
// playerMainReassessHighScores() (sub_8252EE00) and playerMainGetHost() (sub_8252ECD0).
void playerInstReset_8252C200(playerInst_s* player, uint32_t a);
void playerInstReset_82593398();
void playerMainReassessHighScores();
playerInst_s* playerMainGetHost();

// A player's session key (its first byte). Read inline. (As in avatar_pending.h.)
uint8_t playerInstGetKey(const playerInst_s* player);

// The player workspace's tutorial (+48) and just for fun (+52) flags, written inline.
void playerInstSetTutorialFlag(int32_t flag);
void playerInstSetJustForFunFlag(int32_t flag);

// The save slot of a player (+716 of its block at +7792). Written inline.
int32_t* playerInstGetSaveSlot(playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::scene {

// The pinata workspace's cursors (+2280) and its ui game cursor of a slot (0 the one at +20 of the cursors), defined
// in scene_pinata_access.cpp.
cursor::cursorMain_s* scenePinataGetCursorMain(sceneMainPinataWorkspace_s* pinata);
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

// sceneRegionGetRandomPosInRegion(regions, region, exclude, out) (sub_8226A1F0), native in scene_region.cpp (whose
// header clashes with actor_pending.h's names here).
int32_t sceneRegionGetRandomPosInRegion(sceneRegionWorkspace_s* regions, const sceneRegion_s* region, const sceneRegion_s* excludeRegion, ml::mlVec* out);

// The first region of a kind (its first word) in the workspace's region list (+4 its blocks, +8 their end, 64 bytes
// each), null when none is. The title garden walks the list inline.
sceneRegion_s* sceneRegionWorkspaceFindFirstOfKind(sceneRegionWorkspace_s* regions, uint32_t kind);

// sceneSfxOneShotPlay(scene, cueId, pos, dir, volume) (sub_8226C9D8) and sceneSfxOneShotHash(scene, token, pos, dir,
// volume) (sub_8226CA28), native in scene_sfx.cpp (whose header brings in scene_types.h).
void sceneSfxOneShotPlay(app::appScene_s* scene, const char* cueId, const ml::mlVec* pos, const ml::mlVec* dir, float volume);
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* position, const ml::mlVec* direction, float volume);

}  // namespace detip::native::scene

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name. (As in other pending headers.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::stats {

struct statsCommon_s;  // the part every stats asset starts with (stats_types.h)

}  // namespace detip::native::stats

namespace detip::native::support {

using supportPinataTargetHandle_s = Ptr<ds::dsHandleUnit_s>;  // as support_pinata_world.h

// supportActorCreateFromStatsTag(scene, pos, rot, tag) (sub_82285C78): the instance a tag's stats asset describes.
avatar::avatarInst_s* supportActorCreateFromStatsTag(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, const char* tag);

// supportCameronTwoPointCam(camera, pos, rot, a) (sub_8254C9B0): the camera sent to a point and rotation.
uint32_t supportCameronTwoPointCam(obj::objInst_s* cameron, const ml::mlVec* from, const ml::mlVec* to, uint32_t mode);

// supportPinataMsg_meShowLiveError(msg, popup, pip, owner, callback, context) (sub_8258D050).
void supportPinataMsg_meShowLiveError(obj::objMsg_s* msg, uint32_t* popup, uint32_t* pip, void* owner, game::gameEventPopupFunc callback, void* context);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0). (As in other pending headers.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// supportPinataTagIsUsable(tag) (sub_825A2168), supportPinataTagClassify(tag) (sub_825A0818) and
// supportPinataTagGetShortestName(tag) (sub_825A1B58). (As in other pending headers.)
int32_t supportPinataTagIsUsable(int32_t tag);
int32_t supportPinataTagClassify(int32_t tag);
const char* supportPinataTagGetShortestName(int32_t tag);

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8), supportPinataMsg_Send_AbilityModify
// (avatar, ability, state) (sub_82588BF8), supportPinataMsg_Send_AbilityQuery(avatar, ability, a, player)
// (sub_82588B98), supportPinataMsg_Send_SetClearPlayerStat(stat, set) (sub_8258ADC8).
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);
int32_t supportPinataMsg_Send_AbilityQuery(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t a, player::playerInst_s* player);
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);

// supportPinataSaveGameAutoSaveToDefaultSpot(a, b, c, d) (sub_825914D0), and the bytes a save needs (+32 of the
// support's first save slot, 0x82BA4858, read inline).
uint32_t supportPinataSaveGameAutoSaveToDefaultSpot(uint32_t a, uint32_t b, uint32_t c, uint32_t d);
uint32_t supportPinataSaveGameGetBytesRequired();

// supportPinataCreateSpecificPinata(scene, tag, a, b, c, d, e) (sub_82575DB8).
avatar::avatarInst_s* supportPinataCreateSpecificPinata(app::appScene_s* scene, int32_t tag, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e);

// supportPinataAvatarHideRemove(avatar, flags) (sub_82564210) and supportPinataAvatarHideReturn(avatar, flags, a, b,
// c) (sub_82564358).
void supportPinataAvatarHideRemove(avatar::avatarInst_s* avatar, uint32_t flags);
void supportPinataAvatarHideReturn(avatar::avatarInst_s* avatar, uint32_t flags);

// supportPinataActorPosWarp(avatar, pos) (sub_82558B28).
void supportPinataActorPosWarp(avatar::avatarInst_s* avatar, const ml::mlVec* pos);

// supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, point, a, b, c, nearRadius, farRadius, d)
// (sub_82556550); the original leaves r6 and r7 over, which it overwrites before it reads them.
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, uint32_t enabled, uint32_t source, float speed, float radius);

// supportPinataAStarIsWpSafeForActorX(actor, pos, a) (sub_8255FC70).
uint32_t supportPinataAStarIsWpSafeForActorX(avatar::avatarInst_s* actor, const ml::mlVec* pos, uint32_t a);

// supportPinataMsg_Send_GetTargetGroup(avatar) (sub_8258A7D0): the avatar's target group, null for none.
ds::dsHandleUnit_s* supportPinataMsg_Send_GetTargetGroup(avatar::avatarInst_s* avatar);

// supportPinataTargetFindNearestInGroup(out, group, avatar, pos, targets, mask, a, b) (sub_825A3300): the nearest
// target of the group into *out; returns out.
supportPinataTargetHandle_s* supportPinataTargetFindNearestInGroup(supportPinataTargetHandle_s* out, const supportPinataTargetHandle_s* group, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t level, int32_t type, uint32_t anyAvailability, int32_t state);

// supportPinataActorMindGoalAdd_SetPathTarget(mind, target) (sub_82550A88),
// supportPinataActorMindGoalAdd_GenerateLandTarget(mind, radius, flags, target, a) (sub_82550B88),
// supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind, status) (sub_82285F30),
// supportPinataActorMindGoalAdd_LandAtTargetX(mind, type, min, max, target, radius, a, b) (sub_82550458) and
// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, pos, flag) (sub_82550720).
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_SetPathTarget(actor::actorMindInst_s* mind, const Ptr<ds::dsHandleUnit_s>* target);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_GenerateLandTarget(actor::actorMindInst_s* mind, int32_t region, const Ptr<ds::dsHandleUnit_s>* target, uint32_t atHead, float radius);
actor::actorMindGoal_s* supportActorMindGoalAdd_ClearGoalsIfExitStatus(actor::actorMindInst_s* mind);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_LandAtTargetX(actor::actorMindInst_s* mind, int32_t mode, const Ptr<ds::dsHandleUnit_s>* target, uint32_t hover, int32_t region, float minTime, float maxTime, float approach);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* pos, uint32_t flag);

// The title garden's flag in the cutscene camera (g_cutsceneCamera +544, 0x82C3C298): the title garden runs.
// Written inline.
void supportCutsceneCameraSetTitleGardenActive(uint32_t active);

}  // namespace detip::native::support

namespace detip::native::ui {

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8) and the index of the signed in user (+0x2C,
// 0x83DBD4EC). Read inline. (As in scene_pinata_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8): a ui scene opened. (As in
// scene_pinata_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// XuiSystem_c::CreateScene(system, id, created, init, a, b) (sub_82299D58): a ui scene made, its handle in *created.
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const uiXuiSceneCreateInit_s* init, uint32_t a, uint32_t b);

// XuiSystem_c::GetInstance(manager, handle) (sub_82297D28): the scene a handle stands for, null when unknown.
uiXuiScene_s* uiXuiSystemGetInstance(uiXuiHandleManager_s* manager, uint32_t handle);

// An XUI system's handle manager (+84). Read inline.
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);

// XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8): the XUI object of a handle.
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// XuiFindClass(name) (sub_826A7A08), XuiObjectFromHandle(handle, object) (sub_826A9758), XuiHandleIsValid(handle)
// (sub_826A9A80), XuiSceneInterruptTransitions(object) (sub_826B36E0) and XuiDestroyObject(object) (sub_826A9990).
uiXuiClass_s* uiXuiFindClass(const char16_t* name);
int32_t uiXuiObjectFromHandle(uint32_t handle, void** object);
int32_t uiXuiHandleIsValid(uint32_t handle);
void uiXuiSceneInterruptTransitions(uint32_t object);
void uiXuiDestroyObject(uint32_t object);

// XuiClass_Scene__Close(scene) (sub_82293290), XuiClass_Scene___MeCloseFromHandle(scene) (sub_822933B8),
// XuiClass_Scene__NavigateBackToScene(scene, back, a) (sub_822931D0) and XuiClass_Scene__NavigateToScene(scene, next)
// (sub_82293158).
void uiXuiSceneClose(uiXuiScene_s* scene);
void uiXuiSceneMeCloseFromHandle(uiXuiScene_s* scene);
void uiXuiSceneNavigateBackToScene(uiXuiScene_s* scene, uint32_t back, uint32_t a);
void uiXuiSceneNavigateToScene(uiXuiScene_s* scene, uint32_t next);

// An XUI scene's fields: its system (+32), its own handle (+376) and the scene it goes back to (+380). Read and
// written inline.
uiXuiSystem_s* uiXuiSceneGetSystem(const uiXuiScene_s* scene);
uint32_t uiXuiSceneGetHandle(const uiXuiScene_s* scene);
uint32_t uiXuiSceneGetBackScene(const uiXuiScene_s* scene);
void uiXuiSceneSetBackScene(uiXuiScene_s* scene, uint32_t back);

// XuiClass_Scene_Pinata__ModifyAbility(scene, ability, enable) (sub_825C5838) and
// XuiClass_Scene_Pinata__GetCurrentPlayer() (sub_825C59E0).
void uiXuiScenePinataModifyAbility(void* scene, uint32_t ability, uint32_t enable);
player::playerInst_s* uiXuiScenePinataGetCurrentPlayer();

// ButtonMenu::GetObjectFromHandle(object) (sub_822C57D0), and a button menu ignoring the cursor (+700). Written inline.
uiButtonMenu_s* uiButtonMenuGetObjectFromHandle(uint32_t object);
void uiButtonMenuSetIgnoresCursor(uiButtonMenu_s* menu, uint32_t ignores);

// StarMenu::_MeRefreshOrBuildMenu(menu, a, b, c) (sub_82636138), and a star menu's fields: busy (+28), its refresh
// flag (+852), the scene it goes back to (+380) and its child scene (+484, through the object the class lookup gives).
// Read and written inline.
void uiStarMenuMeRefreshOrBuildMenu(uiStarMenu_s* menu, uint32_t a, uint32_t b, uint32_t c);
int32_t uiStarMenuGetBusy(const uiStarMenu_s* menu);
void uiStarMenuSetRefresh(uiStarMenu_s* menu, uint32_t refresh);
uint32_t uiStarMenuGetChildScene(const uiStarMenu_s* menu);

// uiGameCanDoReleaseForScene88(scene) (sub_825AF1B0), uiGamePlayBackScene(a, handle) (sub_825B4210) and
// uiGameOpenLoadingBorder() (sub_825B4B50).
void uiGameCanDoReleaseForScene88(app::appScene_s* scene);
void uiGamePlayBackScene(uint32_t a, uint32_t handle);
void uiGameOpenLoadingBorder();

// The ui game's can do sets (0x83DC23E8, 248 bytes a set), the set in use (+496) and the frontend's panic reason
// (+508). Read and written inline.
uiGameCanDoSet_s* uiGameCanDoGetSet(uint32_t index);
int32_t uiGameCanDoGetCurrentSet();
void uiGameCanDoSetPanicReason(uint32_t reason);

// The bad profile state beside the ui game's hold count (the word at 0x83DC25E4). Written inline. (As in
// scene_main_pending.h.)
uint32_t* uiGameGetBadProfile();

// The frontends counted (the word at 0x83DC25EC, which scene_pinata_pending.h reads as the tutorial's frozen flag; the
// frontend's constructor adds one and its destructor takes one off) and whether a profile was named "Pinata People"
// (0x83DC25DC). Written inline.
int32_t* uiGameGetFrontendCount();
void uiGameSetPinataPeopleNamed(uint32_t named);

// uiLocTextArgListInit() (sub_825B4F30), uiLocTextArgListAddTextArg(list, text, length) (sub_825B5128) and
// uiLocTextArgListRelease(list) (sub_825B4F78). (As in bif_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiLocTextPinataGetParsedText(aid, label, tag, args) (sub_825B5310) and uiLocTextGetText(aid, group, name)
// (sub_8228D9B8): a localised text.
const char16_t* uiLocTextPinataGetParsedText(const char* aid, const char* label, const char* tag, uiLocTextArgList_s* args);
const char16_t* uiLocTextGetText(const char* aid, const char* group, const char* name);

}  // namespace detip::native::ui

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi
