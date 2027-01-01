#pragma once

// requirements, native: what the native requirements code calls that has no native version yet. Declared only, with
// the guest symbol each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads inline from structures that have no native layout yet
// (the avatar, the garden, the player and its workspace). They are declared as accessors, with the
// offset or address the original reads, and are replaced by plain field reads once those structures are native.
// Declarations other pending headers already have are repeated here word for word where they agree with stage 1.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/award/award_types.h"
#include "game/ds/ds_types.h"
#include "game/garden/garden_types.h"
#include "game/ml/ml_rest.h"
#include "game/obj/obj_pending.h"          // obj::objIdIsLocal, libcmt::strncpy_s, gl::glStringCompare, app::appSceneGetActiveScene, live::liveSessionInst_s
#include "game/pinatajuice/pinatajuice.h"  // pinatajuice::pinatajuiceAddMemory
#include "game/requirements/requirements.h"
#include "game/stats/stats_pending.h"      // support::supportPinataTagClassify, supportPinataAnimalGetBaseTag, supportPinataReqName, asset::*, asset::assetDbExists, asset::assetManOpen, libcmt::sprintf_s, player::playerInstGetJustForFunFlag
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_types.h"

namespace detip::native::requirements {

// requirementsManagerSendEvent(event, obj, actor, value) (sub_82535EB8, name proposed): an event this box's object
// remembered, packed into a live message and sent to every member of the session. Not native: it packs guest bits and
// sends live messages.
void requirementsManagerSendEvent(uint32_t event, avatar::avatarInst_s* obj, avatar::avatarInst_s* actor, uint32_t value);

}  // namespace detip::native::requirements

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state

// The clock state's +4: the seconds of the day. Read inline.
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::avatar {

// An object's pinata juice (+120), tag (+132), class (+136, 0 for an animal), scene (+248), requirements manager unit
// (+2772) and whether the avatar of its juice is grown (+2780, its isMature at +144). Read inline. Every
// object starts with its objInst_s, whose id the requirements code reads as it is.
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);
int32_t avatarInstGetTag(const avatarInst_s* obj);
uint32_t avatarInstGetClass(const avatarInst_s* obj);
app::appScene_s* avatarInstGetScene(const avatarInst_s* obj);
requirements::requirementsManagerUnit_s* avatarInstGetRequirementsUnit(const avatarInst_s* obj);
uint32_t avatarInstGetJuiceOwnerIsMature(const avatarInst_s* obj);

}  // namespace detip::native::avatar

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// gardenMainUpdateGardenTagTableCache(garden) (sub_824E1208): the garden's per tag cache of what it has, brought up to
// date.
void gardenMainUpdateGardenTagTableCache(gardenMain_s* garden);

// The garden's clock state (the pointer at +19204), its nine requirements (pointers from +19432), whether its tag cache
// has a tag (the word at +19968 + tag * 4) and its crates on their way (the list pointer at +29016: base, top). Read
// inline.
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);
const requirements::reqAnimal_Structure_s* gardenMainGetRequirement(const gardenMain_s* garden, uint32_t index);
uint32_t gardenMainGetTagCached(const gardenMain_s* garden, int32_t tag);
const ds::dsList2_s* gardenMainGetPendingCrates(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::game {

// gameAssetRefGetAid(name, aid) (sub_822215D8): the assetId_s a label stands for.
int32_t gameAssetRefGetAid(const char* name, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::gl {

// glStringCompareWithExtendedWildcards(string, pattern) (sub_822272B0): 0 when the string matches the pattern.
int32_t glStringCompareWithExtendedWildcards(const char* string, const char* pattern);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strstr(string, part) (sub_82ADEBD8): the guest CRT's own.
char* strstr(char* string, const char* part);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session.
uint32_t liveSessionInstIsClient(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::pinataactor {

// pinataactorAccessoryHasAccessory(actor, tag) (sub_82500378): nonzero when the actor wears the accessory of tag.
int32_t pinataactorAccessoryHasAccessory(avatar::avatarInst_s* actor, int32_t tag);

}  // namespace detip::native::pinataactor

namespace detip::native::player {

struct playerInst_s;  // a player

// The player workspace at 0x83DBED4C: the local player (+4), the tutorial player (+24) and the tutorial flag (+48);
// the just for fun flag (+52) is stats_pending.h's playerInstGetJustForFunFlag.
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();

// The workspace's highest level (+0x1C), score (+0x20) and credits (+0x24), lowest credits (+0x28) and highest play
// time (+0x2C) of all players. Read inline.
uint32_t playerInstGetHighestLevel();
uint32_t playerInstGetHighestScore();
uint32_t playerInstGetHighestCredits();
uint32_t playerInstGetLowestCredits();
float playerInstGetHighestTime();

// A player's credits (+4), points block (+8, its points at +16), level (+20), play time here (+40) and online (+52),
// and its awards (awardId_s from the pointer at +7752 to the one at +7756). Read inline.
uint32_t playerInstGetCredits(const playerInst_s* player);
uint32_t playerInstGetPointsBlock(const playerInst_s* player);
uint32_t playerInstGetPoints(const playerInst_s* player);
uint32_t playerInstGetLevel(const playerInst_s* player);
float playerInstGetLocalPlayTime(const playerInst_s* player);
float playerInstGetOnlinePlayTime(const playerInst_s* player);
const award::awardId_s* playerInstGetAwardsBase(const playerInst_s* player);
const award::awardId_s* playerInstGetAwardsTop(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::scene {

struct scenePinataSearchFlags_s;  // what a search asks of an avatar (game/scene/scene_pinata_foodsource_types.h)

// meMatchPinataTag (sub_82547290) and meFindClose (sub_82547110) are native: game/scene/scene_pinata_foodsource.h.

// scenePinataCount_meCountSceneObjects(sceneId, tag, tagClass, filter, a, b, c, d, then six more on the stack)
// (sub_8253D280).
int32_t scenePinataCount_meCountSceneObjects(int32_t sceneId, int32_t tag, int32_t tagClass, const scenePinataSearchFlags_s* filter, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h, uint32_t i, uint32_t j);

// The tests stage 1 has in scene_main_pinata_construct.cpp, in the test table.
int32_t meGardenSurfaceCoverMultipleTagGroup(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);  // sub_82539828
int32_t meGardenSurfaceCoverSingle(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);            // sub_825397C8
int32_t meGardenValue(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);                         // sub_82539920
int32_t meGardenSurfaceCoverMultiple(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);          // sub_825398C0
int32_t mePlayerHasEvent(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);                      // sub_825399D0
int32_t mePlayerHasStat(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);                       // sub_82539AB8
int32_t meAnimalGeneratorFlagSet(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);              // sub_82539B90
int32_t mePlayerIsClient(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);                      // sub_82539C90
int32_t meCurrentGardenIsOfType(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);               // sub_82539CD0
int32_t meDummy(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);                               // sub_82539D90
int32_t CouchSocialGamePlayTimeReached(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);        // sub_82539550
int32_t SelfIsOfTag(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);                           // sub_82539D40
int32_t LearntTrick(garden::gardenMain_s* self, int32_t result, const requirements::reqAnimal_Structure_s** cursor, int32_t* percent, uint32_t depth, uint32_t section, avatar::avatarInst_s* target, uint32_t mode, const requirements::requirementsTestStack_s& stack);                           // sub_82539DA8

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataTagGroupOpenAssetEx(aid, a) (sub_825A1428): the tag group of an assetId_s with one more reference.
supportPinataTagGroup_Unit_s* supportPinataTagGroupOpenAssetEx(const uint8_t* aid, uint32_t a);

// supportPinataTagGroupIsTagInGroup(tag, group, a) (sub_825A1780) and supportPinataTagGroupIsTagInTagClassGroup(tag,
// classes, a) (sub_825A17E8): nonzero when tag is in the tag list, or in one of the classes.
int32_t supportPinataTagGroupIsTagInGroup(int32_t tag, const ds::dsList2_s* group, uint32_t a);
int32_t supportPinataTagGroupIsTagInTagClassGroup(int32_t tag, const ds::dsList2_s* classes);

// supportPinataObjGetResidency(avatar) (sub_8258D168) and supportPinataObjGetMaturity(avatar) (sub_8258D1C0).
int32_t supportPinataObjGetResidency(avatar::avatarInst_s* avatar);
uint32_t supportPinataObjGetMaturity(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_GetLogicalSize(avatar) (sub_8258A330) and supportPinataAnimalGetVariantType(avatar)
// (sub_8255CEC0).
uint32_t supportPinataMsg_Send_GetLogicalSize(avatar::avatarInst_s* avatar);
uint32_t supportPinataAnimalGetVariantType(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player) (sub_8258ACE8).
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);

// supportPinataMsg_Send_CheekilySetAutoPlayerStat(stat, tag, value) (sub_8258AFC8).
void supportPinataMsg_Send_CheekilySetAutoPlayerStat(uint32_t stat, int32_t tag, uint32_t value);

// supportPinataTagIsUsable(tag) (sub_825A2168): nonzero when the pinata of tag is in the game.
int32_t supportPinataTagIsUsable(int32_t tag);

// supportPinataTimeIsBetweenHours(state, from, to) (sub_825A4870): nonzero when the clock's time of day is from the hour
// from to the hour to.
int32_t supportPinataTimeIsBetweenHours(const pinata::pinataClockState_s* state, float from, float to);

}  // namespace detip::native::support
