// app_main, native: the app's boot and its main tick (stage 1 game/app/app_main.cpp): the modules set up in order, then
// each frame the scenes ticked and post ticked, the app's own modules (digital objects, files, guide, missing controller
// screen) ticked after them.

#include "core/frame_stats.h"
#include "core/native.h"
#include "core/profile.h"
#include "game/app/app.h"
#include "game/app/app_pending.h"
#include "game/app/app_support.h"
#include "game/cam/cam.h"
#include "game/gl/gl.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/modding.h"
#include "game/obj/obj.h"
#include "game/scene/scene_main.h"
#include "game/serialise/serialise.h"

namespace detip::native::app {

namespace {

constexpr const char* kTitleShortName = "pinata";  // 0x82113384

// The notification the guide and the missing controller screen listen for, in the system listener.
constexpr uint32_t kNotifySystem = 0;
constexpr uint32_t kNotifyGuideMsg = 9;
constexpr uint32_t kNotifyNoControllerMsg = 18;

// The console starts logged off.
constexpr int32_t kConsoleLogOff = 1;

// The luminance readback textures, two of the downsampled size at level 5.
constexpr uint32_t kLuminanceReadbackTextureCount = 2;
constexpr uint32_t kLuminanceDownsampleLevel = 5;
constexpr uint32_t kLuminanceFormat = 0x18280186;
constexpr uint32_t kLuminancePool = 3;

// The debug hooks the boot and the tick call.
constexpr uint32_t kDebugHookBoot = 31;
constexpr uint32_t kDebugHookTick = 7;
constexpr uint32_t kDebugHookTickEnd = 35;
constexpr uint32_t kDebugHookNoControllerPaused = 30;

// The missing controller screen's notification callback (nullsub_1, 0x8249E9D0).
void NullNotify(const game::gameNotifyData_s* data) {
}

bool ShouldWeHalt() {
  return meShouldWeHalt(1) != 0;
}

}  // namespace

// appMainBoot(): the app set up: its title, appMainInit and the files, the digital objects with a logged off console,
// the guide and the missing controller screen (their inits, inlined, with their notification callbacks), the pause
// state, and the luminance readback textures.
void appMainBoot() {
  appMainGetWorkspace()->titleShortName = kTitleShortName;
  obj::objFactoryGetStaticWorkspace()->objectCount = 0;
  appMainStatics_s* statics = appMainGetStatics();
  statics->dirtyDiskError = 0;
  statics->dirtyDiskIgnored = 0;
  appMainInit();
  appMainFileInit();

  // appMainDigitalObjectsInit
  appMainDigitalObjectsWorkspace_s* objects = appMainDigitalObjectsGetWorkspace();
  objects->mode = kDigitalObjectsModeInactive;
  objects->callbacks.giftOnCommit = nullptr;
  objects->callbacks.giftOnRollback = nullptr;
  objects->callbacks.retrieveOnCommitStart = nullptr;
  objects->callbacks.retrieveOnCommit = nullptr;
  objects->callbacks.retrieveOnCommitEnd = nullptr;
  objects->callbacks.retrieveOnRollback = nullptr;
  xenontvConsole_s* console = static_cast<xenontvConsole_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(xenontvConsole_s))));
  console->userIndex = 0xFFFFFFFF;
  console->mode = 0;
  console->log = nullptr;
  console->handle = nullptr;
  console->permissions = 0;
  console->unknown_14 = 0;
  xenontv::meXenontvConsoleSetMode(console, kConsoleLogOff);
  objects->console = console;

  // appMainGuideInit and appMainNoControllerInit
  appMainGuideInst_s* guide = appMainGuideGetInst();
  appMainNoControllerInst_s* noController = appMainNoControllerGetInst();
  game::gameNotifyCallbackInit(&guide->notify, kNotifySystem, kNotifyGuideMsg, meAppMainGuideNotify, nullptr);
  noController->handle = 0xFFFFFFFF;
  guide->pauseCounter = 0;
  noController->isHalted = 0;
  guide->mode = kGuideModeInactive;
  guide->activeBlades = 0;
  noController->haltDisabled = 0;
  noController->mode = 0;
  game::gameNotifyCallbackInit(&noController->notify, kNotifySystem, kNotifyNoControllerMsg, NullNotify, nullptr);
  meSetModeNoController(kNoControllerModeWaiting);

  // appMainPauseInit's state
  appMainPauseWorkspace_s* pause = appMainPauseGetWorkspace();
  pause->mode = 0;
  pause->canBeUsed = 0;
  support::CallDebugHook(kDebugHookBoot, nullptr);

  uint32_t width = 0;
  uint32_t height = 0;
  post::postGetDownsampleSize(kLuminanceDownsampleLevel, &width, &height);
  Ptr<gpu::D3DTexture>* textures = post::postGetLuminanceReadbackTextures();
  for (uint32_t i = 0; i < kLuminanceReadbackTextureCount; ++i) {
    textures[i] = gpu::D3DDevice_CreateTexture(width, height, 1, 1, 0, kLuminanceFormat, 0, kLuminancePool);
  }
}
DETIP_NATIVE(sub_821C8A80, appMainBoot);

// meTick(): one frame of the app: the scenes ticked, the achievements and the presence, then every loaded scene post
// ticked (last unit first) as the active one while it is the active one or ticks when not active; then the post tick
// callback, the framebuffer and the camera shake, the app's modules, and the missing controller screen: a watched pad
// that is gone halts the game, a halted game resumes when a pad is back, and waiting ends once the sign in state is
// known. Returns what appSceneTick returned.
int32_t meTick() {
  DETIP_ZONE("meTick");
  const profile::FrameStatScope stat(profile::FrameStat::kTick);
  // Native only: the mods' step of the frame (game/modding/modding.h), before the scenes and their actors.
  modding::Tick(gl::glTickerGetWorkspace()->secs);
  const int32_t result = appSceneTick() ? 1 : 0;
  achievement::achievementMainTick();
  presence::presenceTick();
  appSceneWorkspace_s* scenes = appSceneGetWorkspace();
  appSceneUnit_s* active = scenes->activeScene;
  scenes->reallyActiveScene = active;
  for (int i = kAppSceneUnitCount - 1; i >= 0; --i) {
    appSceneUnit_s* unit = &scenes->scenes[i];
    if (!unit->scene) {
      continue;
    }
    scenes->activeScene = unit;
    if (active == unit || unit->tickIfNotActive != 0) {
      scene::sceneMainPostTickScene(unit->scene);
      active = scenes->reallyActiveScene;
    }
  }
  const appSceneCallback postTick = scenes->postTickCallback;
  scenes->activeScene = active;
  if (postTick != nullptr && active != nullptr) {
    postTick(active->scene);
  }
  support::CallDebugHook(kDebugHookTick, nullptr);
  render::drawFramebufferTick();
  cam::camShakeTick();
  appMainDigitalObjectsTick();
  appMainFileTick(0);
  appMainGuideTick();

  // appMainNoControllerTick
  switch (appMainNoControllerGetInst()->mode) {
    case kNoControllerModeWatching:
      if (ShouldWeHalt()) {
        meSetModeNoController(kNoControllerModeHalted);
      }
      break;
    case kNoControllerModeHalted:
      if (!ShouldWeHalt()) {
        meSetModeNoController(kNoControllerModeWatching);
      } else {
        meAppMainNoControllerPauseEverything();
        debug::debugHookCall(kDebugHookNoControllerPaused, nullptr);
      }
      break;
    case kNoControllerModeWaiting:
      if (pad::padHardwareGetStatus() != 0) {
        meSetModeNoController(kNoControllerModeWatching);
      }
      break;
    default:
      break;
  }
  support::CallDebugHook(kDebugHookTickEnd, nullptr);
  serialise::serialiseManagerTick();
  return result;
}
DETIP_NATIVE(sub_821C93D8, meTick);

// appMainWorkspace_Serialise(stream, workspace): the app workspace's two fields read or written. Returns 1.
int32_t appMainWorkspace_Serialise(serialise::serialiseStream_s* stream, appMainWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(appMainWorkspace_s)));
  serialise::RWInt(stream, &workspace->dummy, "dummy");
  serialise::RWBool(stream, &workspace->disableFramebufferClear, "disableFramebufferClear");
  return 1;
}
DETIP_NATIVE(sub_821C9560, appMainWorkspace_Serialise);

}  // namespace detip::native::app
