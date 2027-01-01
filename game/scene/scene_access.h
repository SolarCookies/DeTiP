#pragma once

// scene, native: the scene's fields the other native modules read inline, as the functions their pending headers
// declare (native only and unmarked: the original reads each field in place, so there is no guest function). Each
// comment gives the retail offset the original reads. The control area's four (the clock, the controllers, the
// markers and the effect lists) are in scene_control.h.
//
// Reads that pass through a module that is not native yet stay pending in the callers' headers: the first background,
// pinata and actor avatars (avatar list nodes), the garden's clock state and regions, the animation perch table and
// the scene stack's units and ids (game/app).

#include <cstdint>

#include "game/scene/scene_types.h"

namespace detip::native::cursor {

struct cursorInst_s;
struct cursorMain_s;

}  // namespace detip::native::cursor

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFactoryInst_s;

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::app {

// The pinata game's workspace (+0x4A00), and through it the garden (its +0x8E4), the passability map (+0x838), the
// food sources' page list the passability map calls the placed objects (+0x880), and the tick counter of the scene it
// names (+0x1C, that scene's +0xC38).
scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene);
garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene);
scene::scenePinataIMap_s* appSceneGetPinataIMap(const appScene_s* scene);
ds::dsPageList_s* appSceneGetPlacedObjects(appScene_s* scene);
uint32_t appSceneGetPinataSceneTick(const appScene_s* scene);

// The workspaces embedded in the scene.
scene::sceneAStar_s* appSceneGetAStar(appScene_s* scene);                              // +0xD4
astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene);                     // +0xD4, its graph
astar::aStarNodeInst_s* appSceneGetAStarNodeInstances(const appScene_s* scene);        // +0xD8, its node states
scene::sceneLookAtWorkspace_s* appSceneGetLookAts(appScene_s* scene);                  // +0x1B4
scene::sceneLightWorkspace_s* appSceneGetLight(appScene_s* scene);                     // +0x1E8
scene::sceneMultiplayerWorkspace_s* appSceneGetMultiplayer(appScene_s* scene);         // +0x590
scene::sceneObjWorkspace_s* appSceneGetObj(appScene_s* scene);                         // +0x620
scene::sceneObjDeflectWorkspace_s* appSceneGetObjDeflect(appScene_s* scene);           // +0x690
scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene);              // +0x718
scene::scenePartitionCube_s* appSceneGetPartitionCube(appScene_s* scene);              // +0xA58
scene::scenePartitionCubeWorkspace_s* appSceneGetPartitionCubeWorkspace(appScene_s* scene);  // +0xA58
scene::scenePathObjectSystem_s* appSceneGetPathObjects(appScene_s* scene);             // +0xAD4
scene::sceneRegions_s* appSceneGetRegions(appScene_s* scene);                          // +0xB08
scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene);          // +0xB08
fx::fxNextGenSceneWorkspace_s* appSceneGetFxNextGen(appScene_s* scene);                // +0xC00
ds::dsPageList_s* appSceneGetSkeletonManager(appScene_s* scene);                       // +0xD7C, the skeleton pool
cutscene::cutsceneMainWorkspace_s* appSceneGetCutscenes(appScene_s* scene);             // +0xC48, the cutscene stack
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);                                  // +0xDB0
ds::dsHandleWorkspace_s* appSceneGetHandles(appScene_s* scene);                        // +0xEC8
weather::weatherObject_s* appSceneGetWeather(appScene_s* scene);                       // +0x42DC

// Single fields.
const char* appSceneGetName(const appScene_s* scene);                                  // +0x000 sceneName
uint32_t appSceneGetType(const appScene_s* scene);                                     // +0x084 mode
uint32_t appSceneGetPoseIndex(const appScene_s* scene);                                // +0x0C4
pad::padInfo_s* appSceneGetNullPad(const appScene_s* scene);                           // +0x0C8 fixedPad
int32_t appSceneGetStrategyLock(const appScene_s* scene, uint32_t which);              // +0x0CC actionDisabled[which]
uint8_t appSceneGetHasBounds(const appScene_s* scene);                                 // +0x118 extent.bgBound.isValid
uint8_t appSceneGetHasWater(const appScene_s* scene);                                  // +0x119 extent.bgBound.hitsValid
const ml::mlVec* appSceneGetBoundsMin(const appScene_s* scene);                        // +0x11C extent.bgBound.min
const ml::mlVec* appSceneGetBoundsMax(const appScene_s* scene);                        // +0x128 extent.bgBound.max
float appSceneGetWaterHeight(const appScene_s* scene);                                 // +0x198 extent.bgBound.hitsMin.y
uint32_t appSceneGetEffectFlags(const appScene_s* scene);                              // +0x1B0 flags
float* appSceneGetFogColour(appScene_s* scene);                                        // +0x234 light.fog: opacity, then the colour
float appSceneGetTickSecs(const appScene_s* scene);                                    // +0xC24 timer.scale
float appSceneGetLightSecs(const appScene_s* scene);                                   // +0xC2C timer.elapsedSecs
uint32_t appSceneGetTick(const appScene_s* scene);                                     // +0xC38 timer.elapsedTicks
float appSceneGetPauseSecs(const appScene_s* scene);                                   // +0xC3C timer.pauseTimer

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarAnimManagerWorkspace_s;  // the avatar module's view of scenePinataRenderJobs_s (avatar_types.h)

}  // namespace detip::native::avatar

namespace detip::native::scene {

// The sentinel of view `view`'s draw list (the obj workspace's cameraListSentinel[view], +1592, 8 bytes a view).
ds::dsLinkedListNode_s* sceneGetDrawListSentinel(app::appScene_s* scene, uint32_t view);

// The pinata workspace's animation manager (renderJobs, +0x9BC), as the avatars point at it (the avatar module lays the
// same 24 bytes out as avatarAnimManagerWorkspace_s), and its load balance key counter (flags[6], +14).
avatar::avatarAnimManagerWorkspace_s* scenePinataGetAnimManager(scenePinata_s* pinata);
uint8_t* scenePinataGetLoadBalanceKey(scenePinata_s* pinata);

// The tick counters (the workspace's flags from +8: the mate check's at +3, the tick slot's at +11, the walk's load
// balance at +8) and the counter the bodies take their scene ids from (flags[9], +17).
uint8_t* scenePinataGetTickCounters(scenePinata_s* pinata);
uint8_t* scenePinataGetBodyIdCounter(scenePinata_s* pinata);

// The scene's diggable surface avatar: the first avatar of its background list (the obj workspace's
// backgroundListSentinel, whose next word, +1644, points 2400 bytes into the background), null for none.
avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene);
void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits);
void meRecursiveRemove(avatar::avatarInst_s* child, avatar::avatarInst_s* parent);
sceneObjWorkspace_s* sceneMainGetTickTree(app::appScene_s* scene);
ds::dsLinkedListNode_s* sceneMainGetAvatarNodes(const app::appScene_s* scene);
ds::dsLinkedListNode_s* sceneMainGetObjNodes(const app::appScene_s* scene);
obj::objInst_s* sceneObjFromNode(ds::dsLinkedListNode_s* node);
int32_t sceneGetMode(app::appScene_s* scene);
ds::dsList_s* sceneGetPointLightList(const app::appScene_s* scene);
sceneSfxWorkspace_s* appSceneGetSfxWorkspace(app::appScene_s* scene);
sceneObjHitWorkspaceMain_s* appSceneGetObjHit(app::appScene_s* scene);
const ds::dsList2_s* appSceneGetRegionList(app::appScene_s* scene);
scenePinataCursorTargets_s* appSceneGetPinataCursorTargets(app::appScene_s* scene);
garden::gardenMain_s* scenePinataGetGarden(app::appScene_s* scene);
const float* scenePinataGetTauntTable(app::appScene_s* scene);
cursor::cursorInst_s* scenePinataGetCursorShown(app::appScene_s* scene);
sceneControlObjInst_s* appSceneGetFirstController(app::appScene_s* scene);
sceneControlObjInst_s* sceneControlObjGetNextInScene(sceneControlObjInst_s* control);
garden::gardenMain_s* appSceneGetPinataGarden(app::appScene_s* scene);
table::tableMainWorkspace_s* appSceneGetPinataTables(app::appScene_s* scene);
sceneRegionWorkspace_s* appSceneGetRegions(app::appScene_s* scene);
sceneRegionWorkspace_s* appSceneGetRegionWorkspace(app::appScene_s* scene);
scenePartitionCubeWorkspace_s* appSceneGetPartition(app::appScene_s* scene);
sceneObjHitWorkspaceMain_s* appSceneGetObjHits(app::appScene_s* scene);
generator2::generator2Generator_s* scenePinataGetGenerator(app::appScene_s* scene);
app::appScene_s* scenePinataGetFlagsScene(const scenePinata_s* pinata);
entity::scenecontrol::entitySceneControlPinataFactoryInst_s* scenePinataGetFactory(const scenePinata_s* pinata);
void scenePinataSetFactory(scenePinata_s* pinata, void* factory);
ds::dsHandleWorkspace_s* scenePinataGetHandles(scenePinata_s* pinata);
ds::dsHandleWorkspace_s* scenePinataGetTargetHandles(scenePinata_s* pinata);
ds::dsHandleWorkspace_s* scenePinataTargetGroupsGetHandles(scenePinataTargetWorkspace_s* targets);
cursor::cursorMain_s* scenePinataGetCursorMain(scenePinata_s* pinata);
cursor::cursorMain_s* scenePinataGetCursors(scenePinata_s* pinata);
cursor::cursorInst_s* scenePinataGetLocalCursor(scenePinata_s* pinata);
cursor::cursorInst_s* scenePinataGetSecondCursor(scenePinata_s* pinata);
generator2::generator2Generator_s* scenePinataGetGenerator2(scenePinata_s* pinata);
void scenePinataSetGenerator(scenePinata_s* pinata, generator2::generator2Generator_s* generator);
table::tableJointEffects_s* scenePinataGetJointEffects(scenePinata_s* pinata);
const table::tableAnimWeights_s* scenePinataGetAnimWeights(scenePinata_s* pinata);
uint32_t scenePinataIMapHasPassability(const scenePinataIMap_s* imap);
astar::aStarData_s* sceneAStarGetData(const sceneAStar_s* aStar);
astar::aStarData_s* sceneAStarGetData(sceneAStar_s* aStar);
astar::aStarInst_s* scenePathObjectGetAStar(scenePathObject_s* pathObject);
astar::aStarInst_s* scenePathObjectGetAStarInstance(scenePathObject_s* pathObject);
astar::aStarInst_s* scenePathObjectGetAStarInstance(const scenePathObject_s* pathObject);
const astar::aStarSurfaceTable_s* scenePathObjectGetSurfaceTable(scenePathObject_s* pathObject);
astar::aStarNodeList_s* scenePathObjectGetNodeList(const scenePathObject_s* pathObject);
float* scenePathObjectGetExtraCostRadius(scenePathObject_s* pathObject);
ds::dsList2_s* scenePathObjectGetAvoidList(scenePathObject_s* pathObject);
ds::dsList2_s* scenePathObjectGetInterests(scenePathObject_s* pathObject);
ds::dsList2_s* sceneRegionWorkspaceGetRegionList(sceneRegionWorkspace_s* regions);
uint32_t sceneRegionWorkspaceGetCount(const sceneRegionWorkspace_s* regions);
sceneRegion_s* sceneRegionWorkspaceGetRegion(sceneRegionWorkspace_s* regions, uint32_t index);
sceneRegion_s* sceneRegionWorkspaceFindFirstOfKind(sceneRegionWorkspace_s* regions, uint32_t kind);
uint32_t* sceneRegionWorkspaceGetAllUnitsFlags(sceneRegionWorkspace_s* regions);
uint32_t sceneRegionGetKind(const sceneRegion_s* region);
uint32_t sceneRegionGetRegionId(const sceneRegion_s* region);
uint32_t* sceneRegionGetFlags(sceneRegion_s* region);
sceneRegionWorkspace_s* sceneRegionGetWorkspace(const sceneRegion_s* region);
void sceneRegionSetFlags(sceneRegion_s* region, uint32_t flags);
sceneLookAt_s* sceneLookAtFromAvatarNode(ds::dsLinkedListNode_s* node);
sceneLookAt_s* sceneLookAtFromAvatarLink(ds::dsLinkedListNode_s* node);
const ml::mlVec* sceneLookAtGetPosition(const sceneLookAt_s* lookAt);
void sceneLookAtSetLocator(sceneLookAt_s* lookAt, const db::dbLocatorUnit_s* unit);
int32_t* sceneLookAtGetOffsetJoint(sceneLookAt_s* lookAt);
ml::mlVec* sceneLookAtGetLocalOffset(sceneLookAt_s* lookAt);
Ptr<ds::dsList_s>* sceneObjHitWorkspaceGetIgnoreList(sceneObjHitWorkspace_s* hits);
avatar::avatarInst_s* sceneObjHitWorkspaceGetContact(const sceneObjHitWorkspace_s* hits, int32_t index);
ds::dsList_s* sceneObjHitWorkspaceGetHitResults(sceneObjHitWorkspace_s* hits);
const ml::mlVec* sceneObjDeflectWorkspaceGetNormal(const sceneObjDeflectWorkspace_s* workspace);

}  // namespace detip::native::scene
