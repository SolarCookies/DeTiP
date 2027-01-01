#pragma once

// support_pinata_animal, native: what the animal support files (the animal, anim table, speech phrase, gossip, memory,
// queue, callout, accessory, create, cursor and cutscene files) call that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native. Declarations other
// pending headers already have are repeated here word for word.
//
// Fields the original reads inline from structures that have no native layout yet are declared as accessors with the
// offset they stand for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/obj/obj_types.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_region.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_animal_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cursor {

struct cursorArea_s;
struct cursorInst_s;
struct cursorMarker_s;

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbModel_s;

}  // namespace detip::native::db

namespace detip::native::entity {

struct entitySceneControlPinataRuffianLists_s;

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFightAudienceInst_s;

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;
struct glModel_s;

}  // namespace detip::native::gl

namespace detip::native::live {

struct liveSessionInst_s;
struct netPackInst_s;

}  // namespace detip::native::live

namespace detip::native::ml {

struct mlRot_s;

}  // namespace detip::native::ml

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::pinata {

struct pinataClockState_s;

}  // namespace detip::native::pinata

namespace detip::native::player {

struct playerHistory_s;
struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::cursor {

// The cursor's area (+228). Read inline. cursorAreaClear(area) (sub_822BFAF0): the area cleared.
cursorArea_s* cursorInstGetArea(cursorInst_s* cursor);
void cursorAreaClear(cursorArea_s* area);

// cursorCookieCutterSpawnCells(cursor, pos, radius): the cookie cutter's cells spawned at pos.
void cursorCookieCutterSpawnCells(cursorInst_s* cursor, const ml::mlVec* pos, float radius);

// cursorNetSyncSendSparkleOrCloseTool(cursor, avatar, mode) (sub_822E41D0): the sparkle sent for an avatar, or the cursor's
// tool closed.
void cursorNetSyncSendSparkleOrCloseTool(cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t mode);

// A cursor's marker (+224) and whether it is driven remotely (+1280), the flag the line of sight reads as the cursor
// owning one of its own; its position (+3924). Read inline. (As in entity_body_pincam_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);

// cursorInstGetPos. (As in entity_scenecontrol_pinata_gardenparts_pending.h.)
ml::mlVec* cursorInstGetPos(cursorInst_s* cursor);

// cursorInstGetRemote. (As in entity_body_pincam_pending.h.)
int32_t cursorInstGetRemote(const cursorInst_s* cursor);

// cursorInstSetPosAndRot(cursor, pos, rot, a) (sub_822C9F98). (As in entity_scenecontrol_pinata_frontend_pending.h.)
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t a);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// The spade's pond hole (depth, radius and a third float, +3844). Read inline.
float* entityAvatarPinataSpadeGetPondHole(avatar::avatarInst_s* spade);

// entityAvatarPinataSpade_meSetMode(spade, mode) (sub_823688A8): the spade's mode set.
void entityAvatarPinataSpade_meSetMode(avatar::avatarInst_s* spade, uint32_t mode);

// entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(ability, mode) (sub_82381DC0): an animal's colour
// displacement set to a mode. (As in entity_body_pinata_animal_specialability.h.)
void entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(entityBodyPinataAnimalSpecialAbility_s* ability, int32_t mode);

// The spade avatar's cursor (+3920). Read inline.
cursor::cursorInst_s* entityAvatarPinataSpadeGetCursor(avatar::avatarInst_s* spade);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataDastardosWorkspace_s;

// The fight audience's mode set (sub_823CEBC0) is entitySceneControlPinataFightAudience_meSetMode, in
// entity_scenecontrol_pinata_fightaudience.h.

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false. (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said;
// returns the alert's handle. (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::garden {

// The garden's Dastardos workspace (+0x4B1C). (As in entity_scenecontrol_pinata_dastardos_pending.h.)
entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* gardenMainGetDastardosWorkspace(gardenMain_s* garden);

// The garden's ruffian lists (+19368). Reached inline. (As in actor_mind_pending.h.)
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffians(gardenMain_s* garden);

// The garden's requirement of a species the garden evolves (the index to 5), null for none. Read inline.
const requirements::reqAnimal_Structure_s* gardenMainGetSpeciesRequirement(const gardenMain_s* garden, int32_t index);

// SpaceCheck2(kind) (sub_824DD508): nonzero when the garden has no room for the kind. (As in bif_pending.h.)
int32_t SpaceCheck2(uint32_t kind);

// The garden's clock (gardenMain_s +19204) and the garden object its link at +1644 holds (an avatar of kind 23
// whose +3712 is the diggable surface): the garden's diggable surface, null when the link is not the garden. Read
// inline. (As in entity_avatar_pinata_bifplant_pending.h.)
const pinata::pinataClockState_s* gardenMainGetClock(const gardenMain_s* garden);

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's fields the join messages read inline: its scene (+0), time name (+4), hidden items (+2280), owner
// (+19112), time in seconds (the float at +4 of the block whose address is at +19204) and the list of avatars sent to
// joining boxes (the dsList2_s whose address is at +29016, null for none). (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelSetColourDisplacementBlendByName(model, name, blend) (sub_822263D0). (As in avatar_pending.h.)
void glModelSetColourDisplacementBlendByName(model::modelInst_s* model, const char* name, float blend);

// A model's override of a texture swap (glModelTexOverrideAlloc, sub_822241E0) and its blend shape weights, one float per
// blend shape. (The first as in asset_pending.h.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
float* glModelGetBlendShapeWeights(model::modelInst_s* model);

// glModelBlendShapeGetWeightNameFromAbsoluteIndex(model, index) (sub_822240B8): the name of a blend shape weight, null
// past the last. (As in entity_body_pinata_pending.h.)
const char* glModelBlendShapeGetWeightNameFromAbsoluteIndex(model::modelInst_s* model, uint32_t index);

// glModelBlendShapeGetWeightPtrFromName(model, name) (sub_82224140): the model's weight of a blend shape, null for none. (As in avatar_pending.h.)
float* glModelBlendShapeGetWeightPtrFromName(model::modelInst_s* model, const char* name);

// glModelMakeFromDbModel(aid, model, createMtxBuffer) (sub_822246D8): an instance of the loaded model unit of the aid.
// (As in gl_model.h.)
model::modelInst_s* glModelMakeFromDbModel(const uint8_t* aid, db::dbModel_s* model, uint32_t createMtxBuffer);

// glModelGetSwitchStates. (As in avatar_pending.h.)
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);

// glModelTexOverrideReplaceTexture(override, texture, frame) (sub_82224328): the override's texture set (null restores
// the model's own). (As in asset_pending.h.)
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);

// glStringGetStaticBuffer's buffer (0x83E9ECB0, 2048 bytes): the scratch text other callers format into. (As in
// entity_state_pinata_perch_pending.h.) (As in entity_state_pinata_anim2stand_pending.h.)
char* glStringGetStaticBuffer();

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// sprintf_s(buffer, size, format, ...) (sub_82ADE598): the guest CRT's printf into size bytes. (As in avatar_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstGetIsHost. (As in diggablesurface_pending.h.)
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// liveSessionInstGetState. (As in asset_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);

// liveSessionsGetByKey. (As in entity_body_pinata_animal_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);

// The live state the gossip needs: signed in (2 online) and connected. Read inline.
int32_t liveGetSignInState();
int32_t liveGetConnectionState();

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsClient(session) (sub_821C21A8). (Also in
// pinatajuice_pending.h.) (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionInstIsUserLocal. (As in entity_avatar_pinata_bifplant_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// liveUserPrivilegeCanViewUserCreateContent. (As in entity_scenecontrol_misc_pending.h.)
int32_t liveUserPrivilegeCanViewUserCreateContent(uint32_t user);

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

namespace detip::native::net {

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, a, bitOffset) (sub_8224EAE0): a value packed into a message buffer at a bit offset, and back. (As in asset_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);

// netPackGetPinataSwitchPack(): the net pack of a dinosaur or dragon switch state (the pinata packs +464).
live::netPackInst_s* netPackGetPinataSwitchPack();

// A pack's size in bits (its word at +8). (As in asset_pending.h.)
uint32_t netPackInstGetBits(const live::netPackInst_s* pack);

}  // namespace detip::native::net

namespace detip::native::pinata {

// The garden clock's time scale (+16 of the clock state). Read inline.
float pinataClockStateGetTimeScale(const pinataClockState_s* clock);

}  // namespace detip::native::pinata

namespace detip::native::pinataactor {

// pinataactorNetSyncSendReadyToProduce(actor, ready) (sub_8250F1E0): whether an animal is ready to produce, sent on.
void pinataactorNetSyncSendReadyToProduce(avatar::avatarInst_s* actor, uint32_t ready);

}  // namespace detip::native::pinataactor


namespace detip::native::player {

// A player's level for gossip and the gossip it has heard. Read inline.
uint32_t playerInstGetGossipLevel(const playerInst_s* player);
const ds::dsList2_s* playerInstGetHeardGossip(const playerInst_s* player);

// playerNetSyncStartupCreate(key, amount) (sub_82530630): coins for a remote player sent over the net.
void playerNetSyncStartupCreate(uint32_t key, uint32_t amount);

// playerCreditsCredit(player, amount, a) (sub_8252B960) and playerCreditsDebit(player, amount, a) (sub_8252B9C0). (As in entity_scenecontrol_pinata_mateminigame_pending.h.)
void playerCreditsCredit(playerInst_s* player, uint32_t amount);

// playerHistoryGetEventCount(history, event, tag) (sub_8252BC00). (As in generator2_pending.h.)
uint32_t playerHistoryGetEventCount(const playerHistory_s* history, uint32_t event, int32_t tag);

// playerInstGetFromKey(key) (sub_8223C0F8), and the player's key, its first byte. Read inline. (As in avatar_pending.h.)
playerInst_s* playerInstGetFromKey(uint32_t key);

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// playerInstGetHistory. (As in entity_scenecontrol_pinata_store_pending.h.)
playerHistory_s* playerInstGetHistory(const playerInst_s* player);

// playerInstGetJustForFunFlag. (As in entity_scenecontrol_pending.h.)
int32_t playerInstGetJustForFunFlag();

// The player workspace (0x83DBED4C): the local player (+4), the tutorial's player (+24) and the tutorial flag (+48). (As in diggablesurface_pending.h.)
playerInst_s* playerInstGetLocalPlayer();

// playerInstGetTutorialFlag. (As in diggablesurface_pending.h.)
int32_t playerInstGetTutorialFlag();

// playerInstGetTutorialPlayer. (As in diggablesurface_pending.h.)
playerInst_s* playerInstGetTutorialPlayer();

}  // namespace detip::native::player

namespace detip::native::scene {

// sceneMainPinataStallUntilGraphicsThreadIdle. (As in entity_scenecontrol_pinata_competition_pending.h.)
void sceneMainPinataStallUntilGraphicsThreadIdle(app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataTagClassLastTag(tagClass): the last tag of a pinata class (the table at 0x820D3628, read inline; the first
// tag is supportPinataTagClassFirstTag).
int32_t supportPinataTagClassLastTag(int32_t tagClass);

// supportPinataMsg_Send_QueryPlayerStatForPlayer. (As in entity_scenecontrol_pinata_dastardos_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui
