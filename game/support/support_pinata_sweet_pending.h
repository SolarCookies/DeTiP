#pragma once

// support_pinata_sweet, native: what the sweet, mate mini game, meter, booty, wishing well, pickup and crate files
// call that has no native version yet. Declared only, with the guest symbol each stands for; they get their definitions
// when their modules go native. Declarations other pending headers already have are repeated here word for word.
//
// Fields the original reads inline from structures that have no native layout yet (an entity avatar class's own part,
// a cursor, a body's pinata part, the stats past what game/stats names, the mate mini game's settings past what
// game/entity names, the live sessions) are declared as accessors with the offset they stand for. The calls into the
// other support groups are the last block; they go once the support headers are merged.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset.h"
#include "game/ds/ds_types.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_sweet_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorBodyInst_s;

}  // namespace detip::native::actor

namespace detip::native::app {

struct appScene_s;

// The scene workspace's units (0x83D26F70, five of 504 bytes from +144): a unit's scene (+4) and its scene type
// (appSceneId_e, +16). Read inline. (As in pinataactor_pending.h.)
appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit);
int32_t appSceneWorkspaceGetUnitType(uint32_t unit);

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdGetToken(name) (stage 1 game/audio): the token of a cue name. (As in avatar_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::cursor {

struct cursorInst_s;

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the box. (As in pinataactor_pending.h.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// Whether a cursor is the second player's (+1280) and the avatar it drives (the first word of its +216). (As in
// entity_scenecontrol_pinata_helperchars_pending.h.)
int32_t cursorInstIsSecondPlayer(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetAvatar(const cursorInst_s* cursor);

}  // namespace detip::native::cursor


namespace detip::native::frame_rate {

// stage 1 support/frame_rate.h: whether the frame rate fixes are on, the console frames a step of seconds is, a share
// of a gap closed each console frame made a share closed over the step, and a factor kept each console frame made the
// factor kept over the step.
bool Enabled();
float ConsoleFrames(float seconds);
float ShareOver(float share, float seconds);
float KeepOver(float keep, float seconds);

}  // namespace detip::native::frame_rate

namespace detip::native::game {

struct gameIdPatchupTask_s;

// gameIdPatchupCancelTask(task) (stage 1 game/game). (As in bif_pending.h.)
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);

// gameAssetRefGetAidString(label, aidText) (sub_822214B0) and gameAssetRefGetAid(label, aid) (sub_822215D8): the aid
// string or the assetId_s a label stands for. (As in table_pending.h and asset_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said. (As
// in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;

// SpaceCheck2(kind) (sub_824DD508): nonzero when the garden has no room for the kind. (As in bif_pending.h.)
int32_t SpaceCheck2(uint32_t kind);

// The garden's played seconds (+19964). (As in pinataactor_accessory_pending.h.)
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveMsg_s;          // a received live message
struct liveSessionInst_s;  // a live session
struct netPackInst_s;      // a net pack table

// liveSessionInstIsClient(session) (sub_821C21A8) and liveSessionInstIsHosting(session) (sub_821C2158). (As in
// bif_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

// liveSessionInstIsUserLocal(session, key) (stage 1 game/live): nonzero when the session key is a user of this box. (As
// in entity_avatar_pinata_bifplant_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). A
// session's state (+12), its member group (+176), member count (+460), the members' keys (+468, a byte each) and
// whether a member is connected (it has a player, whose bit 0 at +12 is set). (As in
// entity_state_pinata_perch_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
struct liveSessionGroup_s;     // a session's member group
struct liveNetworkAddress_s;   // a network address
liveSessionGroup_s* liveSessionInstGetMembers(liveSessionInst_s* session);
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
int32_t liveSessionInstIsMemberConnected(const liveSessionInst_s* session, uint8_t member);

// liveSessionGroupGetAddress(members, member) (sub_82235540): the address of a member, null for none.
liveNetworkAddress_s* liveSessionGroupGetAddress(liveSessionGroup_s* group, uint32_t key);

// liveMsgsOutboxSendEx(a, sessionKey, b, msgId, channel, header, buffer, bits, address, c, d, e, f) (sub_82230E28).
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t sessionKey, uint32_t b, uint32_t msgId, uint32_t channel, const void* header, const void* buffer, uint32_t bits, void* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// meLiveMsgsInstGetDataBuffer(clear) (sub_8222ED40), the buffer let go (inlined), and
// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0). (As in
// pinataactor_pending.h.)
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8): an object's game id; the bits written.
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer, data,
// a, bitOffset) (sub_8224EAE0). (As in entity_state_pinata_perch_pending.h and pinataactor_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);

// A pack's size in bits (netPackInst_s +8, as in asset_pending.h) and the bits its first entry takes (its
// netPackEntry_s, the word at +4, then that entry's +4; as in entity_state_pinata_perch_pending.h).
uint32_t netPackInstGetBits(const live::netPackInst_s* pack);
uint32_t netPackInstGetFirstEntryBits(const live::netPackInst_s* pack);

// The pinata net packs (g_netPackPinataWorkspace, 0x83DBE370): the bool pack (+80) most messages send a flag with (as
// in entity_state_pinata_perch_pending.h), the pack at +464 (the requirements pack in pinataactor_pending.h; a sweet's
// colour goes through it), the DOV1 sweet pack (0x83DBF968), the DOV2 sweet pack (+5656) and the sweet pack (+5688).
live::netPackInst_s* netPackPinataGetBoolPack();
live::netPackInst_s* netPackGetPinataRequirementsPack();
live::netPackInst_s* netPackGetPinataSweetDOV1Pack();
live::netPackInst_s* netPackGetPinataSweetDOV2Pack();
live::netPackInst_s* netPackGetPinataSweetPack();

// The live workspace's session key pack (0x83D3CC18).
live::netPackInst_s* netPackGetSessionKeyPack();

// netPackPinataCompressBoolFrom(buffer, value, bit) (sub_824F9E78) and netPackCommonCompressSessionKeyFrom(buffer, key,
// bit) (sub_8224E8C8): a flag, a session key; the bits read. (As in pinataactor_pending.h.)
uint32_t netPackPinataCompressBoolFrom(const uint8_t* buffer, uint32_t* value, uint32_t bit);
uint32_t netPackCommonCompressSessionKeyFrom(const uint8_t* buffer, uint8_t* key, uint32_t bit);

// netPackPinataCompressAvatarMoveVecTo(buffer, move, bit) and ...From (stage 1 game/net): an avatar's velocity; the bits
// written or read.
uint32_t netPackPinataCompressAvatarMoveVecTo(uint8_t* buffer, const ml::mlVec* move, uint32_t bit);
uint32_t netPackPinataCompressAvatarMoveVecFrom(const uint8_t* buffer, ml::mlVec* move, uint32_t bit);

// netPackDOV1PinataCompressCarryingCursor(avatar, buffer, bit) (stage 1 game/net): the cursor carrying the avatar
// packed at *bit, which moves on.
void netPackDOV1PinataCompressCarryingCursor(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* bit);

}  // namespace detip::native::net

namespace detip::native::pinataavatar {

// The pinata avatar (stage 1 game/pinataavatar). (As in entity_avatar_pending.h, but for the impact sound: its third
// argument is a user index and its fourth a cursor, as stage 1 pinataavatar_impact.cpp takes them.)
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature);
void pinataavatarSetYOffset(avatar::avatarInst_s* avatar);
void pinataavatarImpactPlayImpactSfx(avatar::avatarInst_s* avatar, uint32_t a, int32_t user, cursor::cursorInst_s* cursor);
uint32_t pinataavatarImpactGetHitStrength(avatar::avatarInst_s* avatar, uint32_t a);
uint32_t pinataavatarImpactInflictDamage(avatar::avatarInst_s* avatar, uint32_t strength, uint32_t a);
void pinataavatarNetSyncSendHealthChange(avatar::avatarInst_s* avatar, uint32_t healthy);
void pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(avatar::avatarInst_s* avatar, uint32_t canSell);

}  // namespace detip::native::pinataavatar

namespace detip::native::stats {

struct statsActorCommon_s;
struct statsCommon_s;

}  // namespace detip::native::stats

// ---------------------------------------------------------------------------------------------------------------------
// The other support groups
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::support {

// Other support groups (merged at the end).

// The messages (support_pinata_msg.h): supportPinataMsg_Send_AbilityModify (sub_82588BF8), ...SetClearPlayerStatForPlayer
// (sub_8258AC58, one argument: the callers' second is not read), supportPinataMsg_RaisePlayerStat,
// supportPinataObjIsDecoy (sub_8258D258) and supportPinataTagClassify (sub_825A0818).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);
uint32_t supportPinataMsg_RaisePlayerStat(uint32_t stat, uint32_t value);
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* object);
int32_t supportPinataTagClassify(int32_t tag);

// The pinata avatar support (support_pinata_avatar.h).
void supportPinataAvatarPosRePosOnDiggSurfByVolume(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* rot);
uint32_t supportPinataAvatarSquashUpdateSquashEffect(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash);
void supportPinataAvatarSquashUndoSquash(supportPinataAvatarSquashScaleEffect_s* squash, avatar::avatarInst_s* avatar);
void supportPinataAvatarSquash_meSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarSquashScaleEffect_s* squash, int32_t mode);
int32_t supportPinataAvatarSquashScaleEffect_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarSquashScaleEffect_s* squash);
void supportPinataAvatarEatRelease(supportPinataAvatarEatData_s* eat);
void supportPinataAvatarEatTick(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food);
void supportPinataAvatarEatMessageHandler(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food, obj::objMsg_s* msg);
void supportPinataAvatarEat_meSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food, int32_t mode);
int32_t supportPinataAvatarEatData_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarEatData_s* eat);
void supportPinataAvatarSetupAvailability(avatar::avatarInst_s* avatar, uint32_t available);
void supportPinataAvatarSendAvatarDroppedToNearestAnimal(avatar::avatarInst_s* avatar);
void supportPinataAvatarNetSyncSendForcePositionAndLand(avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t land);
void supportPinataAvatarNetSyncCalcNewPos(avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t onSurface);

// The cursors (support_pinata_cursor.cpp): supportPinataCursorCanBePlaced(avatar, scene, useModel) (sub_82576250).
uint32_t supportPinataCursorCanBePlaced(avatar::avatarInst_s* avatar, app::appScene_s* scene, uint32_t useModel);

// supportPinataRewardPlayerForAction(action, key, cursor, avatar, a) (sub_82591160). (As in
// entity_avatar_pinata_bifplant_pending.h.)
void supportPinataRewardPlayerForAction(uint32_t action, uint32_t key, cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t a);

// The avatar support (stage 1 support_avatar_fx.cpp and support_avatar_trail.cpp): supportAvatarFxExplodeFrom(avatar,
// a, size, speed, b, from, kind), supportAvatarTrailRelease(actor, trail) (sub_8228A1F8; as in pinataactor_body_pending.h)
// and meCreateEmittersCalloutCallback (0x8228A250, the callout step that makes a trail's emitters; as in
// entity_body_pinata_pending.h).
avatar::avatarInst_s* supportAvatarFxExplodeFrom(avatar::avatarInst_s* avatar, void* a, float size, float speed, void* b, const ml::mlVec* from, uint32_t kind);
void supportAvatarTrailRelease(avatar::avatarInst_s* actor, supportAvatarTrail_s* trail);
void meCreateEmittersCalloutCallback(const db::dbCallout_CommonAndSize_s* record, avatar::dbOpCodeRunTime_s* runTime, avatar::avatarInst_s* inst, avatar::avatarInst_s* other);

// supportPinataMsg_Send_QueryPlayerStatForPlayer. (As in entity_scenecontrol_pinata_dastardos_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::ml {

// The single precision helpers the support files reach as ml::MulAdd and the like (ml/ml_fpu.h keeps them in ml::fpu).
using fpu::ConvertToInt32TowardZero;
using fpu::ConvertToInt64TowardZero;
using fpu::MulAdd;
using fpu::MulSub;
using fpu::NegMulSub;
using fpu::Select;

}  // namespace detip::native::ml

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (sub_821EBC08), avatarRotGetPYR(avatar, rot) (sub_821EBFB0) and avatarRotSetPYR(avatar,
// rot) (sub_821EC198). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// sceneSfxOneShotHash(scene, token, position, direction, volume) (sub_8226CA28): the cue of token played once. (As in avatar_pending.h.)
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* position, const ml::mlVec* direction, float volume);

}  // namespace detip::native::scene

// ---------------------------------------------------------------------------------------------------------------------
// The booty, wishing well and pickup files
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::ui {

// Whether the tutorial has released the game it froze (the guest word at 0x83DC25F0; the booty is not dropped while it
// is set). (As in entity_avatar_pinata_spade_pending.h.)
uint32_t uiTutorialGetReleased();

// uiSystemMessageHandler(msg) (stage 1 game/ui): a message the ui system answers in place. (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui

namespace detip::native::player {

struct playerInst_s;

// playerMainGetHost() (sub_8252ECD0) and playerInstSendMessage(player, msg) (stage 1 game/player). (As in
// entity_avatar_pinata_crate_pending.h and award_pending.h.)
playerInst_s* playerMainGetHost();
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

}  // namespace detip::native::player

namespace detip::native::garden {

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden's budget allows one more of the
// tag. (As in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

}  // namespace detip::native::garden

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

// pinatajuiceGetPickedUp(juice) (sub_82519E50, native in game/entity/entity_strategy, whose header cannot be included
// beside the support headers): the avatar carrying the juice's pinata. (As entity_strategy_decl_animal.h declares it.)
avatar::avatarInst_s* pinatajuiceGetPickedUp(pinatajuiceInst_s* juice);

}  // namespace detip::native::pinatajuice

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::gl {

// The two words of a drawn model (glModel_s) at +588 and +592 (its scenegraph instance's unknown +0x108 and +0x10C)
// that a carried avatar put down clears. Written inline.
uint32_t* glModelGetWord588(model::modelInst_s* model);
uint32_t* glModelGetWord592(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::entity {

// A seed's planting launch (name proposed; 36 bytes in the caller's frame): its angle, speed and spin, where it starts
// and where it lands.
struct entityAvatarPinataSeedLaunch_s {
  float angle;
  float speed;
  float spin;
  ml::mlVec from;
  ml::mlVec to;
};

// entityAvatarPinataFruit_meRestOnFloor(fruit, velocity, a, b, scene) (sub_82343F28),
// entityAvatarPinataSeedSetInitialActionPlant(seed, velocity) (sub_8235EF28) and
// entityAvatarPinataSeedSetInitialActionLaunch(seed, launch, kind, velocity) (stage 1 game/entity): a dropped fruit put
// to rest, a dropped seed planted or launched.
void entityAvatarPinataFruit_meRestOnFloor(avatar::avatarInst_s* fruit, const ml::mlVec* velocity, uint32_t a, uint32_t b, app::appScene_s* scene);
void entityAvatarPinataSeedSetInitialActionPlant(avatar::avatarInst_s* seed, const ml::mlVec* velocity);
void entityAvatarPinataSeedSetInitialActionLaunch(avatar::avatarInst_s* seed, const entityAvatarPinataSeedLaunch_s* launch, uint32_t kind, const ml::mlVec* velocity);

// The field the booty sets on a fruit it drops (its own part's rest state, +3800). Written inline. (A coin's velocity it
// sets through MoneyOf, entity_avatar_pinata_money_types.h.)
int32_t* entityAvatarPinataFruitGetRestState(avatar::avatarInst_s* fruit);

// The wishing well's own fields (entity_avatar_pinata_wishingwell, guest +0xEC0 on): its params asset (+3896), the
// money its bonus gives (+3904) and the items it chose (a dsList2_s of supportPinataWishingWellItem_s at +3924). Read
// and written inline.
support::supportPinataWishingWellParams_s* entityAvatarPinataWishingWellGetParams(avatar::avatarInst_s* well);
uint32_t* entityAvatarPinataWishingWellGetMoney(avatar::avatarInst_s* well);
ds::dsList2_s* entityAvatarPinataWishingWellGetItems(avatar::avatarInst_s* well);

}  // namespace detip::native::entity
