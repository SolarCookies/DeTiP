// scene, native: the scene's fields the other native modules read inline (scene_access.h). Native only: the original
// reads each in place, so none is marked.

#include "game/scene/scene_access.h"

#include "game/asset/asset_misc_types.h"
#include "game/avatar/avatar.h"
#include "game/scene/scene_obj.h"

namespace detip::native::app {

scene::scenePinata_s* appSceneGetPinata(const appScene_s* scene) {
  return scene->game;
}

garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene) {
  return scene->game->garden;
}

scene::scenePinataIMap_s* appSceneGetPinataIMap(const appScene_s* scene) {
  return scene->game->iMap;
}

ds::dsPageList_s* appSceneGetPlacedObjects(appScene_s* scene) {
  return &scene->game->foodSource.list;
}

uint32_t appSceneGetPinataSceneTick(const appScene_s* scene) {
  const appScene_s* named = scene->game->flagsScene;
  return named->timer.elapsedTicks;
}

scene::sceneAStar_s* appSceneGetAStar(appScene_s* scene) {
  return &scene->aStar;
}

astar::aStarData_s* appSceneGetAStarData(const appScene_s* scene) {
  return scene->aStar.data;
}

astar::aStarNodeInst_s* appSceneGetAStarNodeInstances(const appScene_s* scene) {
  return scene->aStar.nodes;
}

scene::sceneLookAtWorkspace_s* appSceneGetLookAts(appScene_s* scene) {
  return &scene->lookat;
}

scene::sceneLightWorkspace_s* appSceneGetLight(appScene_s* scene) {
  return &scene->light;
}

scene::sceneMultiplayerWorkspace_s* appSceneGetMultiplayer(appScene_s* scene) {
  return &scene->multiplayer;
}

scene::sceneObjWorkspace_s* appSceneGetObj(appScene_s* scene) {
  return &scene->obj;
}

scene::sceneObjDeflectWorkspace_s* appSceneGetObjDeflect(appScene_s* scene) {
  return &scene->objdeflect;
}

scene::sceneObjHitWorkspaceMain_s* appSceneGetObjHits(appScene_s* scene) {
  return &scene->objhit;
}

scene::scenePartitionCube_s* appSceneGetPartitionCube(appScene_s* scene) {
  return &scene->partition;
}

scene::scenePartitionCubeWorkspace_s* appSceneGetPartitionCubeWorkspace(appScene_s* scene) {
  return &scene->partition;
}

scene::scenePathObjectSystem_s* appSceneGetPathObjects(appScene_s* scene) {
  return &scene->pathobject;
}

scene::sceneRegions_s* appSceneGetRegions(appScene_s* scene) {
  return &scene->region;
}

scene::sceneRegionWorkspace_s* appSceneGetRegionWorkspace(appScene_s* scene) {
  return &scene->region;
}

fx::fxNextGenSceneWorkspace_s* appSceneGetFxNextGen(appScene_s* scene) {
  return &scene->fxNextGen;
}

ds::dsPageList_s* appSceneGetSkeletonManager(appScene_s* scene) {
  return &scene->skeletonPool;
}

cutscene::cutsceneMainWorkspace_s* appSceneGetCutscenes(appScene_s* scene) {
  return &scene->cutscene;
}

scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene) {
  return &scene->sfx;
}

ds::dsHandleWorkspace_s* appSceneGetHandles(appScene_s* scene) {
  return &scene->handleWorkspace;
}

weather::weatherObject_s* appSceneGetWeather(appScene_s* scene) {
  return &scene->weather;
}

const char* appSceneGetName(const appScene_s* scene) {
  return scene->sceneName;
}

uint32_t appSceneGetType(const appScene_s* scene) {
  return static_cast<uint32_t>(scene->mode);
}

uint32_t appSceneGetPoseIndex(const appScene_s* scene) {
  return static_cast<uint32_t>(scene->poseIndex);
}

pad::padInfo_s* appSceneGetNullPad(const appScene_s* scene) {
  return static_cast<pad::padInfo_s*>(static_cast<void*>(scene->fixedPad));
}

int32_t appSceneGetStrategyLock(const appScene_s* scene, uint32_t which) {
  return scene->action.actionDisabled[which];
}

uint8_t appSceneGetHasBounds(const appScene_s* scene) {
  return scene->extent.bgBound.isValid;
}

uint8_t appSceneGetHasWater(const appScene_s* scene) {
  return scene->extent.bgBound.hitsValid;
}

const ml::mlVec* appSceneGetBoundsMin(const appScene_s* scene) {
  return &scene->extent.bgBound.min;
}

const ml::mlVec* appSceneGetBoundsMax(const appScene_s* scene) {
  return &scene->extent.bgBound.max;
}

float appSceneGetWaterHeight(const appScene_s* scene) {
  return scene->extent.bgBound.hitsMin.y;
}

uint32_t appSceneGetEffectFlags(const appScene_s* scene) {
  return scene->flags.flags;
}

float* appSceneGetFogColour(appScene_s* scene) {
  return &scene->light.fog.opacity;
}

float appSceneGetTickSecs(const appScene_s* scene) {
  return scene->timer.scale;
}

float appSceneGetLightSecs(const appScene_s* scene) {
  return scene->timer.elapsedSecs;
}

uint32_t appSceneGetTick(const appScene_s* scene) {
  return scene->timer.elapsedTicks;
}

float appSceneGetPauseSecs(const appScene_s* scene) {
  return scene->timer.pauseTimer;
}

#if DETIP_NATIVE_POINTER_BITS == 32
// The retail offsets the callers' pending headers give.
constexpr size_t kBounds = offsetof(appScene_s, extent) + offsetof(scene::sceneExtentWorkspace_s, bgBound);
static_assert(kBounds + offsetof(scene::sceneExtentBounds_s, hitsValid) == 0x119 && kBounds + offsetof(scene::sceneExtentBounds_s, min) == 0x11C);
static_assert(kBounds + offsetof(scene::sceneExtentBounds_s, hitsMin) + sizeof(float) == 0x198);
static_assert(offsetof(appScene_s, light) + offsetof(scene::sceneLightWorkspace_s, fog) + offsetof(scene::sceneLightFog_s, opacity) == 0x234);
static_assert(offsetof(appScene_s, timer) + offsetof(scene::sceneTimerWorkspace_s, elapsedTicks) == 0xC38 && offsetof(appScene_s, timer) + offsetof(scene::sceneTimerWorkspace_s, elapsedSecs) == 0xC2C);
static_assert(offsetof(scene::sceneMainPinataWorkspace_s, foodSource) + offsetof(scene::scenePinataFoodSourceWorkspace_s, list) == 0x880);
#endif

}  // namespace detip::native::app

namespace detip::native::scene {

ds::dsLinkedListNode_s* sceneGetDrawListSentinel(app::appScene_s* scene, uint32_t view) {
  return &scene->obj.cameraListSentinel[view];
}

// The darkness tint and its scalars in the scene's post process settings: the render manager reads them +14488 past its
// own start, which is 40 bytes into the settings (+0x4A2C of the scene).
constexpr size_t kPostParamsDarknessTint = 40;

const ml::mlVec4* sceneRenderManagerGetDarknessTint(const sceneRenderManagerWorkspace_s* manager) {
  const auto* const scene = reinterpret_cast<const app::appScene_s*>(reinterpret_cast<const uint8_t*>(manager) - offsetof(app::appScene_s, renderManager));
  return reinterpret_cast<const ml::mlVec4*>(scene->postParams + kPostParamsDarknessTint);
}

avatar::avatarAnimManagerWorkspace_s* scenePinataGetAnimManager(scenePinata_s* pinata) {
  return reinterpret_cast<avatar::avatarAnimManagerWorkspace_s*>(&pinata->renderJobs);
}

// The load balance key counter: the workspace's flags[6] (+14).
constexpr uint32_t kFlagLoadBalanceKey = 6;

uint8_t* scenePinataGetLoadBalanceKey(scenePinata_s* pinata) {
  return &pinata->flags[kFlagLoadBalanceKey];
}

// The tick counters (the flags from +8) and the counter the bodies take their scene ids from (flags[9], +17).
constexpr uint32_t kFlagBodyIdCounter = 9;

uint8_t* scenePinataGetTickCounters(scenePinata_s* pinata) {
  return &pinata->flags[0];
}

uint8_t* scenePinataGetBodyIdCounter(scenePinata_s* pinata) {
  return &pinata->flags[kFlagBodyIdCounter];
}

avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene) {
  ds::dsLinkedListNode_s* const node = scene->obj.backgroundListSentinel.nextPtr;
  return node != nullptr ? avatar::avatarInstFromSceneListNode(node) : nullptr;
}

// The scene's lists: the tick tree (+1568, the obj workspace, whose functions take it whole), the first avatar of its
// avatar list (+1572) and the first of its controllers (+240) with the controller a node is in.
sceneObjWorkspace_s* sceneMainGetTickTree(app::appScene_s* scene) {
  return &scene->obj;
}

ds::dsLinkedListNode_s* sceneMainGetAvatarNodes(const app::appScene_s* scene) {
  return scene->obj.avatarListSentinel.nextPtr;
}

ds::dsLinkedListNode_s* sceneMainGetObjNodes(const app::appScene_s* scene) {
  return scene->control.sentinel.nextPtr;
}

obj::objInst_s* sceneObjFromNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<obj::objInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneControlObjInst_s, listNode));
}

// Parts of the scene by the names other modules gave them.
int32_t sceneGetMode(app::appScene_s* scene) {
  return static_cast<int32_t>(scene->mode);
}

ds::dsList_s* sceneGetPointLightList(const app::appScene_s* scene) {
  return scene->light.pointLights;
}

sceneSfxWorkspace_s* appSceneGetSfxWorkspace(app::appScene_s* scene) {
  return &scene->sfx;
}

sceneObjHitWorkspaceMain_s* appSceneGetObjHit(app::appScene_s* scene) {
  return &scene->objhit;
}

const ds::dsList2_s* appSceneGetRegionList(app::appScene_s* scene) {
  return &scene->region.regionList;
}

scenePinataCursorTargets_s* appSceneGetPinataCursorTargets(app::appScene_s* scene) {
  return &scene->game->cursorTargets;
}

garden::gardenMain_s* scenePinataGetGarden(app::appScene_s* scene) {
  return scene->game->garden;
}

// The pinata workspace's taunt table (its tables' tauntbasedonaggression floats, game +0x7B4): the chance of a hit back
// by aggression level from 1.
const float* scenePinataGetTauntTable(app::appScene_s* scene) {
  return scene->game->tables.tauntTable->values.data();
}

// The cursor whose display the pinata workspace shows (its cursor targets' +0x14).
cursor::cursorInst_s* scenePinataGetCursorShown(app::appScene_s* scene) {
  return scene->game->cursorTargets.cursorShown;
}

// The scene's controllers as the original walks them inline: from the controller list's first node (the control
// workspace's sentinel, scene +0xF0) along each controller's listNode (its +0x70). Null after the last.
namespace {

sceneControlObjInst_s* ControllerOfNode(ds::dsLinkedListNode_s* node) {
  return node != nullptr ? reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneControlObjInst_s, listNode)) : nullptr;
}

}  // namespace

sceneControlObjInst_s* appSceneGetFirstController(app::appScene_s* scene) {
  return ControllerOfNode(scene->control.sentinel.nextPtr);
}

sceneControlObjInst_s* sceneControlObjGetNextInScene(sceneControlObjInst_s* control) {
  return ControllerOfNode(control->listNode.nextPtr);
}

// The scene's workspaces as the animal strategies reach them inline (their pending headers declare them in the scene
// namespace): the pinata workspace's garden (its +2276) and tables (its +0x20), the regions (+0xB08), the partition
// (+0xA58) and the object hits (+0x718).
garden::gardenMain_s* appSceneGetPinataGarden(app::appScene_s* scene) {
  return scene->game->garden;
}

table::tableMainWorkspace_s* appSceneGetPinataTables(app::appScene_s* scene) {
  return &scene->game->tables;
}

sceneRegionWorkspace_s* appSceneGetRegions(app::appScene_s* scene) {
  return &scene->region;
}

sceneRegionWorkspace_s* appSceneGetRegionWorkspace(app::appScene_s* scene) {
  return &scene->region;
}

scenePartitionCubeWorkspace_s* appSceneGetPartition(app::appScene_s* scene) {
  return &scene->partition;
}

sceneObjHitWorkspaceMain_s* appSceneGetObjHits(app::appScene_s* scene) {
  return &scene->objhit;
}

generator2::generator2Generator_s* scenePinataGetGenerator(app::appScene_s* scene) {
  return scene->game->generator;
}

// The pinata workspace: the scene again (+0x1C), the factory (+4), the targets' handles (+0x834), the cursors (+0x8E8;
// the box's own at +20 of them, the couch's at +24), the visitor generator (+0x9B8) and the tables' joint effects and
// animation weights.
app::appScene_s* scenePinataGetFlagsScene(const scenePinata_s* pinata) {
  return pinata->flagsScene;
}

entity::scenecontrol::entitySceneControlPinataFactoryInst_s* scenePinataGetFactory(const scenePinata_s* pinata) {
  return static_cast<entity::scenecontrol::entitySceneControlPinataFactoryInst_s*>(pinata->controllers.get());
}

void scenePinataSetFactory(scenePinata_s* pinata, void* factory) {
  pinata->controllers = factory;
}

ds::dsHandleWorkspace_s* scenePinataGetHandles(scenePinata_s* pinata) {
  return pinata->targets.handleWorkspace;
}

ds::dsHandleWorkspace_s* scenePinataGetTargetHandles(scenePinata_s* pinata) {
  return pinata->targets.handleWorkspace;
}

ds::dsHandleWorkspace_s* scenePinataTargetGroupsGetHandles(scenePinataTargetWorkspace_s* targets) {
  return targets->handleWorkspace;
}

cursor::cursorMain_s* scenePinataGetCursorMain(scenePinata_s* pinata) {
  return reinterpret_cast<cursor::cursorMain_s*>(&pinata->cursorTargets);
}

cursor::cursorMain_s* scenePinataGetCursors(scenePinata_s* pinata) {
  return reinterpret_cast<cursor::cursorMain_s*>(&pinata->cursorTargets);
}

cursor::cursorInst_s* scenePinataGetLocalCursor(scenePinata_s* pinata) {
  return pinata->cursorTargets.cursorShown;
}

cursor::cursorInst_s* scenePinataGetSecondCursor(scenePinata_s* pinata) {
  return pinata->cursorTargets.cursorOther;
}

generator2::generator2Generator_s* scenePinataGetGenerator2(scenePinata_s* pinata) {
  return pinata->generator;
}

void scenePinataSetGenerator(scenePinata_s* pinata, generator2::generator2Generator_s* generator) {
  pinata->generator = generator;
}

table::tableJointEffects_s* scenePinataGetJointEffects(scenePinata_s* pinata) {
  return &pinata->tables.jointEffects;
}

const table::tableAnimWeights_s* scenePinataGetAnimWeights(scenePinata_s* pinata) {
  return &pinata->tables.animWeights;
}

uint32_t scenePinataIMapHasPassability(const scenePinataIMap_s* imap) {
  return imap->inst != nullptr ? 1u : 0u;
}

// The A* graph (+0 of the scene's A*), and a path object's search (+0x20), nodes (+0x24), extra cost radius (+0x34) and
// avoid list (+0x7C, which the helpers call its interests).
astar::aStarData_s* sceneAStarGetData(const sceneAStar_s* aStar) {
  return aStar->data;
}

astar::aStarData_s* sceneAStarGetData(sceneAStar_s* aStar) {
  return aStar->data;
}

astar::aStarInst_s* scenePathObjectGetAStar(scenePathObject_s* pathObject) {
  return pathObject->aStarInstance;
}

astar::aStarInst_s* scenePathObjectGetAStarInstance(scenePathObject_s* pathObject) {
  return pathObject->aStarInstance;
}

astar::aStarInst_s* scenePathObjectGetAStarInstance(const scenePathObject_s* pathObject) {
  return pathObject->aStarInstance;
}

// The surface table of its A* instance (its +32's +52), which the strategies' searches hand on.
const astar::aStarSurfaceTable_s* scenePathObjectGetSurfaceTable(scenePathObject_s* pathObject) {
  return &pathObject->aStarInstance->surfaces;
}

astar::aStarNodeList_s* scenePathObjectGetNodeList(const scenePathObject_s* pathObject) {
  return pathObject->nodeList;
}

float* scenePathObjectGetExtraCostRadius(scenePathObject_s* pathObject) {
  return &pathObject->extraCostRadius;
}

ds::dsList2_s* scenePathObjectGetAvoidList(scenePathObject_s* pathObject) {
  return &pathObject->avoidList;
}

ds::dsList2_s* scenePathObjectGetInterests(scenePathObject_s* pathObject) {
  return &pathObject->avoidList;
}

// The regions: the workspace's list (+4) and its units' flags (+24), the first region of a kind, and a region's id (its
// kind, +0), flags (+4) and workspace (+12).
ds::dsList2_s* sceneRegionWorkspaceGetRegionList(sceneRegionWorkspace_s* regions) {
  return &regions->regionList;
}

uint32_t sceneRegionWorkspaceGetCount(const sceneRegionWorkspace_s* regions) {
  return regions->regionList.listSize;
}

sceneRegion_s* sceneRegionWorkspaceGetRegion(sceneRegionWorkspace_s* regions, uint32_t index) {
  return reinterpret_cast<sceneRegion_s*>(regions->regionList.base.get()) + index;
}

sceneRegion_s* sceneRegionWorkspaceFindFirstOfKind(sceneRegionWorkspace_s* regions, uint32_t kind) {
  for (uint32_t index = 0; index < regions->regionList.listSize; ++index) {
    sceneRegion_s* region = sceneRegionWorkspaceGetRegion(regions, index);
    if (region->regionId == kind) {
      return region;
    }
  }
  return nullptr;
}

uint32_t* sceneRegionWorkspaceGetAllUnitsFlags(sceneRegionWorkspace_s* regions) {
  return &regions->allUnitsFlags;
}

uint32_t sceneRegionGetKind(const sceneRegion_s* region) {
  return region->regionId;
}

uint32_t sceneRegionGetRegionId(const sceneRegion_s* region) {
  return region->regionId;
}

uint32_t* sceneRegionGetFlags(sceneRegion_s* region) {
  return &region->flags;
}

sceneRegionWorkspace_s* sceneRegionGetWorkspace(const sceneRegion_s* region) {
  return region->regionWorkspace;
}

// Flags set in a region and in its workspace's flags of all units, as the strategies inline it (the region's flags
// with the new ones, or'd into the workspace's).
void sceneRegionSetFlags(sceneRegion_s* region, uint32_t flags) {
  region->flags |= flags;
  region->regionWorkspace->allUnitsFlags |= region->flags;
}

// A look at: the one a node of an avatar's look at list is in (+4), its position (+32), its locator (+16), and an offset
// one's joint (+16) and offset (+20).
sceneLookAt_s* sceneLookAtFromAvatarNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<sceneLookAt_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneLookAt_s, node));
}

sceneLookAt_s* sceneLookAtFromAvatarLink(ds::dsLinkedListNode_s* node) {
  return sceneLookAtFromAvatarNode(node);
}

const ml::mlVec* sceneLookAtGetPosition(const sceneLookAt_s* lookAt) {
  return &lookAt->position;
}

void sceneLookAtSetLocator(sceneLookAt_s* lookAt, const db::dbLocatorUnit_s* unit) {
  lookAt->unit.locator.locator = unit;
}

int32_t* sceneLookAtGetOffsetJoint(sceneLookAt_s* lookAt) {
  return &lookAt->unit.offset.jointId;
}

ml::mlVec* sceneLookAtGetLocalOffset(sceneLookAt_s* lookAt) {
  return &lookAt->unit.offset.localOffset;
}

// The hit and deflect workspaces: a locked one's ignore list, its contacts' avatars, the results of its last test (the
// first contact's) and its unlocking (its ignore list emptied); the normal of the deflection being made.
Ptr<ds::dsList_s>* sceneObjHitWorkspaceGetIgnoreList(sceneObjHitWorkspace_s* hits) {
  return &hits->ignoreList;
}

avatar::avatarInst_s* sceneObjHitWorkspaceGetContact(const sceneObjHitWorkspace_s* hits, int32_t index) {
  return hits->contacts[index].avatar;
}

ds::dsList_s* sceneObjHitWorkspaceGetHitResults(sceneObjHitWorkspace_s* hits) {
  return hits->contacts[0].hitResultList;
}

const ml::mlVec* sceneObjDeflectWorkspaceGetNormal(const sceneObjDeflectWorkspace_s* workspace) {
  return &workspace->pointsOfContact[workspace->numContactAvatars];
}

void sceneObjHitUnlock(sceneObjHitWorkspace_s* hits) {
  ds::dsList_s* list = hits->ignoreList;
  list->listSize = 0;
  list->top = list->base;
  hits->scene->partition._common.isLocked[hits->index] = 0;
}

// meRecursiveRemove by its callers' words: the first child as the tick tree's word at the avatar's +2364.
void meRecursiveRemove(avatar::avatarInst_s* child, avatar::avatarInst_s* parent) {
  meRecursiveRemove(reinterpret_cast<ds::dsTreeNode_s*>(child), parent);
}

}  // namespace detip::native::scene
