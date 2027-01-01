#pragma once

// scene, native: what the pinata food source and search area of the scene module (scene_pinata_foodsource.cpp,
// scene_pinata_foodsource/, scene_pinata_search.cpp, scene_pinata_search/) calls that has no native version yet.
// Declared only, with the guest symbol each stands for; they get their definitions when their modules go native.
// Declarations other pending headers already have are repeated here word for word.
//
// A few are not guest functions but fields the original reads inline in structures that have no native layout yet
// (avatars, actor bodies, the garden, the player, the live sessions, the net packs). They are declared as accessors,
// with the guest address or offset the original uses.

#include <cstdint>

#include "game/scene/scene_fwd.h"
#include "game/scene/scene_partition_types.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_region_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::anim {

struct animPose_s;  // a model's pose (game/anim)

}  // namespace detip::native::anim

namespace detip::native::db {

struct dbLocatorUnit_s;  // one locator of a model (game/db)

}  // namespace detip::native::db

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // a background's diggable ground

}  // namespace detip::native::diggablesurface

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an actor's body (stage 1 game/entity)

}  // namespace detip::native::entity

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

}  // namespace detip::native::live

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // a pinata's juice (game/pinatajuice)

}  // namespace detip::native::pinatajuice

namespace detip::native::platform::online {

struct netPackInst_s;  // a net pack instance (stage 1 game/ml/ml_net)

}  // namespace detip::native::platform::online

namespace detip::native::player {

struct playerInst_s;            // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::requirements {

struct reqAnimal_Structure_s;  // a requirement's first entry (game/requirements)

}  // namespace detip::native::requirements

namespace detip::native::stats {

struct statsCommon_s;  // a stats asset's data (game/stats)

}  // namespace detip::native::stats

namespace detip::native::scene {

// scene, another area (scene_pathobject): not yet declared there.

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's first background (pinatabgInst_s): its node at +1644 is 2400 into it; null when there is none. (Also in
// diggablesurface_pending.h and fx_pending.h.)
avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene);

// The scene of the scene workspace's really active unit (+0xC64 of g_appSceneWorkspace, 0x83D26F70, the word at
// 0x83D27BD4 and its +4), the drawn one; null without one. Read inline. (Also in award_pending.h.)
appScene_s* appSceneGetReallyActiveScene();

}  // namespace detip::native::app

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08). (Also in other pending headers.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// avatarModelLocatorGetFirst(avatar, id) (sub_821E7BC0): the avatar's first locator with the id, null for none. (Also
// in actor_body_pending.h.)
const db::dbLocatorUnit_s* avatarModelLocatorGetFirst(avatarInst_s* avatar, uint32_t id);

// avatarDrawIsInDrawListAndNotHidden(inst) (sub_821E0DE8): whether the avatar is drawn. (Also in avatar.h, being converted.)
int32_t avatarDrawIsInDrawListAndNotHidden(avatarInst_s* inst);

// avatarInst_s fields read inline: its juice (+120), tag (+132), class (+136, 0 for an animal), maturity (+144), scene
// (+248), model (+596), matrix (+656), object class (the objInst_s defId), body (+2416) and its resident flag (the byte
// at +1120 of the body, null without one). (All also in other pending headers.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);
int32_t avatarInstGetTag(const avatarInst_s* avatar);
uint32_t avatarInstGetClass(const avatarInst_s* obj);
uint32_t avatarInstGetIsMature(const avatarInst_s* avatar);
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);
model::modelInst_s* avatarInstGetModel(const avatarInst_s* avatar);
const ml::mlMtx44* avatarInstGetMtx(const avatarInst_s* avatar);
int32_t avatarInstGetDefId(const avatarInst_s* avatar);
entity::entityBodyPinataInst_s* avatarInstGetBody(const avatarInst_s* avatar);
const uint8_t* avatarInstGetResidentFlag(const avatarInst_s* avatar);

// A pinatabg's diggable ground (+3712 of the background avatar). Read inline. (Also in bif_pending.h and fx_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (Also in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::db {

// dbLocatorGetPosition(unit, mtx, pose, position) (sub_821FB040): a locator placed on a posed model. (Also in
// avatar_pending.h.)
void dbLocatorGetPosition(const dbLocatorUnit_s* unit, const ml::mlMtx44* mtx, const anim::animPose_s* pose, ml::mlVec* position);

}  // namespace detip::native::db

namespace detip::native::entity {

// entityBodyPinataHappyMeterGetValue(body) (sub_82387248): the pinata's candiosity level.
int32_t entityBodyPinataHappyMeterGetValue(entityBodyPinataInst_s* body);

}  // namespace detip::native::entity

namespace detip::native::garden {

// The garden's scene (+0). Read inline. (Also in scene_pinata_pending.h and others.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region. regions is
// the garden scene's region workspace (+2824 of the scene).
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenRegionContainsPositionMutuallyExclusive(garden, region, pos) (sub_824E7EF0): nonzero when pos lies in the
// region and in none of the regions inside it.
int32_t gardenRegionContainsPositionMutuallyExclusive(gardenMain_s* garden, uint32_t region, const ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0): the host's player, null for none.
playerInst_s* playerMainGetHost();


}  // namespace detip::native::player

namespace detip::native::live {

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of group 0 at +20, null for none. (Also in
// diggablesurface_pending.h.)
liveSessionInst_s* liveSessionsGetGroupZero();

// A session's state at +12 and its word at +484, set on the box that hosts it. (Also in diggablesurface_pending.h.)
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (Also in
// bif_pending.h and others.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::platform::online {

// The one flag pack of the pinata net packs (0x83DBE370 + 80). Read inline. (Also in avatar_pending.h.)
netPackInst_s* netPackGetFlagPack();

// The bits of a pack's entry (netPackEntry_s.sizeInBits, +4 of the entry; the original reads its first entry through
// the word at 0x83DBE370 + 84). Read inline.
uint32_t netPackInstGetEntryBits(const netPackInst_s* pack, uint32_t index);

// netPackInstCompressTo(pack, buffer, data, index, extraOffset) (sub_8224E998): entry index of the pack written from
// the 4 byte value at data, at the entry's bit offset plus extraOffset. (Also in avatar_pending.h.)
void netPackInstCompressTo(const netPackInst_s* pack, uint8_t* buffer, const void* data, uint32_t index, uint32_t extraOffset);

}  // namespace detip::native::platform::online

namespace detip::native::support {

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of tag, 46 for none. (Also in
// bif_pending.h and stats_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataTagIsPest(tag) (sub_825A1CA8). (Also in actor_pending.h.)
int32_t supportPinataTagIsPest(int32_t tag);

// supportPinataTag_meGetLinkedTagOfTag(tag) (sub_825A5718): the tag a tag is linked to, 1 for none.
int32_t supportPinataTag_meGetLinkedTagOfTag(int32_t tag);

// supportPinataTagGroup_meIsSearchedClass(tagClass) (sub_825A1A90): whether a ruffian searches the class.
int32_t supportPinataTagGroup_meIsSearchedClass(uint32_t tagClass);

// supportPinataObjIsDecoy(avatar) (sub_8258D258). (Also in actor_mind_pending.h.)
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);

// supportPinataObjGetResidency(avatar) (sub_8258D168) and supportPinataObjGetMaturity(avatar) (sub_8258D1C0). (Also
// in requirements_pending.h.)
int32_t supportPinataObjGetResidency(avatar::avatarInst_s* avatar);
uint32_t supportPinataObjGetMaturity(avatar::avatarInst_s* avatar);

// supportPinataAvatarEatNetSyncSendEat(avatar, target) (sub_82560E20): the eat sent over the network.
void supportPinataAvatarEatNetSyncSendEat(avatar::avatarInst_s* avatar, avatar::avatarInst_s* target);

// supportPinataAvatarGetInteractPosAndRadius(avatar, pos, radius, a) (sub_8256FCF8). (Also in pinatajuice_pending.h.)
int32_t supportPinataAvatarGetInteractPosAndRadius(avatar::avatarInst_s* avatar, ml::mlVec* pos, float* radius, uint32_t a);

// supportPinataAvatarIsObstruction(avatar) (sub_8256F2D8) and supportPinataAvatarCanBreakThroughObstruction(actor,
// obstruction) (sub_8256F450).
uint32_t supportPinataAvatarIsObstruction(avatar::avatarInst_s* avatar);
uint32_t supportPinataAvatarCanBreakThroughObstruction(avatar::avatarInst_s* actor, avatar::avatarInst_s* obstruction);

// supportPinataActorIsAvailableToFight(actor) (sub_825588D0).
uint32_t supportPinataActorIsAvailableToFight(avatar::avatarInst_s* actor);

// supportPinataFightGetFightAbility(scene, avatar) (sub_82578288) and supportPinataFightGetBreakAtemptsForObject
// (attempts, attacker, object) (sub_82578560): whether the attacker can break the object, the hits it takes written to
// attempts when given. (As in support_pinata_garden.h.)
int32_t supportPinataFightGetFightAbility(app::appScene_s* scene, avatar::avatarInst_s* avatar);
uint32_t supportPinataFightGetBreakAtemptsForObject(uint32_t* attempts, avatar::avatarInst_s* attacker, avatar::avatarInst_s* object);

// The messages asked of an avatar: supportPinataMsg_Send_AbilityQuery(avatar, ability, a, player) (sub_82588B98),
// _CalculateValue(avatar, a, b) (sub_8258A1C0), _GetLogicalSize(avatar) (sub_8258A330), _GetAge(avatar)
// (sub_825884D0), _GetParentAttachedTo(avatar, a) (sub_825876F0), _GetFoodSource(avatar) (sub_82588748),
// _SetProduceWillFallNext(parent, produce) (sub_825881C8), _IsAvailableForInteraction(avatar) (sub_8258AB30) and
// _IsActorFighting(avatar) (sub_8258BE70). (_CalculateValue and _GetLogicalSize also in pinatajuice_pending.h.)
int32_t supportPinataMsg_Send_AbilityQuery(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t a, player::playerInst_s* player);
int32_t supportPinataMsg_Send_CalculateValue(avatar::avatarInst_s* avatar, uint32_t a, uint32_t b);
uint32_t supportPinataMsg_Send_GetLogicalSize(avatar::avatarInst_s* avatar);
float supportPinataMsg_Send_GetAge(avatar::avatarInst_s* avatar);
avatar::avatarInst_s* supportPinataMsg_Send_GetParentAttachedTo(avatar::avatarInst_s* avatar, uint32_t a);
scene::scenePinataFoodSource_s* supportPinataMsg_Send_GetFoodSource(avatar::avatarInst_s* avatar);
uint32_t supportPinataMsg_Send_SetProduceWillFallNext(avatar::avatarInst_s* parent, scene::scenePinataFoodSource_s* produce);
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* avatar);
int32_t supportPinataMsg_Send_IsActorFighting(avatar::avatarInst_s* avatar);

// meCanAvatarGoInCrate(avatar, a, player) (sub_82575258).
int32_t meCanAvatarGoInCrate(avatar::avatarInst_s* avatar, uint32_t a, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::pinataactor {

// pinataactorStatsGetFightAbility(actor, fightAbility) (sub_82511440): the actor's fight ability, a byte.
void pinataactorStatsGetFightAbility(avatar::avatarInst_s* actor, uint8_t* fightAbility);

// pinataactorAccessoryHasAccessory(actor, tag) (sub_82500378): nonzero when the actor wears the accessory of tag.
// (Also in requirements_pending.h.)
int32_t pinataactorAccessoryHasAccessory(avatar::avatarInst_s* actor, int32_t tag);

}  // namespace detip::native::pinataactor

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said;
// returns the alert's handle. (Also in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game
