// app_main_ida, native: the game's frame (appMainTickPreDraw, appMainDraw and meRender; retail 0x821C91C0, 0x821C8E78
// and 0x821C8C28), which stage 1 hooked and never decompiled, so converted straight from the IDB. The tick measures the
// frame from the platform's clock (glTickerTick), steps the app's tick counter and ticks the engine's modules and the
// scenes; the draw begins the renderer's frame, draws the scenes into it and presents it.

#include "game/app/app_main_ida.h"

#include <cstddef>

#include "core/frame_stats.h"
#include "core/native.h"
#include "core/profile.h"
#include "game/anim/anim_table_ida.h"
#include "game/app/app.h"
#include "game/app/app_frame_rate.h"
#include "game/app/app_scene.h"
#include "game/app/app_ticker.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/debug/debug.h"
#include "game/draw/draw.h"
#include "game/ds/ds_list.h"
#include "game/fontcache/fontcache.h"
#include "game/fs/fs.h"
#include "game/game/game.h"
#include "game/gl/gl.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model.h"
#include "game/light/light.h"
#include "game/pad/pad.h"
#include "game/render/render_device.h"
#include "game/scene/scene_avatar/scene_avatar_threadstate_ida.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/thread/thread.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/video/video.h"
#include "game/video/video_main_ida.h"
#include "game/vision/vision.h"

namespace detip::native::app {

namespace {

// The debug hooks the frame calls inline (the hooks at 0x83D28CF0): slot 9 at the end of the tick's engine part, 13 the
// pre tiling draw (the pinata game's mePreTilingDraw: its shadow buffers and screen mask) and 36 after the controllers'
// pre tiling draws (the pinata game's is empty).
constexpr uint32_t kDebugHookTickPreDraw = 9;
constexpr uint32_t kDebugHookPreTilingDraw = 13;
constexpr uint32_t kDebugHookAfterPreTilingDraw = 36;

// The frame's clear: depth and stencil only (0x30) while the scene's sky dome covers the colour or the app keeps the
// frame buffer, else colour too (0x3F).
constexpr uint32_t kClearDepthStencil = 0x30;
constexpr uint32_t kClearAll = 0x3F;

// The ends of the 3D part of the frame videoMainFinishTiling runs (depth of field and fog, exposure and bloom, the
// scene effects: 7, every one).
constexpr uint32_t kFinishTilingAll = 7;

// appSceneDraw's passes: the 3D pass before the frame's 3D part ends, the 2D pass after it.
constexpr int32_t kScenePass3D = 0;
constexpr int32_t kScenePass2D = 1;

// The render manager's job whose record says the scene's main pass was rendered (job 3, the main pass's opaque half;
// each job's record is 12 words at the start of the render manager, its rendered word of each tick parity after the
// two command buffers: rendermanager.h's rendermanagerJobRecord_s, which cannot be included beside the scene's types),
// and the one view the game draws.
constexpr size_t kJobMainOpaque = 3;
constexpr size_t kJobRecordWords = 12;
constexpr size_t kJobRenderedWord = 2;
constexpr uint32_t kView = 0;

// The scene of the active unit, null when there is none or it has no scene.
appScene_s* ActiveScene() {
  const appSceneUnit_s* const unit = appSceneGetWorkspace()->activeScene;
  return unit != nullptr ? unit->scene.get() : nullptr;
}

// The camera the one view looks through (the camera manager's viewedCamera, 0x83D28CE0), null for none.
cam::camVirt_s* ViewedCamera() {
  return cam::camManGetWorkspace()->viewedCamera[0];
}

// The render manager's synced word (g_rendermanagerSyncFlags +8, 0x82BEFE34; the IDB's Me_4.graphicsThreadStopped):
// set while the render thread holds the frame, when the scene's render list is not built.
bool GraphicsThreadStopped() {
  return drawcommon::drawCommonGetCameraCut() != 0;
}

// A debug hook called with no argument when one is set (the original reads the hook table inline).
void CallDebugHook(uint32_t slot) {
  const debug::debugHookFunc hook = debug::debugHookGetHooks()[slot];
  if (hook != nullptr) {
    hook(nullptr);
  }
}

// Each of the scene's controllers' slot of its class table at +0xB4 (the pre tiling draw) or +0xB8 (the post tiling
// draw), called with the controller; the original calls it unchecked (every class has one, a null draw by default).
using ControllerDrawSlot = Fn<scene::sceneControlObjTickFunc> scene::sceneControlObjFunc_s::*;

void DrawControllers(appScene_s* scene, ControllerDrawSlot slot) {
  for (ds::dsLinkedListNode_s* link = scene->control.sentinel.nextPtr; link != nullptr;) {
    auto* const controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
    link = link->nextPtr;
    const auto* const funcs = reinterpret_cast<const scene::sceneControlObjFunc_s*>(controller->objInstance.func.get());
    const scene::sceneControlObjTickFunc draw = funcs->*slot;
    draw(controller);
  }
}

// Whether the render manager rendered the scene's main pass of a tick parity.
bool MainPassRendered(appScene_s* scene, uint32_t parity) {
  const auto* const words = reinterpret_cast<const uint32_t*>(&scene->renderManager);
  return words[kJobRecordWords * kJobMainOpaque + kJobRenderedWord + parity] != 0;
}

// The camera's viewport put back to the full back buffer when it is not; marks the output viewport (and with
// markDevice the device's viewport) to be worked out again.
void FitViewportToBackBuffer(cam::camMainWorkspace_s* camera, bool markDevice) {
  const video::videoParams_s& params = video::videoMainGetWorkspace()->params;
  const int32_t width = static_cast<int32_t>(params.width);
  const int32_t height = static_cast<int32_t>(params.height);
  cam::camViewport_s& viewport = camera->viewport;
  if (viewport.x == 0 && viewport.y == 0 && viewport.w == width && viewport.h == height) {
    return;
  }
  viewport.w = width;
  viewport.h = height;
  viewport.x = 0;
  viewport.y = 0;
  if (markDevice) {
    camera->D3DViewportIsDirty = 1;
  }
  camera->outputViewportIsDirty = 1;
}

// glMemTick (inlined): under the arenas' lock, the arenas walked in their map order (arena 1 on, each found by its
// order). The retail build keeps only the walk; what the debug build did with each arena is compiled out.
void GlMemTick() {
  gl::glMemWorkspace_s* const memory = gl::glMemGetWorkspace();
  thread::threadSpinLockLock(&memory->lock);
  int32_t order = 1;
  while (order != 0) {
    int32_t found = 0;
    for (int32_t arena = 1; arena < gl::glMemWorkspace_s::kArenas; ++arena) {
      if (memory->arenas[arena].order == order) {
        found = arena;
        break;
      }
    }
    order = found != 0 ? order + 1 : 0;
  }
  thread::threadSpinLockUnlock(&memory->lock);
}

// glModelTick (inlined): the model frame counter stepped, and every model killed more than one frame ago destructed,
// freed and taken off the dump list (the last entry moves into its place, which is looked at again).
void GlModelTick() {
  gl::glModelWorkspace_s* const models = gl::glModelGetWorkspace();
  ++models->counter;
  ds::dsList_s* const list = models->dumpList;
  auto* entry = reinterpret_cast<gl::glModelDumpEntry_s*>(list->base.get());
  auto* top = reinterpret_cast<gl::glModelDumpEntry_s*>(list->top.get());
  while (entry < top) {
    if (models->counter - entry->unknown_04 > 1) {
      model::modelInst_s* const model = entry->model;
      gl::meModelDestruct(model);
      gl::glMemFree(model);
      ds::dsListRemoveBlockQuick(list, entry);
      --top;
      continue;
    }
    ++entry;
  }
}

}  // namespace

// appMainTickPreDraw() (see app_main_ida.h). The tick counter's game seconds add the frame's real length (unclamped),
// its delayed calls are made when their count reaches 0, and a camera left orthographic by the last draw is put back
// first. The scene loop sets each loaded unit active in turn (last first) and applies the lighting of the one that is
// active; the original leaves the drawn scene (reallyActiveScene) at the active unit.
int32_t appMainTickPreDraw() {
  DETIP_ZONE("appMainTickPreDraw");
  const profile::FrameStatScope stat(profile::FrameStat::kPreDraw);
  gl::glTickerTick();
  frame_rate::StartFrame();
  appTickerWorkspace_s* const ticker = appTickerGetWorkspace();
  ticker->secs += gl::glTickerGetWorkspace()->realSecs;
  ++ticker->ticksSceneChange;
  ++ticker->ticks;
  for (appTickerDelayed_s& delayed : ticker->delayArray) {
    if (delayed.ticks == 0) {
      continue;
    }
    --delayed.ticks;
    if (delayed.ticks == 0) {
      const appTickerDelayedFunc call = delayed.callBack;
      call(delayed.data.get());
      delayed.data = nullptr;
      delayed.callBack = nullptr;
    }
  }

  cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  if (camera->isOrthoCamera != 0) {
    camera->isOrthoCamera = 0;
    camera->outputViewportIsDirty = 1;
    camera->viewIsDirty = 1;
    camera->projIsDirty = 1;
    cam::camMainUpdate(render::renderGetDevice());
  }

  pad::padHardwareTick(0);
  pad::padManagerTick();
  asset::assetDbBundleLoadTick();
  asset::assetDbPackageManagerTick();
  audio::audioMainTick();
  fs::fsTick();
  GlMemTick();
  game::gameIdMasterTick();
  game::gameNotifyTick();
  CallDebugHook(kDebugHookTickPreDraw);
  vision::visionTickPreDraw();
  render::drawCommonResetStateNoBlock(render::renderGetDevice());
  const int32_t running = meTick();

  appSceneWorkspace_s* const scenes = appSceneGetWorkspace();
  appSceneUnit_s* const active = scenes->activeScene;
  scenes->reallyActiveScene = active;
  for (int i = kAppSceneUnitCount - 1; i >= 0; --i) {
    appSceneUnit_s* const unit = &scenes->scenes[i];
    if (!unit->scene) {
      continue;
    }
    scenes->activeScene = unit;
    if (unit == active) {
      scene::sceneApplyLightingParams(unit->scene);
    }
  }
  const appSceneCallback preDraw = scenes->preDrawCallback;
  scenes->activeScene = active;
  if (preDraw != nullptr && active != nullptr) {
    preDraw(active->scene);
  }
  return running;
}
DETIP_NATIVE(sub_821C91C0, appMainTickPreDraw);

// appMainDraw() (see app_main_ida.h). Nothing happens without an active scene. The frame is held (the front buffer
// already shown swapped again) while the scene stack skips frames or the render manager has not rendered the main pass
// of the tick before.
//
// Native only: without an active scene the original draws nothing and the console keeps showing its last frame. A
// window needs a frame each time round the loop (and the renderer's present paces the loop), so an empty one is
// presented instead, black, unless the loading screen is up and draws its own.
void appMainDraw() {
  DETIP_ZONE("appMainDraw");
  const profile::FrameStatScope stat(profile::FrameStat::kDraw);
  appScene_s* const drawn = ActiveScene();
  if (drawn == nullptr) {
    if (*video::videoMainGetLoadingScreenUsers() <= 0) {
      constexpr float kBlack[3] = {0.0f, 0.0f, 0.0f};
      render::renderDeviceBeginFrame(kBlack);
      render::renderDeviceEndFrame();
    }
    return;
  }
  uint32_t clearFlags = kClearDepthStencil;
  if (drawn->skydome.layers[0].draw == nullptr && appMainGetWorkspace()->disableFramebufferClear == 0) {
    clearFlags = kClearAll;
  }
  render::drawCommonResetStateNoBlock(render::renderGetDevice());
  GlModelTick();
  asset::assetManTick();
  fontcache::CFontCache__UpdateCache(fontcache::fontcacheFontCache());

  cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  camera->viewIsDirty = 1;
  camera->projIsDirty = 1;
  cam::camMainUpdate(render::renderGetDevice());
  light::lightShadowGetGlobalLightSourceOverrideData()->active = 0;

  // sceneObjDrawBuildRenderListsForAllViews (inlined): the avatars' thread state captured for the render jobs, the
  // camera list sorted and the view's draw list of this tick's parity emptied and built, then the drawn scene's shadows.
  if (ActiveScene() != nullptr && !GraphicsThreadStopped() && ViewedCamera() != nullptr) {
    scene::sceneAvatarThreadStateCapture(ActiveScene());
    appScene_s* const scene = ActiveScene();
    if (ViewedCamera() != nullptr && !GraphicsThreadStopped()) {
      ds::dsLinkedListNode_s* const cameraList = &scene->obj.cameraListSentinel[0];
      scene::meSortAvatars(scene, cameraList, 0, 0);
      rendermanager::rendermanagerSystemCommonGenerateRenderList(&scene->renderManager, scene, &scene->obj.backgroundListSentinel, cameraList, kView);
    }
    if (appSceneGetIsTheDrawnScene(ActiveScene()) != 0) {
      scene::sceneObjDrawShadowUpdate(ActiveScene());
    }
  }

  debug::debugHookCall(kDebugHookPreTilingDraw, nullptr);
  if (appScene_s* const scene = ActiveScene(); scene != nullptr) {
    DrawControllers(scene, &scene::sceneControlObjFunc_s::unknown_B4);
  }
  CallDebugHook(kDebugHookAfterPreTilingDraw);

  // uiSystemDrawOffscreen (inlined): while the ui is not held, each live XUI scene drawn into its texture.
  const ui::uiSystemInst_s* const ui = ui::uiSystemGetInst();
  if (ui->holdCount == 0 && ui->xuiSystem != nullptr) {
    DETIP_ZONE("ui offscreen scenes");
    ui::uiXuiSystem_s* const xui = ui->xuiSystem;
    ui::XuiHandleManager_c__IterateAllAssets(xui->handleManager, ui::meDrawSceneOffscreen, xui);
  }

  video::videoMainBeginTiling(clearFlags);
  meRender();
  cam::meOrthoCameraEnable(render::renderGetDevice());
  if (camera->isOrthoCamera != 0) {
    camera->isOrthoCamera = 0;
    camera->outputViewportIsDirty = 1;
    camera->viewIsDirty = 1;
    camera->projIsDirty = 1;
    cam::camMainUpdate(render::renderGetDevice());
  }
  appScenePostDraw();

  const uint32_t previousParity = (appGetGameTicks() & 1) ^ 1;
  const bool hold = appSceneGetWorkspace()->skipDrawFrames > 0 || !MainPassRendered(drawn, previousParity);
  video::videoMainAfterRender(hold ? 1 : 0, 1);
}
DETIP_NATIVE(sub_821C8E78, appMainDraw);

// meRender() (see app_main_ida.h). The game draws one view, so the split screen viewports (two to four views: the left
// half, the top half or the top left quarter) never apply; the view's viewport is the whole back buffer. Between the
// two passes the camera is brought up to date with the viewport marked for the device again.
void meRender() {
  DETIP_ZONE("meRender");
  cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  const int32_t views = ViewedCamera() != nullptr ? 1 : 0;
  const video::videoParams_s& params = video::videoMainGetWorkspace()->params;
  const int32_t width = static_cast<int32_t>(params.width);
  const int32_t height = static_cast<int32_t>(params.height);
  int32_t halfWidth = 0;
  int32_t halfHeight = 0;
  if (views > 1) {
    halfWidth = width / 2;
    halfHeight = height / 2;
  }

  if (cam::camManBeginDrawX(0) != 0) {
    if (views > 1) {
      if (ViewedCamera() != nullptr) {
        switch (views) {
          case 2: cam::camMainSetViewport(0, 0, halfWidth, height); break;
          case 3: cam::camMainSetViewport(0, 0, width, halfHeight); break;
          case 4: cam::camMainSetViewport(0, 0, halfWidth, halfHeight); break;
          default: break;
        }
      }
    } else {
      FitViewportToBackBuffer(camera, false);
    }
    camera->D3DViewportIsDirty = 1;
    gpu::D3DDevice* const device = render::renderGetDevice();
    cam::meUpdateOutputViewport();
    cam::meSetViewport(device);
    cam::camMainUpdate(render::renderGetDevice());
    appSceneDraw(kScenePass3D, 0);
    render::drawCommonPostDrawUpdate();
    FitViewportToBackBuffer(camera, true);
    cam::camMainUpdate(render::renderGetDevice());
  }
  video::videoMainFinishTiling(kFinishTilingAll);
  if (cam::camManBeginDrawX(0) != 0) {
    appSceneDraw(kScenePass2D, 0);
    if (appScene_s* const scene = ActiveScene(); scene != nullptr) {
      DrawControllers(scene, &scene::sceneControlObjFunc_s::unknown_B8);
    }
  }
  cam::camMainPostDrawLetterbox();
}
DETIP_NATIVE(sub_821C8C28, meRender);

}  // namespace detip::native::app
