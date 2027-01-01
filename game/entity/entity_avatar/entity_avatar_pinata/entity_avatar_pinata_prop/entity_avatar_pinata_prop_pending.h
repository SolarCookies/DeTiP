#pragma once

// entity_avatar_pinata_prop, native: what the prop's files call that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native. Declarations other pending
// headers already have are repeated word for word: entity_avatar_pending.h is not included here, since
// game/avatar/avatar_pending.h (which it brings in) declares supportPinataMsg_Send_SetAnimDuration with another return
// type than the native support_pinata_msg.h the prop calls, and its scene stand ins clash with game/scene/scene_types.h.
// The net sync file includes entity_avatar_pending.h through entity_avatar_pinata_prop_net.h instead.
//
// Fields the original reads or writes inline in structures of modules that are not native (the garden, the session,
// the cursor) or that the native juice leaves unknown are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::entity {

struct entityAvatarPinataProp_s;  // a garden prop as a whole, as the asset module names it

}  // namespace detip::native::entity

namespace detip::native::garden {

struct gardenMain_s;  // the garden (stage 1 game/garden)

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModel_s;             // a model instance (stage 1 game/gl)
struct glModelTexOverride_s;  // a texture of a model replaced

}  // namespace detip::native::gl

namespace detip::native::platform::online {

struct liveSessionInst_s;  // a live session

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::support {

struct supportPinataLabelWorkspace_s;    // the garden's labels (support_pinata_label_types.h)
struct supportPinataWishingWellParams_s;  // the wishing well's params asset (support_pinata_sweet_types.h)

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiXuiSystem_s;  // the XUI system

}  // namespace detip::native::ui

namespace detip::native::app {

// The scene a scene slot in the state holds (the five app scene units, their type read as a state), null when none
// is; the active scene is in state 1. Inlined by the original. (As in avatar_pending.h.)
appScene_s* appSceneGetSceneInState(int32_t state);

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdGetToken. (As in actor_body_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// The user a cursor's player shows to: the player (+212), its user (+8), asked through the user's slot at +260. Read
// inline.
uint32_t cursorInstGetUserIndex(cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// A prop's fields the lights texture code reads: its pinata tag (+132), its model (+596), its lights texture override
// (+3960) and the texture asset it holds open (+3964). (As in asset_pending.h; the prop defines them natively, in
// entity_avatar_pinata_prop_class.cpp.)
uint32_t entityAvatarPinataPropGetTag(const entityAvatarPinataProp_s* prop);
gl::glModel_s* entityAvatarPinataPropGetModel(entityAvatarPinataProp_s* prop);
Ptr<gl::glModelTexOverride_s>* entityAvatarPinataPropGetLightsOverride(entityAvatarPinataProp_s* prop);
Ptr<void>* entityAvatarPinataPropGetLightsTexture(entityAvatarPinataProp_s* prop);

// The wishing well's own fields (entity_avatar_pinata_wishingwell, guest +0xEC0 on): its params asset (+3896), the
// money its bonus gives (+3904) and the items it chose (a dsList2_s of supportPinataWishingWellItem_s at +3924). Read
// and written inline. (As in support_pinata_sweet_pending.h; the prop defines them natively, in
// entity_avatar_pinata_prop_class.cpp.)
support::supportPinataWishingWellParams_s* entityAvatarPinataWishingWellGetParams(avatar::avatarInst_s* well);
uint32_t* entityAvatarPinataWishingWellGetMoney(avatar::avatarInst_s* well);
ds::dsList2_s* entityAvatarPinataWishingWellGetItems(avatar::avatarInst_s* well);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in
// asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// What a pip calls when it closes: the context it was given, the result and the result's value (Pip's finished
// callbacks, as game_event_types.h's gameEventPipFunc).
using gameEventPipCallback = void (*)(void* user, uint32_t result, uint32_t value);

// gameEventSendCharacterFromTablePipCallback(character, line, a, data, b, callback, user, c) (sub_824CB4A0): a
// character's line shown as a pip, the callback called when it closes; returns the pip's handle (as game_event_send.h).
uint32_t gameEventSendCharacterFromTablePipCallback(uint32_t character, uint32_t line, uint32_t a, void* data, uint32_t b, gameEventPipCallback callback, void* user, uint32_t c);

// gameLiveSessionSyncSendGardenBool(value) (sub_824D64D0): the garden's flag (the gramophones playing) sent to the
// session.
void gameLiveSessionSyncSendGardenBool(uint32_t value);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in entity_body_pinata_animal_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden object its link at +1644 holds (an avatar of kind 23 whose +3712 is the diggable surface): the garden's
// diggable surface, null when the link is not the garden. Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

// gardenPavingGetPavingFactorAtPos(garden, pos) (sub_824E3BF0): how much the paving at pos raises what stands on it.
float gardenPavingGetPavingFactorAtPos(gardenMain_s* garden, const ml::mlVec* pos);

// gardenPaving_meFindFirstUsedLine(garden, axis, direction) (sub_824E3CF0): the first line of the paving grid with a
// disco slab, from the side the direction starts at.
int32_t gardenPaving_meFindFirstUsedLine(gardenMain_s* garden, uint32_t axis, uint32_t direction);

// gardenTotemPoleTryAddHead(garden, tag, a, b, c) (sub_824E8D58): a head put on the totem pole. (As in
// entity_avatar_pinata_crate_pending.h.)
avatar::avatarInst_s* gardenTotemPoleTryAddHead(gardenMain_s* garden, int32_t tag, avatar::avatarInst_s* head, int32_t sayIt, int32_t setStat);

// The garden's paving grid (+2472: 32 squares a column, 16 bytes a square, the slab at its +0) and its counts of disco
// slabs per column (+18856, a word each) and per row (+18984). Read and written inline. (As in
// entity_avatar_pinata_paving_pending.h.)
Ptr<avatar::avatarInst_s>* gardenMainGetPavingSquare(gardenMain_s* garden, int32_t column, int32_t row);
uint32_t* gardenMainGetPavingColumnCount(gardenMain_s* garden, int32_t column);
uint32_t* gardenMainGetPavingRowCount(gardenMain_s* garden, int32_t row);

// The garden's labels (+19208) and its challenges controller (+19400). Read inline. (As in scene_pinata_pending.h and
// entity_strategy_pending_id09.h.)
support::supportPinataLabelWorkspace_s* gardenMainGetLabels(const gardenMain_s* garden);
Ptr<void>& gardenMainChallenges(gardenMain_s* garden);

// The garden's count of props still landing (+160), its count of each global effect's holders (+19116, 8 bytes an
// effect) and its count of gramophones playing (+19112, which the paving reads as the garden's owner word). Read and
// written inline.
uint32_t* gardenMainGetPropsLanding(gardenMain_s* garden);
uint32_t* gardenMainGetGlobalEffectCount(gardenMain_s* garden, uint32_t effect);
uint32_t* gardenMainGetGramophonesPlaying(gardenMain_s* garden);

// The garden's global effects' start and end functions (the table at 0x820E6528, 8 bytes an effect, null for none: the
// happy meter event for effect 0, a forced weather for 5 to 9), called with the garden and the effect.
using gardenGlobalEffectFunc = void (*)(gardenMain_s* garden, uint32_t effect);
gardenGlobalEffectFunc gardenGlobalEffectGetStart(uint32_t effect);
gardenGlobalEffectFunc gardenGlobalEffectGetEnd(uint32_t effect);

// gardenObstacle_meSetIdleAnim(avatar) (sub_824E3778): an obstacle's idle anim.
void gardenObstacle_meSetIdleAnim(avatar::avatarInst_s* avatar);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glTickerWorkspace_s.secs (the float at 0x83D30254): the frame's length in seconds. Read inline. (As in
// asset_pending.h.)
float glTickerGetSecs();

// A drawn model's count of units (+328). Read inline.
int32_t glModelGetUnitCount(const model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// sprintf_s(buffer, size, format, ...) (sub_82ADE598). (As in avatar_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsClient(session) (sub_821C21A8). (As in
// bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in obj_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinataavatar {

// pinataavatarClassFuncInit(funcs) (sub_82511E18), _pinataavatarMessageHandler(avatar, msg) (sub_82513A08),
// pinataavatarInstTick(avatar) (sub_82516080) and pinataavatarInstDraw(avatar, params) (sub_825131B0). (As in
// entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);

// pinataavatarImpactDestroy(avatar) (sub_82512978). (As in entity_avatar_pending.h.)
void pinataavatarImpactDestroy(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// The juice's second impact slot (+432, which the native juice leaves unknown), given the same callback as onImpact.
// Written inline.
void pinatajuiceSetOnImpactHard(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc onImpact);

}  // namespace detip::native::pinatajuice

namespace detip::native::pinataobj {

// pinataobjSetInteractionPossible(avatar, possible) (sub_82523790). (As in entity_avatar_pinata_crate_pending.h.)
void pinataobjSetInteractionPossible(avatar::avatarInst_s* avatar, uint32_t possible);

}  // namespace detip::native::pinataobj

namespace detip::native::platform::online {

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). A
// session's state at +12 (0 idle) and its word at +484 (set on the box that hosts it). Read inline. (As in
// avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

}  // namespace detip::native::platform::online

namespace detip::native::player {

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// playerCreditsDebit(player, amount, a) (sub_8252B9C0). (As in entity_scenecontrol_pinata_mateminigame_pending.h.)
void playerCreditsDebit(playerInst_s* player, uint32_t amount);

// A player's session key (its first byte). Read inline. (As in avatar_pending.h.)
uint8_t playerInstGetKey(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in
// entity_avatar_pinata_slotmachine_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

// The UI system's XUI system (the pinata net workspace's +40) and XuiSystem_c::OpenScene(system, id, data, user, owner,
// a, b, c, d, e, f) (sub_82299FF8). (As in entity_avatar_pinata_slotmachine_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// The XUI system's scene (+100), whose game workspace's cursors the wishing well asks for the player who acts. Read
// inline.
app::appScene_s* uiXuiSystemGetScene(const uiXuiSystem_s* system);

// Whether the tutorial has released the game it froze (the guest word at 0x83DC25F0). (As in
// entity_avatar_pinata_spade_pending.h.)
uint32_t uiTutorialGetReleased();

// uiGameAddSubjectLineWarning() (sub_825B4E78) and meStartToJournalTransition(scene) (sub_825B6260).
void uiGameAddSubjectLineWarning();
void meStartToJournalTransition(app::appScene_s* scene);

}  // namespace detip::native::ui
