#pragma once

// generator2, native: what the native visitor generator calls that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native.
//
// Many are not guest functions but fields the original reads inline from structures with no native layout yet (the
// scene stack, the scenes, the garden, the avatars and what hangs off them, the player workspace).
// They are declared as accessors, with the guest address or offset each stands for; one returning a pointer stands for
// a field the original also writes. They become plain field reads once those structures are native.
//
// A message the original builds in its frame is a local here; its size is its id's in the message table (0x820EA0FC).

#include <cstdint>

#include "game/anim/anim_pending.h"    // asset::assetManCloseData
#include "game/asset/asset.h"
#include "game/generator2/generator2_types.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_msg_types.h"  // support::supportPinataGameEvent_s
#include "game/stats/stats_pending.h"  // support::supportPinataTagClassify, supportPinataAnimalGetBaseTag, supportPinataTagGetShortestName, asset::assetManOpen, asset::statsCommonGetStatsAidFromTag, player::playerInstGetJustForFunFlag
#include "game/table/table_pending.h"  // support::supportPinataTagIsUsable
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (sceneMainWorkspace_s, stage 1 game/app)

}  // namespace detip::native::app

namespace detip::native::entity {

struct entityBodyPinataInst_s;  // an avatar's body (+2416 of a pinata avatar)

}  // namespace detip::native::entity

namespace detip::native::garden {

struct gardenMain_s;        // a garden's main workspace (gardenMainWorkspace_s)
struct gardenEntryPoint_s;  // a point visitors come into the garden from

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveSessionInst_s;  // a live session

}  // namespace detip::native::live

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state

}  // namespace detip::native::pinata

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;  // what a pinata keeps of itself (pinatajuice_types.h)

}  // namespace detip::native::pinatajuice

namespace detip::native::player {

struct playerInst_s;     // a player
struct playerHistory_s;  // what a player has done

}  // namespace detip::native::player

namespace detip::native::app {

// appSceneGetSceneById(id), inlined: the scene of the scene stack's five units (504 bytes each from +0x90 of the
// workspace at 0x83D26F70: +16 the id, +4 the scene) with that id, null when none has it.
appScene_s* appSceneGetSceneById(int32_t id);

// The first pinata avatar of a scene: the list at +1652 links each avatar at its +2400. Null for none.
avatar::avatarInst_s* appSceneGetFirstPinata(const appScene_s* scene);

// The scene's pinata workspace at +18944.
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

// The scene's clock at +3104.
scene::sceneTime_s* appSceneGetTime(appScene_s* scene);

// The regions of a garden scene at +2824.
scene::sceneRegionWorkspace_s* appSceneGetGardenRegions(const appScene_s* scene);

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240.
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::avatar {

// The next pinata avatar of the scene's list after this one (the link at +2400, its next at +2404), null at the end.
avatarInst_s* avatarInstGetNextPinata(const avatarInst_s* avatar);

// The avatar's pinata tag (+132) and state (+136).
int32_t avatarInstGetTag(const avatarInst_s* avatar);
int32_t avatarInstGetState(const avatarInst_s* avatar);

// The avatar's unique id, the half word at +20 (in its game id).
uint16_t avatarInstGetUniqueId(const avatarInst_s* avatar);

// The avatar's scene (+248).
app::appScene_s* avatarInstGetScene(const avatarInst_s* avatar);

// The avatar's pinata juice (+120) and body (+2416). (The juice's is also in requirements_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);
entity::entityBodyPinataInst_s* avatarInstGetBody(const avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::entity {

}  // namespace detip::native::entity

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// The garden's scene (+0).
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's clock state (+19204).
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);

// The garden's half size in world units (+8).
int32_t gardenMainGetHalfSize(const gardenMain_s* garden);

// The garden's played seconds (+19964).
float gardenMainGetPlayedSeconds(const gardenMain_s* garden);

// A species barred by the garden's bouncer board (its word at +1560 + tag * 4), read while the garden has a board
// (+240).
int32_t gardenMainGetSpeciesBarred(const gardenMain_s* garden, int32_t tag);

// The garden's entry points: their count at +196, their 32 byte units at the word at +200 (+0 the point, +4 in use).
int32_t gardenMainGetEntryPointCount(const gardenMain_s* garden);
gardenEntryPoint_s* gardenMainGetEntryPoint(const gardenMain_s* garden, int32_t index);
uint32_t gardenMainGetEntryPointInUse(const gardenMain_s* garden, int32_t index);

// An entry point's facing (+24), walkthrough marker (the half word at +44) and the arrival it gives (+52).
float gardenEntryPointGetFacing(const gardenEntryPoint_s* point);
uint16_t gardenEntryPointGetMarker(const gardenEntryPoint_s* point);
uint32_t gardenEntryPointGetArrival(const gardenEntryPoint_s* point);

// gardenEntryPointGetPeekWalkthroughMarkers(tag, a, b, marker) (sub_824DE3E8): the walkthrough marker of the species'
// peek. Nonzero when it has one.
int32_t gardenEntryPointGetPeekWalkthroughMarkers(int32_t tag, int32_t* peekMarker, int32_t* walkthroughEntryMarker, int32_t* walkthroughExitMarker);

// gardenWayPointsSetHubInUse(garden, hub, user, inUse) (sub_824E9378).
void gardenWayPointsSetHubInUse(gardenMain_s* garden, int32_t hub, uint32_t user, uint32_t inUse);

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270): nonzero when pos lies in the region.
int32_t gardenRegionContainsPosition(const scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);

// gardenBudgetAddTag(tag, tagClass) (sub_824DCCA8) and gardenBudgetRemoveTag(tag, tagClass) (sub_824DCEE8): one more,
// or one less, of the tag counted.
void gardenBudgetAddTag(int32_t tag, int32_t tagClass);
void gardenBudgetRemoveTag(int32_t tag, int32_t tagClass);

// SpaceCheck2(kind) (sub_824DD508): nonzero when the garden has no room for the kind.
int32_t SpaceCheck2(uint32_t kind);

}  // namespace detip::native::garden

namespace detip::native::generator2 {

// The word for a species in the guest table at 0x83D1DD18 (from tag 3): which block of the history's entries is the
// species'.
uint32_t PeekSpeciesIndex(int32_t tag);

// The word at 0x83DC2358 (set by sceneMainPinataConstruct): what a history's entries per species are scaled by.
uint32_t PeekEntryScale();

// meGenerator2GeneratorCheckSightingAwardSet(avatar, tag, hadIt, exists) (sub_824EDCE8): the sighting counted in the
// auto player stats and sent to the other boxes. Not native: it packs a live message into the guest's net buffer.
void meGenerator2GeneratorCheckSightingAwardSet(avatar::avatarInst_s* avatar, int32_t tag, uint32_t hadIt, int32_t exists);

}  // namespace detip::native::generator2

namespace detip::native::libcmt {

// wcsncpy_s(dst, size, src, count) (sub_82ADE758): at most count characters of src into dst of size characters,
// terminated; an errno. (Also in loc_pending.h.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. The generator
// passes null, the current session.
uint32_t liveSessionInstIsClient(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::pinata {

// The clock state's seconds of the day (+4), the last frame's (+8), and the seconds it moved this frame (+12).
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);
float pinataClockStateGetSecondsOfDayBefore(const pinataClockState_s* state);
float pinataClockStateGetSecondsDelta(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::player {

// The player workspace at 0x83DBED4C: the local player (+4), the tutorial player (+24) and the tutorial flag (+48);
// the just for fun flag (+52) is stats_pending.h's playerInstGetJustForFunFlag.
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();

// The player's history (+64).
playerHistory_s* playerInstGetHistory(const playerInst_s* player);

// playerHistoryGetEventCount(history, event, tag) (sub_8252BC00).
uint32_t playerHistoryGetEventCount(const playerHistory_s* history, uint32_t event, int32_t tag);

// playerInstSendMessage(player, msg) (sub_8252C6B8).
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

}  // namespace detip::native::player

namespace detip::native::scene {

struct scenePinataSearchFlags_s;  // what a search asks of an avatar (game/scene/scene_pinata_foodsource_types.h)

// The pinata workspace's garden main (+2276), visitor generator (+2488) and target groups (+2004).
garden::gardenMain_s* scenePinataGetGardenMain(const scenePinata_s* pinata);
generator2::generator2Generator_s* scenePinataGetGenerator(const scenePinata_s* pinata);
scenePinataTargetGroup_s* scenePinataGetTargetGroups(scenePinata_s* pinata);

// The scene clock's time scale (+4) and pause (+28, above 0 while paused).
float sceneTimeGetScale(const sceneTime_s* time);
float sceneTimeGetPause(const sceneTime_s* time);

// sceneTimerCountDown(time, timer) (sub_8226EF18): the timer run down by the scene's step; nonzero when it ran out.
int32_t sceneTimerCountDown(sceneTime_s* time, float* timer);

// scenePinataCount_meCountSceneObjects(sceneId, tag, tagClass, filter, a, b, c, d, then six more on the stack)
// (sub_8253D280): the scene's objects that pass the filter.
int32_t scenePinataCount_meCountSceneObjects(int32_t sceneId, int32_t tag, int32_t tagClass, const scenePinataSearchFlags_s* filter, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h, uint32_t i, uint32_t j);

// scenePinataCountGetNumWithTag(sceneId, tag, filter, b, c, d) (sub_8253D218): the scene's pinatas of the tag.
int32_t scenePinataCountGetNumWithTag(int32_t sceneId, int32_t tag, const scenePinataSearchFlags_s* filter, uint32_t b, uint32_t c, uint32_t d);

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null.
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::support {

// supportPinataTagIsPest(tag) (sub_825A1CA8).
int32_t supportPinataTagIsPest(int32_t tag);

// supportPinataScript_meIsStatSet() (sub_82593B28): whether the story's player has stat 9190.
int32_t supportPinataScript_meIsStatSet();

// supportPinataScriptGetNothingHappens() (sub_825931A0): nonzero while the story says nothing happens.
int32_t supportPinataScriptGetNothingHappens();

// supportPinataScriptStoryPreventsTag(tag, scene) (sub_82593B90).
int32_t supportPinataScriptStoryPreventsTag(int32_t tag, app::appScene_s* scene);

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8).
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player) (sub_8258ACE8).
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);

// supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat) (sub_8258AC58).
void supportPinataMsg_Send_SetClearPlayerStatForPlayer(uint32_t stat);

// supportPinataMsg_Send_GameEvent(event) (sub_8258A558).
uint32_t supportPinataMsg_Send_GameEvent(const supportPinataGameEvent_s* event);

// supportPinataMsg_Send_JournalEntryUnlock(tag) (sub_8258B240).
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);

// supportPinataMsg_Send_SetResident(avatar, resident, a) (sub_82588800).
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);

// supportPinataPermissions_meIsTagClassUnlocked(tag) (sub_8258D650).
int32_t supportPinataPermissions_meIsTagClassUnlocked(int32_t tag);

// supportPinataAnimalSetWildAbilities(avatar) (sub_8255DB38).
void supportPinataAnimalSetWildAbilities(avatar::avatarInst_s* avatar);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0).
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

// supportPinataTimeIsBetweenHours(state, from, to) (sub_825A4870): nonzero when the clock's time of day is from the hour
// from to the hour to, wrapping over midnight.
int32_t supportPinataTimeIsBetweenHours(const pinata::pinataClockState_s* state, float from, float to);

// supportPinataTimeCtrlAlloc(ctrl, time) (sub_825A52B0) and supportPinataTimeCtrlTick(ctrl, time) (sub_825A51D8): the
// time control caught up to, or ticked at, a time of day (a share of the day).
void supportPinataTimeCtrlAlloc(supportPinataTimeCtrl_s* ctrl, float time);
void supportPinataTimeCtrlTick(supportPinataTimeCtrl_s* ctrl, float time);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258).
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui
