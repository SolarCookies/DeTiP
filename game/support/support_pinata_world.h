#pragma once

// support pinata world, native: the support functions that work on the garden's ground and growth, by the stage 1
// file they mirror (game/support/support_pinata): the pinata code's use of the A* graph (blocked nodes, exclusion
// zones, gates, surface costs, the occupancy, reach and trace files), the trapped fill and the transmutation and linked
// tag actions stage 1 keeps beside it, the targets pinatas walk, perch and fly to, the garden helpers and Dastardos's
// path to a sick animal, and the bif support, its journal plants and its message relay. Each is marked with its guest
// symbol where it is defined.
//
// Natively, supportPinataAStarSerialiseInstall has to run once before a save that points at
// supportPinataAStarFillIsNodeClear is loaded or written: it hands the callback to the serialise module's function
// table (serialise_functionaddress).

#include <cstdint>

#include "game/scene/scene_fwd.h"
#include "game/support/support_pinata_world_types.h"
#include "ml/ml_types.h"

namespace detip::native::actor {

struct actorStrategyInst_s;

}  // namespace detip::native::actor

namespace detip::native::anim {

struct animMixer_s;

}  // namespace detip::native::anim

namespace detip::native::astar {

struct aStarInst_s;

}  // namespace detip::native::astar

namespace detip::native::bif {

struct bifPartInst_s;
struct bifWatermeter_s;

}  // namespace detip::native::bif

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::ds {

struct dsList_s;
struct dsList2_s;
struct dsPageList_s;

}  // namespace detip::native::ds

namespace detip::native::entity {

struct entityStrategyPinataAnimalInst_s;

}  // namespace detip::native::entity

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataDastardosWorkspace_s;  // the garden's Dastardos workspace (game/entity)

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::obj {

struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::scene {

struct scenePinataTargetWorkspace_s;
struct sceneMainPinataWorkspace_s;

}  // namespace detip::native::scene

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::support {

// A field holding a handle of the scene's handle workspace (scene::scenePinataTargetHandle_s).
using supportPinataTargetHandle_s = Ptr<ds::dsHandleUnit_s>;

// What meSendAlert asks of the helper's stats: nonzero with the alert's aid.
using supportPinataHelperAlertCheckFunc = int32_t (*)(const stats::statsCommon_s* stats, uint8_t* aid);

// support_pinata_astar.cpp
uint32_t supportPinataAStarNodeAdjustWp(ml::mlVec* out, const ml::mlVec* wp, uint32_t a, app::appScene_s* scene, float radius);
uint32_t supportPinataAStarIsWpSafeForActorX(avatar::avatarInst_s* actor, const ml::mlVec* wp, uint32_t anywhere);
ds::dsList_s* supportPinataAStarBuildPathToActor(astar::aStarInst_s* inst, avatar::avatarInst_s* actor, avatar::avatarInst_s* target);
uint32_t supportPinataAStarRemoveGatesIfPathable(avatar::avatarInst_s* actor, uint32_t a, float b);
void supportPinataAStarDoExclusionZoneCircle(app::appScene_s* scene, const ml::mlVec* pos, uint32_t a, uint32_t solid, uint32_t nearCost, uint32_t data, float radius);
int32_t supportPinataAStarIsZoneOccupied(app::appScene_s* scene, const ml::mlVec* pos, float radius);
void supportPinataAStarDoExclusionZoneLine(app::appScene_s* scene, astar::aStarNodeList_s* nodes, uint32_t a, uint32_t b, uint32_t c, float cost);
void supportPinataAStarApplySurfaceCostlyTransitions(astar::aStarInst_s* aStar);
void supportPinataAStarAllActorsAffectAStar(app::appScene_s* scene, uint32_t affect);
uint32_t supportPinataAStarIsActorOnAStar(avatar::avatarInst_s* actor);
int32_t supportPinataAStarIsNodeBlocked(const astar::aStarData_s* aStarData, int32_t node, int32_t from, const astar::aStarSurfaceTable_s* surfaces, float size);
int32_t supportPinataAStarIsNodeBlockedIgnoreOccupancy(const astar::aStarData_s* aStarData, int32_t node, int32_t from, const astar::aStarSurfaceTable_s* surfaces, float size);
int32_t supportPinataAStarFillIsNodeClear(int32_t node, int32_t from, uint32_t depth, void* context);
uint32_t supportPinataAStarNodeAdjustWpForActor(ml::mlVec* wp, avatar::avatarInst_s* actor, uint32_t a);
void meAddAllGatesToActorIgnoreList(avatar::avatarInst_s* actor, uint32_t inRangeOnly, float range);
uint32_t supportPinataAStarNodesAreAdjacent(const astar::aStarData_s* aStarData, int32_t node, int32_t other);
int32_t supportPinataAStarNodesGetSharedAdjacentNode(const astar::aStarData_s* aStarData, const ml::mlVec* posA, const ml::mlVec* posB, const astar::aStarSurfaceTable_s* surfaces, uint32_t which, float range);
int32_t supportPinataAStarIsDiagonalNodeBlockedCheckAdjacentNodes(const astar::aStarData_s* aStarData, int32_t node, int32_t other, const astar::aStarSurfaceTable_s* surfaces, float size);
int32_t supportPinataAStarHasPathingFailedLots(avatar::avatarInst_s* actor);
void supportPinataAStarConfigureSurfaceCostAll(astar::aStarInst_s* aStar, float* costs, const void* movement, uint32_t surface, int32_t tag, uint32_t tender, uint32_t blocked, uint32_t costly);
int32_t supportPinataAStarIsNodeBlockedEx(const astar::aStarData_s* aStarData, int32_t node, int32_t from, const astar::aStarSurfaceTable_s* surfaces, float size, uint32_t checkOccupancy);
uint32_t supportPinataAStarConvertSurfaceUnitsToNodes(app::appScene_s* scene, uint32_t units);
void supportPinataAStarSerialiseInstall();  // native only: supportPinataAStarFillIsNodeClear handed to the serialise module

// support_pinata_astar/support_pinata_astar_occupancy.cpp
void meAffectAStarCallback(ds::dsLinkedListNode_s* list, uint32_t affect);

// support_pinata_astar/support_pinata_astar_reach.cpp
uint32_t supportPinataAStarReachCanPathFromActorToPosition(ds::dsList_s** result, avatar::avatarInst_s* actor, const ml::mlVec* from, const ml::mlVec* to, uint32_t recalculate);

// support_pinata_astar/support_pinata_astar_trace.cpp
uint32_t meStep(int32_t* out, int32_t* blocked, ml::mlVec* dir, const astar::aStarData_s* aStarData, const astar::aStarSurfaceTable_s* surfaces, int32_t node, float turn, float unused, float size);
uint32_t supportPinataAStarTraceBlocked(astar::aStarData_s* aStarData, astar::aStarNodeList_s** nodesA, astar::aStarNodeList_s** nodesB, const astar::aStarInst_s* inst, const ml::mlVec* from, const ml::mlVec* to, uint32_t steps, float size);
uint32_t meStepForwards(ml::mlVec* side, int32_t* node, const ml::mlVec* base, int32_t from, const ml::mlVec* dir, const astar::aStarData_s* aStarData, const astar::aStarSurfaceTable_s* surfaces, float turn, float unused, float size);
uint32_t meGetNodeInDirection(int32_t* node, ml::mlVec* pos, const ml::mlVec* base, const ml::mlVec* dir, const astar::aStarData_s* aStarData);

// support_pinata_trapped.cpp
uint32_t supportPinataTrappedCalculateIsTrapped(const astar::aStarData_s* aStarData, const astar::aStarSurfaceTable_s* surfaceTable, uint32_t count, const ml::mlVec* centre, const ml::mlVec* min, const ml::mlVec* max, float radius, Ptr<astar::aStarNodeList_s>* nodeListPtr);

// support_pinata_trapped/support_pinata_trapped_fill.cpp
void supportPinataTrappedFill_meSetIsVisited(supportPinataTrappedFill_s* fill, int32_t node, uint32_t visited);
uint32_t supportPinataTrappedFill_meGetIsVisited(const supportPinataTrappedFill_s* fill, int32_t node);
void supportPinataTrappedFillSeedFill(supportPinataTrappedFill_s* fill, const ml::mlVec* centre, const supportPinataTrappedFillParams_s* params, supportPinataTrappedFillResult_s* result);
uint32_t supportPinataTag_meChangeAvatarToTag(avatar::avatarInst_s* avatar, int32_t tag);
void supportPinataTag_meModifyLinkedTagActions(avatar::avatarInst_s* avatar, cursor::cursorInst_s* cursor, uint32_t check);

// support_pinata_target.cpp
uint32_t supportPinataTargetGetTypeFromVertexPathType(uint32_t type);
uint32_t supportPinataTargetGetVertexPathTypeFromTargetType(uint32_t type);
int32_t supportPinataTargetTypeStartOfPathMustBeInGarden(int32_t type);
int32_t supportPinataTargetTypeStartOfPathMustBeNoneSolid(int32_t type);
void supportPinataTargetRemoveAll(scene::scenePinataTargetWorkspace_s* targets, supportPinataTargetHandle_s* group);
supportPinataTargetHandle_s* supportPinataTargetFindNearest(supportPinataTargetHandle_s* out, ds::dsPageList_s* groups, avatar::avatarInst_s* avatar, int32_t level, float range, const avatar::avatarInst_s* exclude);
ds::dsList2_s* supportPinataTargetGetAllTargetsInGroup(scene::scenePinataTargetWorkspace_s* targets, const supportPinataTargetHandle_s* group, int32_t level, int32_t type);
supportPinataTargetHandle_s* supportPinataTargetFindNearestInGroup(supportPinataTargetHandle_s* out, const supportPinataTargetHandle_s* group, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t level, int32_t type, uint32_t anyAvailability, int32_t state);
supportPinataTargetHandle_s* supportPinataTargetFindNearestInGroupWithPathId(supportPinataTargetHandle_s* out, const supportPinataTargetHandle_s* group, avatar::avatarInst_s* avatar, uint32_t unused, int32_t type, int32_t pathId, uint32_t checkAvailable);
supportPinataTargetHandle_s* supportPinataTargetFindNearestInGroupWithMayaPathId(supportPinataTargetHandle_s* out, const supportPinataTargetHandle_s* group, avatar::avatarInst_s* avatar, uint32_t a, uint32_t b, uint32_t c, uint32_t d, int32_t state);
supportPinataTargetHandle_s* supportPinataTargetFindNearestWithSameId(supportPinataTargetHandle_s* out, const supportPinataTargetHandle_s* group, avatar::avatarInst_s* avatar, const supportPinataTargetHandle_s* same, uint32_t checkAvailable);
uint32_t supportPinataTargetCheckTargetsAreClear(app::appScene_s* scene, const supportPinataTargetHandle_s* group);
supportPinataTargetHandle_s* supportPinataTargetFindTargetInArea(supportPinataTargetHandle_s* out, ds::dsPageList_s* groups, int32_t type, int32_t level, const ml::mlVec* min, const ml::mlVec* max, uint32_t unused, const avatar::avatarInst_s* exclude, uint32_t checkClass);
void supportPinataTargetUpdateGroup(scene::scenePinataTargetWorkspace_s* targets, supportPinataTargetHandle_s* group, uint32_t force);
void supportPinataTargetAddAll(app::appScene_s* scene, avatar::avatarInst_s* avatar, int32_t groupType, supportPinataTargetHandle_s* group);
supportPinataTargetHandle_s* supportPinataTargetFindTargetAtOtherEndOfPathNearestToActor(supportPinataTargetHandle_s* out, avatar::avatarInst_s* from, const supportPinataTargetHandle_s* group, const supportPinataTargetHandle_s* previous, avatar::avatarInst_s* actor, uint32_t a);

// support_pinata_helper.cpp
int32_t& supportPinataHelperGiveMoneyAmount();     // native only: g_supportPinataHelperGiveMoneyAmount, 0x82BA0BAC
uint32_t& supportPinataHelperGiveMoneyPending();   // native only: the word the money dialog reads beside it, 0x83E9A1E8
void supportPinataHelperRestrictMovementToGarden(avatar::avatarInst_s* actor);
void supportPinataHelperTryToGoHome(entity::entityStrategyPinataAnimalInst_s* strategy);
void supportPinataHelperSetWorkplaceAbilities(avatar::avatarInst_s* helper, uint32_t value);
int32_t supportPinataHelperGetQuartersOfWorkDayRemaining(avatar::avatarInst_s* helper);
void supportPinataHelperSendHomeEarly(avatar::avatarInst_s* helper, uint32_t reason);
void supportPinataHelperArriveAtHome(avatar::avatarInst_s* helper);
void supportPinataHelperArriveAtGarden(avatar::avatarInst_s* helper);
uint32_t supportPinataHelperGiveMoneyStart(avatar::avatarInst_s* helper, uint32_t second);
void supportPinataHelperGiveMoneyEnd(void* context, uint32_t result);
void supportPinataHelperSendOutOfWorkAlert(avatar::avatarInst_s* helper, entity::entityStrategyPinataAnimalInst_s* strategy);
void supportPinataHelperSendIsTrappedByGateAlert(avatar::avatarInst_s* helper);
void supportPinataHelperSetAButtonToTalk(avatar::avatarInst_s* inst);
void meSendAlert(avatar::avatarInst_s* helper, supportPinataHelperAlertCheckFunc check);

// support_pinata_helper/support_pinata_helper_dastardos.cpp: Dastardos's path, kept in the garden's Dastardos workspace
// (its runtime from +4: the sick animal, the crossing, the leg's point, the obstruction count and the path modes).
void supportPinataHelperDastardosPathTick(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, entity::entityStrategyPinataAnimalInst_s* strategy);
void supportPinataHelperDastardosSetPathMode(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, int32_t mode);
uint32_t supportPinataHelperDastardosCanCollectSickAnimal(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path);
uint32_t meIsDastardosWithinHittingRangeOfSickAnimal(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, avatar::avatarInst_s* avatar);
void meMoveAlongPath(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, entity::entityStrategyPinataAnimalInst_s* strategy);
void meOnReachedPathDestination(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path);
uint32_t meShouldRecalculatePath(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path);
uint32_t meShouldWalkThroughObstacleImmediately(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, avatar::avatarInst_s* avatar);
uint32_t meGetPathToNodeOnOtherSideOfFirstObstruction(ds::dsList_s** reach, entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, const ml::mlVec* from, const ml::mlVec* to);
uint32_t meGetPathToNodeInFrontOfFirstObstruction(ds::dsList_s** reach, entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, const ml::mlVec* from, int32_t node);
uint32_t meGetNodeAtBestPlaceToCrossObstruction(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, const ml::mlVec* from, const ml::mlVec* to, ml::mlVec* lastClear, int32_t* out);
uint32_t supportPinataHelperDastardosGeneratePathToPoint(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, avatar::avatarInst_s* avatar, const ml::mlVec* destination);
int32_t supportPinataHelperDastardosFindAccessibleNodeWithLeastNumObstructionsX(entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* path, const ml::mlVec* from, const ml::mlVec* to, uint32_t maxObstructions);
uint32_t supportPinataHelperDastardosMakeNodesEitherSideOfObstacleAdjacent(astar::aStarData_s* graph, app::appScene_s* scene, const astar::aStarSurfaceTable_s* surfaces, float footprint, ml::mlVec* posA, ml::mlVec* posB, int32_t* nodeA, int32_t* nodeB);
void supportPinataDastardosGetObstructionNodes(app::appScene_s* scene, const ml::mlVec* from, const ml::mlVec* to, int32_t* first, int32_t* last, int32_t* node, uint32_t unused, const astar::aStarSurfaceTable_s* surfaces, float footprint, uint32_t groundOnly);

// support_pinata_bif.cpp
uint32_t supportPinataBifSpecGetNumAnims(const uint8_t* aid);
uint32_t supportPinataBifGetMeterValue(avatar::avatarInst_s* avatar);
void supportPinataBifTickResponseToRain(avatar::avatarInst_s* avatar, bif::bifWatermeter_s* watermeter);
const void* supportPinataBifGetCatalystItemsInfo(const stats::statsCommon_s* stats);
uint32_t meGetCatalystItemCount(const stats::statsCommon_s* stats);
void supportPinataBifSerialiseParts(bif::bifPartInst_s* part, serialise::serialiseStream_s* stream);
void supportPinataBifExplodeBifAvatar(avatar::avatarInst_s* avatar, float scale);
void supportPinataBifCheckDistFromCamera(avatar::avatarInst_s* bif);
void meSupportPinataBifPartGetListOfNodesRecursive(bif::bifPartInst_s* part, Ptr<ds::dsList_s>* list);
int32_t supportPinataBifIndividualCatalystItem_Serialise(serialise::serialiseStream_s* stream, int32_t* item);

// support_pinata_bif/support_pinata_bif_journal.cpp
void supportPinataBifJournalAddPartDataToJournalData(supportPinataBifJournalData_s* journal, uint32_t stream, uint32_t group, const uint8_t* aid, uint32_t a, uint32_t b);
avatar::avatarInst_s* supportPinataBifJournalCreatePlant(app::appScene_s* scene, int32_t tag, supportPinataBifJournalData_s* journal);
void supportPinataBifJournalStartPlantAnimating(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal, int32_t state, uint32_t catalyst);
void supportPinataBifJournalTickPlantAnimating(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal);
avatar::avatarInst_s* meCreatePlantJournalAvatar(app::appScene_s* scene, int32_t tag, const stats::statsCommon_s* stats, uint32_t a, const ml::mlVec* pos, const ml::mlRot_s* rot);
void supportPinataBifJournal_meStartStream(avatar::avatarInst_s* avatar, uint32_t stream, const supportPinataBifJournalPartAnim_s* anim, uint32_t start, int32_t kind, float speed);
void meKillStreams(avatar::avatarInst_s* avatar);
void meStartAndPauseDefaultAnimations(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal);
void meStartAndPauseCatalystAnimations(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal);
uint32_t meAdvanceDefaultAnimation(anim::animMixer_s* mixer, supportPinataBifJournalData_s* journal);
void meTickDefaultAnimations(avatar::avatarInst_s* avatar, supportPinataBifJournalData_s* journal);
const char* meGetModelAidFormat(int32_t tag, uint32_t journal);

// support_pinata_bif/support_pinata_bif_msgrelay.cpp
void supportPinataBifMsgRelayMessageHandler(supportPinataBifMsgRelayGrowthStage_s* relay, avatar::avatarInst_s* inst, obj::objMsg_s* msg);
void meEchoBifMsgToGrowthStageMembers(supportPinataBifMsgRelayGrowthStage_s* relay, uint32_t (*callback)(bif::bifPartInst_s* member, obj::objMsg_s* msg), obj::objMsg_s* msg);
uint32_t meCheckIfOtherBranchesAreCatchingUpCallback(bif::bifPartInst_s* inst, obj::objMsg_s* msg);
uint32_t meNotifyOwnerToPauseBifPartsCallback(bif::bifPartInst_s* inst, obj::objMsg_s* msg);
uint32_t meGetBifPartLargestProgressCallback(bif::bifPartInst_s* inst, obj::objMsg_s* msg);
int32_t supportPinataBifMsgRelayGrowthStage_Serialise(serialise::serialiseStream_s* stream, supportPinataBifMsgRelayGrowthStage_s* relay);

}  // namespace detip::native::support
