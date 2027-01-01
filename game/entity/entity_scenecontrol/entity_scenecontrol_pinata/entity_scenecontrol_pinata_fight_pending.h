#pragma once

// entity scenecontrol pinata fight, native: what the fight and fight audience scene controllers
// (entity_scenecontrol_pinata_fight2.cpp, entity_scenecontrol_pinata_fight2/ and entity_scenecontrol_pinata_fightaudience.cpp)
// call that has no native version yet, on top of entity_scenecontrol_pending.h. Declared only, with the guest symbol each
// stands for; they get their definitions when their modules go native.
//
// Fields of structures with no native layout yet (the stats record's fight fields, the garden's ruffians, the pinata
// workspace's fight tables, a cursor, the running live session) are accessors with the offset or address the original
// reads. Declarations other headers already have are repeated word for word where including that header would clash
// (scene_access.h, scene_obj.h and scene_sfx.h bring in scene types avatar_types.h redefines). The strategy functions
// are declared as entity_strategy's own headers declare them; the strategy's types come from entity_strategy_types.h.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/audio/audio.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/game_event/game_event_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataobj/pinataobj.h"
#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_types.h"

namespace detip::native::actor {

struct actorMindInst_s;  // an actor's mind (game/actor)
struct actorMindGoal_s;  // a mind's goal (game/actor)

}  // namespace detip::native::actor

namespace detip::native::asset {

struct assetDbPackageManagerLoadUnit_s;  // a package load (game/asset)

}  // namespace detip::native::asset

namespace detip::native::astar {

struct aStarInst_s;          // a path search (game/astar)
struct aStarSurfaceTable_s;  // the surfaces a search may cross (game/astar)

}  // namespace detip::native::astar

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::ds {

struct dsList_s;   // a growable array with its header (game/ds)
struct dsList2_s;  // a growable array (game/ds)

}  // namespace detip::native::ds

namespace detip::native::entity {

struct entityBodyPinataInst_s;
struct entityBodyPinataHappyMeter_s;

}  // namespace detip::native::entity

namespace detip::native::live {

struct liveMsg_s;  // a received live message (stage 1 game/live)

}  // namespace detip::native::live

namespace detip::native::scene {

struct sceneControlObjInst_s;       // a scene controller (game/scene)
struct sceneControlObjParams_s;     // what a scene controller is made from (game/scene)
struct sceneLightWorkspace_s;       // the scene's lighting (game/scene)
struct sceneRegionWorkspace_s;      // the scene's regions (game/scene)
struct sceneSfxUnit_s;              // a sound unit (avatar_types.h)

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;  // a stats record (game/stats)

}  // namespace detip::native::stats

namespace detip::native::support {

struct supportPinataFightGlobal_s;

struct supportPinataTagGroup_Unit_s;  // an opened tag group asset (stage 1 game/support)

}  // namespace detip::native::support

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFactoryInst_s;

struct entitySceneControlPinataFight2Inst_s;  // the fight (entity_scenecontrol_pinata_fight2_types.h)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::app {

// The scene's lighting (+0x1E8) and sound units (+0xDB0). (As in scene_access.h, which brings in scene_types.h.) Its A*
// workspace (+0xD4) is actor_body_pending.h's appSceneGetAStar.
scene::sceneLightWorkspace_s* appSceneGetLight(appScene_s* scene);
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar::netsync {

struct avatarNetSyncScene_s;  // a box joining the session (avatar_netsync/avatar_netsync_support.h)

}  // namespace detip::native::avatar::netsync

namespace detip::native::avatar {

// avatarAnimGetMoveDataDeltaTranslationBase(inst, stream, delta) (sub_821DE6D8) and avatarNetSyncGetSceneFromParams(key)
// (sub_824D4E10): native in avatar.h, which clashes with actor_body_pending.h.
int32_t avatarAnimGetMoveDataDeltaTranslationBase(avatarInst_s* inst, uint32_t stream, ml::mlVec* delta);
netsync::avatarNetSyncScene_s* avatarNetSyncGetSceneFromParams(uint32_t key);

}  // namespace detip::native::avatar

namespace detip::native::audio {

// The cue functions are native, on uint32_t sound handles: game/audio/audio.h (included above).

}  // namespace detip::native::audio

namespace detip::native::cursor {

// cursorInstGetPartnerCursor(cursor) (sub_822CBB08): the other cursor of the same player box. (As in
// scene_region_pending.h.)
cursorInst_s* cursorInstGetPartnerCursor(cursorInst_s* cursor);

// The cursor's couch flag (+1280: a box's second cursor, which its partner's camera shows), and the cursor's camera's
// avatar (the camera at +216, its avatar at +0). Read inline. (As in scene_region_pending.h.)
int32_t cursorInstHasPartner(const cursorInst_s* cursor);
avatar::avatarInst_s* cursorInstGetCameraAvatar(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// The animal strategy's functions, as entity_strategy_decl_animal.h, entity_strategy_decl_interrupt.h and
// entity_strategy_decl_move.h declare them: entityStrategyPinataAnimalControllerSet (sub_82436E60),
// entityStrategyPinataAnimalResidentCanBecomeResident (sub_824AFD70), entityStrategyPinataSelectorTryToDo
// (sub_824C0288), entityStrategyPinataSelectorDoSomething (sub_824C01A0), entityStrategyPinataAnimalInterruptHandleSingle
// (sub_824A7790), entityStrategyPinataAnimalInterruptHandleMask (sub_824A7720), entityStrategyPinataAnimalMoveTickX
// (sub_824ABFC8), meMoveToPosition (sub_824AD620) and entityStrategyPinataAnimalLookAtClosestPointOnAvatar
// (sub_824A9430).
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);
int32_t entityStrategyPinataAnimalResidentCanBecomeResident(entityStrategyPinataAnimalInst_s* strategy, int32_t force);
int32_t entityStrategyPinataSelectorTryToDo(entityStrategyPinataAnimalInst_s* strategy, int32_t strategyId, entityStrategyPinataSelector_s* selector);
int32_t entityStrategyPinataSelectorDoSomething(entityStrategyPinataAnimalInst_s* strategy, entityStrategyPinataSelector_s* selector);
int32_t entityStrategyPinataAnimalInterruptHandleSingle(entityStrategyPinataAnimalInst_s* strategy, uint32_t mask);
int32_t entityStrategyPinataAnimalInterruptHandleMask(entityStrategyPinataAnimalInst_s* strategy, const interruptMask_s* mask);
int32_t entityStrategyPinataAnimalMoveTickX(entityStrategyPinataAnimalInst_s* strategy, uint32_t* out);
int32_t meMoveToPosition(entityStrategyPinataAnimalMoveContext_s* context, const ml::mlVec* pos);
void entityStrategyPinataAnimalLookAtClosestPointOnAvatar(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* avatar);

// entityBodyPinataAddHappyMeterEvent(body, meter, event, amount) (sub_82386EC0). (As in pinataactor_body_pending.h.)
void entityBodyPinataAddHappyMeterEvent(entityBodyPinataInst_s* body, entityBodyPinataHappyMeter_s* meter, uint32_t event, int32_t value);

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataAmbientTuneSetEvent(event) (sub_823A3F60): an event for the garden's ambient tune. (Native in
// this module: entity_scenecontrol_pinata_ambienttune.cpp.)
void entitySceneControlPinataAmbientTuneSetEvent(uint32_t event);

// entitySceneControlPinataFactoryGetParams(factory, kind) (sub_823C8B90): fresh parameters of the factory's kind
// (1 a fight, 2 a fight audience), freed by the caller with glMemFree; entitySceneControlPinataFactoryAddNewObject
// (factory, params, kind) (sub_823C8BF0): the controller made from them, or null. (Native in this module:
// entity_scenecontrol_pinata_factory.cpp.)
obj::objParams_s* entitySceneControlPinataFactoryGetParams(entitySceneControlPinataFactoryInst_s* inst, uint32_t id);
obj::objInst_s* entitySceneControlPinataFactoryAddNewObject(entitySceneControlPinataFactoryInst_s* factory, obj::objParams_s* params, uint32_t id);

// entitySceneControlPinataRuffiansDoSomething(strategy) (sub_823F73D8): the ruffians' controller picks what the ruffian
// does. The ruffians' five kinds' active words (+404: tags 391, 392, 390, 393 and 403 in that order), read inline.
// (Both native in this module: entity_scenecontrol_pinata_ruffians.cpp.)
void entitySceneControlPinataRuffiansDoSomething(entityStrategyPinataAnimalInst_s* strategy);
const uint32_t* entitySceneControlPinataRuffiansGetActiveKinds(const scene::sceneControlObjInst_s* ruffians);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::game {

// gameEventSendCharacterFromTable is in entity_scenecontrol_pending.h.

// gameIdFindOwner(id, a, b) (sub_82221FE8): the instance that owns the game id, null for none. (As in
// scene_control_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t requestIfMissing, uint32_t skipDestroyed);

// gameLiveSessionPropertiesRemoveRecord(record, params) (sub_824D26F0): a create put off until its scene exists, let
// go. (As in entity_avatar_pinata_bifplant_pending.h.)
void gameLiveSessionPropertiesRemoveRecord(avatar::netsync::avatarNetSyncScene_s* record, const obj::objNetSyncCreateParams_s* params);

// gameEventSendFight(first, second, start, winner, params) (sub_824CAA88): the fight event of two animals; start 1 with
// the alert's params when it begins, 0 with the winner (1 or 2) when it ends. (As in
// entity_scenecontrol_pinata_hunt_pending.h.)
uint32_t gameEventSendFight(avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint32_t start, uint32_t winner, gameEventFightParams_s* params);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenMainGetGarden() (sub_824E10D8): the garden being played. (As in avatar_pending.h.)
gardenMain_s* gardenMainGetGarden();

// The garden's scene (+0). (As in avatar_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's ruffians controller (+19368), null for none. Read inline.
scene::sceneControlObjInst_s* gardenMainGetRuffians(const gardenMain_s* garden);

}  // namespace detip::native::garden

namespace detip::native::live {

// Whether a session of another box runs here (the running session, +20 of the live sessions at 0x82C4A4D8, is there,
// in play (+12), with members (+492) and not hosted by this box (+484 clear)). Read inline.
bool liveSessionIsOthersRunning();

}  // namespace detip::native::live

namespace detip::native::ml {

// mlRndInstFloat(seed, chance) (sub_82249C98): the seed stepped, nonzero with the chance given. (As in
// actor_mind_goal_pending.h.)
bool mlRndInstFloat(uint32_t* seed, float chance);

}  // namespace detip::native::ml

namespace detip::native::scene {

// A cursor of the ui game block (+0x8E8): slot 0 the one at its +20, slot 1 the one at its +24. (Native in
// scene_pinata_access.cpp; scene_pinata.h brings in scene_types.h.)
cursor::cursorInst_s* scenePinataGetUiGameCursor(const sceneMainPinataWorkspace_s* pinata, uint32_t slot);

// The pinata workspace's controllers (+4, the factory). Read inline. Its fightwatered table and fight settings are
// native in scene_pinata.h.
entity::scenecontrol::entitySceneControlPinataFactoryInst_s* scenePinataGetFactory(const sceneMainPinataWorkspace_s* pinata);  // as garden_pending.h

// sceneAStarGetUnoccupiedCylinderWithinRadiusSource(...) (sub_8225C6E8): native in scene_astar.cpp; scene_astar.h
// names the A* workspace sceneAStar_s as an alias, which actor_body_pending.h forward declares as a struct of its own.
int32_t sceneAStarGetUnoccupiedCylinderWithinRadiusSource(sceneAStarWorkspace_s* aStarWorkspace, const ml::mlVec* position, const ml::mlVec* source, float radiusMin, float radiusMax, float cylinderRadius, const sceneRegion_s* region, const sceneRegion_s* ownRegion, ml::mlVec* out, uint32_t flags, uint32_t tag, float freeSpaceRadius, const astar::aStarSurfaceTable_s* surfaceTable, int32_t preferNearest, int32_t needVisibility);

// sceneObjMsgSendToAllInScene(scene, msg) (sub_822666E8). (As in actor_pending.h.)
void sceneObjMsgSendToAllInScene(app::appScene_s* scene, obj::objMsg_s* msg);

// sceneSfxUnitRelease(sfx, unit) (sub_8226D228), sceneSfxOneShotHash(scene, token, position, direction, volume)
// (sub_8226CA28). (As in avatar_pending.h and pinataactor_accessory_pending.h.)
void sceneSfxUnitRelease(sceneSfx_s* sfx, sceneSfxUnit_s* unit);
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* position, const ml::mlVec* direction, float volume);

}  // namespace detip::native::scene

namespace detip::native::stats {


}  // namespace detip::native::stats

namespace detip::native::support {

// The stage's functions: supportPinataStageAlloc(first, second, a, b, places) (sub_8259E910), supportPinataStageFree
// (stage, exclusion) (sub_8259EA18), supportPinataStageTickBuild(stage) (sub_8259EA80, nonzero once built),
// supportPinataStageDoExclusionZone(stage, a, b, exclusion) (sub_8259EF88), supportPinataStage_Serialise (sub_8259F6A0),
// supportPinataStageReadjustStage(stage) (sub_8259EFF8) and supportPinataStageGenerateGetTicket(stage, owner, out,
// fighter, actor, radius) (sub_8259EE80: a place beside the fighter's side into out, 0 when there is none). (The first
// five as in entity_scenecontrol_pinata_hunt_pending.h.)
supportPinataStage_s* supportPinataStageAlloc(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, uint32_t useActorScale);
void supportPinataStageFree(supportPinataStage_s* stage, uint32_t exclusion);
int32_t supportPinataStageTickBuild(supportPinataStage_s* stage);
void supportPinataStageDoExclusionZone(supportPinataStage_s* stage, uint32_t a, uint32_t b, uint32_t exclusion);
int32_t supportPinataStage_Serialise(serialise::serialiseStream_s* stream, supportPinataStage_s* stage);
void supportPinataStageReadjustStage(supportPinataStage_s* stage);
int32_t supportPinataStageGenerateGetTicket(supportPinataStage_s* stage, float range, ml::mlVec* out, avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar);

// supportPinataAStarBuildPathToActor(aStar, first, second) (sub_8255F040): the path from the first avatar to the second,
// null when there is none. (As in entity_scenecontrol_pinata_hunt_pending.h.)
ds::dsList_s* supportPinataAStarBuildPathToActor(astar::aStarInst_s* aStar, avatar::avatarInst_s* first, avatar::avatarInst_s* second);

// supportPinataAStarIsWpSafeForActorX(actor, pos, a) (sub_8255FC70). (As in entity_scenecontrol_pinata_hunt_pending.h.)
uint32_t supportPinataAStarIsWpSafeForActorX(avatar::avatarInst_s* actor, const ml::mlVec* pos, uint32_t a);

// supportPinataActorStrategyDestinationGetSafeFrontPosition(strategy, pos, a, target, b, distance, c, d) (sub_825569F8)
// and supportPinataActorStrategyDestinationSelectNearPoint(strategy, out, point, radius, size, a, b, c, d)
// (sub_82556550). (As in entity_scenecontrol_pinata_hunt_pending.h.)
uint32_t supportPinataActorStrategyDestinationGetSafeFrontPosition(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, float* distance, avatar::avatarInst_s* target, uint32_t exclusive, int32_t region, float speed, float radius);
uint32_t supportPinataActorStrategyDestinationSelectNearPoint(entity::entityStrategyPinataAnimalInst_s* strategy, ml::mlVec* out, const ml::mlVec* point, uint32_t exclusive, int32_t region, uint32_t enabled, uint32_t source, float speed, float radius);

// supportPinataActorGetStandSpaceForFreeSpace(actor) (sub_825582E8): the space the actor needs to stand.
float supportPinataActorGetStandSpaceForFreeSpace(avatar::avatarInst_s* actor);

// The mind goal adds of the support module: supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, seconds)
// (sub_825507D8), supportPinataActorMindGoalAdd_TurnToFacePointX(mind, point, a) (sub_82550720),
// supportActorMindGoalAdd_ClearGoalsIfExitStatus(mind, status) (sub_82285F30) and
// supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(mind, exitStatus, reluctant, preferred, value, atHead,
// speed) (sub_825508F8: the walk goal, its surface scripts named).
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float seconds);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t a);
actor::actorMindGoal_s* supportActorMindGoalAdd_ClearGoalsIfExitStatus(actor::actorMindInst_s* mind);
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_WalkToDestinationSurfaceAwareX(actor::actorMindInst_s* mind, uint32_t isPlayerDirected, uint32_t atHead, float speed);

// supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8) and supportPinataAnimalScareDirectReaction(actor, scarer, seconds)
// (sub_8255B530).
int32_t supportPinataAnimalGetBaseTag(int32_t tag);
void supportPinataAnimalScareDirectReaction(avatar::avatarInst_s* actor, avatar::avatarInst_s* scarer, float seconds);

// supportPinataAvatarNetSyncCalloutExec(avatar, callout) (sub_82564B58).
void supportPinataAvatarNetSyncCalloutExec(avatar::avatarInst_s* avatar, uint32_t callout);

// The fight helpers: supportPinataFightAbilityPercentage(first, second) (sub_82577E50), supportPinataFightGetFightAbility
// (scene, avatar) (sub_82578288), supportPinataFightGetStandApartDistance(actor) (sub_825784A0) and
// meAmmendFightSkill(avatar, won, fightGlobal) (sub_82578040).
float supportPinataFightAbilityPercentage(avatar::avatarInst_s* first, avatar::avatarInst_s* second);
int32_t supportPinataFightGetFightAbility(app::appScene_s* scene, avatar::avatarInst_s* avatar);
float supportPinataFightGetStandApartDistance(avatar::avatarInst_s* actor);
void meAmmendFightSkill(avatar::avatarInst_s* avatar, uint32_t won, const supportPinataFightGlobal_s* fight);

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). The other pinata messages are native
// (support_pinata_msg.h).
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// supportPinataSceneGetFightController() (sub_825929E0): the fight running in the scene, null for none, and
// supportPinataScriptGetNothingHappens() (sub_825931A0).
scene::sceneControlObjInst_s* supportPinataSceneGetFightController();
int32_t supportPinataScriptGetNothingHappens();

// A tag group unit's group (+12), read inline.
const ds::dsList2_s* supportPinataTagGroupUnitGetGroup(const supportPinataTagGroup_Unit_s* unit);

}  // namespace detip::native::support
