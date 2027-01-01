#pragma once

// entity scenecontrol pinata, native: what the Dastardos, helpers and Seedos controllers call that has no native
// version yet, beyond entity_scenecontrol_pending.h. Declared only, with the guest symbol each stands for; they get
// their definitions when their modules go native.
//
// Fields the original reads inline from structures with no native layout yet (the garden, the entity pinata mind and
// body, a scene's path object, a drawn model, the doctor's controller) are accessors with the offset the original
// uses. Declarations other pending headers already have are repeated word for word. The entity strategy functions are
// the entity strategy module's (being converted alongside); their structures come from its types header.

#include <cstdint>

#include "game/generator2/generator2_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindInst_s;
struct actorMindPinataMemory_s;

}  // namespace detip::native::actor

namespace detip::native::astar {

struct aStarData_s;
struct aStarInst_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::pinata {

struct pinataClockState_s;  // the game clock's state

}  // namespace detip::native::pinata

namespace detip::native::scene {

struct scenePathObject_s;
struct sceneControlObjInst_s;
using sceneControl_s = sceneControlObjInst_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::ui {

struct uiLocTextArgList_s;

}  // namespace detip::native::ui

namespace detip::native::entity {

struct entityStrategyPinataAnimalInst_s;
struct entityStrategyPinataSelector_s;
struct entityStrategyPinataAnimalMoveContext_s;
struct interruptMask_s;

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataDastardosWorkspace_s;  // the garden's Dastardos workspace (this module)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::action {

// actionNetSyncSendAbility(avatar, ability, state) (sub_822AF288): an ability change sent to the other boxes.
void actionNetSyncSendAbility(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);

}  // namespace detip::native::action

namespace detip::native::avatar {

// avatarModelIsSwitchPresent(model, index) (sub_822259D8): native in avatar.h, which clashes with actor_body_pending.h
// in one translation unit.
int32_t avatarModelIsSwitchPresent(model::modelInst_s* model, uint32_t index);

}  // namespace detip::native::avatar

namespace detip::native::app {

// The scene's A* data (+212). (As in imap_pending.h.)
astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::entity {

// entityStrategyPinataSelectorTryToDo(strategy, strategyId, selector) (sub_824C0288): nonzero when the selector took
// the strategy. (The entity strategy module's, being converted alongside.)
int32_t entityStrategyPinataSelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, entityStrategyPinataSelector_s* selector);

// entityStrategyPinataAnimalControllerSet(strategy, controller) (sub_82436E60): the controller driving the animal. The
// scene controllers hand over themselves; the entity strategy module types the field as an avatar.
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);

// entityStrategyPinataAnimalInterruptHandleMask(strategy, mask) (sub_824A7720).
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask);

// meMoveToPosition(context, pos) (sub_824AD620): the animal moved by the context to the position.
int32_t meMoveToPosition(entityStrategyPinataAnimalMoveContext_s* context, const ml::mlVec* pos);

// entityMindPinataAnimal_meAdjustSurfaceCosts(mind, willCrossReluctant, willCrossBoundary, willCrossExterior)
// (sub_823966A0): the animal's A* surface costs. (Native in entity_mind_pinata_animal_inst.h.)
struct entityMindPinataAnimalInst_s;
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameEventSendCharacterFromTableEx(character, line, r5 to r10, then eight stack words) (sub_824CB760): a character's
// line with its options. (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, ui::uiLocTextArgList_s* args, uint32_t g, uint32_t h, uint32_t i, uint32_t j, uint32_t k, uint32_t l, uint32_t m);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played.
gardenMain_s* gardenMainGetGarden();

// The garden's clock state (+19204). (As in generator2_pending.h.)
pinata::pinataClockState_s* gardenMainGetClockState(const gardenMain_s* garden);

// The garden's Seedos controller at +19224 (0x4B18), null when it has none. Read inline. (As in generator_pending.h.)
// Written inline too.
scene::sceneControl_s* gardenMainGetSeedosController(const gardenMain_s* garden);
void gardenMainSetSeedosController(gardenMain_s* garden, scene::sceneControl_s* controller);

// The garden's Dastardos workspace (+19228, 140 bytes in place: the controller, then its runtime).
entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* gardenMainGetDastardosWorkspace(gardenMain_s* garden);

// The garden's helpers controller (+19404) and doctor controller (+19408). Read and written inline.
void gardenMainSetHelpersController(gardenMain_s* garden, scene::sceneControl_s* controller);
scene::sceneControl_s* gardenMainGetDoctorController(const gardenMain_s* garden);

// The garden's count (+19148) above 0 while the sick delays are scaled, and their scale (+19152). Read inline.
int32_t gardenMainGetSickDelayCount(const gardenMain_s* garden);
float gardenMainGetSickDelayScale(const gardenMain_s* garden);

// gardenBudgetSetException(tag, tagClass) (sub_824DC068): the garden budget lifted for the tag's class while it is
// set. (As in marker_pending.h.)
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

// meFindEntryPointAsset(aid, tag) (sub_824DE4F0): the entry point asset of a helper's tag.
void meFindEntryPointAsset(uint8_t* aid, int32_t tag);

// gardenWayPointsGetUnusedSpawnPoint(garden, allowed, pos, hub, a, tag, b) (sub_824E94D0): an unused spawn point of
// the hubs allowed (256 bytes, one per hub), its position and hub; 0 when there is none.
int32_t gardenWayPointsGetUnusedSpawnPoint(gardenMain_s* garden, const uint8_t* allowed, ml::mlVec* pos, int32_t* hub, uint32_t type, int32_t tag, Ptr<ds::dsHandleUnit_s>* found);

// gardenWayPointsSetHubInUse(garden, hub, user, inUse) (sub_824E9378). (As in generator2_pending.h.)
void gardenWayPointsSetHubInUse(gardenMain_s* garden, int32_t hub, uint32_t user, uint32_t inUse);

// gardenRegionGetRegionIdFromPosition(garden, pos) (sub_824E7F70): the garden region id of a position.
int32_t gardenRegionGetRegionIdFromPosition(gardenMain_s* garden, const ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::live {

struct liveSessionInst_s;  // a live session (stage 1 game/live)

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of group 0 at +20, null for none. A session's state at
// +12, its word at +484 (set on the box that hosts it) and its word at +492. Read inline. (The first three as in
// diggablesurface_pending.h.)
liveSessionInst_s* liveSessionsGetGroupZero();
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);
uint32_t liveSessionInstGetWord492(const liveSessionInst_s* session);

}  // namespace detip::native::live

namespace detip::native::ml {

// mlRndInstFloat(seed, chance) (sub_82249C98): the seed stepped, nonzero with the chance given. (As in
// actor_mind_goal_pending.h.)
bool mlRndInstFloat(uint32_t* seed, float chance);

}  // namespace detip::native::ml

namespace detip::native::model {

// A drawn model's switch states (+212, two bits per switch). Written inline.
uint8_t* modelInstGetSwitchStates(modelInst_s* model);

}  // namespace detip::native::model

namespace detip::native::pinata {

// The clock state's seconds of the day (+4). (As in generator2_pending.h.)
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::player {

// playerMainGetHost() (sub_8252ECD0): the host's player, null for none. (As in scene_pinata_foodsource_pending.h.)
playerInst_s* playerMainGetHost();

}  // namespace detip::native::player

namespace detip::native::scene {

// A scene path object's flags (+8), its A* search (+32, whose surfaces at +52 the visibility test takes), its extra
// cost zone's reach (+52) and the path objects it avoids (+124, a dsList2_s of scenePathObjectAvoidUnit_s). Read and
// written inline; scene_region_types.h has the structure but clashes with actor_pending.h in one translation unit.
uint32_t* scenePathObjectGetFlags(scenePathObject_s* pathObject);
astar::aStarInst_s* scenePathObjectGetAStarInstance(const scenePathObject_s* pathObject);
float* scenePathObjectGetExtraCostRadius(scenePathObject_s* pathObject);
ds::dsList2_s* scenePathObjectGetAvoidList(scenePathObject_s* pathObject);

// sceneVisibilityAStarCountObstructions(scene, source, destination, ...) (sub_82270078): native in scene_misc.h, whose
// includes clash with the avatar's in one translation unit.
int32_t sceneVisibilityAStarCountObstructions(app::appScene_s* scene, const ml::mlVec* source, const ml::mlVec* destination, uint32_t unused3, uint32_t unused4, uint32_t unused5, uint32_t unused6, const astar::aStarSurfaceTable_s* surfaceTable);

}  // namespace detip::native::scene

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30): a new pinata, or null. (As in generator2_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::support {

// supportPinataTimeGetJustPassedTime(clock, hour) (sub_825A4818): nonzero on the tick the clock passes the hour. (As
// in entity_scenecontrol_pinata_ruffians_pending.h.)
int32_t supportPinataTimeGetJustPassedTime(const pinata::pinataClockState_s* clock, float hour);

// supportPinataContractGetHelperForContract(contract) (sub_82574A78): the helper tag of a contract's tag.
int32_t supportPinataContractGetHelperForContract(int32_t contract);

// supportPinataTagIsHiredHelp(tag) (sub_825A1CF8), supportPinataTagIsUsable(tag) (sub_825A2168), supportPinataTagClassify(tag)
// (sub_825A0818). (As in other pending headers.) supportPinataTagIsPest is actor_pending.h's.
uint32_t supportPinataTagIsHiredHelp(int32_t tag);
int32_t supportPinataTagIsUsable(int32_t tag);
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataObjIsDecoy(avatar) (sub_8258D258).
uint32_t supportPinataObjIsDecoy(avatar::avatarInst_s* avatar);

// supportPinataActorPosWarp(avatar, pos) (sub_82558B28): the avatar put at the position at once.
void supportPinataActorPosWarp(avatar::avatarInst_s* avatar, const ml::mlVec* pos);

// supportPinataTimeCtrlAlloc(ctrl, time) (sub_825A52B0), supportPinataTimeCtrlTick(ctrl, time) (sub_825A51D8) and
// supportPinataTimeCtrl_Serialise(stream, ctrl) (sub_825A53A8). (As in pinataactor_body_pending.h.)
void supportPinataTimeCtrlAlloc(supportPinataTimeCtrl_s* ctrl, float time);
void supportPinataTimeCtrlTick(supportPinataTimeCtrl_s* ctrl, float time);
int32_t supportPinataTimeCtrl_Serialise(serialise::serialiseStream_s* stream, supportPinataTimeCtrl_s* ctrl);

// The player stat messages: supportPinataMsg_Send_JournalEntryUnlock(tag) (sub_8258B240),
// supportPinataMsg_Send_SetClearPlayerStat(stat, set) (sub_8258ADC8), supportPinataMsg_Send_CheekilySetPlayerStat(stat,
// value) (sub_8258AE40) and supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8).
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);
void supportPinataMsg_Send_CheekilySetPlayerStat(uint32_t stat, uint32_t value);
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// The abilities: supportPinataMsg_Send_AbilityQuery(avatar, ability, a, player) (sub_82588B98) and
// supportPinataMsg_Send_AbilityModify(avatar, ability, state) (sub_82588BF8).
int32_t supportPinataMsg_Send_AbilityQuery(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t a, player::playerInst_s* player);
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);

// supportPinataMsg_Send_BifGetSafeApproachDistance(avatar) (sub_82588108).
float supportPinataMsg_Send_BifGetSafeApproachDistance(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_ActorInteruptDastardos(actor, seconds) (sub_8258BC10): the actor keeps Dastardos off.
uint32_t supportPinataMsg_Send_ActorInteruptDastardos(avatar::avatarInst_s* actor, float seconds);

// supportPinataHelperSetAButtonToTalk(avatar) (sub_8257CBF8). (As in pinataactor_accessory_pending.h.)
void supportPinataHelperSetAButtonToTalk(avatar::avatarInst_s* avatar);

// supportPinataHelperRestrictMovementToGarden(avatar, a) (sub_8257BED8); the original passes a second word (0).
void supportPinataHelperRestrictMovementToGarden(avatar::avatarInst_s* actor);

// The memories of a mind: supportPinataMemoryGetFirstMemory(mind, type) (sub_82586E98),
// supportPinataMemoryGetNextMemory(memory, type) (sub_82586F08) and supportPinataMemoryAddExperienceEx(pinata, hours,
// kind, a, b, needed, kept, replace) (sub_82586D68).
actor::actorMindPinataMemory_s* supportPinataMemoryGetFirstMemory(actor::actorMindInst_s* memories, int32_t kind);
actor::actorMindPinataMemory_s* supportPinataMemoryGetNextMemory(actor::actorMindPinataMemory_s* memory, int32_t kind);
void supportPinataMemoryAddExperienceEx(avatar::avatarInst_s* pinata, float hours, uint32_t kind, avatar::avatarInst_s* a, uint32_t b, uint32_t needed, uint32_t kept, uint32_t replace);

// supportPinataAStarIsNodeBlocked(aStarData, node, from, surfaces, size) (sub_8255FB28): nonzero when the node is no
// place for an animal of the size coming from `from`.
int32_t supportPinataAStarIsNodeBlocked(const astar::aStarData_s* aStarData, int32_t node, int32_t from, const astar::aStarSurfaceTable_s* surfaces, float size);

// supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, point, minRadius, maxRadius, a, b, c, d)
// (sub_82556550): a destination between the radii of the point; nonzero when one was found. The floats go in f1 and
// f2 (their GPR slots r6 and r7 unused), a to c in r8 to r10, d the first stack word.
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, uint32_t enabled, uint32_t source, float speed, float radius);

// The listeners told of an inserted pinata (pinataactor_accessory_pending.h reads them): the totem's (the word at
// 0x83DBDBF4) and the pets' (0x83DBDC08), and the word before the totem's (0x83DBDBF0, which Dastardos' destructor
// clears). Written inline.
inline constexpr uint32_t kInsertListenerSetTotem = 0;
inline constexpr uint32_t kInsertListenerSetPet = 1;
void supportPinataSetInsertListener(uint32_t listener, scene::sceneControl_s* controller);
void supportPinataClearInsertListenerHead();

}  // namespace detip::native::support

namespace detip::native::ui {

// uiGameAlertCheckViewed(alert) (sub_825AD8E0): nonzero once the alert has been seen. (As in bif_pending.h.)
int32_t uiGameAlertCheckViewed(uint32_t alert);

}  // namespace detip::native::ui
