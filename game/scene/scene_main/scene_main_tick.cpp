// scene_main_tick, native: a scene's tick: the mode changes it was asked for, the work of its mode, the controllers and
// avatars made during the tick, its sounds and clock after the tick, and pausing its sounds.

#include <atomic>
#include <cstddef>
#include <cstring>

#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/fx/fx.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_main_pending.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_pending.h"
#include "game/thread/thread.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "core/profile.h"

namespace detip::native::scene {

namespace {

constexpr int32_t kMaxModeChanges = kSceneWantedModes;

// The debug hooks the tick calls: after the tick (while playing or in a network transfer), when a reset ends, and the
// one the loading inlines (the hooks at 0x83D28CF0, +48) before the objects are made.
constexpr uint32_t kHookPostTick = 11;
constexpr uint32_t kHookReset = 8;
constexpr uint32_t kHookLoadObjects = 12;

// The serialise manager's stage from which a save is being loaded: the dynamic controllers stay in their list.
constexpr int32_t kLoadStageFromSave = 2;

// A scene whose label starts "aid_" names a garden by its asset id; its unit's package loads its bundles.
constexpr char kGardenSceneLabel[] = "aid_";
constexpr size_t kGardenSceneLabelSize = 4;

// The pinata tag the cutscene blends test for: while it is usable, no blend runs.
constexpr int32_t kTagNoBlend = 15;

// What the loading mode gives the scene before it fades up, and the asset list it opens.
constexpr int32_t kTicksBeforeFadeUp = 4;
constexpr int32_t kScriptListBlockSize = static_cast<int32_t>(sizeof(script::scriptListEntry_s));  // 8 bytes on the guest
constexpr int32_t kScriptListAllocSize = 1;

// A load unit reset as appSceneInit leaves it: no package, no bundle, and no box that asked.
constexpr int32_t kNoPackage = -1;
constexpr uint8_t kNoNetSyncPlayer = 0xFE;

// The sound banks of the placed sounds.
constexpr uint32_t kSfxBanks = 2;

// The mode `mode` queued unless it is the scene's current mode (with nothing queued) or the last queued already. With
// popPause, a queued pause is dropped instead.
void QueueMode(app::appScene_s* scene, int32_t current, int32_t mode, bool popPause) {
  const int32_t queued = scene->numModeChanges;
  if (queued == 0) {
    if (current == mode) {
      return;
    }
  } else if (queued > 0) {
    const int32_t last = scene->wantedMode[queued - 1];
    if (last == mode) {
      return;
    }
    if (popPause && last == kSceneModePause) {
      scene->numModeChanges = queued - 1;
      return;
    }
  }
  scene->wantedMode[queued] = mode;
  ++scene->numModeChanges;
}

// The screen saver's blend moved in or out, unless the no blend tag is usable.
void BlendCutscene(void (*blend)()) {
  if (support::supportPinataTagIsUsable(kTagNoBlend) == 0) {
    blend();
  }
}

// Between the loading's steps: the loading screen drawn, the garden kept ticking.
void KeepLoading(app::appScene_s* scene) {
  video::videoMainUpdateUILoadingScreen();
  app::appSceneKeepGardenTicking(scene);
}

// Whether the scene's label names a garden by its asset id.
bool IsGardenScene(const app::appScene_s* scene) {
  return std::memcmp(scene->sceneName, kGardenSceneLabel, kGardenSceneLabelSize) == 0;
}

// The finished one shot sounds of the scene dropped from its list and freed, under the list's lock.
void DropFinishedOneShots(app::appScene_s* scene) {
  thread::threadSpinLock_s* lock = &scene->sfxOneShot.lock;
  thread::threadSpinLockLock(lock);
  ds::dsLinkedListNode_s* next = scene->sfxOneShot.sceneSfxOneShotListSentinel.nextPtr;
  while (next != nullptr) {
    ds::dsLinkedListNode_s* node = next;
    next = node->nextPtr;
    if (audio::audioCueGetPlayingStatus(sceneSfxOneShotGetCue(reinterpret_cast<const sceneSfxOneShot_s*>(node))) != 0) {
      continue;
    }
    ds::dsLinkedListNode_s* previous = node->prevPtr;
    if (previous != nullptr) {
      previous->nextPtr = node->nextPtr;
    }
    ds::dsLinkedListNode_s* following = node->nextPtr;
    if (following != nullptr) {
      following->prevPtr = node->prevPtr;
    }
    node->prevPtr = nullptr;
    node->nextPtr = nullptr;
    gl::glMemFree(node);
  }
  thread::threadSpinLockUnlock(lock);
}

// A garden scene's unit of the scene stack: its package load unit reset and its bundles loaded.
void LoadGardenBundles(app::appScene_s* scene) {
  for (uint32_t unit = 0; unit < app::kAppSceneUnitCount; ++unit) {
    if (scene != app::appSceneWorkspaceGetUnitScene(unit)) {
      continue;
    }
    uint8_t aid[kSceneAidSize];
    asset::statsCommonGetStatsAidFromTag(scene->sceneName, aid);
    asset::assetDbPackageManagerLoadUnit_s* loadUnit = app::appSceneWorkspaceGetUnitLoadUnit(unit);
    gl::glMemClear1(loadUnit, 0, static_cast<uint32_t>(sizeof(asset::assetDbPackageManagerLoadUnit_s)));
    loadUnit->finishedLoading = 1;
    loadUnit->loadingBundleId = kNoPackage;
    loadUnit->packageInfoIndex = kNoPackage;
    loadUnit->requiredPackageId = kNoPackage;
    loadUnit->netSyncPlayer = kNoNetSyncPlayer;
    asset::assetDbPackageManagerLoadBundlesX(aid, loadUnit, 0, 0);
  }
}

}  // namespace

// sceneMainTickSceneChanges(scene): the modes the scene was asked for carried out, up to eight (only a kill while it
// is loading), the mode before them kept. Always 1.
int32_t sceneMainTickSceneChanges(app::appScene_s* scene) {
  scene->lastTickMode = scene->mode;
  if (scene->numModeChanges == 0) {
    return 1;
  }
  int32_t i = 0;
  do {
    if (i >= kMaxModeChanges) {
      break;
    }
    if (scene->numModeChanges != 0) {
      const int32_t mode = scene->wantedMode[i];
      if (scene->loading == 0 || mode == kSceneModeKill) {
        meSetSceneMode(scene, scene->wantedMode[i]);
      }
    }
    ++i;
  } while (scene->numModeChanges != 0);
  return 1;
}
DETIP_NATIVE(sub_82262FA8, sceneMainTickSceneChanges);

// sceneMainPostTickScenePart1(scene): the controllers and avatars made during the tick inserted and begun, the dynamic
// controllers ticked once and dropped from the dynamic list (unless a save is loading), the dynamic avatars ticked;
// then the post tick debug hook, and while playing the scene's particles.
void sceneMainPostTickScenePart1(app::appScene_s* scene) {
  sceneControlWorkspace_s* control = &scene->control;
  sceneObjWorkspace_s* objects = &scene->obj;
  sceneControlInsertControllers(control, scene);
  sceneObjInsertAvatars(objects, scene);
  sceneControlSendBeginMessageToDynamicControllers(control, scene);
  sceneObjSendBeginMessageToDynamicAvatars(objects);
  if (serialise::serialiseManagerGetStage() < kLoadStageFromSave && control->dynamicListSentinel.nextPtr != nullptr) {
    ds::dsLinkedListNode_s* node = control->dynamicListSentinel.nextPtr;
    do {
      sceneControlObjInst_s* controller = reinterpret_cast<sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(sceneControlObjInst_s, dynamicListNode));
      ds::dsLinkedListNode_s* previous = node->prevPtr;
      if (previous != nullptr) {
        previous->nextPtr = node->nextPtr;
      }
      ds::dsLinkedListNode_s* next = node->nextPtr;
      if (next != nullptr) {
        next->prevPtr = node->prevPtr;
      }
      node->prevPtr = nullptr;
      node->nextPtr = nullptr;
      const sceneControlObjFunc_s* funcs = reinterpret_cast<const sceneControlObjFunc_s*>(controller->objInstance.func.get());
      funcs->tick(controller);
      node = control->dynamicListSentinel.nextPtr;
    } while (node != nullptr);
  }
  sceneObjTickDynamicAvatars(objects);
  const int32_t mode = scene->mode;
  if (mode == kSceneModePlay) {
    debug::debugHookCall(kHookPostTick, scene);
    fx::fxNextGenSceneTick(&scene->fxNextGen);
  } else if (mode == kSceneModeNetTransfer) {
    debug::debugHookCall(kHookPostTick, scene);
  }
}
DETIP_NATIVE(sub_82263030, sceneMainPostTickScenePart1);

// sceneMainTickScene(scene): the scene's mode changes, the screen saver on the drawn scene, the game's tick callback,
// then the work of its mode: the scripts and the game's play tick, the transition out, the loading (the bundle stream,
// then the objects, then the transition in queued), the transition in's next mode, the end of a reset and of a network
// transfer (play queued). 0 when it quits, else 1.
int32_t sceneMainTickScene(app::appScene_s* scene) {
  sceneMainTickSceneChanges(scene);
  if (support::supportPinataTagIsUsable(kTagNoBlend) == 0 && app::appSceneGetIsTheDrawnScene(scene) != 0) {
    sceneMainTickScreenSaver();
  }
  sceneMainGameCallbacks_s* callbacks = sceneMainGetGameCallbacks();
  const sceneMainGameTickFunc tick = callbacks->tick;
  if (tick != nullptr) {
    tick(scene);
  }
  const int32_t mode = scene->mode;
  switch (mode) {
    case kSceneModePlay: {
      script::scriptListTick(scene);
      const sceneMainGameTickFunc tickPlay = callbacks->tickPlay;
      if (tickPlay != nullptr) {
        tickPlay(scene);
      }
      return 1;
    }
    case kSceneModeTransitionOut:
      if (scene->loadingTransitionTicked != 0) {
        meSetSceneMode(scene, kSceneModeLoading);
      }
      scene->loadingTransitionTicked = 1;
      return 1;
    case kSceneModeLoading: {
      if (app::appSceneIsScenePackageLoaded(scene) == 0) {
        return 1;
      }
      // The first tick starts the scene's bundle stream (a garden scene also enters the scene); the later ones load
      // the bundles until they are in.
      sceneMainLoadWorkspace_s* load = &scene->load;
      if (load->streamStarted == 0) {
        load->streamStarted = 1;
        gl::glMemClear1(load->bundleAids, 0, static_cast<uint32_t>(sizeof(load->bundleAids)));
        load->nextBundle = 0;
        load->numBundles = 0;
        // Retail tests the old flag again here; it is still 0, so this tick ends in this branch.
        if (!IsGardenScene(scene)) {
          return 1;
        }
        KeepLoading(scene);
        sceneSetupEnterScene(scene, scene->sceneName);
        KeepLoading(scene);
        return 1;
      }
      if (sceneStreamLoadNextBundle(load) == 0) {
        return 1;
      }
      scene->loading = 0;
      debug::debugHookCall(kHookLoadObjects, scene);
      sceneMainLoadCreateObjects(load, scene);
      QueueMode(scene, scene->mode, kSceneModeTransitionIn, false);
      return 1;
    }
    case kSceneModeTransitionIn:
      sceneMainSetMode(scene, scene->nextSceneMode);
      return 1;
    case kSceneModeReset:
      sceneObjPurgeDeleteList(&scene->obj, scene, 0);
      debug::debugHookCall(kHookReset, scene);
      QueueMode(scene, scene->mode, kSceneModePlay, true);
      return 1;
    case kSceneModeQuit:
      return 0;
    case kSceneModeNetTransfer: {
      const live::liveSessionInst_s* session = live::liveSessionsGetCurrentGroup();
      if (session != nullptr && live::liveSessionInstGetState(session) != 0) {
        return 1;
      }
      QueueMode(scene, mode, kSceneModePlay, true);
      return 1;
    }
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_82262C88, sceneMainTickScene);

// sceneMainPostTickScene(scene): the controllers and avatars made during the tick begun; unless the garden is kept
// ticking for another scene, the finished one shots dropped, the sound banks updated and the streams ticked; while
// playing, the scene timer's clocks stepped (not while its pause runs); on the drawn scene the ui's tick hook and the
// ui ticked; then the controllers and avatars deleted during the tick purged.
void sceneMainPostTickScene(app::appScene_s* scene) {
  DETIP_ZONE("sceneMainPostTickScene");
  sceneMainPostTickScenePart1(scene);
  if (app::appSceneIsKeepingGardenTicking(scene) == 0) {
    DropFinishedOneShots(scene);

    sceneSfxWorkspace_s* sfx = &scene->sfx;
    thread::threadSpinLockNested_s* lock = sceneSfxGetLock(sfx);
    thread::threadSpinLockNestedLock(lock);
    for (uint32_t i = 0; i < kSfxBanks; ++i) {
      sceneSfxListUnit_s* bank = sceneSfxGetList(sfx, i);
      meUpdateActiveSounds(sfx, bank);
      meSortRequestList(bank);
      meStartNewSounds(sfx, bank);  // the original also leaves the bank's index in r5, which the callee does not read
    }
    thread::threadSpinLockNestedUnlock(lock);
    sceneStreamTick(&scene->stream);
  }

  if (scene->mode == kSceneModePlay) {
    sceneTimerWorkspace_s* timer = &scene->timer;
    float step = 0.0f;
    if (!(timer->pauseTimer > step)) {
      step = timer->scale * app::appGetDeltaTick();
    }
    timer->elapsedTotalSecs += step;
    timer->elapsedSecs += step;
    timer->gameStats.timer += step;
    ++timer->elapsedTicks;
    timer->gameStats.tickedOn = timer->elapsedTicks;
  }

  if (app::appSceneIsKeepingGardenTicking(scene) == 0 && app::appSceneGetIsTheDrawnScene(scene) != 0) {
    ui::uiSystemInst_s* ui = ui::uiSystemGetInst();
    // The original hands the tick hook the hooks' context and 0, which the pinata ui's hook does not read.
    const ui::uiSystemTickFunc tickHook = ui->callbacks.onTick;
    if (tickHook != nullptr) {
      tickHook();
    }
    ui::uiXuiSystem_s* xuiSystem = ui->xuiSystem;
    if (xuiSystem != nullptr) {
      ui::uiSystemTick(xuiSystem);
    }
  }
  sceneControlPurgeDeleteList(&scene->control, scene);
  sceneObjPurgeDeleteList(&scene->obj, scene, 0);
}
DETIP_NATIVE(sub_82263138, sceneMainPostTickScene);

// meSetSceneMode(scene, mode): one queued change taken off; when mode is new, the old mode left (a stop or pause
// resumes the sounds, a loading drops its holds), the game's mode callback told, and the new mode entered: the stop and
// pause pause the sounds and blend the screen saver, the loading holds the pause and the no controller test, opens the
// scene's asset list and loads a garden's bundles into its unit, a quit quits to the launcher. The mode is stored but
// for a quit.
void meSetSceneMode(app::appScene_s* scene, int32_t mode) {
  --scene->numModeChanges;
  const int32_t current = scene->mode;
  if (current == mode) {
    return;
  }
  if (current == kSceneModeStop || current == kSceneModePause) {
    mePauseSceneAudio(scene, 0);
  } else if (current == kSceneModeLoading) {
    const int32_t pauseDisable = *app::appMainGetPauseDisable() - 1;
    const uint32_t haltDisable = *app::appMainGetNoControllerHaltDisable() - 1;
    *app::appSceneWorkspaceGetGardenTickEnabled() = 0;
    *app::appMainGetPauseDisable() = pauseDisable;
    *app::appMainGetNoControllerHaltDisable() = haltDisable;
  }
  const sceneMainGameSetModeFunc setMode = sceneMainGetGameCallbacks()->setMode;
  if (setMode != nullptr) {
    setMode(scene, mode);
  }

  switch (mode) {
    case kSceneModeStop:
      BlendCutscene(sceneCutsceneBlendIn);
      mePauseSceneAudio(scene, 1);
      break;
    case kSceneModePlay:
      BlendCutscene(sceneCutsceneBlendOut);
      asset::assetDbBundleGetWorkspace()->canDoBundleUnload = 1;
      break;
    case kSceneModeTransitionOut:
      scene->sceneDataLoaded = 0;
      scene->loadingTransitionTicked = 0;
      scene->loading = 1;
      BlendCutscene(sceneCutsceneBlendIn);
      break;
    case kSceneModeLoading: {
      *app::appSceneWorkspaceGetGardenTickLast() = 0;
      *app::appSceneWorkspaceGetGardenTickEnabled() = 1;
      scene->loading = 1;
      scene->sceneDataLoaded = 0;
      scene->loadingTransitionTicked = 0;
      BlendCutscene(sceneCutsceneBlendIn);
      if (IsGardenScene(scene)) {
        LoadGardenBundles(scene);
      }
      const uint32_t haltDisable = *app::appMainGetNoControllerHaltDisable() + 1;
      const int32_t pauseDisable = *app::appMainGetPauseDisable() + 1;
      const sceneMainHookFunc loadingHook = sceneMainGetHooks()->loading;
      *app::appMainGetNoControllerHaltDisable() = haltDisable;
      scene->ticksBeforeFadeUp = kTicksBeforeFadeUp;
      *app::appMainGetPauseDisable() = pauseDisable;
      scene->load.loadActive = 1;
      if (loadingHook != nullptr) {
        loadingHook();
      }
      scene->scriptList = ds::dsListAllocX(kScriptListBlockSize, kScriptListAllocSize);
      scene->sceneDataLoaded = 1;
      BlendCutscene(sceneCutsceneBlendIn);
      break;
    }
    case kSceneModeTransitionIn:
      BlendCutscene(sceneCutsceneBlendIn);
      break;
    case kSceneModePause:
      BlendCutscene(sceneCutsceneBlendOut);
      mePauseSceneAudio(scene, 1);
      break;
    case kSceneModeQuit:
      *app::appMainGetPauseDisable() = *app::appMainGetPauseDisable() + 1;
      *app::appMainGetNoControllerHaltDisable() = *app::appMainGetNoControllerHaltDisable() + 1;
      app::mainQuitToLauncher();
      return;
    default:
      break;
  }
  scene->mode = mode;
}
DETIP_NATIVE(sub_82263348, meSetSceneMode);

// mePauseSceneAudio(scene, pause): the scene's placed sounds, one shots and streams paused or resumed, and the music
// with them when it plays and is not so already. A pause of the ui master scene is ignored unless the guide is up or the
// game is halted for a lost controller.
void mePauseSceneAudio(app::appScene_s* scene, int32_t pause) {
  if (pause != 0 && scene != nullptr && app::appSceneGetId(scene) == app::kAppSceneIdUIMaster) {
    if (app::appMainGetGuideActive() == 0 && app::appMainGetNoControllerState() != app::kAppMainNoControllerHalted) {
      return;
    }
  }
  sceneSfxPause(&scene->sfx, pause);
  sceneSfxOneShotPause(&scene->sfxOneShot, pause);
  sceneStreamStackPauseStreamsForSceneChange(&scene->stream, pause);
  audio::audioMusicPlayer_s* music = audio::audioGetMusicPlayer();
  if (music == nullptr) {
    return;
  }
  if (audio::audioCueGetPlayingStatus(audio::audioMusicPlayerGetCue(music)) == 0) {
    return;
  }
  uint32_t* paused = audio::audioMusicPlayerGetPaused(music);
  if (static_cast<int32_t>(*paused) == pause) {
    return;
  }
  const uint32_t pausedNow = pause != 0 ? 1u : 0u;
  audio::audioCuePause(audio::audioMusicPlayerGetCue(music), pausedNow);
  *paused = pausedNow & 0xFF;
}
DETIP_NATIVE(sub_82263630, mePauseSceneAudio);

}  // namespace detip::native::scene
