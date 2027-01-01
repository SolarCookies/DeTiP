// scene_main_pinata, native: the pinata game's side of a scene: its hooks into the app installed, the game's settings
// reset, one tick of play, the garden finished after the background, the food sources' memory, the strategy tables,
// the astar flushed after a tick, and the render manager the pinata workspace keeps.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>

#include "game/asset/asset.h"
#include "game/award/award.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata.h"
#include "game/asset/asset_pending.h"  // game::gameAssetRefGetAid
#include "game/scene/scene_pinata_pending.h"
#include "game/scene/scene_types.h"
#include "game/table/table.h"
#include "ml/ml_fpu.h"
#include "core/native.h"
#include "core/profile.h"

namespace detip::native::scene {

namespace {

// The scene the game boots into, loaded as the game scene (appSceneId_e 22).
constexpr const char* kBootToThisScene = "boottothissceneinrelease";  // 0x8213CA38
constexpr int32_t kAppSceneIdGame = 22;

// The award categories asset, kept open: its entries are 64 bytes on the guest.
constexpr const char* kAwardCategoriesRef = "awardCategories";  // 0x8212AEF0

// The players' session keys, all cleared.
constexpr int kPlayerKeyCount = 13;
constexpr uint8_t kNoPlayer = 0xFE;

// The imap system's items updated a tick.
constexpr uint16_t kImapItemsPerTick = 30;

// The message to the render thread that starts it (thread 2).
constexpr uint32_t kMsgRenderStart = 9;
constexpr uint32_t kThreadRender = 2;

// The partition's cube grid: an edge of 256 at init, 64 with the garden's box once the garden is known; the box's half
// width a fifth of the way from the garden's to the forest's, its half height 128.
constexpr int32_t kCubeSizeInit = 256;
constexpr int32_t kCubeSizeGarden = 64;
constexpr float kForestShare = 0.2f;        // 0x820C92DC
constexpr float kWorldHalfHeight = 128.0f;  // 0x82161134

// The scene timer's ticks a second (60 less one ulp, 0x821612C8).
constexpr float kTicksPerSecond = 59.99999618530273f;

// The app's scene units and the types the play tick looks for.
constexpr uint32_t kAppSceneUnitCount = 5;
constexpr int32_t kAppSceneIdGarden = 1;

// The network package units' member for none.
constexpr uint8_t kNoMember = 254;

// The kinds of scene whose drawn scene ticks the vision card (retail's jump table on kind - 1: 1, 18 and 36 to 44).
constexpr uint32_t kVisionKindLast = 43;
constexpr uint32_t kVisionKindGarden = 0;
constexpr uint32_t kVisionKindGardenAlt = 17;
constexpr uint32_t kVisionKindFirstRange = 35;

// The object class of a pinatabg (the garden's background).
constexpr uint32_t kObjDefPinataBg = 23;

// The serialise manager's stage from which the garden is one a save had.
constexpr int32_t kSerialiseStageFromSave = 2;

// The food source page lists: blocks taken 20 at a time from a container made for 1024.
constexpr uint32_t kFoodSourceContainerBlocks = 1024;
constexpr uint32_t kFoodSourceAllocBlocks = 20;

// What sceneMainPinataReset puts back.
constexpr int32_t kCameraResetWordA = 3;
constexpr int32_t kCameraResetWordB = 5;
constexpr float kDefaultRange = 40.0f;    // 0x820E6E9C
constexpr int32_t kDefaultCount = 25;
constexpr float kDefaultSeconds = 25.0f;  // 0x8212D030

// The app callbacks the guest fills with its empty function (emptyFunction, sub_8249E9D0). A native slot has its own
// signature, so these stand in for it.
void NothingForScene([[maybe_unused]] app::appScene_s* scene) {}
void NothingForSceneName([[maybe_unused]] const char* sceneName) {}

// The Xbox Live systems' callbacks take nothing; the app slots they fill pass the scene.
void LiveSystemsTick([[maybe_unused]] app::appScene_s* scene) {
  award::meLiveSystemsTickCallback();
}
void LiveSystemsCallLastSlot([[maybe_unused]] app::appScene_s* scene) {
  award::meLiveSystemsCallLastSlot();
}

// Whether the garden has a size, as the original tests it: its int size turned float, above 0.
bool GardenHasSize(const garden::gardenMain_s* garden) {
  return static_cast<float>(garden::gardenMainGetSize(garden)) > 0.0f;
}

// A scene controller by its link in the scene's controller list, and its class's function table.
sceneControlObjInst_s* ControllerOfLink(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(sceneControlObjInst_s, listNode));
}
const sceneControlObjFunc_s* ControllerClass(const sceneControlObjInst_s* controller) {
  return reinterpret_cast<const sceneControlObjFunc_s*>(controller->objInstance.func.get());
}

// The scene of the app's garden unit (the first unit of type 1), null when there is none.
app::appScene_s* GardenUnitScene() {
  for (uint32_t unit = 0; unit < kAppSceneUnitCount; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == kAppSceneIdGarden) {
      return app::appSceneWorkspaceGetUnitScene(unit);
    }
  }
  return nullptr;
}

// Each loaded network package tells its member once, after its delay when it has one. Stage 1 reads the units' fields
// by their guest offsets from 0x83D27E24 (each unit's +0x1C4): the aid at -28, finishedLoading at -448, the package id
// at -444, the acks at -4, the timer at +0, the member at +4, the remote unit at +8 and the sent flag at +12.
void AcknowledgePackageLoads() {
  asset::assetDbPackageManagerNetSyncWorkspace_s* const netSync = asset::assetDbPackageManagerGetNetSyncWorkspace();
  for (asset::assetDbPackageManagerLoadUnit_s& unit : netSync->dynamicPackages) {
    if (asset::LoadAid(unit.aidHash) == 0) {
      continue;
    }
    const uint8_t member = unit.netSyncPlayer;
    const int32_t pending = unit.finishedLoading;
    if (member == kNoMember) {
      if (pending == 0) {
        continue;
      }
    } else {
      const float left = unit.netSyncTimer - gl::glTickerGetSecs();
      unit.netSyncTimer = left;
      if (pending == 0 || (unit.netSyncAcks != 0 && left > 0.0f)) {
        continue;
      }
    }
    if (unit.netSyncRemoteSpare != 0) {
      continue;
    }
    const uint32_t key = live::liveSessionGetCurrentKey();
    asset::assetDbPackageManagerNetSyncSendLoadComplete(key, member, static_cast<uint32_t>(unit.requiredPackageId), unit.netSyncRemoteUnit);
    unit.netSyncRemoteSpare = 1;
  }
}

// The animation manager's list of this tick animated and their models ticked; the turn flips.
void AnimateRenderTurn(scenePinataRenderJobs_s* jobs) {
  DETIP_ZONE("AnimateRenderTurn");
  const int32_t turn = jobs->curTickList;
  const ds::dsList2_s* const list = jobs->avatarLists[turn];
  const uint8_t* const top = list->top;
  for (const uint8_t* entry = list->base; entry < top; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    avatar::avatarInst_s* const avatar = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry);
    if (avatar::avatarInstGetScene(avatar) == nullptr) {
      continue;
    }
    model::modelInst_s* const model = avatar::avatarInstGetModel(avatar);
    avatar::avatarAnimUpdateAnimation(avatar);
    avatar::avatarSkeletonTick(avatar);
    avatar::avatarAnimBuildAnimation(avatar);
    avatar::avatarModelTick(avatar);
    model::modelInstRequestPoseCopy(model);
  }
  int32_t next = turn + 1;
  if (!(next < kScenePinataRenderTurns)) {
    next = 0;
  }
  jobs->curTickList = next;
}

// One of the food sources' page lists: its container made for 1024 blocks, empty, taking 20 blocks at a time.
void ConstructFoodSourceList(ds::dsPageList_s* list, uint32_t blockSize) {
  ds::dsMemoryContainerConstruct(&list->memoryContainer, blockSize * kFoodSourceContainerBlocks);
  list->freeListSentinel.first = nullptr;
  list->freeListSentinel.last = nullptr;
  list->blockSize = blockSize;
  list->numFreeBlocks = 0;
  list->memoryContainer.allocSize = blockSize * kFoodSourceAllocBlocks;
}

// The imap system's word at +28 (nonzero while a swap is pending), which the imap module leaves unnamed (unknown_1C).
uint32_t ImapSwapPending(const imap::imapSystem_s* system) {
  uint32_t pending = 0;
  std::memcpy(&pending, system->unknown_1C, sizeof(pending));
  return pending;
}

// The render manager the pinata workspace keeps, null without the workspace.
rendermanager::rendermanagerScreenMaskManager_s* RenderManager(const app::appScene_s* scene) {
  const scenePinata_s* const pinata = scene->game;
  return pinata != nullptr ? pinata->screenMasks.get() : nullptr;
}

}  // namespace

// sceneMainPinataInit(): the pinata game's hooks into the app and the scene installed (no astar preprocessing, its own
// visibility tests, the partition's first cube size), the award categories opened and kept, every player key cleared,
// the imap system started at 30 items a tick, and the render thread started.
void sceneMainPinataInit() {
  app::appSceneCallbacks_s* const callbacks = app::appSceneGetCallbacks();
  sceneAStarPreProcess_s* const preProcess = sceneAStarGetPreProcess();
  scenePartitionCubeStaticWorkspace_s* const cube = scenePartitionCubeGetStaticWorkspace();
  sceneVisibilityStaticWorkspace_s* const visibility = sceneVisibilityGetStaticWorkspace();
  callbacks->sceneLoadCallback = app::meSceneLoadCallback;
  callbacks->sceneKillCallback = NothingForSceneName;
  callbacks->initCallback = app::meAppInitCallback;
  callbacks->tickCallback = app::meAppTickCallback;
  callbacks->preDrawCallback = NothingForScene;
  callbacks->sceneFinalKillCallback = NothingForSceneName;
  callbacks->drawCallback = LiveSystemsCallLastSlot;
  callbacks->promotedCallback = award::meSceneLoadCallback;
  callbacks->postTickCallback = LiveSystemsTick;
  callbacks->demotedCallback = award::meSceneKillCallback;
  preProcess->extendEdges = 0;
  callbacks->postDrawCallback = NothingForScene;
  preProcess->solidifyIsolatedNodes = 0;
  cube->cubeSize = kCubeSizeInit;
  preProcess->increaseOutermostCost = 0;
  preProcess->breakByHeight = 0;
  visibility->checkFn = sceneVisibilityAStarCheck;
  visibility->checkWithExclusionsFn = sceneVisibilityAStarCheckWithExclusions;
  visibility->checkExFn = sceneVisibilityAStarCheckEx;
  cube->worldHalfWidth = 0.0f;
  cube->worldHalfHeight = 0.0f;
  visibility->checkFromAvatarFn = sceneVisibilityAStarCheckFromAvatar;
  visibility->checkFromNodeFn = sceneVisibilityAStarCheckFromNode;
  visibility->checkCylinderVisibileFn = sceneVisibilityAStarIsCylinderVisible;

  // The award categories: the asset's data and its entries (its virtual and physical bytes in 64 byte entries).
  uint8_t aid[asset::kAidSize] = {};
  game::gameAssetRefGetAid(kAwardCategoriesRef, aid);
  auto* const table = static_cast<award::awardCategoryTable_s*>(asset::assetManOpen_821D1CD0(aid));
  award::awardCategoryWorkspace_s* const categories = award::awardCategoryGetWorkspace();
  categories->categories = table != nullptr ? table->categories.data() : nullptr;
  categories->numCategories = table != nullptr ? static_cast<int32_t>(table->categories.size()) : 0;
  uint8_t* const playerKeys = garden::gardenMainGetPlayerKeys();
  for (int i = 0; i < kPlayerKeyCount; ++i) {
    playerKeys[i] = kNoPlayer;
  }

  imap::imapSystemInitialise();
  imap::imapSystem_s* const imapSystem = imap::imapSystemGetWorkspace();
  {
    const std::lock_guard<std::recursive_mutex> lock(imapSystem->section);
    imapSystem->updateRate = kImapItemsPerTick;
  }

  // The render thread: its lock made once (a mutex needs no making), then the message that starts it, carrying the
  // lock, sent.
  rendermanager::rendermanagerSyncFlags_s* const sync = rendermanager::rendermanagerGetSyncFlags();
  if (sync->sectionMade == 0) {
    sync->sectionMade = 1;
  }
  sync->synced = 0;
  thread::threadMsg_s* msg = nullptr;
  thread::threadMsgCreate(kMsgRenderStart, kThreadRender, &msg);
  *static_cast<Ptr<std::recursive_mutex>*>(thread::threadMsgGetPayload(msg)) = &sync->section;
  thread::threadMsgSend(msg);
  sync->started = 1;
}
DETIP_NATIVE(sub_8253AB70, sceneMainPinataInit);

// sceneMainPinataTickPlay(scene): one tick of play: the scene timer stepped, the cutscene, the controllers (tick and
// post tick around the avatars), the garden's modules and players, on the garden's own scene the imaps, the mate sync
// and the network package acknowledgements, the vision on the drawn scene of some kinds, one of the two turns of
// avatars animated, then the animation jobs, the sky dome and the effects.
void sceneMainPinataTickPlay(app::appScene_s* scene) {
  DETIP_ZONE("sceneMainPinataTickPlay");
  sceneTimerWorkspace_s* const timer = &scene->timer;
  scenePinata_s* const pinata = scene->game;
  const float countdown = timer->pauseTimer;
  const float delta = timer->scale * gl::glTickerGetSecs();
  if (countdown > 0.0f) {
    const float left = countdown - delta;
    timer->pauseTimer = left;
    if (!(left > 0.0f)) {
      timer->pauseTimer = 0.0f;
    }
  }
  const float ticks = timer->timeStep.remainder + delta * kTicksPerSecond;
  const int32_t whole = ml::fpu::ConvertToInt32TowardZero(ticks);
  timer->timeStep.count = whole;
  timer->timeStep.remainder = ticks - static_cast<float>(whole);
  cutscene::sceneCutsceneTick(&scene->cutscene);

  // Controllers, then avatars (the tick tree's roots with their children, then the backgrounds), then the controllers'
  // post tick; each list reads its next link before the call. (The blocks only scope the profiler's zones.)
  {
    DETIP_ZONE("controllers tick");
    for (ds::dsLinkedListNode_s* link = scene->control.sentinel.nextPtr; link != nullptr;) {
      sceneControlObjInst_s* const controller = ControllerOfLink(link);
      link = link->nextPtr;
      ControllerClass(controller)->tick(controller);
    }
  }
  {
    DETIP_ZONE("tick tree");
    for (ds::dsTreeNode_s* node = scene->obj.tickTreeSentinel.childPtr; node != nullptr;) {
      ds::dsTreeNode_s* const next = node->nextSiblingPtr;
      meTickOneAvatar(avatar::avatarInstFromTickTreeNode(node), scene);
      ds::dsTreeNode_s* const child = node->childPtr;
      if (child != nullptr) {
        meTickTree(child, scene);
      }
      node = next;
    }
    for (ds::dsLinkedListNode_s* node = scene->obj.backgroundListSentinel.nextPtr; node != nullptr;) {
      avatar::avatarInst_s* const background = avatar::avatarInstFromSceneListNode(node);
      node = node->nextPtr;
      meTickOneAvatar(background, scene);
    }
  }
  {
    DETIP_ZONE("controllers post tick");
    for (ds::dsLinkedListNode_s* link = scene->control.sentinel.nextPtr; link != nullptr;) {
      sceneControlObjInst_s* const controller = ControllerOfLink(link);
      link = link->nextPtr;
      ControllerClass(controller)->postSceneObjTick(controller);
    }
  }

  garden::gardenMain_s* const garden = pinata->garden;
  if (GardenHasSize(garden)) {
    DETIP_ZONE("garden tick");
    garden::gardenPerimeterTick(garden);
    scenePinataFencePanelsUpdateAllNodeRadii(garden::gardenMainGetFencePanels(garden));
    scenePinataTriggerTick(garden::gardenMainGetTriggers(garden));
    support::supportPinataLabelWorkspace_s* labels = garden->label;
    if (labels == nullptr) {
      labels = garden->mainLabel;
    }
    if (labels != nullptr) {
      support::supportPinataLabelWorkspaceTick(labels);
    }
    support::supportPinataTimeTick(garden::gardenMainGetClockState(garden));
    player::playerMainTickAllPlayers(garden);
    if (garden::gardenMainWidthResetFlag(garden) != 0) {
      garden::gardenMainWidthResetFlag(garden) = 0;
    }
    const pinata::pinataClockState_s* const clock = garden::gardenMainGetClockState(garden);
    if (clock != nullptr) {
      garden::gardenMainPlayedSeconds(garden) = pinata::pinataClockStateGetTickSeconds(clock) + garden::gardenMainPlayedSeconds(garden);
    }
  }

  // The garden's own scene.
  if (GardenUnitScene() == scene) {
    DETIP_ZONE("garden scene imap tick");
    scenePinataIMapTick(scene->game->iMap);
    imap::imapSystem_s* const imapSystem = imap::imapSystemGetWorkspace();
    if (ImapSwapPending(imapSystem) == 0) {
      const std::lock_guard<std::recursive_mutex> lock(imapSystem->section);
      imap::meSwapCompletedImaps();
      imap::meUpdateImapItems(scene);
    }
    entity::scenecontrol::entitySceneControlPinataMateNetSyncTick();
    AcknowledgePackageLoads();
  }

  // The vision ticks for the drawn scene of some kinds.
  app::appScene_s* const pinataScene = pinata->scene;
  const uint32_t index = static_cast<uint32_t>(app::appSceneGetId(pinataScene) - 1);
  if (index <= kVisionKindLast && (index == kVisionKindGarden || index == kVisionKindGardenAlt || index >= kVisionKindFirstRange)) {
    if (app::appSceneGetIsTheDrawnScene(pinataScene) != 0) {
      ui::meVisionTick(pinataScene);
    }
  }

  scenePinataRenderJobs_s* const jobs = &pinata->renderJobs;
  if (jobs->totalNumAvatars > 0) {
    AnimateRenderTurn(jobs);
  }
  avatar::meTickAnim(reinterpret_cast<avatar::avatarAnimManagerWorkspace_s*>(jobs));
  sceneSkyDomeTick(&scene->skydome);
  sceneEffectsTick(&scene->effect);
}
DETIP_NATIVE(sub_8253ADC0, sceneMainPinataTickPlay);

// sceneMainPinataResetToStartOfGame(): the scene to boot into loaded as the game scene.
void sceneMainPinataResetToStartOfGame() {
  uint8_t aid[asset::kAidSize] = {};
  game::gameAssetRefGetAid(kBootToThisScene, aid);
  // The two words stage 1 passes after the id are registers appSceneLoad never reads.
  app::appSceneLoad(reinterpret_cast<const char*>(aid), kAppSceneIdGame);
}
DETIP_NATIVE(sub_8253B2A0, sceneMainPinataResetToStartOfGame);

// sceneMainPinataMakeAfterBackgroundImmediate(scene): for a garden with a size, the partition's cubes made 64 wide
// over a box a fifth of the way from the garden's fixed half width to the forest's, 128 high.
void sceneMainPinataMakeAfterBackgroundImmediate(app::appScene_s* scene) {
  garden::gardenMain_s* const garden = scene->game->garden;
  if (!GardenHasSize(garden)) {
    return;
  }
  const float start = static_cast<float>(garden::gardenMainGetPerimeterFixedHalfWidth(garden));
  const int32_t halfWidth = garden::meCalculateForestHalfWidth(garden);
  scenePartitionCubeStaticWorkspace_s* const cube = scenePartitionCubeGetStaticWorkspace();
  cube->cubeSize = kCubeSizeGarden;
  cube->worldHalfHeight = kWorldHalfHeight;
  const float width = static_cast<float>(halfWidth);
  cube->worldHalfWidth = start + (width - start) * kForestShare;
}
DETIP_NATIVE(sub_8253B2E0, sceneMainPinataMakeAfterBackgroundImmediate);

// sceneMainPinataMakeAfterBackground(scene): once per scene, after the background: the garden finished (as loaded
// from a save or new), its astar set up with an imap workspace for a garden with a size, and the garden's first
// background, when it is the diggable ground, told the graph is ready.
void sceneMainPinataMakeAfterBackground(app::appScene_s* scene) {
  scenePinata_s* const pinata = scene->game;
  garden::gardenMain_s* const garden = pinata->garden;
  diggablesurface::diggablesurfaceInst_s* surface = nullptr;
  avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden));
  if (background != nullptr && reinterpret_cast<const obj::objInst_s*>(background)->defId == kObjDefPinataBg) {
    surface = avatar::avatarInstGetDiggableSurface(background);
  }
  const uint32_t fromSave = serialise::serialiseManagerGetStage() < kSerialiseStageFromSave ? 0u : 1u;
  if (pinata->madeAfterBackground != 0) {
    return;
  }
  garden::gardenMainPostBackgroundConstruct(garden, fromSave);
  if (GardenHasSize(pinata->garden)) {
    _scenePinataAStarPPInit(&pinata->aStar, scene);
    scenePinataIMapWorkspace_s* const imap = static_cast<scenePinataIMapWorkspace_s*>(gl::glMemAllocCleared(sizeof(scenePinataIMapWorkspace_s)));
    imap->scene = scene;
    pinata->iMap = imap;
  } else {
    pinata->iMap = nullptr;
  }
  if (surface != nullptr) {
    diggablesurface::diggablesurfaceInstAfterAstarInit(surface);
  }
  pinata->madeAfterBackground = 1;
}
DETIP_NATIVE(sub_8253B390, sceneMainPinataMakeAfterBackground);

// sceneMainPinataSceneMake(scene): the food sources' two page lists (the second for type 9, the drinks), each in a container made for
// 1024 blocks.
void sceneMainPinataSceneMake(app::appScene_s* scene) {
  scenePinataFoodSourceWorkspace_s* const foodSource = &scene->game->foodSource;
  ConstructFoodSourceList(&foodSource->list, scenePinataFoodSourceSize());
  ConstructFoodSourceList(&foodSource->specialList, scenePinataFoodSourceSize());
  foodSource->scene = scene;
}
DETIP_NATIVE(sub_8253B480, sceneMainPinataSceneMake);

// sceneMainPinataPostPackageLoad(scene): the strategy tables set up, when the garden asks for them.
void sceneMainPinataPostPackageLoad(app::appScene_s* scene) {
  scenePinata_s* const pinata = scene->game;
  if (garden::gardenMainGetTablesSetUp(pinata->garden) == 0) {
    return;
  }
  table::tableMainInit(&pinata->tables);
}
DETIP_NATIVE(sub_8253B520, sceneMainPinataPostPackageLoad);

// sceneMainPinataReset(scene): the camera reset and the game's settings back to their defaults.
void sceneMainPinataReset([[maybe_unused]] app::appScene_s* scene) {
  entity::entityPincamCameraReset_s* const reset = entity::entityStrategyPincamGetCameraReset();
  scenePinataGameSettings_s* const settings = scenePinataGetGameSettings();
  reset->position[2] = 0.0f;
  reset->position[1] = 0.0f;
  reset->apply = 0;
  reset->position[0] = 0.0f;
  reset->unknown_1C = kCameraResetWordA;
  reset->rotation[2] = 0.0f;
  settings->count = kDefaultCount;
  reset->rotation[1] = 0.0f;
  reset->unknown_20 = kCameraResetWordB;
  reset->rotation[0] = 0.0f;
  settings->range = kDefaultRange;
  settings->seconds = kDefaultSeconds;
}
DETIP_NATIVE(sub_8253B540, sceneMainPinataReset);

// sceneMainPinataPostSceneTick(scene): the astar nodes dirtied during the tick written to the graph.
void sceneMainPinataPostSceneTick(app::appScene_s* scene) {
  sceneMainPinataAStarFlushDirtyNodesToAStar(&scene->game->aStar);
}
DETIP_NATIVE(sub_8253B5C0, sceneMainPinataPostSceneTick);

// sceneGetScreenMaskManager(scene): the pinata workspace's render manager, null without the workspace.
rendermanager::rendermanagerScreenMaskManager_s* sceneGetScreenMaskManager(app::appScene_s* scene) {
  return RenderManager(scene);
}
DETIP_NATIVE(sub_8253B5D0, sceneGetScreenMaskManager);

// sceneMainPinataStallUntilGraphicsThreadIdle(scene): every render job of the scene finished and the pending
// visibility queries flushed.
void sceneMainPinataStallUntilGraphicsThreadIdle(app::appScene_s* scene) {
  rendermanager::rendermanagerSystemPinataWaitForAllJobsToFinish(RenderManager(scene), &scene->renderManager, 0u);
  rendermanager::rendermanagerSystemPinataFlushPendingVisQueries(RenderManager(scene));
}
DETIP_NATIVE(sub_8253B5E8, sceneMainPinataStallUntilGraphicsThreadIdle);

}  // namespace detip::native::scene
