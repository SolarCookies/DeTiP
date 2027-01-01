#pragma once

// support, native: what the pinata avatar support files (stage 1 game/support/support_pinata/support_pinata_avatar.cpp
// and its folder, the sweets aside) call that has no native version yet. Declared only, with the guest symbol each stands
// for; they get their definitions when their modules go native. Declarations other pending headers already have are
// repeated here word for word.
//
// Fields the original reads inline from structures that have no native layout yet (the object's game id, a model's
// volumes and locators, a live message's data, the live sessions) are declared as accessors with the offset they stand
// for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers_ida.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"
#include "platform/platform_online_types.h"

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::db {

struct dbLocatorUnit_s;
struct dbLocator_s;
struct dbModel_s;

}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::garden {

struct gardenBudgetWorkspace_s;
using gardenBudget_s = gardenBudgetWorkspace_s;
struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::obj {

struct gameIdComplete_s;

}  // namespace detip::native::obj

namespace detip::native::platform::online {

struct liveMsgAddress_s;
struct liveMsg_s;
struct liveSessionInst_s;
struct liveSessionMember_s;
struct liveSessionUser_s;

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerHistory_s;
struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::scene {

struct scenePartitionCubeWorkspace_s;
struct scenePinataFoodSourceWorkspace_s;
struct sceneRegionWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::scenegraph {

struct scenegraphInst_s;

}  // namespace detip::native::scenegraph

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::app {

// The first pinata avatar of a scene: the list at +1652 links each avatar at its +2400. Null for none. (As in generator2_pending.h.)
avatar::avatarInst_s* appSceneGetFirstPinata(const appScene_s* scene);

// appSceneGetActiveSceneId() (sub_821C9FA0): the active scene's app scene id. (As in entity_scenecontrol_pinata_store_pending.h.)
uint32_t appSceneGetActiveSceneId();

// The scene's partition (+0xA58), its controllers' list (+0xEC, sceneControlWorkspace_s, its sentinel first) and the
// garden of its pinata workspace (+0x4A00, its +0x8E4). Read inline; scene/scene_types.h has them but clashes with
// actor_body_pending.h (sceneAStar_s, scenePathObjectSystem_s) for now. (As in entity_strategy_pending_id08.h.)
scene::scenePartitionCubeWorkspace_s* appSceneGetPartition(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08), avatarRotGetPYR(avatar, rot) (sub_821EBFB0) and avatarRotSetPYR(avatar,
// rot) (sub_821EC198). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::db {

// dbLocatorGetNumUnits (native, game/db/db.h).
uint32_t dbLocatorGetNumUnits(const dbLocator_s* locators);

// dbLocatorGetUnit. (As in avatar_pending.h.)
const dbLocatorUnit_s* dbLocatorGetUnit(const dbLocator_s* locators, uint32_t index);

// dbLocatorUnitGetId. (As in avatar_pending.h.)
uint16_t dbLocatorUnitGetId(const dbLocatorUnit_s* unit);

// dbModelGetLocators. (As in avatar_pending.h.)
const dbLocator_s* dbModelGetLocators(const dbModel_s* model);

}  // namespace detip::native::db

namespace detip::native::entity {

// A field of a pinata avatar class's own part (guest +3776 on) at the offset the original reads it at. Read inline.
void* entityAvatarPinataGetClassField(avatar::avatarInst_s* avatar, uint32_t offset);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameAssetRefGetAidString(label, aidText) (sub_822214B0), gameAssetRefGetAid(label, aid) (sub_822215D8) and
// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440). (As in entity_body_pinata_animal_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

}  // namespace detip::native::game

namespace detip::native::garden {

// The garden's size (+4, an int; above 0 once the garden is made) and the perimeter's fixed half width (+28). Read
// inline. (As in entity_mind_pinata_animal_pending.h.)
int32_t gardenMainGetSize(const gardenMain_s* garden);

// gardenBudgetAccept. (As in entity_strategy_pending_id05.h.)
void gardenBudgetAccept(int32_t tag, uint32_t kind);

// gardenBudgetGetCountLimit. (As in entity_strategy_pending_id08.h.)
uint32_t gardenBudgetGetCountLimit();

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden budget takes one more of tag. (As in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region. (Also in
// scene_pinata_foodsource_pending.h.) (As in entity_body_pinata_pending.h.)
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenRegionGetClosestRegionId(garden, pos) (sub_824E80D0): the garden region nearest pos. (As in entity_body_pinata_pending.h.)
int32_t gardenRegionGetClosestRegionId(gardenMain_s* garden, const ml::mlVec* pos);

// The garden budget's memory of an item and its overhead, its count of gates and of the tag's items. Read inline.
uint32_t gardenBudgetGetItemMemory();
uint32_t gardenBudgetGetItemMemoryOverhead();
uint32_t gardenBudgetGetGateCount();
uint32_t gardenBudgetGetTagCountOf(int32_t tag);

// gardenBudgetGetCountUsed. (As in entity_strategy_pending_id08.h.)
uint32_t gardenBudgetGetCountUsed();

// The garden budget's count of the tags that count towards the tag limit (+27556 of the budget at 0x83A5A8A8). (As in entity_scenecontrol_pinata_slotmachine_pending.h.)
uint32_t gardenBudgetGetLimitedTagCount();

// gardenBudgetGetSizeUsed. (As in entity_strategy_pending_id08.h.)
uint32_t gardenBudgetGetSizeUsed();

// gardenGlobalEffectsIsSyncedEffectActive(garden, type) (sub_824DEFF0): whether a synced global effect of a type runs.
uint32_t gardenGlobalEffectsIsSyncedEffectActive(const gardenMain_s* garden, int32_t type);

// What the garden's budget holds, as the avatar file reads it without a budget argument: the items, the tags with a count of
// their own, the memory used and reserved, and whether a tag's assets are loaded. Read inline.
uint32_t gardenBudgetGetItemCount();
uint32_t gardenBudgetGetItemLimit();
uint32_t gardenBudgetGetMemoryReserved();
uint32_t gardenBudgetGetMemoryUsed();
uint32_t gardenBudgetGetSpecialTagCount(uint32_t slot);
uint32_t gardenBudgetIsTagLoaded(int32_t tag);

// gardenBudgetIsSubGardenOrLangstonShowing. (As in entity_scenecontrol_pinata_store_pending.h.)
int32_t gardenBudgetIsSubGardenOrLangstonShowing();

// gardenBudgetGetFullness. (As in entity_strategy_pending_id08.h.)
float gardenBudgetGetFullness();

// gardenBudgetGetPlayerTag. (As in entity_strategy_pending_id08.h.)
int32_t gardenBudgetGetPlayerTag(uint32_t sceneId);

// gardenBudgetGetUnlimited. (As in entity_strategy_pending_id08.h.)
int32_t gardenBudgetGetUnlimited();

// gardenBudgetRefuse. (As in bif_pending.h.)
int32_t gardenBudgetRefuse(int32_t tag, uint32_t kind, uint32_t reason);

// gardenMainGetTopMostGardenScene. (As in entity_avatar_pinata_bifplant_pending.h.)
app::appScene_s* gardenMainGetTopMostGardenScene();

// The garden's fields the join messages read inline: its scene (+0), time name (+4), hidden items (+2280), owner
// (+19112), time in seconds (the float at +4 of the block whose address is at +19204) and the list of avatars sent to
// joining boxes (the dsList2_s whose address is at +29016, null for none). (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::generator {

// generatorSeedGeneratorGetSeedTag(gardenMain, maxPoints, isWeed) (sub_824E9E90): the tag of a seed species to hand
// out. Native in generator.h; copied from its definition.
int32_t generatorSeedGeneratorGetSeedTag(const garden::gardenMain_s* gardenMain, int32_t maxPoints, int32_t isWeed);

}  // namespace detip::native::generator

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

// glModelGetScenegraphInst. (As in avatar_pending.h.)
scenegraph::scenegraphInst_s* glModelGetScenegraphInst(model::modelInst_s* model);

// The section flags of a model, a word per section (40). Read inline.
uint32_t* glModelGetSectionFlags(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158) and liveSessionInstIsClient(session) (sub_821C21A8). (Also in
// pinatajuice_pending.h.) (As in bif_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

// Native in game/live (game/live/live.h, which this header cannot include beside its own live records).
void* meLiveMsgsInstGetDataBuffer(uint32_t clear);
uint32_t liveSessionInstIsClient(uint32_t sessionKey);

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

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in actor_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::live {

// meLiveMsgsInstReleaseDataBuffer(buffer): a message data buffer let go (native in game/live/live_msgs/live_msgs_inst.cpp;
// the original inlines it).
void meLiveMsgsInstReleaseDataBuffer(void* buffer);

}  // namespace detip::native::live

namespace detip::native::platform::online {

// netPackValue_s, netPackEntry_s and netPackInst_s (stage 1 game/ml/ml_net/ml_net.h): a pack instance is a run of entries
// laid end to end in a bit stream; the support files read the size of the first entry. (As in avatar_pending.h.)
// A session's host address, a member key by index, and meLiveSessionGroupSendToSingleBox(session, a, address, b, msgId,
// channel, c, buffer, bits, d) (sub_822342A0): a message sent to one box of the session.
const liveMsgAddress_s* liveSessionInstGetHostAddress(const liveSessionInst_s* session);
uint8_t liveSessionInstGetMemberKey(const liveSessionInst_s* session, int32_t index);
uint32_t meLiveSessionGroupSendToSingleBox(liveSessionInst_s* session, uint32_t a, const liveMsgAddress_s* address, uint32_t b, uint32_t msgId, uint32_t channel, const void* c, const uint8_t* buffer, uint32_t bits, uint32_t d);

// liveMsgsOutboxSendEx(a, key, b, msgId, properties, data, extra, extraBits, address, c, d, e, f) (sub_82230E28): a
// message sent on the key's session, its fixed data and extraBits of extra. (As in avatar_pending.h.)
uint32_t liveMsgsOutboxSendEx(uint32_t a, uint32_t key, uint32_t b, uint32_t msgId, uint32_t properties, const void* data, const uint8_t* extra, uint32_t extraBits, const liveMsgAddress_s* address, uint32_t c, uint32_t d, uint32_t e, uint32_t f);

// liveSessionGroupGetAddress. (As in entity_avatar_pinata_bifplant_pending.h.)
liveMsgAddress_s* liveSessionGroupGetAddress(liveSessionMember_s* members, uint8_t member);

// The running session's members (the session +460 the member count, +468 their member numbers), and
// liveSessionGroupGetAddress(members, member) (sub_8223A0F0): where a member's box is. Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
int32_t liveSessionInstGetMemberCount(const liveSessionInst_s* session);

// liveSessionInstGetMembers. (As in avatar_pending.h.)
liveSessionMember_s* liveSessionInstGetMembers(liveSessionInst_s* session);

// A session's state at +12 (0 idle), its word at +484 (set on the box that hosts it), its own member at +508 and its
// member table at +176 (68 bytes a member, the member's user at +4). Read inline. (As in avatar_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);

// liveSessionMemberGetUser. (As in avatar_pending.h.)
liveSessionUser_s* liveSessionMemberGetUser(liveSessionMember_s* members, int32_t member);

// A session user's flags at +12 (bit 0 connected) and its in session word of a key (the word (key + 14024) * 4 into
// the user, which liveSessionUserIsInSession reads). Read and written inline. (As in avatar_pending.h.)
uint32_t* liveSessionUserGetFlags(liveSessionUser_s* user);

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own), the
// current group's (101) at +28. Read inline. (As in avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);

// meLiveMsgsInstReleaseDataBuffer. (As in avatar_pending.h.)
using live::meLiveMsgsInstReleaseDataBuffer;

// liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, buffer, a, msgOffset) (sub_822308F0): a received message's
// header and data unpacked. (As in avatar_pending.h.)
uint32_t liveMsgsInstUnpackUsingStaticBufferForEx(const liveMsg_s* msg, void* header, uint8_t* buffer, uint32_t a, uint32_t msgOffset);

}  // namespace detip::native::platform::online

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0): the host's player, null for none. (As in entity_scenecontrol_pinata_dastardos_pending.h.)
playerInst_s* playerMainGetHost();

// playerHistoryAddEventEx. (As in entity_avatar_pinata_bifplant_pending.h.)
void playerHistoryAddEventEx(playerHistory_s* history, uint32_t event, int32_t tag, uint32_t count);

// playerInstGetCurrentPlayer(): the current player (g_playerCurrent). (As in entity_body_pinata_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// playerInstGetHistory. (As in entity_scenecontrol_pinata_store_pending.h.)
playerHistory_s* playerInstGetHistory(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::scene {

// A scene's pinata break table (what an avatar's pieces break into). Read inline.
const uint8_t* scenePinataGetBreakTable(const scenePinata_s* pinata);

// sceneMainGetDiggableSurfaceAvatar. (As in avatar_pending.h.)
avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene);

// The pinata workspace's food sources (+2172). (As in bif_pending.h.)
scenePinataFoodSourceWorkspace_s* scenePinataGetFoodSources(scenePinata_s* pinata);

}  // namespace detip::native::scene

namespace detip::native::support {

// supportAvatarExplodeTick(explode, a) and supportAvatarExplode_Serialise(stream, explode) (stage 1
// support_avatar_explode.cpp, symbols 82288xxx): the core group's avatar explode, ticked and saved.
uint32_t supportAvatarExplodeTick(supportAvatarExplode_s* explode, uint32_t a);
int32_t supportAvatarExplode_Serialise(serialise::serialiseStream_s* stream, supportAvatarExplode_s* explode);

// supportAvatarFxExplodeFrom(avatar, speed, spread, a, b, from, kind) (sub_82289500): the explosion avatar of an avatar;
// native in support_avatar/support_avatar.h, copied from its definition.
avatar::avatarInst_s* supportAvatarFxExplodeFrom(avatar::avatarInst_s* avatar, float speed, float spread, uint32_t a, uint32_t b, const ml::mlVec* from, uint32_t kind);

}  // namespace detip::native::support

namespace detip::native::ui {

// XuiClass_Scene_Pinata__GetCurrentPlayer() (sub_825C59E0; as game/ui/ui_xui/ui_xui.h has it).
player::playerInst_s* XuiClass_Scene_Pinata__GetCurrentPlayer();

}  // namespace detip::native::ui

// support_pinata_avatar hide, netsync, path, place, pos, producepoint and triggervolume (part 4 of wave 2): what those
// files call that has no native version yet.

namespace detip::native::hit {

struct HitResult_s;

}  // namespace detip::native::hit

namespace detip::native::app {

// appSceneGetActiveScene() (sub_821C9F78): the active unit's scene, null without one. (As in asset_pending.h.)
appScene_s* appSceneGetActiveScene();

}  // namespace detip::native::app

namespace detip::native::cursor {

struct cursorInst_s;    // a player's cursor (stage 1 game/cursor)
struct cursorMarker_s;  // a cursor's marker (+224 of a cursor)

// cursorMainGetCursorCarryingAvatar(avatar) (sub_822CC720): the cursor carrying the avatar, null for none.
cursorInst_s* cursorMainGetCursorCarryingAvatar(avatar::avatarInst_s* avatar);

// A cursor's marker (+224). Read inline. (As in entity_scenecontrol_misc_pending.h.)
cursorMarker_s* cursorInstGetMarker(const cursorInst_s* cursor);

// cursorMarkerDrop(marker, a) (sub_822DF000). (As in entity_scenecontrol_misc_pending.h.)
void cursorMarkerDrop(cursorMarker_s* marker, uint32_t release);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// An animal strategy's party time (+0x1480, seconds away at a party). Written inline. (As in
// entity_scenecontrol_pinata_store_pending.h.)
float* entityStrategyPinataAnimalGetPartyTime(actor::actorStrategyInst_s* strategy);

// entityAvatarPinataBudSetInitialActionRestOnFloorEx(inst, a, b, c, scene) (sub_8231D6D8): a bud resting on the floor of
// the scene as a food source (a, b and c are not read). entityAvatarPinataBifTreeInstSetPreferredSurfaces(inst)
// (sub_82315468): the surfaces a bif tree grows on.
void entityAvatarPinataBudSetInitialActionRestOnFloorEx(avatar::avatarInst_s* inst, uint32_t a, uint32_t b, uint32_t c, app::appScene_s* scene);
void entityAvatarPinataBifTreeInstSetPreferredSurfaces(avatar::avatarInst_s* inst);

// entityAvatarPinataBifPlantInstSetPreferredSurfaces(inst) (native in entity_avatar_pinata_bifplant.h, whose types header
// cannot be included beside this one: it defines its own supportPinataAvatarEatData_s). Its definition's signature.
void entityAvatarPinataBifPlantInstSetPreferredSurfaces(avatar::avatarInst_s* inst);

}  // namespace detip::native::entity

namespace detip::native::game {

// What gameIdPatchupAddTask calls once the object of an id exists: (avatar, id, userData). (As in bif_pending.h.)
using gameIdPatchupCallback = void (*)(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);

// gameIdPatchupAddTask(id, slot, callback, userData) (sub_82221B28): a task that fills slot with the object of id once
// it exists, and calls callback. (As in bif_pending.h.)
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData);

// gameIdCompleteMarkForSave(id) (sub_822229A8): an id marked as one a save refers to. (As in bif_pending.h.)
void gameIdCompleteMarkForSave(obj::gameIdComplete_s* id);

}  // namespace detip::native::game

namespace detip::native::garden {

// SpaceCheck2(kind) (sub_824DD508): nonzero when the garden has no room for the kind. (As in bif_pending.h.)
int32_t SpaceCheck2(uint32_t kind);

}  // namespace detip::native::garden

namespace detip::native::ml {

// mlNetPosXZCompressTo(buffer, pos, bit, scene, full) (sub_822489B0) and ...From (sub_82248AA8): a position's x and z
// for the scene; the bits. (As in support_pinata_shop_pending.h.)
uint32_t mlNetPosXZCompressTo(uint8_t* buffer, const mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);
uint32_t mlNetPosXZCompressFrom(const uint8_t* buffer, mlVec* pos, uint32_t bit, const app::appScene_s* scene, int32_t full);

}  // namespace detip::native::ml

namespace detip::native::pinataavatar {

// pinataavatarInstSetMature(avatar, mature) (sub_825654D8): the avatar's maturity set and sent to the session. (As in
// entity_avatar_pending.h.)
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature);

// The pinata avatar's target group (+0x960), a handle of the scene's handle workspace. Read inline.
// (entity_avatar_types_pending.h lays the field out as an int32_t, which cannot hold a handle in 64 bit mode.)
Ptr<ds::dsHandleUnit_s>* pinataavatarInstGetTargetGroup(avatar::avatarInst_s* avatar);

}  // namespace detip::native::pinataavatar

namespace detip::native::pinatabg {

// pinatabgClassHitTestMovingPoint(background, from, to, mask, ignoreMask, result) (sub_82516348): the move tested
// against the background's ground and models, to cut short at the hit; nonzero on a hit. (As in scene_obj_pending.h.)
uint32_t pinatabgClassHitTestMovingPoint(avatar::avatarInst_s* background, const ml::mlVec* from, ml::mlVec* to, uint32_t mask, uint32_t ignoreMask, hit::HitResult_s* result);

}  // namespace detip::native::pinatabg

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588): a juice net sync send, which packs network bits.
// (As in entity_avatar_pinata_bifplant_pending.h.)
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice

namespace detip::native::platform::online {

// netPackInstCompressTo(pack, buffer, data, index, extraOffset) (sub_8224E998) and netPackInstCompressFrom
// (sub_8224EAE0): entry index of the pack written from, or read into, the 4 byte value at data, at the entry's bit
// offset plus extraOffset. (As in avatar_pending.h.)
void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset);
void netPackInstCompressFrom(const netPackInst_s* pack, const uint8_t* buffer, void* data, uint32_t index, uint32_t extraOffset);

// The pinata pack workspace (0x83DBE370, netPackInst_s of 16 bytes each, built by the pinata net code): the pack
// instance at byte `offset` into it, as the original reads it inline. (As in entity_avatar_pending.h.)
netPackInst_s* netPackPinataGetPack(uint32_t offset);

}  // namespace detip::native::platform::online

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in generator2_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

// ---------------------------------------------------------------------------------------------------------------------
// support_pinata_avatar_seed.cpp, support_pinata_avatar_squash.cpp
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::entity {

// entityAvatarPinataSeedSetInitialActionLaunch(seed, launch, kind, velocity) (stage 1 game/entity): a seed launched.
// support_pinata_sweet_pending.h declares it with entityAvatarPinataSeedLaunch_s, the same 36 byte record as
// supportPinataAvatarSeedLaunchData_s under other field names; merged when the seed's class is native.
void entityAvatarPinataSeedSetInitialActionLaunch(avatar::avatarInst_s* seed, const support::supportPinataAvatarSeedLaunchData_s* launch, uint32_t kind, const ml::mlVec* velocity);

}  // namespace detip::native::entity

// ---------------------------------------------------------------------------------------------------------------------
// support_pinata_avatar_sweet/support_pinata_avatar_sweet_netsync.cpp and _tick.cpp
// ---------------------------------------------------------------------------------------------------------------------

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::gl {

// glModelSetColourDisplacementInBaseTargetFormat(model, origin, target, blend) (sub_82226320). (As in avatar_pending.h.)
void glModelSetColourDisplacementInBaseTargetFormat(model::modelInst_s* model, uint32_t origin, uint32_t target, float blend);

}  // namespace detip::native::gl
