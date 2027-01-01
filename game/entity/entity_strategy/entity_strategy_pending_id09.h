#pragma once

// entity strategy, native: what the strategy id files rampage to ruffiansteal (entity_strategy_pinata_animal_id) call
// that is not native yet (one part of the module's pending declarations, gathered into entity_strategy_pending.h when
// the module is done). Each is declared with its stage 1 symbol.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/cursor/cursor.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_tinker.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/player/player.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::cursor {

struct cursorInst_s;        // a player's cursor
struct cursorMain_s;        // the scene's cursors (+2280 of the pinata workspace)

}  // namespace detip::native::cursor

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::player {

struct playerInst_s;
struct profileInst_s;

}  // namespace detip::native::player

namespace detip::native::generator2 {

struct generator2Generator_s;

}  // namespace detip::native::generator2

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::astar {

struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::traps {

struct trapsManagerTrap_s;  // a trap of the traps manager's list (84 bytes on the guest)

}  // namespace detip::native::traps

namespace detip::native::pinatajuice {

struct pinatajuiceInst_s;

}  // namespace detip::native::pinatajuice

namespace detip::native::scene {

struct sceneControlObjInst_s;  // a scene controller (sceneControl_s to some pending headers)
struct sceneSfxWorkspace_s;
struct sceneAStarWorkspace_s;
struct sceneObjHitWorkspace_s;
struct sceneControlWorkspace_s;
struct sceneObjHitWorkspaceMain_s;

}  // namespace detip::native::scene

namespace detip::native::entity {

struct entitySceneControlPinataRuffianLists_s;  // the garden's ruffians
struct entitySceneControlPinataRuffianNode_s;   // a ruffian of the lists

}  // namespace detip::native::entity

namespace detip::native::actor {

struct actorMindInst_s;

}  // namespace detip::native::actor

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

// The avatar's pinata juice (+120), null for none. (As in actor_pending.h.)
pinatajuice::pinatajuiceInst_s* avatarInstGetJuice(const avatarInst_s* obj);

// avatarHit_meInitialiseHits(inst) (avatar.h, native; declared here as avatar.h has it, since avatar.h and other
// modules' pending headers clash for now).
void avatarHit_meInitialiseHits(avatarInst_s* inst);

}  // namespace detip::native::avatar

namespace detip::native::support {

// supportPinataMsg_Send_GetFoodSource(avatar) and supportPinataMsg_Send_IsAvailableForInteraction(avatar). (As in
// scene_pinata_foodsource_pending.h.)
scene::scenePinataFoodSource_s* supportPinataMsg_Send_GetFoodSource(avatar::avatarInst_s* avatar);
int32_t supportPinataMsg_Send_IsAvailableForInteraction(avatar::avatarInst_s* avatar);

// supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, radius, flag) (sub_82552428): the obstructions within
// radius the actor can break through are ignored by its paths.
void supportPinataActorPathIgnoreAddAllCanBreakThrough(avatar::avatarInst_s* actor, float radius, uint32_t flag);

// supportPinataAnimalTryToFight(avatar, other, strategyId) (sub_8255D210): the avatar starts a fight with other.
obj::objInst_s* supportPinataAnimalTryToFight(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, int32_t strategyId);

// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, point, a) (sub_82550720): a turn to face point added to the
// mind's goals.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t a);

// supportPinataAvatarGetGardenRegionAtPosition(avatar) (sub_8256F248): the garden region the avatar stands in.
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar);

}  // namespace detip::native::support

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerActivity() (sub_8258B460): what the local player is doing.
int32_t supportPinataMsg_Send_QueryPlayerActivity();

// supportPinataSceneGetMinigameSlot(actor, base) (sub_825924A8): the actor's minigame slot.
uint32_t supportPinataSceneGetMinigameSlot(avatar::avatarInst_s* actor, uint32_t base);

// supportPinataMsg_Send_AbilityModify(avatar, ability, state) (sub_82588BF8). (As in pinataactor_accessory_pending.h.)
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* avatar, uint32_t ability, uint32_t state);

// supportPinataActorTalkToPlayerIsWaitingToTalk(actor) and supportPinataActorTalkToPlayerIsTalking(actor). (As in
// pinataactor_pending.h.)
int32_t supportPinataActorTalkToPlayerIsWaitingToTalk(avatar::avatarInst_s* actor);
int32_t supportPinataActorTalkToPlayerIsTalking(avatar::avatarInst_s* actor);

}  // namespace detip::native::support

namespace detip::native::cursor {

// cursorMainGetCursor(cursors, key) (sub_822CC598): the cursor of a session key, null for none. (As in
// pinataactor_accessory_pending.h.)
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key);

// A cursor's hold by a reacting animal (+3772), the count of animals holding it (+3832) and its ignore type (+1280).
// Read and written inline.
int32_t* cursorInstGetHeldByAnimal(cursorInst_s* cursor);
uint32_t* cursorInstGetAnimalLockCount(cursorInst_s* cursor);
int32_t cursorInstGetIgnoreType(const cursorInst_s* cursor);

// A cursor's hold by an animal reacting to the watering can (+3768). Read and written inline.
int32_t* cursorInstGetHeldByWateredAnimal(cursorInst_s* cursor);

// cursorInstSetPosAndRot(cursor, pos, rot, a) (sub_822C9F98): the cursor moved to pos.
void cursorInstSetPosAndRot(cursorInst_s* cursor, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t a);

// cursorNetSyncSendCursorLocks(cursor, locked, avatar) (sub_822E2C50): the cursor's lock by the avatar sent to the
// cursor's box.
void cursorNetSyncSendCursorLocks(cursorInst_s* cursor, uint32_t locked, avatar::avatarInst_s* avatar);

}  // namespace detip::native::cursor

namespace detip::native::live {

// liveSessionInstIsUserLocal(session, key) (sub_821C2210). (As in pinatajuice_pending.h.)
uint32_t liveSessionInstIsUserLocal(uint32_t session, uint32_t key);

}  // namespace detip::native::live

namespace detip::native::player {

// playerInstGetFromKey(key) (sub_8223C0F8). (As in avatar_pending.h.)
playerInst_s* playerInstGetFromKey(uint32_t key);

// The player workspace (0x83DBED4C): the local player (+4), the tutorial's player (+24), the tutorial flag (+48) and
// the just for fun flag (+52). (The first three as in diggablesurface_pending.h.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// The current player. (As in pinataactor_body_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// A player's profile at +7792. (As in diggablesurface_pending.h.)
profileInst_s* playerInstGetProfile(const playerInst_s* player);

// playerProfileGetSpadeLevels(profile, player, a, b, c, d) (sub_82532648): the three spade levels of the player.
void playerProfileGetSpadeLevels(profileInst_s* profile, playerInst_s* player, uint32_t* a, uint32_t* b, uint32_t* c, uint32_t d);

// playerToolSetConfiscated(player, tool, time) (sub_82533400) and playerToolSetFlag(player, tool, time) (sub_82533478):
// the player's tool taken, or flagged, for time seconds.
void playerToolSetConfiscated(playerInst_s* player, uint32_t tool, float time);
void playerToolSetFlag(playerInst_s* player, uint32_t tool, float time);

}  // namespace detip::native::player

namespace detip::native::app {

// A scene's pinata workspace (+18944). Read inline. (As in avatar_pending.h.)
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);

// A scene's A* workspace (+0xD4). Read inline. (As in entity_scenecontrol_pinata_hunt_pending.h.)
scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene);

// The scene's controllers (+0xEC; their list nodes 112 bytes into each). Read inline. (As in
// entity_strategy_pending_id05.h.)
scene::sceneControlWorkspace_s* appSceneGetControllers(const appScene_s* scene);

// A scene's object hit workspaces (+0x718). Read inline. (As in avatar_pending.h.)
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::scene {

// The pinata workspace's garden (+2276) and its cursors (+2280). Read inline. (As in avatar_pending.h and
// entity_scenecontrol_pinata_slotmachine_pending.h.)
garden::gardenMain_s* scenePinataGetGardenMain(const scenePinata_s* pinata);
cursor::cursorMain_s* scenePinataGetCursorMain(scenePinata_s* pinata);

// sceneAvatarRemoveInstX(avatar) (sub_8225D888): the avatar removed from its scene. (As in avatar_pending.h.)
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

// sceneObjHitLock(hits) and sceneObjHitTestStaticSphereVol(hitWorkspace, wp, radius, mask) (scene_obj.h, native;
// declared here as scene_obj.h has them, since scene_obj.h's scene_types.h and other pending headers name the scene's
// workspaces apart for now).
sceneObjHitWorkspace_s* sceneObjHitLock(sceneObjHitWorkspaceMain_s* objHitWorkspaceMain);
int32_t sceneObjHitTestStaticSphereVol(sceneObjHitWorkspace_s* hitWorkspace, const ml::mlVec* wp, float radius, uint32_t mask);

// The pinata workspace's generator (+2488). Read inline. (As in avatar_pending.h.)
generator2::generator2Generator_s* scenePinataGetGenerator(const scenePinata_s* pinata);

// A scene's sound workspace (+3504). Read inline. (As in entity_state_pinata_perch_pending.h.)
sceneSfxWorkspace_s* appSceneGetSfxWorkspace(app::appScene_s* scene);

// sceneAStarGetNodeFromPosition(aStarWorkspace, position) and sceneAStarIsPositionRadiusAllClear(aStarWorkspace,
// position, radius, surfaceTable) (scene_astar.h, native; declared here as scene_astar.h has them, since its types header and the other pending headers name the A* workspace apart).
int32_t sceneAStarGetNodeFromPosition(const sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position);
int32_t sceneAStarIsPositionRadiusAllClear(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, float radius, const astar::aStarSurfaceTable_s* surfaceTable);

}  // namespace detip::native::scene

namespace detip::native::garden {

// The garden's Seedos controller (+19224) and doctor controller (+19408), null when it has none. Read inline. (As in
// entity_scenecontrol_pinata_dastardos_pending.h.) The tinker controller (+19416) likewise.
scene::sceneControlObjInst_s* gardenMainGetSeedosController(const gardenMain_s* garden);
scene::sceneControlObjInst_s* gardenMainGetDoctorController(const gardenMain_s* garden);
scene::sceneControlObjInst_s* gardenMainGetTinkerSceneControl(const gardenMain_s* garden);

// The garden's challenges controller (+19400). Read inline. (As in scene_pinata_pending.h.)
Ptr<void>& gardenMainChallenges(gardenMain_s* garden);

// meFindEntryPointAsset(aid, tag) (sub_824DE4F0): the asset id of the entry points of tag. (As in
// entity_scenecontrol_pinata_dastardos_pending.h.)
void meFindEntryPointAsset(uint8_t* aid, int32_t tag);

// gardenWayPointsGetUnusedSpawnPoint(garden, allowed, pos, hub, type, tag, found) (sub_824E94D0): an unused spawn
// point of the allowed numbers, its position at pos, its hub at hub and the handle of its path at found. (As garden.h
// has it.)
int32_t gardenWayPointsGetUnusedSpawnPoint(gardenMain_s* garden, const uint8_t* allowed, ml::mlVec* pos, int32_t* hub, uint32_t type, int32_t tag, Ptr<ds::dsHandleUnit_s>* found);

// gardenWayPointsFinishedWithHub(garden, user) (sub_824E93E0): the way point hub the user held released. (As in
// entity_strategy_pending_id01.h.)
void gardenWayPointsFinishedWithHub(gardenMain_s* garden, uint32_t user);

// The garden's ruffian lists (+19368). Read inline. (As in actor_mind_pending.h.)
entity::entitySceneControlPinataRuffianLists_s* gardenMainGetRuffians(gardenMain_s* garden);

// gardenRegionClipOffset(garden, kind, pos, inset) (sub_824E7DF8): pos pulled inside the garden's region, inset from
// its edge. (As imap_pending.h has it.)
int32_t gardenRegionClipOffset(gardenMain_s* garden, uint32_t kind, ml::mlVec* pos, float inset);

}  // namespace detip::native::garden

namespace detip::native::entity::scenecontrol {

// The tinker scene control's actor (+164), the avatar it works on (+188) and its queued jobs (+184, a half word); the
// doctor scene control's actor (+164), patient (+208) and whether its queue is empty (+168 equal to +172). Read inline.
avatar::avatarInst_s* entitySceneControlPinataTinkerGetActor(scene::sceneControlObjInst_s* tinker);
avatar::avatarInst_s* entitySceneControlPinataTinkerGetTarget(scene::sceneControlObjInst_s* tinker);
uint16_t entitySceneControlPinataTinkerGetQueued(scene::sceneControlObjInst_s* tinker);
avatar::avatarInst_s* entitySceneControlPinataDoctorGetActor(scene::sceneControlObjInst_s* doctor);
avatar::avatarInst_s* entitySceneControlPinataDoctorGetPatient(scene::sceneControlObjInst_s* doctor);
int32_t entitySceneControlPinataDoctorGetQueueIsEmpty(scene::sceneControlObjInst_s* doctor);

struct entitySceneControlPinataChallengesRuntime_s;

// entitySceneControlPinataRuffiansGetRuffianType(actor) (sub_823F7098): the kind of the ruffian's node.
int32_t entitySceneControlPinataRuffiansGetRuffianType(avatar::avatarInst_s* actor);

// entitySceneControlPinataRuffiansDoSomething(strategy) (sub_823F73D8): the ruffians pick what the ruffian does next.
void entitySceneControlPinataRuffiansDoSomething(entity::entityStrategyPinataAnimalInst_s* strategy);

// entitySceneControlPinataRuffiansGetTrampleAvatar(actor, avatar) (sub_823F7298): the avatar goes on the ruffian
// node's trample list for 30 seconds.
void entitySceneControlPinataRuffiansGetTrampleAvatar(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar);

// entitySceneControlPinataChallengesPinataReturnedFromParty(context, pinata) (entity_scenecontrol_pinata_challenges.h,
// native; declared here as it has it, while its types header is being finished).
uint32_t entitySceneControlPinataChallengesPinataReturnedFromParty(entitySceneControlPinataChallengesRuntime_s* context, avatar::avatarInst_s* pinata);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::ui {

// The user interface system (MeUiSystemInst, 0x83DBD4C0): the player index it talks to (+44). Read inline.
uint32_t uiSystemInstGetPlayerIndex();

// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui

namespace detip::native::support {

// supportPinataActorPosWarp(actor, pos) (sub_82558B28): the actor warped to pos. (As in
// entity_mind_pinata_animal_achievegoal_pending.h.)
void supportPinataActorPosWarp(avatar::avatarInst_s* actor, const ml::mlVec* pos);

// supportPinataTagGetShortestName(tag) (sub_825A1B58): the shortest name of tag. (As in bif_pending.h.)
const char* supportPinataTagGetShortestName(int32_t tag);

// supportPinataAvatarHideReturn(avatar, flags) (sub_82564358): the avatar hidden (or shown again with flags -1). (As
// in entity_scenecontrol_pinata_frontend_pending.h.)
void supportPinataAvatarHideReturn(avatar::avatarInst_s* avatar, uint32_t flags);

// supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player) (sub_8258ACE8). (As in entity_scenecontrol_pending.h.)
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in generator2_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataTagClassify(tag) (sub_825A0818): the supportPinataTagClass_e of tag. (As in bif_pending.h.)
int32_t supportPinataTagClassify(int32_t tag);

// supportPinataMsg_Send_SetResident(avatar, resident, a) (sub_82588800). (As in entity_scenecontrol_pending.h.)
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);

// supportPinataActorExplodeReformWaitForEnd(actor) (sub_8254E790): the actor waits until it has put itself back
// together. (As in entity_strategy_pending_id03.h and pinataactor_pending.h.)
void supportPinataActorExplodeReformWaitForEnd(avatar::avatarInst_s* actor);

// supportPinataActorMindGoalAdd_ReformAtPositionX(mind, pos) (sub_825501B8). (As in entity_strategy_pending_id03.h.)
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_ReformAtPositionX(actor::actorMindInst_s* mind, const ml::mlVec* pos);

// meCreateItemsInsideAvatar(avatar, lifeSweet, a, tags, count, f1 minSpeed, f2 maxSpeed) (sub_82570660): count sweets
// made inside the avatar, thrown out between the speeds.
void meCreateItemsInsideAvatar(avatar::avatarInst_s* avatar, uint32_t lifeSweet, uint32_t seedFromGarden, const ds::dsList2_s* tags, uint32_t count);

// supportPinataAvatarCreateGoodSweetsAndLifeSweet(actor) (sub_825702E8): the actor's good sweets and life sweet made.
void supportPinataAvatarCreateGoodSweetsAndLifeSweet(avatar::avatarInst_s* actor);

}  // namespace detip::native::support

namespace detip::native::entity {

struct entityMindPinataAnimalInst_s;

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will) (sub_82396488). (As in
// entity_mind_pinata_animal_achievegoal_pending.h.)
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t will);

// meAdjustSurfaceCosts(mind, willCrossReluctant, willCrossBoundary, willCrossExterior) (sub_823966A0): the mind's A*
// surface costs set for what it will cross. (As in entity_scenecontrol_pinata_dastardos_pending.h.)
struct entityMindPinataAnimalInst_s;
void entityMindPinataAnimal_meAdjustSurfaceCosts(entityMindPinataAnimalInst_s* mind, uint32_t willCrossReluctant, uint32_t willCrossBoundary, uint32_t willCrossExterior);

// g_happy_meter_events_held_flag (0x83DC25F0): nonzero while happy meter events are held back. Read inline.
int32_t entityBodyPinataGetHappyMeterEventsHeld();

}  // namespace detip::native::entity

namespace detip::native::traps {

// The traps manager's list (the dsList2_s at +96 of 0x83D1DFB0, of traps_manager_types.h's trapData_s, whose fields the
// strategy reads and writes inline). (As game/traps_manager/traps_manager.h declares it.)
ds::dsList2_s* trapsManagerGetTraps();

// trapsManagerAnimalWalksIn(trap, animal) (sub_825AB680): the animal walks into the trap; nonzero when it is caught.
uint32_t trapsManagerAnimalWalksIn(avatar::avatarInst_s* trap, avatar::avatarInst_s* animal);

}  // namespace detip::native::traps

namespace detip::native::support {

// supportPinataActorGetStandSpaceForFreeSpace(avatar) (sub_825582E8): the space the avatar needs to stand.
float supportPinataActorGetStandSpaceForFreeSpace(avatar::avatarInst_s* avatar);

// supportPinataMsg_Send_GetTrappedWalkOutPosition(avatar, out) (sub_8258BB50): where a trapped avatar walks out of
// its trap; nonzero when it has one.
uint32_t supportPinataMsg_Send_GetTrappedWalkOutPosition(avatar::avatarInst_s* avatar, ml::mlVec* out);

// supportPinataAvatarCanBreakThroughObstruction(actor, obstruction) (sub_8256F450). (As in
// scene_pinata_foodsource_pending.h.)
uint32_t supportPinataAvatarCanBreakThroughObstruction(avatar::avatarInst_s* actor, avatar::avatarInst_s* obstruction);

// supportPinataActorIsAvailableToFight(actor) (sub_825588D0). (As in scene_pinata_foodsource_pending.h.)
uint32_t supportPinataActorIsAvailableToFight(avatar::avatarInst_s* actor);

// supportPinataTagDoesAnimalLikeBait(tag, bait) (sub_825A2C00): nonzero when the animal tag likes the bait tag.
int32_t supportPinataTagDoesAnimalLikeBait(int32_t animalTag, int32_t baitTag);

// supportSceneIsThisASubGardenScene(scene) (sub_8228D0F0). (As in diggablesurface_pending.h.)
int32_t supportSceneIsThisASubGardenScene(const app::appScene_s* scene);

}  // namespace detip::native::support

namespace detip::native::stats {

struct statsActorCommon_s;

}  // namespace detip::native::stats

// What the RuffianSteal strategy (entity_strategy_pinata_animal_id_ruffiansteal.cpp) calls besides the above.

namespace detip::native::ds {

struct dsTreeNode_s;

}  // namespace detip::native::ds

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::model {

struct modelInst_s;

}  // namespace detip::native::model

namespace detip::native::scene {

// meRecursiveRemove(node, parent) (sub_8225D9A8) and meRemoveInst(avatar) (sub_8225D8D0): an avatar taken out of its
// scene. (Native in scene_obj.h, which cannot be included beside the actor pending headers; as in
// entity_strategy_pending_id06.h.)
void meRecursiveRemove(ds::dsTreeNode_s* node, avatar::avatarInst_s* parent);
void meRemoveInst(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::avatar {

// avatarDeflectAddIgnoreAvatar(inst, other) (sub_821E0938) and avatarRotGetDirectionVector(avatar, dir)
// (sub_821EC048). (Native in avatar.h, which clashes with the actor pending headers; as in
// entity_strategy_pending_id05.h.)
void avatarDeflectAddIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);
void avatarRotGetDirectionVector(const avatarInst_s* avatar, ml::mlVec* dir);

}  // namespace detip::native::avatar

namespace detip::native::app {

// The tick count of the scene's timer (+3128). Read inline. (As in entity_strategy_pending_move.h.)
uint32_t appSceneGetElapsedTicks(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::entity {

struct entityAvatarFxExplodePartsParams_s;  // what an explode parts effect is made from

// entityAvatarFxExplodePartsParamsInit(params, avatar) (sub_8220D388, native in entity_avatar_fx_explodeparts.h, which
// cannot be included beside the actor pending headers yet), the size of its parameters (a native allocation stands for
// the original's stack frame) and the fields the strategy sets, written inline: the model scale (+212), the callout
// (+460), the speed (+464), the spread (+468), the count (+472), the gravity (+476) and the spin (+480). The accessors
// keep the names support_pinata_actor_pending.h gives them.
void entityAvatarFxExplodePartsParamsInit(entityAvatarFxExplodePartsParams_s* params, avatar::avatarInst_s* avatar);
uint32_t entityAvatarFxExplodePartsParamsSize();
float* entityAvatarFxExplodePartsParamsGetScale(entityAvatarFxExplodePartsParams_s* params);
uint32_t* entityAvatarFxExplodePartsParamsGetKind(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpeed(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetUnit(entityAvatarFxExplodePartsParams_s* params);
uint32_t* entityAvatarFxExplodePartsParamsGetWord472(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpin(entityAvatarFxExplodePartsParams_s* params);
float* entityAvatarFxExplodePartsParamsGetSpread(entityAvatarFxExplodePartsParams_s* params);

}  // namespace detip::native::entity

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158): nonzero while this box hosts the session. (Also in other pending
// headers.)
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

// pinatajuiceNetSyncSendProperty(avatar, properties) (sub_82521588). (As in entity_strategy_pending_id10.h.)
void pinatajuiceNetSyncSendProperty(avatar::avatarInst_s* avatar, uint32_t properties);

}  // namespace detip::native::pinatajuice
