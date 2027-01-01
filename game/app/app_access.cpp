// app_access, native: the reads of the scene and of the scene stack that other native modules declared as accessors in
// their pending headers (app_access.h; native only and unmarked: the original reads each field in place).
//
// Not defined here, as the structures they read are not native yet or their callers' declarations do not fit the field
// (see the report of the scene stack conversion): appSceneSetDoneCallback as the competitions declare it (their callback type is not the scene's doneCallback
// type; the slot machine's, which is, is defined here), appSceneGetTimers
// (marker_pending.h types +0xBF8, the target workspace, as the clock) and appSceneWorkspaceGetSceneChange (+7540 lies past the scene stack, in the cutscenes' globals). Those declared in other
// namespaces than app are listed in the report too.

#include "game/app/app_access.h"

#include <cstddef>

#include "game/anim/anim_pending.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_pending.h"
#include "game/avatar/avatar_types.h"
#include "game/garden/garden_types.h"
#include "game/scene/scene_pinata_pending.h"
#include "game/scene/scene_types.h"

namespace detip::native::app {

namespace {

appSceneUnit_s& Unit(uint32_t index) {
  return appSceneGetWorkspace()->scenes[index];
}

// The scene of a unit, null for no unit.
appScene_s* SceneOfUnit(const appSceneUnit_s* unit) {
  return unit == nullptr ? nullptr : unit->scene.get();
}

// appSceneSlot_s is the ui's name for appSceneUnit_s; it is only declared, so the two are converted here.
appSceneUnit_s* UnitOfSlot(appSceneSlot_s* slot) {
  return reinterpret_cast<appSceneUnit_s*>(slot);
}

const appSceneUnit_s* UnitOfSlot(const appSceneSlot_s* slot) {
  return reinterpret_cast<const appSceneUnit_s*>(slot);
}

// The avatar a background or actor list node belongs to, null for no node.
avatar::avatarInst_s* AvatarOfSceneNode(ds::dsLinkedListNode_s* node) {
  return node == nullptr ? nullptr : avatar::avatarInstFromSceneListNode(node);
}

}  // namespace

// The scene stack.

appScene_s* appSceneGetActiveSlotScene() {
  return SceneOfUnit(appSceneGetWorkspace()->reallyActiveScene);
}

appScene_s* appSceneGetCurrentScene() {
  return SceneOfUnit(appSceneGetWorkspace()->reallyActiveScene);
}

appScene_s* appSceneGetReallyActiveScene() {
  return SceneOfUnit(appSceneGetWorkspace()->reallyActiveScene);
}

appScene_s* appSceneGetViewedScene() {
  return SceneOfUnit(appSceneGetWorkspace()->reallyActiveScene);
}

appScene_s* appSceneWorkspaceGetGardenScene() {
  return SceneOfUnit(appSceneGetWorkspace()->reallyActiveScene);
}

appScene_s* appSceneWorkspaceGetCurrentScene() {
  return SceneOfUnit(appSceneGetWorkspace()->activeScene);
}

appScene_s* appSceneGetSceneById(int32_t id) {
  return appSceneGetThreadWorkspace(id);
}

appScene_s* appSceneGetSceneInState(int32_t state) {
  return appSceneGetThreadWorkspace(state);
}

int32_t appSceneGetId(const appScene_s* scene) {
  return appSceneGetThreadId(scene);
}

appSceneSlot_s* appSceneGetSlot(uint32_t index) {
  return reinterpret_cast<appSceneSlot_s*>(&Unit(index));
}

int32_t appSceneSlotGetId(const appSceneSlot_s* slot) {
  return UnitOfSlot(slot)->id;
}

appScene_s* appSceneSlotGetScene(const appSceneSlot_s* slot) {
  return UnitOfSlot(slot)->scene;
}

void appSceneSlotSetWord12(appSceneSlot_s* slot, uint32_t value) {
  UnitOfSlot(slot)->tickIfNotActive = static_cast<int32_t>(value);
}

int32_t appSceneStackGetUnitId(uint32_t unit) {
  return Unit(unit).id;
}

appScene_s* appSceneStackGetUnitScene(uint32_t unit) {
  return Unit(unit).scene;
}

appScene_s* appSceneWorkspaceGetUnitScene(uint32_t unit) {
  return Unit(unit).scene;
}

int32_t appSceneWorkspaceGetUnitType(uint32_t unit) {
  return Unit(unit).id;
}

void appSceneWorkspaceSetUnitType(uint32_t unit, int32_t type) {
  Unit(unit).id = type;
}

int32_t appSceneWorkspaceGetUnitState(uint32_t unit) {
  return Unit(unit).unload;
}

// The original tests the unit's first word, its parent, for nonzero.
int32_t appSceneWorkspaceGetUnitInUse(uint32_t unit) {
  return Unit(unit).parent ? 1 : 0;
}

asset::assetDbPackageManagerLoadUnit_s* appSceneWorkspaceGetUnitLoadUnit(uint32_t unit) {
  return &Unit(unit).loadUnit;
}

int32_t* appSceneWorkspaceGetTickTransitionIn() {
  return &appSceneGetWorkspace()->tickTransitionIn;
}

int32_t* appSceneWorkspaceGetTickTransitionOut() {
  return &appSceneGetWorkspace()->tickTransitionOut;
}

int32_t* appSceneWorkspaceGetGardenTickEnabled() {
  return &appSceneGetWorkspace()->gardenTickEnabled;
}

int64_t* appSceneWorkspaceGetGardenTickLast() {
  return &appSceneGetWorkspace()->gardenTickLast;
}

// The shop's names for +0xCB8 (gardenTickEnabled) and +0xCD0, words it writes as unsigned.
uint32_t* appSceneWorkspaceGetMenuFlag() {
  return reinterpret_cast<uint32_t*>(&appSceneGetWorkspace()->gardenTickEnabled);
}

uint32_t* appSceneWorkspaceGetRefreshFlag() {
  return reinterpret_cast<uint32_t*>(&appSceneGetWorkspace()->gardenTickStaysOff);
}

void appSceneWorkspaceStopGardenTick() {
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  workspace->gardenTickEnabled = 0;
  workspace->gardenTickStaysOff = 1;
}

// The callbacks block of the scene module's pending header has the scene stack's eleven callback fields in the same
// order and of the same types.
appSceneCallbacks_s* appSceneGetCallbacks() {
  static_assert(sizeof(appSceneCallbacks_s) == offsetof(appSceneWorkspace_s, unknown_C9C) - offsetof(appSceneWorkspace_s, sceneLoadCallback));
  static_assert(offsetof(appSceneCallbacks_s, demotedCallback) == offsetof(appSceneWorkspace_s, demotedCallback) - offsetof(appSceneWorkspace_s, sceneLoadCallback));
  return reinterpret_cast<appSceneCallbacks_s*>(&appSceneGetWorkspace()->sceneLoadCallback);
}

// The scene.

avatar::avatarInst_s* appSceneGetFirstBackground(const appScene_s* scene) {
  return AvatarOfSceneNode(scene->obj.backgroundListSentinel.nextPtr);
}

avatar::avatarInst_s* appSceneGetBackgroundAvatar(appScene_s* scene) {
  return AvatarOfSceneNode(scene->obj.backgroundListSentinel.nextPtr);
}

avatar::avatarInst_s* appSceneGetFirstPinata(const appScene_s* scene) {
  return AvatarOfSceneNode(scene->obj.actorListSentinel.nextPtr);
}

ds::dsLinkedListNode_s* appSceneGetFirstAvatarNode(const appScene_s* scene) {
  return scene->obj.avatarListSentinel.nextPtr;
}

// The first of the avatars made this tick and not yet inserted (the insert list, scene +0x654 on the guest), whose
// nodes are their avatar list nodes.
ds::dsLinkedListNode_s* appSceneGetFirstWaitingAvatarNode(const appScene_s* scene) {
  return scene->obj.insertListSentinel.nextPtr;
}

ds::dsLinkedListNode_s* appSceneGetFirstPinataNode(const appScene_s* scene) {
  return scene->obj.avatarListSentinel.nextPtr;
}

ds::dsLinkedListNode_s* appSceneGetActorList(appScene_s* scene) {
  return &scene->obj.actorListSentinel;
}

ds::dsLinkedListNode_s* appSceneGetControlList(appScene_s* scene) {
  return &scene->control.sentinel;
}

scene::sceneAStarWorkspace_s* appSceneGetAStarWorkspace(appScene_s* scene) {
  return &scene->aStar;
}

scene::sceneExtentWorkspace_s* appSceneGetExtent(appScene_s* scene) {
  return &scene->extent;
}

scene::sceneLookAtWorkspace_s* appSceneGetLookAtWorkspace(appScene_s* scene) {
  return &scene->lookat;
}

scene::scenePartitionCubeWorkspace_s* appSceneGetPartition(appScene_s* scene) {
  return &scene->partition;
}

// The generator's callers hold the scene as const; the regions are written through the pointer.
scene::sceneRegionWorkspace_s* appSceneGetGardenRegions(const appScene_s* scene) {
  return const_cast<scene::sceneRegionWorkspace_s*>(&scene->region);
}

scene::sceneTimerWorkspace_s* appSceneGetTimer(appScene_s* scene) {
  return &scene->timer;
}

scene::sceneSfxWorkspace_s* appSceneGetSfxWorkspace(appScene_s* scene) {
  return &scene->sfx;
}

scene::sceneStreamWorkspace_s* appSceneGetStreams(appScene_s* scene) {
  return &scene->stream;
}

scene::sceneRenderManagerWorkspace_s* appSceneGetRenderManager(appScene_s* scene) {
  return &scene->renderManager;
}

void appSceneSetDoneCallback(appScene_s* scene, void (*callback)(appScene_s* scene, uint32_t* mode)) {
  scene->doneCallback = callback;
}

scene::sceneRegion_s* appSceneFindRegionById(appScene_s* scene, uint32_t regionId) {
  const ds::dsList2_s& regions = scene->region.regionList;
  auto* const end = reinterpret_cast<scene::sceneRegion_s*>(regions.top.get());
  for (auto* region = reinterpret_cast<scene::sceneRegion_s*>(regions.base.get()); region < end; ++region) {
    if (region->regionId == regionId) {
      return region;
    }
  }
  return nullptr;
}

const marker::markerList_s* appSceneGetMarkerList(const appScene_s* scene) {
  return scene->marker.list;
}

int32_t appSceneGetMode(const appScene_s* scene) {
  return scene->mode;
}

int32_t appSceneGetShowing(const appScene_s* scene) {
  return scene->mode;
}

int32_t appSceneGetWord132(const appScene_s* scene) {
  return scene->mode;
}

void appSceneSetNextSceneMode(appScene_s* scene, int32_t mode) {
  scene->nextSceneMode = mode;
}

uint32_t appSceneGetElapsedTicks(const appScene_s* scene) {
  return scene->timer.elapsedTicks;
}

uint32_t appSceneGetTimeSteps(const appScene_s* scene) {
  return static_cast<uint32_t>(scene->timer.timeStep.count);
}

// The pinata game's workspace.

generator2::generator2Generator_s* appSceneGetGenerator(const appScene_s* scene) {
  return scene->game->generator;
}

scene::scenePinataCursorTargets_s* appSceneGetPinataCursors(appScene_s* scene) {
  return &scene->game->cursorTargets;
}

cursor::cursorInst_s* appSceneGetPinataCursor(const appScene_s* scene) {
  return scene == nullptr ? nullptr : scene->game->cursorTargets.cursorShown.get();
}

scene::scenePinataFoodSourceWorkspace_s* appSceneGetPinataFoodSources(appScene_s* scene) {
  return &scene->game->foodSource;
}

scene::scenePinataTargetWorkspace_s* appSceneGetPinataTargets(appScene_s* scene) {
  return &scene->game->targets;
}

// The competitor order counter is the pinata workspace's flag byte 15 (1 to 127).
uint8_t* appSceneGetCompetitorOrderCounter(appScene_s* scene) {
  constexpr int kCompetitorOrderFlag = 15;
  return &scene->game->flags[kCompetitorOrderFlag];
}

const table::tableAnimPerches_s* appSceneGetAnimPerches(const appScene_s* scene) {
  return &scene->game->tables.animPerches;
}

const table::tableStrategyWeights_s* appSceneGetStrategyWeights(const appScene_s* scene, uint32_t id) {
  return &scene->game->tables.strategyWeights[id];
}

// The garden of the pinata game's workspace.

pinata::pinataClockState_s* appSceneGetClockState(appScene_s* scene) {
  return scene->game->garden->time;
}

float appSceneGetGardenClock(const appScene_s* scene) {
  return scene->game->garden->playedSecs;
}

}  // namespace detip::native::app

namespace detip::native::anim {

// The frame count a load balanced mixer's owner keys its rebuilds on: its scene's pinata workspace's scene, that one's
// elapsed ticks (guest +0xF8, +0x4A00, +0x1C, +0xC38, inlined in animMixerUpdate).
uint32_t animMixerGetOwnerFrame(const avatar::avatarInst_s* owner) {
  return app::appSceneGetElapsedTicks(owner->scene->game->flagsScene);
}

}  // namespace detip::native::anim
