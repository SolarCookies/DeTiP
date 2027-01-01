// app_scene, native: the scene stack (stage 1 game/app/app_scene.cpp): up to five scenes loaded at once (the garden, its
// shops and menus), pushed, popped, ticked and drawn in turn, with the active and the drawn scene tracked across them.
//
// Not as on the guest: the scene stack is a native allocation made on first use (appSceneGetWorkspace), not the global
// at 0x83D26F70. The scene's mode requests (sceneMainSetMode and sceneMainIsPausedOrAboutToPauseButNotAboutToPlay,
// inlined by the original) are the scene module's native functions, which do the same. The performance counter the
// garden tick is timed with is the game clock's nanosecond tick (platform::GameNow), so the last tick's time the workspace
// keeps is in those units. The original reads guest memory near address 0 in a few places where a unit or a session is
// missing (noted at each); native code takes the missing thing as absent there.

#include "game/app/app_scene.h"

#include <bit>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app.h"
#include "game/app/app_access.h"
#include "game/app/app_pending.h"
#include "game/app/app_scene_pending.h"
#include "game/app/app_support.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/script/script_flags.h"
#include "game/serialise/serialise.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "lib/fwaudio/audiosystemwrapper.h"
#include "platform/platform_time.h"

namespace detip::native::app {

namespace {

// Drawing is skipped for this many frames after the stack changes.
constexpr int32_t kSkipDrawFramesOnChange = 3;

// The draw pass that is drawn even with the main draw passes off (the ui).
constexpr int32_t kDrawPassUi = 1;

// A loaded package's net sync wait has run out once it is no longer above this.
constexpr float kHoldExpired = 0.0f;  // 0x8215C724

// The garden ticks under a child scene at most this often: 1/30 s (0x821612F4).
constexpr float kGardenTickInterval = std::bit_cast<float>(0x3D088889u);

// The session the garden tick asks about.
constexpr uint32_t kGardenTickSession = 0;

// A purge of the asset manager waits this long after each of its ticks (Sleep(1)).
constexpr double kPurgeSleepSeconds = 0.001;

// The node type a unit's onInit structure is begun with.
constexpr uint32_t kOnInitStructureType = 19;

// A label that names an asset id starts with this (the word 'aid_' appScenePush and appSceneTickSceneChanges test).
constexpr char kAidPrefix[4] = {'a', 'i', 'd', '_'};

bool IsAidLabel(const char* label) {
  return std::memcmp(label, kAidPrefix, sizeof(kAidPrefix)) == 0;
}

// The word every scene push clears (dword_83DBD370) and the hook it calls after (dword_83DBD37C). Retail only ever
// clears the word and never sets the hook; both are kept for the push's own order.
uint32_t g_sceneChangeState = 0;
ui::uiGameSceneChangeHookFunc g_sceneChangeHook = nullptr;

// The scene of the active unit, null without one.
appScene_s* ActiveSceneOf(const appSceneWorkspace_s* workspace) {
  const appSceneUnit_s* active = workspace->activeScene;
  return active == nullptr ? nullptr : active->scene.get();
}

// The id of the first unit holding scene, kAppSceneIdNone when none does.
int32_t ThreadIdOf(const appSceneWorkspace_s* workspace, const appScene_s* scene) {
  for (const appSceneUnit_s& unit : workspace->scenes) {
    if (scene == unit.scene.get()) {
      return unit.id;
    }
  }
  return kAppSceneIdNone;
}

// The first unit of the id, null when none has it.
appSceneUnit_s* UnitOfThread(appSceneWorkspace_s* workspace, int32_t id) {
  for (appSceneUnit_s& unit : workspace->scenes) {
    if (unit.id == id) {
      return &unit;
    }
  }
  return nullptr;
}

// msg to every controller of a scene through its class's message handler; the next controller is read before the
// handler runs.
void SendToControllers(appScene_s* scene, obj::objMsg_s* msg) {
  ds::dsLinkedListNode_s* node = scene->control.sentinel.nextPtr;
  while (node != nullptr) {
    auto* const controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
    node = node->nextPtr;
    obj::objInstSendMsg(&controller->objInstance, msg);
  }
}

// The scene the ui belongs to, which the xui system keeps too, set to scene.
void SetUiScene(appScene_s* scene) {
  ui::uiXuiSystem_s* const xui = ui::uiSystemGetInst()->xuiSystem;
  ui::uiSystemInstSetScene(scene);
  if (xui != nullptr) {
    xui->scene = scene;
  }
}

// assetManPurgeAndDumpNow, inlined: the models dumped, then the asset manager purged and ticked (sleeping a millisecond
// after each tick) until a purge frees nothing more.
void PurgeAndDumpNow() {
  avatar::glModelDumpAllNow();
  const platform::Ticks sleep = platform::SecondsToTicks(kPurgeSleepSeconds);
  int32_t purged;
  do {
    purged = asset::assetManPurge();
    asset::assetManTick();
    platform::SleepPrecise(sleep);
    asset::assetManTick();
    platform::SleepPrecise(sleep);
  } while (purged != 0);
}

// The pad manager units' end of scene flags set to value.
void SetEndOfSceneFlags(uint32_t value) {
  for (uint32_t unit = 0; unit < pad::kPadManagerUnits; ++unit) {
    *pad::padManagerGetEndOfScene(unit) = value;
  }
}

}  // namespace

appSceneWorkspace_s* appSceneGetWorkspace() {
  static appSceneWorkspace_s* const workspace = NewArray<appSceneWorkspace_s>(1);
  return workspace;
}

// appSceneInit(): an empty scene stack: the scene module and the net started (sceneMainInit, inlined, with the game's
// callbacks around it), every unit's load unit reset, the script flags' cleared bits cleared, the main draw passes on.
// Updates the loading screen between steps.
void appSceneInit() {
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  workspace->exitToLauncher = 0;
  workspace->gardenTickEnabled = 0;
  workspace->gardenTickStaysOff = 0;
  workspace->mainDrawPassesEnabled = 1;
  workspace->gardenTickInProgress = 0;
  video::videoMainUpdateUILoadingScreen();
  scene::sceneMainInitGame();
  video::videoMainUpdateUILoadingScreen();
  net::netMainInit();
  video::videoMainUpdateUILoadingScreen();
  const scene::sceneMainGameCallbacks_s* game = scene::sceneMainGetGameCallbacks();
  if (game->init) {
    video::videoMainUpdateUILoadingScreen();
    game->init();
  }
  if (workspace->initCallback) {
    video::videoMainUpdateUILoadingScreen();
    workspace->initCallback(nullptr);
  }
  for (appSceneUnit_s& unit : workspace->scenes) {
    video::videoMainUpdateUILoadingScreen();
    asset::assetDbPackageManagerLoadUnit_s& load = unit.loadUnit;
    gl::glMemClear1(&load, 0, static_cast<uint32_t>(sizeof(load)));
    load.finishedLoading = 1;
    load.loadingBundleId = -1;
    load.packageInfoIndex = -1;
    load.requiredPackageId = -1;
    load.netSyncPlayer = asset::kNoNetSyncPlayer;
  }
  video::videoMainUpdateUILoadingScreen();
  if (script::scriptFlagsGetLoaded() != 0) {
    ds::dsBitArray_s* bits = script::scriptFlagsGetClearedBits();
    gl::glMemClear1(bits->base, 0, bits->numberOfBytes);
  }
  if (game->resetToStartOfGame) {
    video::videoMainUpdateUILoadingScreen();
    game->resetToStartOfGame();
  }
}
DETIP_NATIVE(sub_821C9650, appSceneInit);

// appSceneTick(): pending scene changes made, then every loaded scene ticked from the last unit to the first, each
// active while it ticks: the drawn scene and those that tick when inactive tick fully, the others only take their mode
// changes. Then the game's tick callback for the drawn scene. Returns true unless the game asked to exit to the
// launcher; counts the frames left to skip drawing down.
bool appSceneTick() {
  appSceneTickSceneChanges();
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  appSceneUnit_s* drawn = workspace->activeScene;
  workspace->reallyActiveScene = drawn;
  for (int i = kAppSceneUnitCount - 1; i >= 0; --i) {
    appSceneUnit_s* unit = &workspace->scenes[i];
    if (!unit->scene) {
      continue;
    }
    workspace->activeScene = unit;
    if (drawn == unit || unit->tickIfNotActive != 0) {
      scene::sceneMainTickScene(unit->scene);
    } else {
      scene::sceneMainTickSceneChanges(unit->scene);
    }
    drawn = workspace->reallyActiveScene;
  }
  workspace->activeScene = drawn;
  const appSceneCallback tick = workspace->tickCallback;
  if (tick != nullptr && drawn != nullptr) {
    tick(drawn->scene);
  }
  const bool running = workspace->exitToLauncher == 0;
  const int32_t skip = workspace->skipDrawFrames;
  if (skip > 0) {
    workspace->skipDrawFrames = skip - 1;
  }
  return running;
}
DETIP_NATIVE(sub_821C9780, appSceneTick);

// appSceneDraw(pass, flags): the active scene drawn, when the main draw passes are on or for the ui pass, then the
// game's draw callback (with the scene, or null). The third word the original hands sceneMainDrawScene is its sort list
// natively; the original's only caller (meRender) passes 0, which is the null list here.
void appSceneDraw(int32_t pass, uint32_t flags) {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  appScene_s* scene = ActiveSceneOf(workspace);
  const bool enabled = workspace->mainDrawPassesEnabled != 0 || pass == kDrawPassUi;
  if (scene != nullptr && enabled) {
    scene::sceneMainDrawScene(scene, static_cast<uint32_t>(pass), nullptr);
  }
  const appSceneCallback draw = workspace->drawCallback;
  if (draw != nullptr) {
    draw(scene);
  }
}
DETIP_NATIVE(sub_821C9860, appSceneDraw);

// appSceneGetIsTheDrawnScene(scene): 1 when scene is the drawn unit's.
int32_t appSceneGetIsTheDrawnScene(appScene_s* scene) {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  const appSceneUnit_s* drawn = workspace->reallyActiveScene;
  for (int i = kAppSceneUnitCount - 1; i >= 0; --i) {
    const appSceneUnit_s& unit = workspace->scenes[i];
    if (unit.scene && drawn == &unit && unit.scene == scene) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821C9908, appSceneGetIsTheDrawnScene);

// appSceneGetDrawnScene(): the drawn unit's scene, null without one.
appScene_s* appSceneGetDrawnScene() {
  const appSceneUnit_s* drawn = appSceneGetWorkspace()->reallyActiveScene;
  return drawn == nullptr ? nullptr : drawn->scene.get();
}
DETIP_NATIVE(sub_821C9958, appSceneGetDrawnScene);

// appSceneGetDrawnSceneId() (the beta's name; IDA: sceneType): the id of the drawn scene, kAppSceneIdNone without one.
// The original reads the drawn unit's scene unchecked (guest address 4 without a drawn unit); native code takes no
// drawn unit as no scene.
int32_t appSceneGetDrawnSceneId() {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  const appSceneUnit_s* drawn = workspace->reallyActiveScene;
  const appScene_s* scene = drawn == nullptr ? nullptr : drawn->scene.get();
  if (scene == nullptr) {
    return kAppSceneIdNone;
  }
  return ThreadIdOf(workspace, scene);
}
DETIP_NATIVE(sub_821C9980, appSceneGetDrawnSceneId);

// appScenePostDraw(): after the frame is drawn, every loaded scene from the last unit to the first made active in turn:
// a playing scene that is drawn or ticks when inactive flips its toggle and pose index, and after the drawn one the
// 2.5D sprites are cleared. Then the game's post draw callback for the drawn scene (the original reads the drawn unit's
// scene unchecked; native code passes null without a drawn unit).
void appScenePostDraw() {
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  appSceneUnit_s* drawn = workspace->activeScene;
  workspace->reallyActiveScene = drawn;
  for (int i = kAppSceneUnitCount - 1; i >= 0; --i) {
    appSceneUnit_s* unit = &workspace->scenes[i];
    appScene_s* scene = unit->scene;
    if (scene == nullptr) {
      continue;
    }
    workspace->activeScene = unit;
    if ((drawn == unit || unit->tickIfNotActive != 0) && scene->mode == kSceneModePlay) {
      scene->toggleIndex = scene->toggleIndex == 0 ? 1 : 0;
      scene->poseIndex = scene->poseIndex == 0 ? 1 : 0;
      drawn = workspace->reallyActiveScene;
    }
    if (drawn == unit) {
      *draw::draw25dGetSpriteCount() = 0;
    }
  }
  const appSceneCallback postDraw = workspace->postDrawCallback;
  workspace->activeScene = drawn;
  if (postDraw != nullptr) {
    postDraw(drawn == nullptr ? nullptr : drawn->scene.get());
  }
}
DETIP_NATIVE(sub_821C99C8, appScenePostDraw);

// appScenePop(scene, keepJobs): the unit holding scene marked for unloading, the scenes it pushed popped first, the
// scene asked to die and its mode change taken at once; a pending switch to the unit is dropped. Unless keepJobs, every
// loaded scene's render jobs are purged on the way and drawing is skipped for 3 frames. Returns 1 when a unit was
// popped. The original also matches a null scene against the free units (popping every scene without a parent, then
// writing near guest address 0); native code pops nothing for a null scene.
uint32_t appScenePop(appScene_s* scene, uint32_t keepJobs) {
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  uint32_t popped = 0;
  for (appSceneUnit_s& unit : workspace->scenes) {
    if (keepJobs == 0 && unit.scene) {
      rendermanager::rendermanagerSystemPinataPurgeJobsOnSceneDestruct(unit.scene);
      workspace->skipDrawFrames = kSkipDrawFramesOnChange;
    }
    if (scene == nullptr || unit.scene != scene || unit.unload != 0) {
      continue;
    }
    popped |= 1;
    unit.unload = 1;
    for (const appSceneUnit_s& child : workspace->scenes) {
      if (child.parent == scene) {
        appScenePop(child.scene, 0);
      }
    }
    scene::sceneMainSetMode(unit.scene, kSceneModeKill);
    scene::sceneMainTickSceneChanges(unit.scene);
    if (workspace->wantedActiveScene == &unit) {
      workspace->wantedActiveScene = nullptr;
    }
  }
  return popped;
}
DETIP_NATIVE(sub_821C9C38, appScenePop);

// appScenePopSceneId(id): every loaded unit of the id popped. Returns the last pop's result (0 without one).
int32_t appScenePopSceneId(int32_t id) {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  int32_t result = 0;
  for (const appSceneUnit_s& unit : workspace->scenes) {
    if (unit.id == id && unit.scene) {
      result = static_cast<int32_t>(appScenePop(unit.scene, 0));
    }
  }
  return result;
}
DETIP_NATIVE(sub_821C9D60, appScenePopSceneId);

// appScenePush(parent, label, id, startMode, load, makeActive, tickIfNotActive): the next scene set up (label, id,
// mode, parent) and, with load, loaded into a free unit at once. The garden ticks when inactive exactly in a
// multiplayer game. Purges parent's render jobs, skips drawing for 3 frames, clears the loading border's word and calls
// its hook. Returns the loaded scene, else null.
appScene_s* appScenePush(appScene_s* parent, const char* label, int32_t id, int32_t startMode, int32_t load, int32_t makeActive, int32_t tickIfNotActive) {
  if (id == kAppSceneIdGarden) {
    tickIfNotActive = support::IsMultiplayerGame() ? 1 : 0;
  }
  if (parent != nullptr) {
    rendermanager::rendermanagerSystemPinataPurgeJobsOnSceneDestruct(parent);
  }
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  workspace->skipDrawFrames = kSkipDrawFramesOnChange;
  if (IsAidLabel(workspace->nextSceneName)) {
    workspace->nextSceneName[0] = 0;
  }
  libcmt::strncpy_s(workspace->nextSceneName, kAppSceneNameSize, label, kAppSceneNameSize - 1);
  g_sceneChangeState = 0;
  const ui::uiGameSceneChangeHookFunc hook = g_sceneChangeHook;
  if (hook != nullptr) {
    hook();
  }
  appSceneUnit_s& next = workspace->nextScene;
  next.parent = parent;
  next.tickIfNotActive = tickIfNotActive;
  next.scene = nullptr;
  next.unload = 0;
  next.id = id;
  next.startMode = startMode;
  next.makeActive = makeActive;
  if (load != 0) {
    const appSceneUnit_s* unit = meLoadSceneInAvailableUnit(id);
    return unit == nullptr ? nullptr : unit->scene.get();
  }
  return nullptr;
}
DETIP_NATIVE(sub_821C9DC0, appScenePush);

// appSceneLoad(label, id): every scene popped (appScenePopAll, inlined; from the last unit to the first), the ui's
// scene forgotten, and the scene the aid label names pushed alone as id, playing and active, to load at the next scene
// change. Returns what that push returns (null, as it does not load).
appScene_s* appSceneLoad(const char* label, int32_t id) {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  for (int i = kAppSceneUnitCount - 1; i >= 0; --i) {
    const appSceneUnit_s& unit = workspace->scenes[i];
    if (unit.scene && unit.unload == 0) {
      appScenePop(unit.scene, 0);
    }
  }
  if (ui::uiSystemInstGetScene() != nullptr) {
    SetUiScene(nullptr);
  }
  char sceneId[kAppSceneNameSize] = {};
  asset::assetDbFindByHash(sceneId, reinterpret_cast<const uint8_t*>(label));
  return appScenePush(nullptr, sceneId, id, kSceneModePlay, 0, 1, 0);
}
DETIP_NATIVE(sub_821C9EC8, appSceneLoad);

// appSceneGetActiveScene(): the active unit's scene, null without one.
appScene_s* appSceneGetActiveScene() {
  return ActiveSceneOf(appSceneGetWorkspace());
}
DETIP_NATIVE(sub_821C9F78, appSceneGetActiveScene);

// appSceneGetActiveSceneId() (proposed): the id of the active scene, kAppSceneIdNone without one.
uint32_t appSceneGetActiveSceneId() {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  const appScene_s* scene = ActiveSceneOf(workspace);
  if (scene == nullptr) {
    return static_cast<uint32_t>(kAppSceneIdNone);
  }
  return static_cast<uint32_t>(ThreadIdOf(workspace, scene));
}
DETIP_NATIVE(sub_821C9FA0, appSceneGetActiveSceneId);

// appSceneGetCount(): the loaded scenes.
uint32_t appSceneGetCount() {
  uint32_t count = 0;
  for (const appSceneUnit_s& unit : appSceneGetWorkspace()->scenes) {
    if (unit.scene) {
      ++count;
    }
  }
  return count;
}
DETIP_NATIVE(sub_821C9FF0, appSceneGetCount);

// meDemoteCurrentScene(): the active scene told it is no longer active: the game's demoted callback (given the scene's
// label, as the guest passes the scene), the demoted message to its controllers, the ui and its objects, its audio
// paused.
void meDemoteCurrentScene() {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  appScene_s* scene = ActiveSceneOf(workspace);
  if (scene == nullptr) {
    return;
  }
  const appSceneNameCallback demoted = workspace->demotedCallback;
  if (demoted != nullptr) {
    demoted(scene->sceneName);
  }
  appSceneMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgSceneDemoted);
  msg.scene = scene;
  SendToControllers(scene, &msg.header);
  ui::uiSystemMessageHandler(&msg);
  scene::sceneObjMsgSendToAllInScene(scene, &msg.header);
  scene::mePauseSceneAudio(scene, 1);
}
DETIP_NATIVE(sub_821CA050, meDemoteCurrentScene);

// mePromoteCurrentScene(): the active scene told it is active: made the ui's scene, the promoted message to its
// controllers, the ui and its objects, its audio resumed, then the game's promoted callback.
void mePromoteCurrentScene() {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  appScene_s* scene = ActiveSceneOf(workspace);
  if (scene == nullptr) {
    return;
  }
  if (ui::uiSystemInstGetScene() != scene) {
    SetUiScene(scene);
  }
  appSceneMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgScenePromoted);
  msg.scene = scene;
  SendToControllers(scene, &msg.header);
  ui::uiSystemMessageHandler(&msg);
  scene::sceneObjMsgSendToAllInScene(scene, &msg.header);
  scene::mePauseSceneAudio(scene, 0);
  const appSceneCallback promoted = workspace->promotedCallback;
  if (promoted != nullptr) {
    promoted(scene);
  }
}
DETIP_NATIVE(sub_821CA118, mePromoteCurrentScene);

// meNotifyDemotedSceneOfPromotedScene(demoted): demoted's controllers and the ui told which scene is active now.
void meNotifyDemotedSceneOfPromotedScene(appScene_s* demoted) {
  if (demoted == nullptr) {
    return;
  }
  appSceneMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgDemotedSceneOfPromotedScene);
  msg.activeScene = ActiveSceneOf(appSceneGetWorkspace());
  msg.scene = demoted;
  SendToControllers(demoted, &msg.header);
  ui::uiSystemMessageHandler(&msg);
}
DETIP_NATIVE(sub_821CA1F0, meNotifyDemotedSceneOfPromotedScene);

// meLoadSceneInAvailableUnit(id): the next scene moved into the first free unit and loaded there as id; a scene to make
// active demotes the active one, becomes active and is promoted. Returns the unit (the original returns its scene),
// null when every unit is taken.
appSceneUnit_s* meLoadSceneInAvailableUnit(int32_t id) {
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  appSceneUnit_s* unit = nullptr;
  for (appSceneUnit_s& candidate : workspace->scenes) {
    if (!candidate.scene) {
      unit = &candidate;
      break;
    }
  }
  if (unit == nullptr) {
    return nullptr;
  }
  *unit = workspace->nextScene;
  gl::glMemClear1(&workspace->nextScene, 0, static_cast<uint32_t>(sizeof(appSceneUnit_s)));
  asset::assetDbPackageManagerInitLoadUnit(&unit->loadUnit);
  appScene_s* demoted = nullptr;
  if (unit->makeActive != 0) {
    demoted = ActiveSceneOf(workspace);
    meDemoteCurrentScene();
  }
  if (unit->makeActive != 0) {
    workspace->activeScene = unit;
  }
  meLoadSceneIntoUnit(workspace->nextSceneName, id, unit);
  if (unit->makeActive != 0) {
    mePromoteCurrentScene();
    meNotifyDemotedSceneOfPromotedScene(demoted);
  }
  return unit;
}
DETIP_NATIVE(sub_821CA298, meLoadSceneInAvailableUnit);

// meLoadSceneIntoUnit(sceneName, id, unit): a pending video reset made first (the ui rebuilt around it, the camera
// reset), the old assets purged, then the scene created into the unit, the game's load callback run on it and the scene
// asked to load. sceneName (the workspace's nextSceneName, the only caller's) is cleared after.
void meLoadSceneIntoUnit(const char* sceneName, int32_t id, appSceneUnit_s* unit) {
  int32_t* resetPending = video::videoMainGetResetPending();
  if (*resetPending != 0) {
    ui::uiXuiSystem_s* const xui = ui::uiSystemGetInst()->xuiSystem;
    if (xui != nullptr) {
      ui::XuiSystem_c__Kill(xui);
    }
    video::meVideoInit(video::videoMainGetParams());
    ui::uiXuiSystem_s* const rebuilt = ui::uiSystemGetInst()->xuiSystem;
    if (rebuilt != nullptr) {
      ui::uiXuiSystemInit(rebuilt);
    }
    video::videoSafeAreaUpdateFromParams(video::videoMainGetParams());
    *resetPending = 0;
    cam::camMainReset();
  }
  PurgeAndDumpNow();
  audio::audioWavebankUnloadAllUnused();
  appScene_s* scene = scene::sceneCreate(sceneName, id, unit->startMode, 0);
  unit->scene = scene;
  const appSceneCallback load = appSceneGetWorkspace()->sceneLoadCallback;
  if (load != nullptr) {
    load(scene);
  }
  scene::sceneMainSetMode(unit->scene, kSceneModeLoading);
  const_cast<char*>(sceneName)[0] = 0;
}
DETIP_NATIVE(sub_821CA3A0, meLoadSceneIntoUnit);

// meUnloadUnit(unit): the unit's scene killed and destructed while active, the game's kill callback given its label,
// the bundles still loading finished, a scene's own package freed (one named by an asset id), the assets purged and
// the package manager caught up. The game's final kill callback runs when no scene is left. The unit is cleared.
void meUnloadUnit(appSceneUnit_s* unit) {
  char name[kAppSceneNameSize];
  libcmt::strncpy_s(name, kAppSceneNameSize, unit->scene->sceneName, kAppSceneNameSize - 1);
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  appSceneUnit_s* active = workspace->activeScene;
  workspace->activeScene = unit;
  scene::sceneMainKillExitScene(&unit->scene->kill, unit->scene);
  scene::sceneMainDestruct(unit->scene);
  const appSceneNameCallback kill = workspace->sceneKillCallback;
  workspace->activeScene = active;
  if (kill != nullptr) {
    kill(name);
  }
  unit->scene = nullptr;
  while (asset::assetDbBundleBundlesWaitingToBeLoaded() != 0) {
    asset::assetDbBundleLoadTick();
    fs::fsTick();
  }
  if (IsAidLabel(name)) {
    uint8_t aid[asset::kAidSize];
    asset::statsCommonGetStatsAidFromTag(name, aid);
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit->loadUnit);
  }
  PurgeAndDumpNow();
  asset::assetDbPackageManagerWorkspace_s* packages = asset::assetDbPackageManagerGetWorkspace();
  while (packages->packagesOpened > packages->packagesLoaded) {
    asset::assetDbPackageManagerTick();
    fs::fsTick();
  }
  asset::meRemoveOldBundles(packages);
  if (workspace->activeScene == unit) {
    workspace->activeScene = nullptr;
  }
  if (appSceneGetCount() == 0) {
    const appSceneNameCallback finalKill = workspace->sceneFinalKillCallback;
    if (finalKill != nullptr) {
      finalKill(name);
    }
  }
  gl::glMemClear1(unit, 0, static_cast<uint32_t>(sizeof(appSceneUnit_s)));
}
DETIP_NATIVE(sub_821CA4E0, meUnloadUnit);

// appSceneTickSceneChanges(): a wanted switch of the active unit made (demote, switch, promote, notify), then every
// unit marked for unloading unloaded, last to first, with the pad manager's end of scene flags up meanwhile. When the
// active scene went, the parent of the unloaded unit becomes active (else any loaded scene) and is promoted. Finally
// the next scene is loaded when its label is an asset id, or when nothing is active and no save is loading.
void appSceneTickSceneChanges() {
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  if (workspace->wantedActiveScene) {
    appScene_s* demoted = ActiveSceneOf(workspace);
    meDemoteCurrentScene();
    appSceneUnit_s* wanted = workspace->wantedActiveScene;
    workspace->wantedActiveScene = nullptr;
    workspace->activeScene = wanted;
    mePromoteCurrentScene();
    meNotifyDemotedSceneOfPromotedScene(demoted);
  }
  bool flagged = false;
  for (int i = kAppSceneUnitCount - 1; i >= 0; --i) {
    appSceneUnit_s* unit = &workspace->scenes[i];
    if (unit->unload == 0) {
      continue;
    }
    appScene_s* parent = unit->parent;
    if (!flagged) {
      SetEndOfSceneFlags(1);
      flagged = true;
    }
    const bool wasActive = appSceneGetActiveScene() == unit->scene;
    meUnloadUnit(unit);
    if (!wasActive) {
      continue;
    }
    // The parent first, then any loaded scene.
    appSceneUnit_s* found = nullptr;
    workspace->activeScene = nullptr;
    for (int pass = 0; pass < 2 && found == nullptr; ++pass) {
      for (int j = kAppSceneUnitCount - 1; j >= 0; --j) {
        appSceneUnit_s* candidate = &workspace->scenes[j];
        if (candidate->scene && (parent == nullptr || candidate->scene == parent)) {
          found = candidate;
          workspace->reallyActiveScene = found;
          workspace->activeScene = found;
          break;
        }
      }
      parent = nullptr;
    }
    mePromoteCurrentScene();
  }
  if (flagged) {
    SetEndOfSceneFlags(0);
  }
  if (IsAidLabel(workspace->nextSceneName) || (serialise::serialiseManagerGetBusy() == 0 && ActiveSceneOf(workspace) == nullptr)) {
    meLoadSceneInAvailableUnit(workspace->nextScene.id);
  }
}
DETIP_NATIVE(sub_821CA650, appSceneTickSceneChanges);

// appSceneWorkspace_Serialise(stream, workspace): the units' addresses, the active, drawn and wanted units and the
// main draw passes flag. A read makes the garden's unit active, drawn and wanted (in the live workspace). Returns 1.
int32_t appSceneWorkspace_Serialise(serialise::serialiseStream_s* stream, appSceneWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(appSceneWorkspace_s)));
  for (appSceneUnit_s& unit : workspace->scenes) {
    serialiseStreamRW_AddressX(stream, &unit, "scenes");
  }
  RWPointer(stream, &workspace->activeScene, "activeScene");
  RWPointer(stream, &workspace->reallyActiveScene, "reallyActiveScene");
  RWPointer(stream, &workspace->wantedActiveScene, "wantedActiveScene");
  RWBool(stream, &workspace->mainDrawPassesEnabled, "mainDrawPassesEnabled");
  if (stream->streamType == kStreamRead) {
    appSceneWorkspace_s* live = appSceneGetWorkspace();
    appSceneUnit_s* garden = UnitOfThread(live, kAppSceneIdGarden);
    if (garden != nullptr) {
      live->activeScene = garden;
      live->reallyActiveScene = garden;
      live->wantedActiveScene = garden;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_821CA808, appSceneWorkspace_Serialise);

// appSceneUnit_Serialise(stream, unit): parent, scene, the unload and tick flags, the id and the onInit structure
// (makeActive, startMode). The id and startMode results are not kept as the stream's success. When onInit is missing a
// read clears it; the stream fails either way. Returns 1.
int32_t appSceneUnit_Serialise(serialise::serialiseStream_s* stream, appSceneUnit_s* unit) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(appSceneUnit_s)));
  RWPointer(stream, &unit->parent, "parent");
  RWPointer(stream, &unit->scene, "scene");
  RWBool(stream, &unit->unload, "unload");
  RWBool(stream, &unit->tickIfNotActive, "tickIfNotActive");
  RWIntLeaveSuccess(stream, &unit->id, "id");
  // onInit: makeActive and startMode, two words.
  constexpr uint32_t kOnInitSize = static_cast<uint32_t>(sizeof(unit->makeActive) + sizeof(unit->startMode));
  if (serialiseStreamRW_BeginStructureX(stream, &unit->makeActive, "onInit", kOnInitStructureType, 0) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, kOnInitSize);
    RWBool(stream, &unit->makeActive, "makeActive");
    RWIntLeaveSuccess(stream, &unit->startMode, "startMode");
    serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  if (stream->streamType == kStreamRead) {
    unit->makeActive = 0;
    unit->startMode = 0;
  }
  stream->success = 0;
  return 1;
}
DETIP_NATIVE(sub_821CA960, appSceneUnit_Serialise);

// appSceneSwitchToThread(id): the first loaded unit of the id not being unloaded becomes active at the next
// appSceneTickSceneChanges. Every loaded scene's render jobs up to it are purged. Returns 1 when one was found.
int32_t appSceneSwitchToThread(int32_t id) {
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  for (appSceneUnit_s& unit : workspace->scenes) {
    if (unit.scene) {
      rendermanager::rendermanagerSystemPinataPurgeJobsOnSceneDestruct(unit.scene);
    }
    if (unit.id == id && unit.unload == 0) {
      workspace->wantedActiveScene = &unit;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_821CABE0, appSceneSwitchToThread);

// appSceneGetThreadWorkspace(id): the scene of the first unit of the id, null when none has it.
appScene_s* appSceneGetThreadWorkspace(int32_t id) {
  const appSceneUnit_s* unit = UnitOfThread(appSceneGetWorkspace(), id);
  return unit == nullptr ? nullptr : unit->scene.get();
}
DETIP_NATIVE(sub_821CAC58, appSceneGetThreadWorkspace);

// appSceneGetThreadId(scene): the id of scene's unit, kAppSceneIdNone for none or an unknown scene.
int32_t appSceneGetThreadId(const appScene_s* scene) {
  if (scene == nullptr) {
    return kAppSceneIdNone;
  }
  return ThreadIdOf(appSceneGetWorkspace(), scene);
}
DETIP_NATIVE(sub_821CAC90, appSceneGetThreadId);

// appSceneIsThreadId(scene, id): whether appSceneGetThreadId(scene) is id.
bool appSceneIsThreadId(const appScene_s* scene, int32_t id) {
  if (scene == nullptr) {
    return id == kAppSceneIdNone;
  }
  return ThreadIdOf(appSceneGetWorkspace(), scene) == id;
}
DETIP_NATIVE(sub_821CACD0, appSceneIsThreadId);

// appSceneGetParentScene(scene): the parent of the first unit with scene's id, null when there is none.
appScene_s* appSceneGetParentScene(const appScene_s* scene) {
  if (scene == nullptr) {
    return nullptr;
  }
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  for (const appSceneUnit_s& holder : workspace->scenes) {
    if (holder.scene.get() != scene) {
      continue;
    }
    const int32_t id = holder.id;
    if (id == kAppSceneIdNone) {
      return nullptr;
    }
    const appSceneUnit_s* unit = UnitOfThread(workspace, id);
    return unit == nullptr ? nullptr : unit->parent.get();
  }
  return nullptr;
}
DETIP_NATIVE(sub_821CAD28, appSceneGetParentScene);

// appSceneIsScenePackageLoaded(scene): whether scene's package is loaded (1 for an unknown scene). Counts the unit's net
// sync wait down by the frame's time; with acks outstanding a loaded package counts only once the wait ran out (a NaN
// wait counts as run out). A unit no other box asked for (net sync player 254) answers whether it finished loading.
int32_t appSceneIsScenePackageLoaded(appScene_s* scene) {
  for (appSceneUnit_s& unit : appSceneGetWorkspace()->scenes) {
    if (unit.scene != scene) {
      continue;
    }
    uint8_t aid[asset::kAidSize];
    asset::statsCommonGetStatsAidFromTag(scene->sceneName, aid);
    asset::assetDbPackageManagerLoadUnit_s& load = unit.loadUnit;
    if (load.netSyncPlayer == asset::kNoNetSyncPlayer) {
      return load.finishedLoading;
    }
    const float hold = load.netSyncTimer - gl::glTickerGetWorkspace()->secs;
    const int32_t finished = load.finishedLoading;
    load.netSyncTimer = hold;
    if (finished == 0) {
      return 0;
    }
    if (load.netSyncAcks == 0 || !(hold > kHoldExpired)) {
      return 1;
    }
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_821CADA0, appSceneIsScenePackageLoaded);

// appScenePauseAllScenes(): every loaded scene asked to pause, first unit to last.
void appScenePauseAllScenes() {
  for (const appSceneUnit_s& unit : appSceneGetWorkspace()->scenes) {
    if (unit.scene) {
      scene::sceneMainSetMode(unit.scene, kSceneModePause);
    }
  }
}
DETIP_NATIVE(sub_821CAE78, appScenePauseAllScenes);

// appSceneUnpauseAllScenes() (proposed for this retail function: its body is the beta's appSceneUnpauseAllScenes,
// which IDA's name gives 821CB128): every loaded scene that is paused or about to pause asked to play.
void appSceneUnpauseAllScenes() {
  for (const appSceneUnit_s& unit : appSceneGetWorkspace()->scenes) {
    if (unit.scene && scene::sceneMainIsPausedOrAboutToPauseButNotAboutToPlay(unit.scene) != 0) {
      scene::sceneMainSetMode(unit.scene, kSceneModePlay);
    }
  }
}
DETIP_NATIVE(sub_821CB040, appSceneUnpauseAllScenes);

// appSceneUnpauseAllScenesAfterGuide() (proposed; IDA: appSceneUnpauseAllScenes): the guide's pause flag of every
// loaded scene cleared (not the ui master's), and those paused or about to pause asked to play unless still paused for
// another reason.
void appSceneUnpauseAllScenesAfterGuide() {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  for (const appSceneUnit_s& unit : workspace->scenes) {
    appScene_s* scene = unit.scene;
    if (scene == nullptr) {
      continue;
    }
    if (ThreadIdOf(workspace, scene) != kAppSceneIdUIMaster) {
      scene->pausedByGuide = 0;
    }
    if (scene::sceneMainIsPausedOrAboutToPauseButNotAboutToPlay(scene) == 0 || scene::sceneMainIsPausedBySystem(scene) != 0) {
      continue;
    }
    scene::sceneMainSetMode(scene, kSceneModePlay);
  }
}
DETIP_NATIVE(sub_821CB128, appSceneUnpauseAllScenesAfterGuide);

// appSceneUnpauseAllScenesAfterNoController() (proposed; IDA: appSceneUnpauseAllScenes): the missing controller's pause
// flag of every loaded scene cleared (not the ui master's); unless the app's pause holds the game (its mode 2), those
// paused or about to pause asked to play unless still paused for another reason.
void appSceneUnpauseAllScenesAfterNoController() {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  const int32_t pauseMode = appMainGetPauseMode();
  for (const appSceneUnit_s& unit : workspace->scenes) {
    appScene_s* scene = unit.scene;
    if (scene == nullptr) {
      continue;
    }
    if (ThreadIdOf(workspace, scene) != kAppSceneIdUIMaster) {
      scene->pausedByController = 0;
    }
    if (pauseMode == kPauseModePaused) {
      continue;
    }
    if (scene::sceneMainIsPausedOrAboutToPauseButNotAboutToPlay(scene) == 0 || scene::sceneMainIsPausedBySystem(scene) != 0) {
      continue;
    }
    scene::sceneMainSetMode(scene, kSceneModePlay);
  }
}
DETIP_NATIVE(sub_821CB270, appSceneUnpauseAllScenesAfterNoController);

// appSceneSetModeAllScenes(mode): every loaded scene asked for mode, first unit to last.
void appSceneSetModeAllScenes(int32_t mode) {
  for (const appSceneUnit_s& unit : appSceneGetWorkspace()->scenes) {
    if (unit.scene) {
      scene::sceneMainSetMode(unit.scene, mode);
    }
  }
}
DETIP_NATIVE(sub_821CB3A0, appSceneSetModeAllScenes);

// appSceneIsKeepingGardenTicking(scene) (proposed): 1 while the garden keeps ticking under child scenes and scene is the
// active garden.
int32_t appSceneIsKeepingGardenTicking(appScene_s* scene) {
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  if (workspace->gardenTickEnabled == 0) {
    return 0;
  }
  const int32_t id = scene == nullptr ? kAppSceneIdNone : ThreadIdOf(workspace, scene);
  const appSceneUnit_s* unit = UnitOfThread(workspace, id);
  return workspace->activeScene == unit && id == kAppSceneIdGarden ? 1 : 0;
}
DETIP_NATIVE(sub_821CB5F0, appSceneIsKeepingGardenTicking);

// appSceneKeepGardenTicking(scene) (proposed): called while a child scene loads: at most every 1/30 s the garden scene
// is ticked and post ticked as the active one, and a multiplayer host runs its live ticks. Does nothing for a scene
// without parent, while disabled or already in progress. The original reads the session's member count from near
// guest address 0 when there is no current session, and ticks the scene of guest address 4 when no unit has the
// garden's id; native code takes those as no members and no garden to tick.
void appSceneKeepGardenTicking(appScene_s* scene) {
  if (scene == nullptr) {
    return;
  }
  appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  if (workspace->gardenTickInProgress != 0 || workspace->gardenTickEnabled == 0) {
    return;
  }
  if (appSceneGetParentScene(scene) == nullptr) {
    return;
  }
  const appSceneUnit_s* gardenUnit = UnitOfThread(workspace, kAppSceneIdGarden);
  const appScene_s* garden = gardenUnit == nullptr ? nullptr : gardenUnit->scene.get();
  bool host = false;
  bool tick = true;
  if (live::liveSessionInstIsActive(kGardenTickSession) != 0) {
    const int32_t multiplayer = live::liveSessionInstIsMultiplayerGame(kGardenTickSession);
    const live::liveSessionInst_s* session = live::liveSessionsGetCurrent();
    const bool hasPlayers = session != nullptr && live::liveSessionInstGetMemberCount(session) > 0;
    host = multiplayer != 0 && hasPlayers && live::liveSessionInstIsHosting(kGardenTickSession) != 0;
    tick = host;
  } else {
    tick = false;
  }
  const int64_t elapsed = static_cast<int64_t>(platform::GameNow()) - workspace->gardenTickLast;
  const float seconds = static_cast<float>(static_cast<double>(elapsed) / static_cast<double>(platform::kTicksPerSecond));
  if (!(seconds < kGardenTickInterval) && tick) {
    const int32_t id = garden == nullptr ? kAppSceneIdNone : ThreadIdOf(workspace, garden);
    appSceneUnit_s* unit = UnitOfThread(workspace, id);
    appSceneUnit_s* active = workspace->activeScene;
    workspace->activeScene = unit;
    workspace->gardenTickInProgress = 1;
    workspace->gardenTickLast = static_cast<int64_t>(platform::GameNow());
    appScene_s* ticked = unit == nullptr ? nullptr : unit->scene.get();
    if (ticked != nullptr) {
      scene::sceneMainTickScene(ticked);
    }
    workspace->activeScene = active;
    if (ticked != nullptr) {
      scene::sceneMainPostTickScene(ticked);
    }
  }
  if (host) {
    workspace->gardenTickInProgress = 1;
    live::liveMainTick(0);
    live::liveMainTickPostScene(0);
  }
  workspace->gardenTickInProgress = 0;
}
DETIP_NATIVE(sub_821CB680, appSceneKeepGardenTicking);

// appSceneSendMsgToAllSceneControllersInAllScenes(msg): msg to every controller of every loaded scene, last unit to
// first, then to the ui.
void appSceneSendMsgToAllSceneControllersInAllScenes(obj::objMsg_s* msg) {
  const appSceneWorkspace_s* workspace = appSceneGetWorkspace();
  for (int i = kAppSceneUnitCount - 1; i >= 0; --i) {
    appScene_s* scene = workspace->scenes[i].scene;
    if (scene != nullptr) {
      SendToControllers(scene, msg);
    }
  }
  ui::uiSystemMessageHandler(msg);
}
DETIP_NATIVE(sub_821CB878, appSceneSendMsgToAllSceneControllersInAllScenes);

}  // namespace detip::native::app
