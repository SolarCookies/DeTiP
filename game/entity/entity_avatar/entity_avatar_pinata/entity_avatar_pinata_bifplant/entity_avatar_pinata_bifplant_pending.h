#pragma once

// entity_avatar_pinata_bifplant, native: what the plant's files call that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native. Declarations other
// pending headers already have are repeated word for word: the pinata avatar's from entity_avatar_pending.h and the
// live session's from game/avatar/avatar_pending.h. This header does not include those two, since
// game/avatar/avatar_pending.h's stand ins for the scene's structures clash with game/scene/scene_types.h: the plant's
// files that read the scene include scene_types.h and this header, the net sync files entity_avatar_pending.h.
//
// Fields the original reads inline from structures of other native modules that leave them unknown (the juice's object
// functions) are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/bif/bif_types.h"
#include "game/support/support_pinata_avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::anim {

struct animMixerStreamUnit_s;

}  // namespace detip::native::anim

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::db {

struct dbModel_s;

}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::entity::plant {

struct plantBifParams_s;
struct plantLifespanSync_s;

}  // namespace detip::native::entity::plant

namespace detip::native::fx {

struct fxNextGenSceneWorkspace_s;

}  // namespace detip::native::fx

namespace detip::native::pinata {

struct pinataClockState_s;  // the garden clock (stage 1 game/pinata)

}  // namespace detip::native::pinata

namespace detip::native::platform::online {

struct liveMsgAddress_s;      // where a live message came from
struct liveMsg_s;             // a received live message
struct liveSessionInst_s;     // a live session
struct liveSessionMember_s;   // a session's member table
struct liveSessionUser_s;     // a session user
struct netPackEntry_s;        // one of its entries
struct netPackInst_s;         // a net pack instance (game/avatar/avatar_pending.h lays it out)

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerHistory_s;  // a player's history (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::scene {

struct sceneObjDrawParams_s;  // what an object is drawn with

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::anim {

// animMixerGetStreamAnimationName(stream) (sub_821C2DC0): the name of a stream's animation. (As in avatar_pending.h.)
const char* animMixerGetStreamAnimationName(const animMixerStreamUnit_s* stream);

}  // namespace detip::native::anim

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

// The radius of an avatar's volume unit (its first float). Read inline.
float avatarVolumeUnitGetRadius(const avatarVolumeUnit_s* unit);

}  // namespace detip::native::avatar

namespace detip::native::bif {

// bifWatermeterSetLevel(watermeter, level) (rex_bifWatermeterSetLevel_822BEB40): the level set (kept at the spec's
// bounds). (As in bif_pending.h.)
void bifWatermeterSetLevel(bifWatermeter_s* watermeter, float level);

// The bif serialisers the plant saves its parts with (not native yet, bif.h): bifWatermeter_Serialise (sub_822BEC50),
// bifLifespan_Serialise (sub_822B2BF8), bifColourDisp_Serialise (sub_822B2200) and bifVolume_Serialise (sub_822BE578,
// a word).
int32_t bifWatermeter_Serialise(serialise::serialiseStream_s* stream, bifWatermeter_s* watermeter);
int32_t bifLifespan_Serialise(serialise::serialiseStream_s* stream, bifLifespan_s* lifespan);
int32_t bifColourDisp_Serialise(serialise::serialiseStream_s* stream, bifColourDisp_s* disp);
int32_t bifVolume_Serialise(serialise::serialiseStream_s* stream, uint32_t* volume);

// The lifespan's net sync packers (bif_lifespan/, they pack network bits): the live ones (sub_822B2850 to, sub_822B2918
// from), version 1's (sub_822B2530, sub_822B25F8) and version 2's (sub_822B26C0, sub_822B2788). Each moves *offset on.
void bifLifespanNetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanNetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV1NetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV1NetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV2NetSyncCompressTo(bifLifespan_s* lifespan, uint8_t* buffer, uint32_t* offset);
void bifLifespanDOV2NetSyncCompressFrom(entity::plant::plantLifespanSync_s* lifespan, const uint8_t* buffer, uint32_t* offset);

// bifWatermeterNetSyncSendWaterLevel(avatar, level, fromCan, fromRain, key) (sub_822BE610): the level sent to the
// session.
void bifWatermeterNetSyncSendWaterLevel(avatar::avatarInst_s* avatar, float level, uint32_t fromCan, uint32_t fromRain, uint32_t key);

}  // namespace detip::native::bif

namespace detip::native::cursor {

// A cursor's player key and whether it is the tutorial's. Read inline.
uint32_t cursorInstGetKey(const cursorInst_s* cursor);
int32_t cursorInstGetTutorialFlag(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::db {

// A model asset's bounds (its runtime +28), their radius at +36: the radius, null when the model has no bounds. Read
// inline.
const float* dbModelGetBoundsRadius(const dbModel_s* model);

}  // namespace detip::native::db

namespace detip::native::entity {

// The count of animals burning (g_entityStrategyPinataAnimalIdBurningCount, 0x83DBE1B8). Read inline.
uint32_t entityStrategyPinataAnimalGetBurningCount();

// The vegetable a picked plant makes (stage 1 entity_avatar_pinata_vegetable, another fork's class): its lifespan
// (+3780), its animation name (+3820), its words at +3792, +3796, +4768 and +3872, its juice values (+3812, +3816) and
// its size (+4764). (The first three words as in bif_pending.h.) entityAvatarPinataVegetableSetJuiceValue(vegetable)
// (sub_82379430).
bif::bifLifespan_s* entityAvatarPinataVegetableGetLifespan(avatar::avatarInst_s* avatar);
char* entityAvatarPinataVegetableGetAnimName(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetStartA(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetStartB(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetStartC(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetWord3872(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataVegetableGetValueA(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataVegetableGetValueB(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataVegetableGetSize(avatar::avatarInst_s* avatar);
void entityAvatarPinataVegetableSetJuiceValue(avatar::avatarInst_s* vegetable);

// The seed a plant drops (stage 1 entity_avatar_pinata_seed, another fork's class): its mode (+3792) and seed hole
// (+5276), and entityAvatarPinataSeed_meRandomiseSize(seed, time) (sub_8235F148).
int32_t* entityAvatarPinataSeedGetMode(avatar::avatarInst_s* seed);
Ptr<avatar::avatarInst_s>* entityAvatarPinataSeedGetSeedHole(avatar::avatarInst_s* seed);
uint32_t* entityAvatarPinataSeedGetShouldNotifyAnimalsOnRest(avatar::avatarInst_s* seed);  // +5276
void entityAvatarPinataSeed_meRandomiseSize(avatar::avatarInst_s* seed, float time);

// The tree's functions the plant calls (stage 1 entity_avatar_pinata_biftree, fork B1's files):
// entityAvatarPinataBifTreeNetSyncSendIdOnly(avatar) (sub_8231A148), entityAvatarPinataBifTreeNetSyncSendImpact(avatar,
// kind, a) (sub_8230FB18) and entityAvatarPinataBifTree_meSetAnimPlayOnce(avatar) (sub_82312C70).
void entityAvatarPinataBifTreeNetSyncSendIdOnly(avatar::avatarInst_s* avatar);
uint32_t entityAvatarPinataBifTreeNetSyncSendImpact(avatar::avatarInst_s* avatar, uint32_t kind, uint32_t a);
void entityAvatarPinataBifTree_meSetAnimPlayOnce(avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity

namespace detip::native::fx {

// fxNextGenSceneLetEmitterGo(workspace, handle): the emitter of a handle let go (it ends when done).
void fxNextGenSceneLetEmitterGo(fxNextGenSceneWorkspace_s* workspace, int32_t handle);

}  // namespace detip::native::fx

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists. The
// mature events switch (dword_82BA4C74). Read inline.
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);
int32_t gameGetMatureEventsOn();

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenBudgetSetException(tag, tagClass) (sub_824DC068): the garden budget lifted for the tag's class while it is
// set. (As in marker_pending.h.) gardenMainGetTopMostGardenScene() (sub_824E1158). (As in pinatajuice_pending.h.)
void gardenBudgetSetException(int32_t tag, int32_t tagClass);
app::appScene_s* gardenMainGetTopMostGardenScene();

// The garden's clock (gardenMain_s +19204) and the garden object its link at +1644 holds (an avatar of kind 23
// whose +3712 is the diggable surface): the garden's diggable surface, null when the link is not the garden. Read
// inline.
const pinata::pinataClockState_s* gardenMainGetClock(const gardenMain_s* garden);
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match. (As in avatar_pending.h.)
int32_t glStringCompare(const char* a, const char* b);

// The model's mask words (+32, one per index; an anim event's index may be negative). Read and written inline. (As
// in avatar_pending.h.) glModelSetDoubleBufferedPoseDirty(model) (sub_82226C98).
uint32_t* glModelGetMaskWords(model::modelInst_s* model);
void glModelSetDoubleBufferedPoseDirty(model::modelInst_s* model);

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.) liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsUserLocal(session, key)
// (sub_821C2210).
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

}  // namespace detip::native::live

namespace detip::native::net {

// The net module's bif part sync (stage 1 game/net/net_sync): the live create's pack (sub_824FED70), unpack
// (sub_824FEEB0), execute (sub_824FEF90) and size (sub_824FF078), and the same for version 1 (sub_824FF640,
// sub_824FF780, sub_824FF860, sub_824FF948) and version 2 (sub_824FFBA0, sub_824FFCE0, sub_824FFDC0, sub_824FFEA8).
void netSyncBifPack(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);
void netSyncBifUnpack(obj::objInst_s* obj, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset);
// The part count at the start of a bif's create params, and where its parts' create params start. (As in
// net_sync_bif_parts.h.)
uint32_t& netSyncBifParamsCount(entity::plant::plantBifParams_s* params);
uint8_t* netSyncBifParamsFirstPart(entity::plant::plantBifParams_s* params);
void netSyncBifExecute(avatar::avatarInst_s* avatar, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams);
uint32_t netSyncBifGetSizeInBits(const avatar::avatarInst_s* avatar);
void netSyncDOV1BifPack(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);
void netSyncDOV1BifUnpack(obj::objInst_s* obj, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset);
void netSyncDOV1BifExecute(avatar::avatarInst_s* avatar, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams);
uint32_t netSyncDOV1BifGetSizeInBits(const avatar::avatarInst_s* avatar);
void netSyncDOV2BifPack(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);
void netSyncDOV2BifUnpack(obj::objInst_s* obj, entity::plant::plantBifParams_s* params, const uint8_t* buffer, uint32_t* offset);
void netSyncDOV2BifExecute(avatar::avatarInst_s* avatar, entity::plant::plantBifParams_s* params, app::appScene_s* scene, int32_t createForParams);
uint32_t netSyncDOV2BifGetSizeInBits(const avatar::avatarInst_s* avatar);

// netSyncBifSendCatalystMsg(flora, catalystMask, growthStage) (sub_824FF178), netSyncBifHandleCatalystMsg(flora, msg,
// offset) (sub_824FF318), netSyncBifSendPoisoned(flora, poisoner) (sub_824FF400) and netSyncBifHandlePoisoned(flora,
// msg, offset) (sub_824FF560).
void netSyncBifSendCatalystMsg(avatar::avatarInst_s* flora, uint32_t catalystMask, int32_t growthStage);
uint32_t netSyncBifHandleCatalystMsg(avatar::avatarInst_s* flora, const platform::online::liveMsg_s* msg, uint32_t offset);
uint32_t netSyncBifSendPoisoned(avatar::avatarInst_s* flora, avatar::avatarInst_s* poisoner);
uint32_t netSyncBifHandlePoisoned(avatar::avatarInst_s* flora, const platform::online::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::net

namespace detip::native::pinataactor {

// pinataactorStatsGetFightAbility(actor, fightAbility) (sub_82511440). (As in avatar's pending headers.)
void pinataactorStatsGetFightAbility(avatar::avatarInst_s* actor, uint8_t* fightAbility);

}  // namespace detip::native::pinataactor

namespace detip::native::pinataavatar {

// The pinata avatar's functions the plant calls (as in entity_avatar_pending.h, word for word).
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);
obj::objInst_s* _pinataavatarNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _pinataavatarDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
obj::objInst_s* _pinataavatarDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature);
void pinataavatarSetXZ(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* pyr);
uint32_t pinataavatarImpactGetHitStrength(avatar::avatarInst_s* avatar, uint32_t a);

// The pinata avatar's target group handle (pinataavatarInst_s +0x960, a scenePinataTargetHandle_s). Read inline.
Ptr<ds::dsHandleUnit_s>* pinataavatarInstGetTargetGroup(avatar::avatarInst_s* avatar);

// pinataavatarImpactInflictDamage(avatar, strength, a) (sub_82512AC0): the hit taken; the health left, read as a
// signed byte.
uint32_t pinataavatarImpactInflictDamage(avatar::avatarInst_s* avatar, uint32_t strength, uint32_t a);

// pinataAvatarAdjustOccupancy(avatar, on, occupancy) (sub_8255E6F0): the avatar's A star occupancy changed.
void pinataAvatarAdjustOccupancy(avatar::avatarInst_s* avatar, uint32_t on, uint32_t occupancy);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatajuice {

// The juice's object functions the plant sets, which the native juice leaves as unknown bytes: the place here call
// (+0x1A8), the set XZ call (+0x1B4, whose native type takes guest words), the occupancy call (+0x1B8) and the meter
// value call (+0x1C0, set to supportPinataBifGetMeterValue, 825724A0). Written inline.
using pinatajuicePlaceHereFunc = uint32_t (*)(avatar::avatarInst_s* avatar);
using pinatajuiceSetXZFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* pyr);
using pinatajuiceAdjustOccupancyFunc = void (*)(avatar::avatarInst_s* avatar, uint32_t affect);
void pinatajuiceInstSetPlaceHere(pinatajuiceInst_s* juice, pinatajuicePlaceHereFunc func);
void pinatajuiceInstSetOnSetXZ(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc func);
void pinatajuiceInstSetAdjustOccupancy(pinatajuiceInst_s* juice, pinatajuiceAdjustOccupancyFunc func);
void pinatajuiceInstSetBifMeterValue(pinatajuiceInst_s* juice);

// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588): a juice net sync send, which packs network bits.
// (As in pinataactor_accessory_pending.h.)
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice

namespace detip::native::platform::online {

// The live sessions: the session of each key (key 0 holds the box's own), its state and whether this box hosts it.
// (As in avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// The pack instances of other modules the plant reads inline: the pinata avatar's create packs (0x83DBD588 live,
// 0x83DBD568 version 1, 0x83DBD578 version 2), the water level's packs (0x83DBE500 live and version 2, 0x83DBE340
// version 1).
netPackInst_s* netPackPinataAvatarGetCreatePack(uint32_t version);
netPackInst_s* netPackPinataGetLevelPack(uint32_t version);

// The plant's own pack entries, constant data of the original (netPackEntry_s, 52 bytes each, around 0x82BD98C0): the
// create's 11, the kill's one, version 1's 13 and version 2's 14.
enum class netPackBifPlantEntries : uint32_t {
  kCreate,
  kKill,
  kDOV1Create,
  kDOV2Create,
};

netPackEntry_s* netPackGetBifPlantEntries(netPackBifPlantEntries table);

// The running session's members (the session +460 the member count, +468 their member numbers), and
// liveSessionGroupGetAddress(members, member) (sub_8223A0F0): where a member's box is. Read inline.
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberListEntry(const liveSessionInst_s* session, int32_t index);
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

}  // namespace detip::native::platform::online

namespace detip::native::player {

// Native player functions (copied from player.h, which can't be included beside avatar_pending.h: db_types.h).
int32_t playerInstGetJustForFunFlag();
void playerNetSyncSendIncDecPinataAutoScriptStat(uint32_t stat, int32_t tag);
void playerHistoryAddEventEx(playerHistory_s* history, uint32_t event, int32_t tag, uint32_t count);

// The player the pinata code talks to (the tutorial's player while the tutorial or just for fun mode runs and it has
// one, else the local player) and its history (+64). Read inline.
playerHistory_s* playerInstGetCurrentHistory();

}  // namespace detip::native::player

namespace detip::native::scene {

// sceneSfxOneShotHash(scene, token, position, direction, volume) (sub_8226CA28): the cue of token played once. (As in avatar_pending.h.)
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* position, const ml::mlVec* direction, float volume);

// meRecursiveRemove(child, avatar) (sub_8225D9A8), meRemoveInst(avatar) (sub_8225D8D0) and sceneAvatarRemoveInstX(avatar)
// (sub_8225D888): an avatar taken out of its scene. (As in avatar_pending.h.)
void meRecursiveRemove(ds::dsTreeNode_s* child, avatar::avatarInst_s* avatar);
void meRemoveInst(avatar::avatarInst_s* avatar);
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags)
// (rex_spawn_supportPinataCreateGeneral_82575AB8): a new object of the tag, or null. (As in bif_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::support {

// The pinata messages the plant sends (supportPinataMsg_Send_*) and the tag and time helpers are native
// (support_pinata_msg.h). The pinata support module's other calls the plant makes:
void supportPinataAvatarSetupAvailability(avatar::avatarInst_s* avatar, uint32_t available);                               // sub_825703A0
uint32_t supportPinataCursorCanBePlaced(avatar::avatarInst_s* avatar, app::appScene_s* scene, uint32_t checkAvatars);      // sub_82576318
void supportPinataAvatarLogPlayerEvent(avatar::avatarInst_s* avatar, uint32_t event);                                       // sub_8256FC88
uint32_t meGetCatalystItemCount(const stats::statsCommon_s* stats);                                                         // sub_825726C0
uint32_t supportPinataBifSpecGetNumAnims(const uint8_t* aid);                                                               // sub_82572408
void supportPinataBifSerialiseParts(bif::bifPartInst_s* parts, serialise::serialiseStream_s* stream);                   // sub_82572780
int32_t supportPinataBifMsgRelayGrowthStage_Serialise(serialise::serialiseStream_s* stream, supportPinataBifMsgRelayGrowthStage_s* relay);  // sub_82572318
void supportPinataBifMsgRelayMessageHandler(supportPinataBifMsgRelayGrowthStage_s* relay, avatar::avatarInst_s* inst, obj::objMsg_s* msg);  // sub_825720E0
void supportPinataBifCheckDistFromCamera(avatar::avatarInst_s* avatar);                                                     // sub_825729A8
void supportPinataBifTickResponseToRain(avatar::avatarInst_s* avatar, bif::bifWatermeter_s* watermeter);                   // sub_82572588
int32_t supportPinataAvatarEatData_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarEatData_s* eat);      // sub_82561E50
void supportPinataAvatarEat_meSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food, int32_t mode);  // sub_825614D0
void supportPinataAvatarEatTick(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food);  // sub_82561148
void supportPinataAvatarEatMessageHandler(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food, obj::objMsg_s* msg);  // sub_82561230
void supportPinataAvatarFadeOut(avatar::avatarInst_s* avatar, float time, float fadeTime);                                 // sub_82570268
void supportPinataRewardPlayerForAction(uint32_t action, uint32_t key, cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t a);  // sub_82591160
void supportPinataAvatarNetSyncCalloutExec(avatar::avatarInst_s* avatar, uint32_t callout);                                // sub_82564B58
void supportPinataAvatarSeedGenerateSeeds(avatar::avatarInst_s* avatar, int32_t tag, const ml::mlVec* pos, const ml::mlVec* target, uint32_t count);  // sub_82568178
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);                                                    // sub_8228D0F0
int32_t supportPinataAStarIsZoneOccupied(app::appScene_s* scene, const ml::mlVec* pos, float radius);                       // sub_8255F410
avatar::avatarInst_s* supportPinataFightCreateProjectile(avatar::avatarInst_s* avatar, uint32_t a, avatar::avatarInst_s* target);       // sub_82577638
int32_t supportPinataFlightTargetStartEffect(avatar::avatarInst_s* actor, const ml::mlVec* pos);                           // sub_82578988
void supportPinataScript_meUnlockForTag(int32_t tag);                                                                       // sub_82593CD8
int32_t supportPinataAnimalGetBaseTag(int32_t tag);                                                                         // sub_8255A4E8

// meFindClose (sub_82547110) and its tests meMatchPinataClass (sub_825472B8) and scenePinataSearchIsFree (sub_82546C40)
// are native: game/scene/scene_pinata_foodsource.h.

// g_happy_meter_events_frozen_flag (0x83DC25EC): nonzero while the happy meter's events are frozen. Read inline.
int32_t supportPinataGetHappyMeterEventsFrozen();

// supportPinataTagClassObjType(tagClass): the object type of each tag class (ClassTypes, 0x820D36F0; native in
// support_pinata_tag_names.cpp, as game/support/support_pinata_msg.h declares it).
int32_t supportPinataTagClassObjType(uint32_t tagClass);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAvatarCloseDisplay(cursor, avatar, a) (sub_825ADF50). (As in bif_pending.h.)
void uiGameAvatarCloseDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t a);

}  // namespace detip::native::ui
