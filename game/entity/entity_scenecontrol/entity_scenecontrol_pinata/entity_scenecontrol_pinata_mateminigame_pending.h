#pragma once

// entity_scenecontrol_pinata_mateminigame, native: what the mate mini game's files call that has no native version
// yet, on top of entity_scenecontrol_pending.h. Declared only, with the guest symbol each stands for; they get their
// definitions when their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the XUI scene objects, the pad's frames,
// the entity pinata body, the garden, the cursor, the screen blur) and guest globals other modules own are accessors
// with the offset or address the original uses. The maze the support module makes and the Loathers in it are read
// inline everywhere, so their layouts are declared here as the support module's structures, as the original reads
// them; the level record is a raw record of the maze asset that the native loader fills from the installed json.
// Declarations other pending headers already have are repeated word for word.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_sweet.h"
#include "ml/ml_types.h"

namespace detip::native::actor {

struct actorBodyInst_s;  // an actor's body (game/actor)
struct actorMindGoal_s;  // a goal of an actor's mind (game/actor)
struct actorMindInst_s;  // an actor's mind (game/actor)

}  // namespace detip::native::actor

namespace detip::native::anim {

struct animPose_s;  // a model's pose

}  // namespace detip::native::anim

namespace detip::native::avatar {

struct avatarInst_s;
struct avatarParams_s;

// Native in avatar.h, which clashes with the actor's pending headers (actor_support.h): avatarParamsInit(params)
// (sub_821EB3A0), avatarScaleSetVec(inst, scale) (sub_821EC398), avatarEmitterReleaseAll(inst) (sub_821E1BB0) and
// avatarEmitterReleaseFromRef(inst, id) (sub_821E1A48). avatarPosGet, avatarRotGetPYR, avatarRotSetPYR, avatarMtxBuild,
// avatarModelLocatorGetFirst and avatarCalloutExec come from the actor's pending headers.
void avatarParamsInit(avatarParams_s* params);
void avatarScaleSetVec(avatarInst_s* inst, const ml::mlVec* scale);
void avatarEmitterReleaseAll(avatarInst_s* inst);
int32_t avatarEmitterReleaseFromRef(avatarInst_s* inst, uint32_t id);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor
struct cursorMain_s;  // the scene's cursors (+2280 of the pinata workspace)

}  // namespace detip::native::cursor

namespace detip::native::entity {

struct entityStrategyPinataAnimalInst_s;  // an animal's strategy (the entity strategy agent's)
struct interruptMask_s;                   // a strategy's interrupt mask (the entity strategy agent's)

}  // namespace detip::native::entity

namespace detip::native::fx {

struct effectNode_s;        // a scene effect (game/fx)
struct effectScreenBlur;  // the screen blur behind a character line

}  // namespace detip::native::fx

namespace detip::native::garden {

struct gardenMain_s;  // the pinata garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModel_s;  // a drawn model

}  // namespace detip::native::gl

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::player {

struct playerMVPInst_s;

struct playerInst_s;  // a player

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneSfxUnit_s;  // a sound the scene plays for an object (avatar_types.h has it)

}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiXuiSceneCreateInit_s;  // a scene's create block (ui_xui_types.h)
struct uiXuiClass_s;            // an XUI class (ui_xui_pending.h)

using uiXuiHandle = uint32_t;  // as ui_xui_pending.h
struct uiXuiHtmlText_s;

struct uiLocTextArgList_s;       // the arguments a localised text is filled with
struct uiMateMiniGame_s;         // the MateMiniGame XUI scene object
struct uiMateMiniGameResults_s;  // the GameResults XUI scene object
struct uiXuiHandleManager_s;     // the XUI system's handle manager (+84)
struct uiXuiSystem_s;            // the XUI system the ui draws its scenes with

}  // namespace detip::native::ui

// ---------------------------------------------------------------------------------------------------------------------
// The maze (the support module's, as the original reads it)
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::support {

// The maze's structures are support's (support_pinata_sweet_types.h). The unit flags the mini game tests as one mask:
// the pickups (a heart or another object the player collects; a Loather with them never moves).
inline constexpr uint32_t kMateMiniGameUnitPickups = 0xB8;

}  // namespace detip::native::support

namespace detip::native::app {

// The app's scene units (appSceneWorkspace_s at 0x83D26F70): five of 504 bytes from +144, a unit's scene at +4 and its
// app scene id at +16. Read inline. (As in scene_control_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

// The count of holds on pausing (appMainPauseDisable, the word at 0x83D26F60). (As in scene_control_pending.h.)
int32_t* appMainGetPauseDisable();

// The app's mode (the word at 0x83D26F5C; 2 paused) and whether pausing is allowed (the word at 0x83D28D70). Read
// inline.
int32_t appMainGetMode();
uint32_t appMainGetPauseEnabled();

// meAppMainPauseSetMode(mode) (sub_821C89E8).
void meAppMainPauseSetMode(uint32_t mode);

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (As in
// bif_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// The scene's sound workspace (+3504). Read inline.
scene::sceneSfxWorkspace_s* appSceneGetSfx(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue's name. (As in actor_body_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

// audioWorkspaceSetDistanceScalar(listener, scalar) (sub_82A49800). The settings' distance scalar is native
// (audio.h's audioMainGetDistanceScalar).
void audioWorkspaceSetDistanceScalar(uint32_t listener, float scalar);

}  // namespace detip::native::audio

namespace detip::native::cursor {

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityStrategyPinataAnimalControllerSet(strategy, controller) (sub_82436E60): the scene control that directs the
// animal. (As the entity strategy agent declares it; the mate mini game hands over itself.)
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);

// entityStrategyPinataAnimalInterruptHandleMask(strategy, mask) (sub_824A7720).
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask);

}  // namespace detip::native::entity

namespace detip::native::frame_rate {

// The frame rate fixes of stage 1 (stage 1 support/frame_rate.h, DeTiP's own code with no guest symbol): whether the
// per frame logic steps by time, the frame's seconds, how many 30 Hz console frames they are, and a factor kept once
// per console frame as the factor kept over seconds. (As in entity_state_pinata_walk_pending.h.)
bool Enabled();
float FrameSeconds();
float ConsoleFrames(float seconds);
float KeepOver(float keep, float seconds);

}  // namespace detip::native::frame_rate

namespace detip::native::fx {

// effectScreenBlur__effectScreenBlur(blur, scene, -, -, manualTime, holdForever; fadeInTime, holdTime, strength)
// (sub_822187F8), on an 80 byte block of operator new: the screen blur made. r5 and r6 are left over and not read. Null
// when the block is not had. (As in fx.h, native in fx_effect_screenblur.cpp.)
effectScreenBlur* effectScreenBlurNew(app::appScene_s* scene, uint32_t manualTime, uint32_t holdForever, float fadeInTime, float holdTime, float strength);

// The blur let go (its +76, holdForever, cleared; it then ends itself). Written inline. (As in fx.h.)
void effectScreenBlurRelease(effectScreenBlur* blur);

}  // namespace detip::native::fx

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said.
// (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// The callback a character line calls with its context when it is done.
using gameEventCallback = void (*)(void* context);

// gameEventSendCharacterFromTableArgListAButton(character, line, a, value, b, callback, context, c) (sub_824CB6F8): a
// character's line with an A button, its alert handle returned (-1 none).
uint32_t gameEventSendCharacterFromTableArgListAButton(uint32_t character, uint32_t line, uint32_t a, void* value, uint32_t b, gameEventCallback callback, void* context, uint32_t c);

// gameEventSendCharacterFromTableEx(character, line, a, b, value, c, callback, context, then eight stack words: args,
// 0, 0, 0, 1, -1, 0, -1) (sub_824CB760). bif_pending.h has it with plain words; the mate mini game passes pointers.
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, void* value, uint32_t c, gameEventCallback callback, void* context, ui::uiLocTextArgList_s* args, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h, uint32_t i, uint32_t j);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// gardenBudgetSetException(tag, tagClass) (sub_824DC068). (As in marker_pending.h.)
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

// The garden's scene (+0). (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenNameShowBorder(garden) (sub_824E3108).
void gardenNameShowBorder(gardenMain_s* garden);

// The garden's pinata ui scene handle (+19960). Read inline.
uint32_t gardenMainGetUiSceneHandle(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::pad {

// padInfoInit(slot, kind, flags) (sub_82254150): a virtual pad made into slot. padInfoRelease(pad) (sub_82254400). (As
// in actor_pending.h.)
void padInfoInit(Ptr<padInfo_s>* slot, uint32_t kind, uint32_t flags);
void padInfoRelease(padInfo_s* pad);

// padManagerPush(pad, name) (sub_82254690) and padManagerPop(pad) (sub_82254720). (As in actor_pending.h.)
void padManagerPush(padInfo_s* pad, const char* name);
void padManagerPop(padInfo_s* pad);

// The pad's index and setting it, through its class's slots at +0x104 and +0x108 (-1 for no index). (As in
// scene_misc_pending.h.)
int32_t padInfoGetPadIndex(padInfo_s* pad);
void padInfoSetPadIndex(padInfo_s* pad, int32_t index);

// A frame of a pad's history (40 bytes: the frames from +0x14 of the pad, indexed by the word at +0x14): its button
// words and its sticks. buttons04 holds the buttons the mini game reacts to (A 0x1000, B 0x20 back, X 0x4000, Y 0x8000,
// Start 0x10); buttons0C and buttons10 the A button as it is held.
struct padFrame_s {
  uint32_t unknown_00;
  uint32_t buttons04;
  uint32_t unknown_08;
  uint32_t buttons0C;
  uint32_t buttons10;
  float leftX;
  float leftY;
  float rightX;
  float rightY;
  uint32_t unknown_24;
};

// The pad's current frame, and a hardware pad port's (the port table at 0x82C4AC60: a port's frames from its +4).
// Read inline.
const padFrame_s* padInfoGetCurrentFrame(const padInfo_s* pad);
const padFrame_s* padPortGetCurrentFrame(int32_t port);

}  // namespace detip::native::pad

namespace detip::native::player {

// playerInstSendMessage(player, msg) (sub_8252C6B8). (As in award_pending.h.)
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

// playerCreditsCredit(player, amount, a) (sub_8252B960) and playerCreditsDebit(player, amount, a) (sub_8252B9C0).
void playerCreditsCredit(playerInst_s* player, uint32_t amount);
void playerCreditsDebit(playerInst_s* player, uint32_t amount);

// playerMVPFloatValueChanged (sub_8252F818): a float leaderboard value of the player's MVP stats (r3 the stats, r4 the
// board, r6 the stat, f1 the value).
void playerMVPFloatValueChanged(playerMVPInst_s* mvp, uint32_t leaderboard, uint32_t extra, float value);

// The player's MVP stats (+7792's +48) and whether the player has entered a leaderboard's stat (+7792's +52, a word per
// stat from 3). Read inline.
playerMVPInst_s* playerInstGetMVPStats(const playerInst_s* player);
uint32_t playerInstGetMVPEntered(const playerInst_s* player, uint32_t stat);

// The player's level (+4). Read inline.
uint32_t playerInstGetLevel(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::scene {

struct scenePinataSearchFlags_s;  // what a search asks of an avatar (game/scene/scene_pinata_foodsource_types.h)

// scenePinataCountGetNumWithTag(sceneId, tag, filter, size, residency, maturity) (sub_8253D218), native in
// scene_region.h; that header brings in scene types that clash with avatar_types.h.
int32_t scenePinataCountGetNumWithTag(int32_t sceneId, int32_t tag, const scenePinataSearchFlags_s* filter, uint32_t size, uint32_t residency, uint32_t maturity);

// The pinata workspace's cursors (+2280) and a cursor of its ui game block (slot 1 the one at its +24). Native in
// scene_pinata_access.cpp; scene_pinata.h brings in scene_types.h.
cursor::cursorMain_s* scenePinataGetCursorMain(sceneMainPinataWorkspace_s* pinata);
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

// sceneEffectsDrawStage(effects, stage) (sub_82217178): the scene's effects of a stage drawn. (As in scene_control.h,
// native in scene_effect.cpp.)
void sceneEffectsDrawStage(fx::effectNode_s* effects, uint32_t stage);

// sceneSfxOneShotHash(scene, token, position, direction, volume) (sub_8226CA28), sceneSfxUnitIsActiveOrPending(sfx,
// unit) and sceneSfxUnitRelease(sfx, unit): native in scene_sfx.h, which brings in scene_sfx_types.h (it clashes with
// avatar_types.h).
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* pos, const ml::mlVec* dir, float volume);
int32_t sceneSfxUnitIsActiveOrPending(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);
void sceneSfxUnitRelease(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in generator2_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::support {

// supportPinataMsg_Send_SetClearPlayerStat(stat, set) (sub_8258ADC8) and supportPinataMsg_Send_QueryPlayerStatForPlayer
// (stat, player) (sub_8258ABE8). (As in pinatajuice_pending.h and generator2_pending.h.)
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataMsg_Send_SetOpponent(actor, opponent) (sub_8258A448).
uint32_t supportPinataMsg_Send_SetOpponent(avatar::avatarInst_s* actor, avatar::avatarInst_s* opponent);

// supportPinataTagGetShortestName(tag) (sub_825A1B58) and supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8). (As in
// bif_pending.h and actor_body_pending.h.)
const char* supportPinataTagGetShortestName(int32_t tag);
int32_t supportPinataAnimalGetBaseTag(int32_t tag);

// The supportPinataActorStateTransition_ names by number (the table of 128 byte names at 0x820D6048), read inline.
const char* supportPinataActorStateTransitionGetName(uint32_t transition);

// supportPinataAnimalCopyAppearance(from, to, a) (sub_8255D608).
uint32_t supportPinataAnimalCopyAppearance(avatar::avatarInst_s* from, avatar::avatarInst_s* to);

// supportCamMapPosToPixel(position, outPixel, outOnScreen, a) (sub_8228AD38): nonzero when the position maps to the
// screen; the pixel is two floats.
uint32_t supportCamMapPosToPixel(const ml::mlVec* position, float* outPixel, uint32_t* outOnScreen, uint32_t a);
// supportCamMapPosToCanvas(position, outCanvas, outOnScreen, a): native only (support_core.h); the same in the UI's
// canvas units, for UI placed over the world.
uint32_t supportCamMapPosToCanvas(const ml::mlVec* position, float* outCanvas, uint32_t* outOnScreen, uint32_t a);

// supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, seconds) (sub_825507D8) and
// supportActorMindGoalAdd_SetActorPadSticksX(mind, sticks, other, a) (sub_82285F90).
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float seconds);
actor::actorMindGoal_s* supportActorMindGoalAdd_SetActorPadSticksX(actor::actorMindInst_s* mind, const float* mainStick, const float* subStick);

// supportPinataFightCreateProjectile(thrower, a, target) (sub_82577638).
avatar::avatarInst_s* supportPinataFightCreateProjectile(avatar::avatarInst_s* thrower, uint32_t a, avatar::avatarInst_s* target);

// supportPinataLeaderboardsGetColumnCount(stat) (sub_82582D20): the board of a stat, 197 for none.
uint32_t supportPinataLeaderboardsGetColumnCount(int32_t tag);

// The mate controllers: supportPinataSceneGetMateControllerForUser(uid, a) (sub_82592680), the controller of a uid,
// and supportPinataSceneGetUidForMateMinigame(outUid) (sub_82592BF8). The controller's two actors are at +160's +0 and
// +36 (read inline).
scene::sceneControlObjInst_s* supportPinataSceneGetMateControllerForUser(const obj::gameIdComplete_s* uid);
void supportPinataSceneGetUidForMateMinigame(obj::gameIdComplete_s* uid);
avatar::avatarInst_s* supportPinataSceneMateControllerGetActor(const scene::sceneControlObjInst_s* controller, uint32_t which);

// The mate mini game's support functions are native (support_pinata_sweet.h).


}  // namespace detip::native::support

namespace detip::native::ui {

// The ui system instance's XUI system (MeUiSystemInst +0x28, 0x83DBD4E8) and the index of the signed in user (+0x2C,
// 0x83DBD4EC). Read inline. (As in scene_pinata_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8): a ui scene opened. (As in
// scene_pinata_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// XuiSystem_c::CreateScene(system, id, created, create, a, b) (sub_82299D58): a ui scene made from its create block;
// its handle. (Native in ui_xui_access.cpp.)
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const uiXuiSceneCreateInit_s* init, uint32_t a, uint32_t b);

// XuiSystem_c::meGetSceneWorkspace(system, a) (sub_8229A530): the app scene the ui system plays its sounds in.
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);

// The XUI system's handle manager (+84) and the parent scenes navigate from (+8). Read inline.
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiSystemGetNavigateParent(const uiXuiSystem_s* system);

// XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8) and XuiSystem_c::GetInstance(manager, handle)
// (sub_82297D28).
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);
void* uiXuiHandleManagerGetInstance(uiXuiHandleManager_s* manager, uint32_t handle);

// The Xui calls the mini game makes, by our own names: XuiFindClass (sub_826A7A08), XuiObjectFromHandle (sub_826A9758),
// XuiDynamicCast (sub_826AA200), XuiSendMessage (sub_826AA500), XuiMessageExtra
// (sub_825FC1D0), XuiMessageExtra8 (sub_823F1A48), XuiElementSetPosition (sub_826B42E8), XuiElementGetPosition
// (sub_826B4288), Xui::XuiElementGetBounds (sub_823F1958), XuiElementSetShow::SetShow (sub_825C4018),
// XuiElementPlayTimeline (sub_822907E0), XuiControlSetEnable (sub_82368730), XuiControlPlayVisualRangeEx
// (sub_826B3030), XuiSceneNavigateFirst (sub_826B35A8) and XuiClass_Scene__Close (sub_82293290). Handles are words.
uiXuiClass_s* uiXuiFindClass(const char16_t* name);
int32_t uiXuiObjectFromHandle(uint32_t handle, void** object);
uint32_t uiXuiDynamicCast(uint32_t handle, const uiXuiClass_s* xuiClass);
uiXuiClass_s* uiXuiElementClass();
int32_t uiXuiSendMessage(uint32_t handle, void* msg);
void uiXuiMessageExtra(void* msg, void* data, uint32_t size);
void uiXuiMessageExtra8(void* msg, void* data);
void uiXuiElementSetPosition(uint32_t handle, const ml::mlVec* position);
void uiXuiElementGetPosition(uint32_t handle, ml::mlVec* position);
void uiXuiElementGetBounds(uint32_t handle, float* width, float* height);
void uiXuiElementSetShow(uint32_t handle, uint32_t show);
void uiXuiControlSetEnable(uint32_t handle, uint32_t enable);
int32_t uiXuiControlPlayVisualRangeEx(uint32_t handle, const char16_t* from, const char16_t* a, const char16_t* to, uint32_t b);
void uiXuiSceneNavigateFirst(uint32_t parent, uint32_t scene, uint32_t user);
void uiXuiSceneClose(void* scene);

// An element object's opacity (its +20). Written inline.
void uiXuiElementSetOpacity(void* object, float opacity);

// The class of a plain XUI element (the word at 0x83E9D28C). Read inline.

// An XUI object's handle (its +4). Read inline.
uint32_t uiXuiObjectGetHandle(const void* object);

// XuiClass_Scene_Pinata__ModifyAbility(scene, ability, enable) (sub_825C5838): an ability button of a pinata scene.
void uiScenePinataModifyAbility(void* scene, uint32_t ability, uint32_t enable);


// The ui game's alerts and buttons: uiGameAlertCheckViewed (sub_825AD8E0, as in bif_pending.h),
// uiGameClearAllButtonFlashes (sub_825B3950), uiGameFlashButton (sub_825B39A0), uiGameFlashButtonStop (sub_825B3A08)
// and uiGameGetIngameAllsObj (sub_825B4C30, as in scene_pinata_pending.h).
int32_t uiGameAlertCheckViewed(uint32_t alert);
void uiGameClearAllButtonFlashes();
void uiGameFlashButton(uint32_t button, uint32_t a);
void uiGameFlashButtonStop(uint32_t button);
void* uiGameGetIngameAllsObj();

// Whether the tutorial is frozen (the guest word at 0x83DC25EC). (As in scene_pinata_pending.h.)
uint32_t uiTutorialGetFrozen();

// The mini game globals of the ui system (0x83DBDC20, the mini game's level, and 0x83DBDC24, its pip is open), and the
// can do set in use with a word of it (the mini games running are counted at +140 and +244). Native in ui_game.cpp, as
// ui_game.h declares them.
uint32_t* uiGetMiniGameLevel();
uint32_t* uiGetMiniGameOpen();
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// The loc text calls: uiLocTextGetTextById(locText, tag, name) (sub_8228DA40), uiLocTextPinataGetPressAButtonText
// (locText) (sub_825B53E8; stage 1 callers also pass a key, a label and two words it never reads), uiSetText(handle, text) (sub_82294B28), uiTextExpandIconTokens(handle, text,
// a, b, c, d) (sub_825BD148), and the argument lists (sub_825B4F30, sub_825B5128, sub_825B4F78; as in bif_pending.h).
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* tag, const char* name);
const char16_t* uiLocTextPinataGetPressAButtonText(const uint8_t* locText);
int32_t uiSetText(uiXuiHandle object, const char16_t* text);
uint32_t uiTextExpandIconTokens(uiXuiHtmlText_s* html, const char16_t* text, uint32_t a, uint32_t b, uint32_t iconSize, uint32_t d);
uiLocTextArgList_s* uiLocTextArgListInit();
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataMateNetSyncGetActorIdsToMate(uid, first, second, script) (sub_823E7D68) and
// entitySceneControlPinataMateNetSyncSendCompletedMinigame(uid, success, a, b, c) (sub_823E81E8). (Native in this
// module, entity_scenecontrol_pinata_mate/entity_scenecontrol_pinata_mate_netsync.h; declared here as they are defined.)
uint32_t entitySceneControlPinataMateNetSyncGetActorIdsToMate(const obj::gameIdComplete_s* uid, obj::gameIdComplete_s* first, obj::gameIdComplete_s* second, uint8_t* script);
void entitySceneControlPinataMateNetSyncSendCompletedMinigame(const obj::gameIdComplete_s* uid, uint32_t success, uint32_t a, uint32_t b, uint32_t c);

}  // namespace detip::native::entity::scenecontrol
