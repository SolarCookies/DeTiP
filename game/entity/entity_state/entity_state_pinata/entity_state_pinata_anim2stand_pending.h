#pragma once

// entity state pinata, native: what the anim to stand state and its children (the cocoon, dizzy, drink, eat, groom,
// knock back, produce ready, rest, sick, sleep, special on target and time bomb states) call that has no native
// version yet. Declared only, with the guest symbol each stands for; they get their definitions when their modules go
// native.
//
// Fields the original reads inline from structures that have no native layout yet (the state anim of a pinata body,
// the stats, the live sessions, the net packs) are declared as accessors with the offset or address the original uses.
// Declarations other pending headers already have are repeated word for word.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/entity/entity_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;  // a scene (game/scene/scene_types.h)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct dbOpCodeRunTime_s;  // what an effect's op codes are run with (game/avatar/avatar_types.h)

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbCallout_CommonAndSize_s;  // a record of a callout asset

}  // namespace detip::native::db

namespace detip::native::ui {

struct uiLocTextArgList_s;  // a text's arguments (game/loc)

}  // namespace detip::native::ui

namespace detip::native::fx {

struct effectBase;  // an effect of the scene (game/fx/fx_types.h)

}  // namespace detip::native::fx

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad

}  // namespace detip::native::pad

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;  // a stats asset's data (game/stats/stats_types.h)

}  // namespace detip::native::stats

namespace detip::native::entity {

struct entityStatePinataSpecialParams_s;  // entity_state_pinata_specialontarget_types.h

}  // namespace detip::native::entity

namespace detip::native::scene {

struct sceneLookAtWorkspace_s;  // the scene's look ats (game/scene/scene_control_types.h)
struct sceneSfxWorkspace_s;     // the scene's sound units (game/scene/scene_sfx_types.h)
struct scenePathObject_s;       // what an actor occupies the aStar grid with

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (Also in other pending
// headers.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// Native in game/avatar (avatar.h), declared here word for word until avatar.h and the actor pending headers, which
// declare some of its functions differently, can be included together: avatarAnimTableGetLabel (sub_821DDAA0),
// avatarAnimTableGetAnimCount (sub_821DD9A0), avatarAnimSetStreamPlayMode (sub_821DEB30), avatarAnimGetStreamPlayMode
// (sub_821DE7D8), avatarAnimGetStreamNumberOfLoops (sub_821DEBC0), avatarAnimHasStreamJustPassedCycle (sub_821DE948),
// avatarAnimIsStreamAtEnd (sub_821DEAD0), avatarEmitterReleaseFromRef (sub_821E1A48), avatarCalloutExecAttachedEmitter
// (sub_821E1800), avatarModelSetSwitchState (sub_821E9EE0), avatarScaleSetVec
// (sub_821EC398) and avatarTimerCountDown (sub_821ED1A8).
char* avatarAnimTableGetLabel(const char* label, int32_t number, const char* suffix, char* out);
int32_t avatarAnimTableGetAnimCount(avatarInst_s* inst, const char* label);
void avatarAnimSetStreamPlayMode(avatarInst_s* inst, uint32_t stream, uint32_t mode);
uint32_t avatarAnimGetStreamPlayMode(avatarInst_s* inst);
int32_t avatarAnimGetStreamNumberOfLoops(avatarInst_s* inst);
int32_t avatarAnimHasStreamJustPassedCycle(avatarInst_s* inst, uint32_t stream, float cycle);
int32_t avatarAnimIsStreamAtEnd(avatarInst_s* inst, uint32_t stream);
int32_t avatarEmitterReleaseFromRef(avatarInst_s* inst, uint32_t id);
uint32_t avatarCalloutExecAttachedEmitter(avatarInst_s* inst, const uint8_t* aid, uint32_t locatorId, uint32_t flags, const dbOpCodeRunTime_s* runTime);
void avatarModelSetSwitchState(avatarInst_s* inst, uint32_t index, uint32_t state);
void avatarScaleSetVec(avatarInst_s* inst, const ml::mlVec* scale);
int32_t avatarTimerCountDown(avatarInst_s* inst, float* timer);

}  // namespace detip::native::avatar

namespace detip::native::app {

// The scene's sound units (+0xDB0) and look ats (+0x1B4). The scene is native (game/scene/scene_types.h), but its
// header cannot be included beside the actor pending headers yet, which name some of its types differently.
scene::sceneSfxWorkspace_s* appSceneGetSfxWorkspace(appScene_s* scene);
scene::sceneLookAtWorkspace_s* appSceneGetLookAtWorkspace(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::scene {

// Native in game/scene, declared here word for word for the same reason: scenePathObjectSwitchAstarRepresentation
// (sub_82268A28; scene_region.h) and sceneAvatarRemoveInstX (sub_8225D888; scene_obj.h).
void scenePathObjectSwitchAstarRepresentation(scenePathObject_s* pathObject, uint32_t representation);
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::audio {

// assetIdText_Serialise(stream, aid) (sub_821D9D90): an asset id kept as its text (128 bytes) read or written, and
// assetId_Serialise(stream, aid) (sub_821D1AB8): an assetId_s (8 bytes). (Native in audio.h.)
int32_t assetIdText_Serialise(serialise::serialiseStream_s* stream, char* aid);
int32_t assetId_Serialise(serialise::serialiseStream_s* stream, uint8_t* aid);

}  // namespace detip::native::audio

namespace detip::native::game {

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (Also in
// avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said; the
// alert's xui handle. (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line said with its arguments; the game event. bif_pending.h has it with words in r6 and r8; the produce ready state
// passes the actor there, so its form takes the two avatars as pointers.
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, avatar::avatarInst_s* avatar, uint32_t c, avatar::avatarInst_s* allsObj, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string label stands for, copied to aidText (128
// bytes). (As in scene_region_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::garden {

struct gardenMain_s;  // the pinata garden (stage 1 game/garden)

// gardenBudgetSetException(tag, tagClass) (sub_824DC068): the garden budget lifted for the tag's class while it is
// set. (As in marker_pending.h.)
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

// gardenTotemPoleTryAddHead(garden, head, a, b, c) (sub_824E8D58): a head put on the garden's totem pole.
avatar::avatarInst_s* gardenTotemPoleTryAddHead(gardenMain_s* garden, int32_t tag, avatar::avatarInst_s* head, int32_t sayIt, int32_t setStat);

}  // namespace detip::native::garden

namespace detip::native::model {

struct modelInst_s;  // a model instance (glModel_s)

}  // namespace detip::native::model

namespace detip::native::gl {

// A model's switch states (+212, two bits a switch), written inline (glModelSetSwitchState). (As in avatar_pending.h.)
uint8_t* glModelGetSwitchStates(model::modelInst_s* model);

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. (As in actor_body_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

// glStringGetStaticBuffer's buffer (0x83E9ECB0, 2048 bytes): the scratch text other callers format into. (As in
// entity_state_pinata_perch_pending.h.)
char* glStringGetStaticBuffer();

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// The CRT's own: strncpy_s (sub_82ADE340), sprintf_s (sub_82ADE598), _snprintf_s (sub_82ADE5E0) and strstr
// (sub_82ADEBD8). (As in other pending headers.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);
int32_t _snprintf_s(char* buffer, uint32_t size, uint32_t count, const char* format, ...);
const char* strstr(const char* haystack, const char* needle);

}  // namespace detip::native::libcmt

namespace detip::native::live {

struct liveMsg_s;          // a received live message
struct liveSessionInst_s;  // a live session
struct netPackInst_s;      // a net pack table

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session, and
// liveSessionInstIsHosting(session) (sub_821C2158): nonzero while it hosts one. (Also in other pending headers.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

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
// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
void meLiveMsgsInstReleaseDataBuffer(void* buffer);
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(liveMsg_s* msg, uint8_t* header, void* buffer, uint32_t a, uint32_t msgOffset);

}  // namespace detip::native::live

namespace detip::native::net {

// netPackCommonAvatarTo(buffer, id, extraOffset, global) (sub_822227E8) and netPackCommonAvatarFrom(buffer, id, bit,
// a) (sub_822228D0): an object's game id written or read; the bits.
uint32_t netPackCommonAvatarTo(uint8_t* buffer, const obj::gameIdComplete_s* id, uint32_t extraOffset, uint32_t global);
uint32_t netPackCommonAvatarFrom(const uint8_t* buffer, obj::gameIdComplete_s* id, uint32_t bit, uint32_t a);

// netPackInstCompressTo(pack, buffer, data, a, bitOffset) (sub_8224E998) and netPackInstCompressFrom(pack, buffer,
// data, a, bitOffset) (sub_8224EAE0), and a pack's size in bits (its word at +8). (As in asset_pending.h.)
void netPackInstCompressTo(live::netPackInst_s* pack, void* buffer, const void* data, uint32_t a, uint32_t bitOffset);
void netPackInstCompressFrom(live::netPackInst_s* pack, const void* buffer, void* data, uint32_t a, uint32_t bitOffset);
uint32_t netPackInstGetBits(const live::netPackInst_s* pack);

// The pack tables of the anim to stand state's anim pick (0x83A58F48: the anim number and its loops) and of the cocoon
// state's mode (0x83DBE168), static data of the guest's net pack set up.
live::netPackInst_s* netPackGetEntityStateAnim2StandAnimPack();
live::netPackInst_s* netPackGetEntityStateCocoonModePack();

// The update packs of the fight state (0x83DBE178: its mode, then 0x83DBE188: its fight state), the impact state
// (0x83DBE198: its mode), the perch state (0x83DBE1A8: its mode) and the path state (0x83A58F58: its mode), set up by
// the states' net sync InitDataTable functions (not decompiled in stage 1).
live::netPackInst_s* netPackGetEntityStateFightModePack();
live::netPackInst_s* netPackGetEntityStateFightStatePack();
live::netPackInst_s* netPackGetEntityStateImpactModePack();
live::netPackInst_s* netPackGetEntityStatePerchUpdatePack();
live::netPackInst_s* netPackGetEntityStatePathUpdatePack();

}  // namespace detip::native::net

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in pinataactor_body_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0): the host's player, null for none. (As in scene_pinata_foodsource_pending.h.)
playerInst_s* playerMainGetHost();

// The player the pinata code talks to (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). Inlined by the
// original. (Also in other pending headers.)
playerInst_s* playerInstGetCurrentPlayer();

}  // namespace detip::native::player

namespace detip::native::scene {

// The shop services (0x83DC1F70): their +2 byte, the user of the doctor service (254 while the doctor shortcut is on
// offer, -1 or 0 to 3 for the player using it).
uint8_t* sceneShopGetDoctorService();

}  // namespace detip::native::scene

namespace detip::native::stats {

}  // namespace detip::native::stats

namespace detip::native::support {

// The state anim of a pinata body (supportPinataActorStateAnim_s, pinataactorBodyInst_s +1372): the loops of the
// weighted anim picked (+4), and the anim number and loops another box picked (+8, +12). Read and written inline.
int32_t* supportPinataActorStateAnimGetNumLoops(supportPinataActorStateAnim_s* anim);
int32_t* supportPinataActorStateAnimGetLiveAnimationNumber(supportPinataActorStateAnim_s* anim);
int32_t* supportPinataActorStateAnimGetLiveNumLoops(supportPinataActorStateAnim_s* anim);

// supportPinataActorStateAnimGetNextWeightedAnim(body, label, anim, number) (sub_82552608): 1 when the label is a
// weighted anim, its next pick in number.
int32_t supportPinataActorStateAnimGetNextWeightedAnim(actor::actorBodyInst_s* body, const char* label, supportPinataActorStateAnim_s* anim, int32_t* number);

// supportPinataActorStateAnimRandomGetTime(min, max) (sub_82552D00): a random time between the two, and
// supportPinataActorStateAnimRandomGetNew(count, cursor, zeroBased) (sub_82552B68): the next random anim number.
float supportPinataActorStateAnimRandomGetTime(float min, float max);
int32_t supportPinataActorStateAnimRandomGetNew(int32_t count, int32_t* cursor, int32_t zeroBased);

// supportPinataActorStateSfxStartLoopingSound(actor, name, handle) (sub_82553980): the state's looping sound started.
int32_t supportPinataActorStateSfxStartLoopingSound(avatar::avatarInst_s* actor, const char* name, int32_t* handle);

// supportPinataActorStateGetTransitionFromDb(name) (sub_82553BF0): the transition a parameters' transition names.
uint32_t supportPinataActorStateGetTransitionFromDb(const char* name);

// supportPinataActorStateGetWorkspace(body, pad, workspace) (sub_82553C60): the stick workspace of the pad.
uint32_t supportPinataActorStateGetWorkspace(actor::actorBodyInst_s* body, pad::padInfo_s* pad, entity::supportPinataActorStateWorkspace_s* workspace);

// supportPinataActorStatePathProcessGetButtonsMsg(state, msg, buttons) (sub_82553830) and
// supportPinataActorStatePathGetStateId(body, query) (sub_82553688): a path's answers to the transition message.
uint32_t supportPinataActorStatePathProcessGetButtonsMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg, uint32_t buttons);
uint32_t supportPinataActorStatePathGetStateId(actor::actorBodyInst_s* body, uint32_t query);

// supportPinataActorStateButtonTransition_Serialise(stream, transition) (sub_82555E68).
int32_t supportPinataActorStateButtonTransition_Serialise(serialise::serialiseStream_s* stream, entity::supportPinataActorStateButtonTransition_s* transition);

// supportPinataActorMoveSetOptionalGravity(body, enabled) (sub_82550F78). (As in pinataactor_body_pending.h.)
void supportPinataActorMoveSetOptionalGravity(actor::actorBodyInst_s* body, uint32_t enabled);

// supportPinataActorPathGetTargetPerchPosRot(body, pos, pyr) (sub_82552388): nonzero with the position and rotation of
// the perch the body is on. (As in actor_pending.h.)
int32_t supportPinataActorPathGetTargetPerchPosRot(actor::actorBodyInst_s* body, ml::mlVec* pos, ml::mlRot_s* pyr);

// The pinata messages the states send.
// supportPinataMsg_Send_SetAngry(actor, seconds) (sub_825899C8), supportPinataMsg_Send_GetDizzy(actor, seconds)
// (sub_82589B08), supportPinataMsg_Send_GetOpponent(actor) (sub_8258A4A8), supportPinataMsg_Send_AbilityModify(avatar,
// ability, state) (sub_82588BF8), supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8),
// supportPinataMsg_Send_SetClearPlayerStat(stat, set) (sub_8258ADC8), supportPinataMsg_Send_ActionQuery(avatar, group,
// slot, action) (sub_82588FB8), supportPinataMsg_Send_ActionModify(avatar, group, slot, action) (sub_82589018) and
// supportPinataMsg_Send_CreatedByTransmute(avatar, tag) (sub_82589678).
uint32_t supportPinataMsg_Send_SetAngry(avatar::avatarInst_s* actor, float seconds);
int32_t supportPinataMsg_Send_GetDizzy(avatar::avatarInst_s* actor, float* seconds);
avatar::avatarInst_s* supportPinataMsg_Send_GetOpponent(avatar::avatarInst_s* actor);
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);
int32_t supportPinataMsg_Send_ActionQuery(avatar::avatarInst_s* avatar, uint32_t group, uint32_t slot, uint32_t* action);
int32_t supportPinataMsg_Send_ActionModify(avatar::avatarInst_s* avatar, uint32_t group, uint32_t slot, const uint32_t* action);
uint32_t supportPinataMsg_Send_CreatedByTransmute(avatar::avatarInst_s* avatar, int32_t tag);

// supportPinataFightGetFightAbility(scene, avatar) (sub_82578288) and supportPinataFightSetAnim(actor, anim)
// (sub_82578730).
int32_t supportPinataFightGetFightAbility(app::appScene_s* scene, avatar::avatarInst_s* avatar);
uint32_t supportPinataFightSetAnim(avatar::avatarInst_s* actor, uint32_t anim);

// The pinata tags: supportPinataTagClassify(tag) (sub_825A0818), supportPinataTagGetShortestName(tag) (sub_825A1B58),
// supportPinataTagIsPest(tag) (sub_825A1CA8) and supportPinataTagIsUsable(tag) (sub_825A2168).
int32_t supportPinataTagClassify(int32_t tag);
const char* supportPinataTagGetShortestName(int32_t tag);
int32_t supportPinataTagIsPest(int32_t tag);
int32_t supportPinataTagIsUsable(int32_t tag);

// supportPinataSpecialAbilityCreateEffect(params, actor, target, emitterRef) (sub_8255BD20): the special's effect on
// the target, its emitter in emitterRef; supportPinataSpecialAbilityUse(params, body, target, value) (sub_8255C038).
fx::effectBase* supportPinataSpecialAbilityCreateEffect(const entity::entityStatePinataSpecialParams_s* params, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, uint32_t* emitterRef);
uint32_t supportPinataSpecialAbilityUse(const entity::entityStatePinataSpecialParams_s* params, actor::actorBodyInst_s* body, avatar::avatarInst_s* target, uint32_t value);

// supportPinataAnimalSetReadyToProduce(actor, ready) (sub_8255D3E8). (As in pinataactor_pending.h.)
void supportPinataAnimalSetReadyToProduce(avatar::avatarInst_s* actor, uint32_t ready);

// supportAvatarTrailRelease(actor, trail) (sub_8228A1F8): the trail's effect let go. (As in
// pinataactor_body_pending.h.)
void supportAvatarTrailRelease(avatar::avatarInst_s* actor, supportAvatarTrail_s* trail);

// meCreateEmittersCalloutCallback (0x8228A250): the callout callback that makes a trail's emitters (supportAvatarTrail).
void meCreateEmittersCalloutCallback(const db::dbCallout_CommonAndSize_s* record, avatar::dbOpCodeRunTime_s* runTime, avatar::avatarInst_s* inst, avatar::avatarInst_s* other);

}  // namespace detip::native::support

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, source) (rex_spawn_supportPinataCreateGeneral_
// 82575AB8): a pinata of the tag made in the scene. bif_pending.h has a word as its last argument; the cocoon state
// passes the pinata it replaces there, so its form takes an avatar.
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, avatar::avatarInst_s* source);

}  // namespace detip::native::spawn

namespace detip::native::ui {

// uiGameAlertCheckViewed(alert) (sub_825AD8E0): nonzero once the alert has been seen. (As in bif_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

// uiGameAvatarNewResident(avatar, a) (sub_825AE360) and uiGameAvatarGetDefaultNameForAvatar(avatar, a) (sub_825AEBA8):
// a new resident announced, and the name an unnamed pinata is given.
void uiGameAvatarNewResident(avatar::avatarInst_s* avatar, uint32_t a);
const char16_t* uiGameAvatarGetDefaultNameForAvatar(avatar::avatarInst_s* avatar, uint32_t a);

}  // namespace detip::native::ui

namespace detip::native::entity {

// Entity functions converted alongside (by the entity body forks of this pass): stage 1 entity_body.
// entityBodyPinataDeflectSetPriorityFromLogicalSize(body) (sub_823859F0) and entityBodyPinataAnimalFeelingsClearAll(body)
// (sub_8237E8B8).
void entityBodyPinataDeflectSetPriorityFromLogicalSize(entityBodyPinataInst_s* body);
void entityBodyPinataAnimalFeelingsClearAll(entityBodyPinataAnimalInst_s* body);

}  // namespace detip::native::entity

namespace detip::native::asset {

// Native in game/asset/asset_id.cpp.
// statsCommonGetStatsAidFromTag(name, aid) (rex_statsCommonGetStatsAidFromTag_821D1890): the assetId_s of a stats
// name.
void statsCommonGetStatsAidFromTag(const char* name, uint8_t* aid);

}  // namespace detip::native::asset
