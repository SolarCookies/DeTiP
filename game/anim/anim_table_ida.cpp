// anim_table_ida, native: the game's main (main_ReleaseNotOptBuild, retail 0x821C3D58, which stage 1 never decompiled;
// converted straight from the IDB). In order: the start up counter, the thread table and its local slots, the thread
// messages and the heaps, the file system, video, the main camera, the shaders, the debug text, an empty frame, the
// gamma, the asset database and manager, the asset sections, the launch data, the pads, the game threads (the file
// thread started at once), the language, the packages and the debug database, the boot pad and the boot movies on a
// thread of their own, the app, the audio, the front end's bundles, the asset references, the UI, the pinata game's
// callbacks, the scenes, the font renderer, then (once the movies are over) the first scene, the Chinese glyphs cached
// for a Chinese console, the movie player and the boot pad let go, the other threads resumed and the main loop
// (game/app/app_main_ida.cpp has its frame).

#include "game/anim/anim_table_ida.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

#include "assets/assets.h"
#include "core/frame_stats.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "core/profile.h"
#include "game/app/app.h"
#include "game/app/app_main_ida.h"
#include "game/app/app_pending.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/base/base_script.h"
#include "game/cam/cam.h"
#include "game/cursor/cursor_camera_mouse.h"
#include "game/ds/ds_list.h"
#include "game/fontcache/fontcache.h"
#include "game/fontcache/fontcache_pending.h"
#include "game/fs/fs.h"
#include "game/fs/fs_game/fs_game_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/ml/ml_rest.h"
#include "game/modding/modding.h"
#include "game/net/net_deadreckoning.h"
#include "game/pad/pad.h"
#include "game/photos/photo_gallery.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/replay/replay.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_types.h"
#include "game/thread/thread.h"
#include "game/thread/thread_pending.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/video/video.h"
#include "game/video/video_main_ida.h"
#include "platform/platform_frame_load.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"

namespace detip::native::platform {

// IXMediaXmvPlayer::Stop and XMV_Release (as game/net/net_pending.h declares them).
uint32_t XmvPlayerStop(XmvPlayer_s* player, uint32_t flags);
void XmvPlayerRelease(XmvPlayer_s* player);

}  // namespace detip::native::platform

namespace detip::native::audio {

// audioVolumeSetMute(mute) (as game/net/net_pending.h declares it).
void audioVolumeSetMute(uint32_t mute);

}  // namespace detip::native::audio

namespace detip::native::app {

namespace {

// The main thread's mark in the second thread local slot (0x55556666), and its thread id in the first (0).
constexpr uint32_t kMainThreadMark = 0x55556666u;
constexpr uint32_t kMainThreadId = 0;

// The packages folder under the data root, and the bytes of a path.
constexpr uint32_t kPathSize = 260;
constexpr const char* kPackagesFolder = "packages\\";
// The packages path is the data root, then "packages\", printed over a string the linker put at 0x8210FFEC
// ("actorStrategyId_PinataHunt"); sprintf_s's "%s%s" reads only the first two.

// The main camera's name and its aspect on a narrow display (camVirt_Aspect_4_3, 0).
constexpr const char* kDefaultCameraName = "Default camMain Camera";
constexpr uint32_t kCamAspect4By3 = 0;

// The full screen viewport: the back buffer, depth from 1 (0x8215C734) to 0 (0x8215C724), reversed.
struct FullScreenViewport {
  int32_t x;
  int32_t y;
  uint32_t width;
  uint32_t height;
  float minZ;
  float maxZ;
};
static_assert(sizeof(FullScreenViewport) == 0x18);

// The debug text's start: 4 characters in, 6 down, white (0x820E8FF8) at full alpha (0x820E8FFC).
constexpr uint32_t kDebugTextX = 4;
constexpr uint32_t kDebugTextY = 6;
constexpr uint32_t kDebugTextColour = 0xFFFFFFFFu;
constexpr uint32_t kDebugTextAlpha = 255;

// The empty frame's clear: colour, depth and stencil.
constexpr uint32_t kClearAll = 0xF;

// The launch data the demo launcher leaves starts with 'CDL1'.
constexpr uint32_t kDemoLauncherMagic = 0x43444C31u;

// The pad managers' stacks, each of four units to start.
constexpr int32_t kPadManagerStackUnits = 4;

// The game threads (1 to 5) are made suspended with 256 KB of stack, each on the hardware thread of its id; the file
// thread (4) is started at once.
constexpr uint32_t kGameThreadStack = 0x40000;
constexpr uint32_t kFileThread = 4;

// The debug hooks the file thread runs: its start (hook 18) and its wake (hook 24).
constexpr uint32_t kHookFileThreadStart = 18;
constexpr uint32_t kHookFileThreadWake = 24;

// The debug database: its folder (packed when the debug pack is there), its name, its database index (2), its kind
// and the pack flag.
constexpr const char* kDebugPackedFolder = "packed\\";
constexpr const char* kDebugFolder = "debug\\";
constexpr uint32_t kDebugDbIndex = 2;
constexpr uint32_t kDebugDbFlags = 0x6000FF;

// The boot pad: a pad info of kind 4, pushed as "bootup".
constexpr uint32_t kBootPadKind = 4;
constexpr const char* kBootPadName = "bootup";

// The movie thread's stack (12 KB), and how long the boot waits between checks of it (30 ms).
constexpr uint32_t kMovieThreadStack = 0x3000;
constexpr uint32_t kWaitMilliseconds = 30;

// The front end's scripts loaded first, then the stats of the front end garden's background and avatars whose bundles
// load after them (the guest's table at 0x821120D8, 24 names 128 bytes apart).
constexpr const char* kFrontEndGardenScript = "aid_script_pinata_game_newfrontend_garden";
constexpr const char* kBootBorderScript = "aid_script_pinata_game_bootborder";
constexpr const char* kFrontEndStats[] = {
    "aid_statspinata_pinata_background_background_1", "aid_statspinata_pinata_avatar_prop_130",
    "aid_statspinata_pinata_avatar_zzsignpost_4",     "aid_statspinata_pinata_avatar_zzsignpost_10",
    "aid_statspinata_pinata_avatar_zzsignpost_7",     "aid_statspinata_pinata_avatar_zzsignpost_8",
    "aid_statspinata_pinata_avatar_zzsignpost_6",     "aid_statspinata_pinata_avatar_zzsignpost_9",
    "aid_statspinata_pinata_avatar_zzsignpost_11",    "aid_statspinata_pinata_avatar_biftree_5",
    "aid_statspinata_pinata_avatar_prop_139",         "aid_statspinata_pinata_avatar_biftree_4",
    "aid_statspinata_pinata_avatar_flowerhead_4",     "aid_statspinata_pinata_avatar_bifplant_14",
    "aid_statspinata_pinata_avatar_bifplant_13",      "aid_statspinata_pinata_avatar_flowerhead_3",
    "aid_statspinata_pinata_avatar_flowerhead_1",     "aid_statspinata_pinata_avatar_bifplant_11",
    "aid_statspinata_pinata_avatar_flowerhead_2",     "aid_statspinata_pinata_avatar_bifplant_12",
    "aid_statspinata_pinata_avatar_biftree_21",       "aid_statspinata_pinata_avatar_biftree_14",
    "aid_statspinata_pinata_avatar_bifplant_22",      "aid_statspinata_pinata_avatar_biftree_16",
};
static_assert(sizeof(kFrontEndStats) / sizeof(kFrontEndStats[0]) == 24);

// The first scene: XUI scene 147 for every user, nested in nothing.
constexpr uint32_t kFirstXuiScene = 147;
constexpr uint32_t kNoParent = 0xFFFFFFFFu;
constexpr uint8_t kAllUsers = 0xFF;

// The language whose glyphs are cached before the game starts (9, Chinese), and those glyphs (0x82112CD8, 334
// characters of the legal and online notices).
constexpr int32_t kLanguageChinese = 9;
constexpr uint16_t kChineseGlyphs[] = {
    0x6B63, 0x5728, 0x5132, 0x5B58, 0x5167, 0x5BB9, 0xFF0C, 0x8ACB, 0x52FF, 0x95DC, 0x9589, 0x4E3B, 0x6A5F, 0x6309, 0x0053, 0x0054,
    0x0041, 0x0052, 0x0020, 0x9375, 0x300C, 0x8FD4, 0x56DE, 0x300D, 0x96E2, 0x958B, 0x793A, 0x7BC4, 0x00A9, 0x0026, 0x0028, 0x0070,
    0x0029, 0x0032, 0x0030, 0x0038, 0x004D, 0x0069, 0x0063, 0x0072, 0x006F, 0x0073, 0x0066, 0x0074, 0x0043, 0x0070, 0x0061, 0x0074,
    0x006E, 0x3002, 0x8457, 0x4F5C, 0x6B0A, 0x6240, 0x6709, 0x4E26, 0x4FDD, 0x7559, 0x4E00, 0x5207, 0x5229, 0x904A, 0x6232, 0x7531,
    0x0065, 0x958B, 0x767C, 0x73A9, 0x5BB6, 0x63D0, 0x4F9B, 0x4E4B, 0x7DDA, 0x4E0A, 0x904A, 0x6232, 0x5167, 0x5BB9, 0x53EF, 0x80FD,
    0x6703, 0x4E0D, 0x540C, 0x904A, 0x6232, 0x9AD4, 0x9A57, 0x7DDA, 0x4E0A, 0x904A, 0x6232, 0x9AD4, 0x9A57, 0x53EF, 0x80FD, 0x56E0,
    0x9023, 0x7DDA, 0x901F, 0x5EA6, 0x8207, 0x54C1, 0x8CEA, 0x800C, 0x4E0D, 0x540C, 0x4F60, 0x597D, 0x4F60, 0x5DF2, 0x7D93, 0x6210,
    0x529F, 0x767B, 0x5165, 0x5BF6, 0x8C9D, 0x842C, 0x6B72, 0xFF1A, 0x6A02, 0x5712, 0x5371, 0x7684, 0x904A, 0x6232, 0x56C9, 0xFF01,
    0x8B66, 0x544A, 0xFF1A, 0x672C, 0x904A, 0x6232, 0x4F7F, 0x7528, 0x81EA, 0x52D5, 0x5132, 0x5B58, 0x529F, 0x80FD, 0x7576, 0x5132,
    0x5B58, 0x8A0A, 0x606F, 0x986F, 0x793A, 0x65BC, 0x87A2, 0x5E55, 0x6642, 0x82E5, 0x5C07, 0x0058, 0x0062, 0x0078, 0x0033, 0x0036,
    0x8A18, 0x61B6, 0x5323, 0x79FB, 0x9664, 0x6216, 0x96FB, 0x6E90, 0x53EF, 0x80FD, 0x6703, 0x5C0E, 0x81F4, 0x8CC7, 0x6599, 0x907A,
    0x5931, 0x82E5, 0x5728, 0x904A, 0x6232, 0x4E2D, 0x79FB, 0x9664, 0x8A18, 0x61B6, 0x5323, 0x4F60, 0x5C07, 0x6703, 0x5230, 0x904A,
    0x6232, 0x958B, 0x59CB, 0x756B, 0x9762, 0x7E7C, 0x7E8C, 0x4F60, 0x6C92, 0x53EF, 0x7528, 0x7684, 0x73A9, 0x5BB6, 0x8A2D, 0x5B9A,
    0x6A94, 0x82E5, 0x8981, 0x5EFA, 0x7ACB, 0x6216, 0x8F09, 0x71B1, 0x547C, 0x547C, 0x6C99, 0x6F20, 0x8DEF, 0x6A19, 0x822C, 0x82B1,
    0x5712, 0x904A, 0x6232, 0x904A, 0x6232, 0x6559, 0x5B78, 0x82B1, 0x5712, 0x77AD, 0x89E3, 0x7DDA, 0x4E0A, 0x5B89, 0x5168, 0x8981,
    0x8A23, 0x004C, 0x0049, 0x0056, 0x0045, 0x7CFB, 0x7D71, 0x9023, 0x7DDA, 0x82B1, 0x5712, 0x904A, 0x6232, 0x67E5, 0x770B, 0x73A9,
    0x5BB6, 0x72C0, 0x614B, 0x6B61, 0x6A02, 0x82B1, 0x5712, 0x904A, 0x6232, 0x904A, 0x6232, 0x88FD, 0x7FA4, 0x82B1, 0x5712, 0x904A,
    0x6232, 0x5165, 0x8A2D, 0x5B9A, 0x6A94, 0x7ACB, 0x523B, 0x5982, 0x679C, 0x4F60, 0x5728, 0x7121, 0x8A2D, 0x5B9A, 0x6A94, 0x7684,
    0x72C0, 0x614B, 0x4E0B, 0x7E7C, 0x7E8C, 0x9032, 0x884C, 0x904A, 0x6232, 0x904A, 0x6232, 0x5C07, 0x7121, 0x6CD5, 0x5132, 0x5B58,
    0xFF01, 0x7E7C, 0x7E8C, 0x6210, 0x529F, 0x767B, 0x5165, 0x7121, 0x73A9, 0x5BB6, 0x8A2D, 0x5B9A, 0x6A94, 0x5BF6, 0x8C9D, 0x6D3E,
    0x5C0D, 0x7E3D, 0x90E8, 0x82B1, 0x5712, 0x8DEF, 0x6A19, 0x51B7, 0x98BC, 0x98BC, 0x6975, 0x5340, 0x8DEF, 0x6A19,
};
static_assert(sizeof(kChineseGlyphs) / sizeof(kChineseGlyphs[0]) == 334);

void Sleep(uint32_t milliseconds) {
  if (milliseconds == 0) {
    std::this_thread::yield();
  } else {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
  }
}

// The file thread's debug hooks take the hook's argument, which the async functions do not.
void FileThreadStartHook(void* data) {
  fs::fsThreadAsyncInit();
}

void FileThreadWakeHook(void* data) {
  fs::fsThreadAsyncCheckPostbox();
}

// The packed debug database names each asset by its aid (meDebugGetAid), which the database calls as its file name
// function.
const char* DebugAidAsFileName(uint32_t dbId, const uint8_t* aid) {
  return reinterpret_cast<const char*>(asset::meDebugGetAid(dbId, aid));
}

// The thread entries as the platform calls them.
uint32_t GameThreadEntry(void* parameter) {
  return thread::meThreadStart(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(parameter)));
}

uint32_t MovieThreadEntry(void* parameter) {
  return mePlayVideos(static_cast<appBootXenonMovie_s*>(parameter));
}

// The empty scene callbacks main installs (nullsub_1, 0x8249E9D0).
void NullSceneTick(appScene_s* scene) {
}

void NullSetupScript(const void* script) {
}

// The bundles of a stats aid loaded at once and freed, keeping what is preloaded.
void LoadAndFreeBundles(const uint8_t* aid, asset::assetDbPackageManagerLoadUnit_s* unit) {
  DETIP_ZONE("boot load bundles");
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 1, 0);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnitKeepPreloaded(unit);
}

// The render device's owner made the calling thread (the original checks an owner first only in its debug build).
void TakeRenderDevice() {
  uint32_t* const owner = gpu::D3DDeviceGetOwnerThread(video::videoMainGetD3DDevice());
  if (*owner != 0) {
    platform::CurrentThreadId();
  }
  *owner = platform::CurrentThreadId();
}

// Native only: whether a scene of the stack is loading (or none is there yet), and the name of the last one that is
// (else the active scene's), for the asset service's load spans (assets/asset_stats.h).
bool SceneLoading(std::string_view* name) {
  const appSceneWorkspace_s* const scenes = appSceneGetWorkspace();
  const bool active = scenes->activeScene != nullptr && scenes->activeScene->scene != nullptr;
  if (active) {
    *name = scenes->activeScene->scene->sceneName;
  }
  bool loading = !active;
  for (const appSceneUnit_s& unit : scenes->scenes) {
    const appScene_s* const scene = unit.scene;
    if (scene != nullptr && (scene->loading != 0 || scene->mode == kSceneModeLoading)) {
      loading = true;
      *name = scene->sceneName;
    }
  }
  return loading;
}

// One frame of appMainLoop: its tick, then its draw. `running` is the loop's word, set to what the tick returned.
// Returns false once the tick ends the loop.
bool MainLoopFrame(void* running) {
  DETIP_ZONE("MainLoopFrame");
  int32_t& result = *static_cast<int32_t*>(running);
  result = appMainTickPreDraw();
  // Native only: the mouse captured for the garden camera while it has the player's pad, freed otherwise.
  cursor::cursorCameraMouseFrame();
  appMainDraw();
  // Native only: the asset service's frame step, after the game's own asset tick (assetManTick in appMainDraw).
  std::string_view loadingScene;
  const bool loading = SceneLoading(&loadingScene);
  assets::ServiceFrame(loading, loadingScene);
  // Native only: what the photo gallery's threads found, told to the game (game/photos/photo_gallery.h).
  photos::photoGalleryFrameEnd();
  // Native only: the frame's fingerprint and checkpoints of a recorded or replayed run (game/replay/replay.h).
  replay::replayFrameEnd();
  // Native only: the frame's end for the profiler and --frame-stats (core/profile.h, core/frame_stats.h), numbered as
  // the recording numbers it when there is one.
  static uint64_t frames = 0;
  DETIP_FRAME_MARK();
  const uint64_t number = replay::replayFramesStarted() ? replay::replayFrame() : frames;
  platform::FrameLoadCount();
  const profile::FrameTimes times = profile::FrameStatsFrameEnd(number);
  if (!loading && times.frame >= profile::kLongFrameMs) {
    platform::LogInfo("frame: {} took {}", number, profile::FrameTimesText(times));
  }
  ++frames;
  return result != 0;
}

}  // namespace

mainStatics_s* mainGetStatics() {
  static mainStatics_s* const statics = NewArray<mainStatics_s>(1);
  return statics;
}

launchReturn_s* appGetLaunchReturn() {
  return &mainGetStatics()->launch;
}

int32_t appMainGetDemoMode() {
  return mainGetStatics()->demoMode;
}

demoLaunchData_s* appMainGetDemoLaunchData() {
  return reinterpret_cast<demoLaunchData_s*>(mainGetStatics()->launch.data.get());
}

int32_t* appBootGetMovieSkipAllowed() {
  static int32_t allowed = 0;
  return &allowed;
}

// main_ReleaseNotOptBuild(): the game's main (see the top of the file). It returns once the main loop ends.
void main_ReleaseNotOptBuild() {
  appBootXenonMovie_s movie = {};
  platform::PerformanceCounterStart();

  // threadMainInitialise
  thread::threadMainThread_s* threads = thread::threadMainGetThreads();
  std::memset(static_cast<void*>(threads), 0, sizeof(thread::threadMainThread_s) * thread::kMainThreadCount);
  const uint32_t firstThreadId = platform::CurrentThreadId();
  std::memcpy(threads[0].unknown_04, &firstThreadId, sizeof(firstThreadId));
  thread::threadMsgWorkspace_s* messages = thread::threadMsgGetWorkspace();
  messages->threadIdTlsIndex = platform::TlsAlloc();
  const uint32_t markSlot = platform::TlsAlloc();
  std::memcpy(messages->unknown_04, &markSlot, sizeof(markSlot));
  platform::TlsSetValue(markSlot, kMainThreadMark);
  platform::TlsSetValue(messages->threadIdTlsIndex, kMainThreadId);
  thread::threadMainSetCurrentSlot(kMainThreadId);
  thread::threadMsgInit();
  gl::glMemInit();

  // fsInit: the data root, the async thread's hooks, the object and stream lists, the game device, and no writing
  // from the disc.
  // appBootGetDVDRoot copies "GAME:\beta\" into the data root; natively the data root is the installed content
  // root the platform gives (platform::ContentRootText), so nothing is copied.
  Fn<debug::debugHookFunc>* hooks = debug::debugHookGetHooks();
  hooks[kHookFileThreadStart] = FileThreadStartHook;
  hooks[kHookFileThreadWake] = FileThreadWakeHook;
  fs::fsObjectWorkspace_s* objects = fs::fsObjectGetWorkspace();
  objects->unknown_00 = nullptr;
  objects->head = nullptr;
  objects->numObjects = 0;
  objects->numPendingIO = 0;
  fs::fsStreamGetList() = nullptr;
  fs::fsGameDeviceGetWorkspace()->deviceId = 0;
  // From the disc the original also clears AllowWriteAccess (0x82BF18D4), which nothing reads.

  {
    DETIP_ZONE("videoMainInit");
    video::videoMainInit();
  }

  // camMainInit
  cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  cam::camVirtInit(&camera->defaultVirtCam, kDefaultCameraName, 0);
  video::videoMainWorkspace_s* videoWorkspace = video::videoMainGetWorkspace();
  if (videoWorkspace->wideScreen == 0) {
    camera->defaultVirtCam.aspectType = kCamAspect4By3;
  }
  const FullScreenViewport viewport = {0, 0, videoWorkspace->params.width, videoWorkspace->params.height, 1.0f, 0.0f};
  std::memcpy(camera->FullScreenViewport, &viewport, sizeof(viewport));
  camera->virtCam = nullptr;  // the IDB's xuiViewports.mode, camManDisplayMode_NULL
  camera->viewIsDirty = 1;
  cam::camMainReset();

  render::drawVertexShaderDx9Init();
  render::drawVertexDeclarationDx9Init();
  render::drawPixelShaderDx9Init();

  // debugTvTextInit
  debug::debugTvTextState_s* text = debug::debugTvTextGetState();
  text->x = kDebugTextX;
  text->y = kDebugTextY;
  text->colour = kDebugTextColour;
  text->alpha = kDebugTextAlpha;
  video::videoMainBeginTiling(kClearAll);
  video::videoMainFinishTiling(0);
  draw::drawGammaReset();

  // assetDbInit and assetManInit: the database assets' page list and the manager's units and trees are made by their
  // accessors (natively at the module's own sizes); the manager starts at tick 1, not purging, with no open callback.
  asset::assetDbGetAssetMemory();
  asset::assetManWorkspace_s* manager = asset::assetManGetWorkspace();
  manager->isPurging = 0;
  manager->openCallback = nullptr;
  manager->tick = 1;
  asset::assetSectionInit();

  // The launch data: read when there is any, and the demo launcher's recognised by its first word.
  mainStatics_s* statics = mainGetStatics();
  int32_t launchStatus = platform::LoaderGetLaunchDataSize(&statics->launch.size);
  if (launchStatus == 0) {
    statics->launch.data = static_cast<uint8_t*>(Allocate(statics->launch.size));
    launchStatus = platform::LoaderGetLaunchData(statics->launch.data, statics->launch.size);
  }
  statics->launchDataRead = launchStatus == 0 ? 1 : 0;
  int32_t demoMode = 0;
  if (statics->launch.data != nullptr) {
    const uint8_t* data = statics->launch.data;
    const uint32_t magic = (uint32_t{data[0]} << 24) | (uint32_t{data[1]} << 16) | (uint32_t{data[2]} << 8) | uint32_t{data[3]};
    demoMode = magic == kDemoLauncherMagic ? 1 : 0;
  }
  statics->demoMode = demoMode;
  statics->bootStarted = 1;

  // padInit: the hardware, then each manager's stack.
  {
    DETIP_ZONE("padHardwareInit");
    pad::padHardwareInit();
  }
  pad::padManager_s* managers = pad::padManagerGetWorkspace();
  for (int i = 0; i < pad::kManagerCount; ++i) {
    managers[i].list = ds::dsListAllocX(static_cast<int32_t>(sizeof(pad::padManagerUnit_s)), kPadManagerStackUnits);
    managers[i].size = 0;
    managers[i].lock = 0;
    managers[i].endOfScene = 0;
  }

  // threadMainCreateThreads: the main thread's handle and id, then the game threads made suspended, each on its own
  // hardware thread; the file thread is resumed and waited for.
  threads[0].handle = platform::CurrentThreadHandle();
  const uint32_t mainThreadId = platform::CurrentThreadId();
  std::memcpy(threads[0].unknown_04, &mainThreadId, sizeof(mainThreadId));
  platform::TlsSetValue(messages->threadIdTlsIndex, kMainThreadId);
  for (uint32_t id = 1; id < static_cast<uint32_t>(thread::kMainThreadCount); ++id) {
    thread::threadMainThread_s& unit = threads[id];
    if (unit.started != 0) {
      continue;
    }
    uint32_t threadId = 0;
    unit.handle = platform::ThreadCreate(kGameThreadStack, GameThreadEntry, reinterpret_cast<void*>(static_cast<uintptr_t>(id)), platform::kThreadCreateSuspended, &threadId);
    std::memcpy(unit.unknown_04, &threadId, sizeof(threadId));
    platform::ThreadSetProcessor(unit.handle, id);
  }
  {
    DETIP_ZONE("boot game threads");
    thread::threadMainInitThread();
    platform::ResumeThread(threads[kFileThread].handle);
    while (threads[kFileThread].started == 0 && threads[kFileThread].flag == 0) {
      Sleep(0);
    }
  }

  // The language, then the packages under the data root and the debug database.
  char packagesPath[kPathSize];
  std::snprintf(packagesPath, sizeof(packagesPath), "%s%s", platform::ContentRootText(), kPackagesFolder);
  const uint32_t language = platform::GetLanguage();
  const uint32_t locale = platform::GetLocale();
  const uint32_t region = platform::GetGameRegion();
  {
    DETIP_ZONE("boot language and databases");
    {
      DETIP_ZONE("locMainSetLanguage");
      loc::locMainSetLanguage(language, locale, (region >> 8) & 0xFF);
    }
    {
      DETIP_ZONE("assetDbPackageManagerInit");
      asset::assetDbPackageManagerInit(packagesPath);
    }
    if (asset::debugPackInitialized() != 0) {
      asset::assetDbDebugAdd(kDebugPackedFolder, 0, DebugAidAsFileName, 0, kDebugDbIndex, kDebugDbFlags, 1);
    } else {
      asset::assetDbDebugAdd(kDebugFolder, 0, asset::meGetDebugFilename, 0, kDebugDbIndex, kDebugDbFlags, 0);
    }
  }
  *gpu::D3DDeviceGetOwnerThread(video::videoMainGetD3DDevice()) = 0;

  // The boot pad and the boot movies, played on their own thread while the game loads; the boot waits until they are
  // cached.
  Ptr<pad::padInfo_s> bootPad = nullptr;
  pad::padInfoInit(&bootPad, kBootPadKind, 0);
  movie.pad = bootPad.get();
  pad::padManagerPush(bootPad, kBootPadName);
  movie.moviePlayer = movie::moviePlayerWmvInit(0);
  const platform::Handle movieThread = platform::ThreadCreate(kMovieThreadStack, MovieThreadEntry, &movie, 0, nullptr);
  {
    DETIP_ZONE("boot wait for movies cached");
    while (appMainGetStatics()->finishedCachingMovies == 0) {
      Sleep(kWaitMilliseconds);
    }
  }

  {
    DETIP_ZONE("appMainBoot");
    appMainBoot();
  }
  {
    DETIP_ZONE("audioMainInit");
    audio::audioMainInit();
  }

  // The front end's scripts' bundles, then each background's, the loading screen kept up between them.
  uint8_t frontEndAid[asset::kAidSize];
  uint8_t bootBorderAid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(kFrontEndGardenScript, frontEndAid);
  asset::statsCommonGetStatsAidFromTag(kBootBorderScript, bootBorderAid);
  // The original then starts loading the package numbered by the package manager's word at +0x1A8 when it is set
  // (meStartLoadingPackage with a load unit of its own); retail's assetDbPackageManagerInit clears that word and nothing
  // sets it, so the load never happens. The native workspace keeps the look up table's timestamp in that place, so it
  // is not read here.
  asset::assetDbPackageManagerLoadUnit_s unit;
  LoadAndFreeBundles(bootBorderAid, &unit);
  LoadAndFreeBundles(frontEndAid, &unit);
  for (const char* tag : kFrontEndStats) {
    uint8_t statsAid[asset::kAidSize];
    asset::statsCommonGetStatsAidFromTag(tag, statsAid);
    LoadAndFreeBundles(statsAid, &unit);
    video::videoMainUpdateUILoadingScreen();
  }
  game::gameAssetRefInit();
  video::videoMainUpdateUILoadingScreen();
  {
    DETIP_ZONE("uiSystemInit");
    ui::uiSystemInit();
  }
  video::videoMainUpdateUILoadingScreen();
  *appBootGetMovieSkipAllowed() = 1;
  hook::meInitSundry();

  // The pinata game's callbacks on every scene, and the scene hooks.
  scene::sceneMainGameCallbacks_s* callbacks = scene::sceneMainGetGameCallbacks();
  callbacks->init = scene::sceneMainPinataInit;
  callbacks->construct = scene::sceneMainPinataConstruct;
  callbacks->tick = NullSceneTick;
  callbacks->tickPlay = scene::sceneMainPinataTickPlay;
  callbacks->resetToStartOfGame = scene::sceneMainPinataResetToStartOfGame;
  callbacks->destruct = scene::sceneMainPinataDestruct;
  callbacks->setMode = nullptr;
  scene::sceneMainHooks_s* sceneHooks = scene::sceneMainGetHooks();
  sceneHooks->loading = nullptr;
  sceneHooks->scriptAid = nullptr;
  sceneHooks->script = NullSetupScript;
  sceneHooks->kill = nullptr;
  // The word after the hooks (0x82C4EB44) is set to rex_Null (0x825CE718) too; nothing in the IDB reads it.
  video::videoMainUpdateUILoadingScreen();
  {
    DETIP_ZONE("appSceneInit");
    appSceneInit();
  }
  video::videoMainUpdateUILoadingScreen();

  // The XUI font renderer, then the font cache ticked until the movies are over.
  fontcache::Xui_FontCache_Renderer* renderer = fontcache::fontcacheRendererNew();
  video::videoMainUpdateUILoadingScreen();
  ui::XuiFontSetRenderer(renderer);
  // Natively the window's events are taken here too: the movie thread presents, but only this thread may take them, and
  // the pads the movie thread reads to skip a movie are built from them (the console's pads were read directly).
  uint32_t exitCode = platform::kThreadStillActive;
  do {
    DETIP_ZONE("boot wait for movies to end");
    exitCode = platform::ThreadGetExitCode(movieThread);
    fontcache::CFontCache__UpdateCache(fontcache::fontcacheFontCache());
    video::videoMainUpdateUILoadingScreen();
    render::renderDevicePumpEvents();
    Sleep(kWaitMilliseconds);
  } while (exitCode == platform::kThreadStillActive);
  TakeRenderDevice();
  video::videoMainUpdateUILoadingScreen();

  // The first scene.
  ui::uiXuiSceneCreateInit_s init = {};
  init.parent = kNoParent;
  init.user = kAllUsers;
  ui::uiXuiHandle scene = 0;
  ui::uiXuiSystem_s* xui = ui::uiSystemInstGetXuiSystem();
  ui::XuiSystem_c__CreateScene(xui, kFirstXuiScene, &scene, &init, 0, 0);
  ui::uiXuiSceneNavigateFirst(xui->root, scene, init.user);

  // On a Chinese console every glyph of the notices is drawn into the font cache before the game goes on, the
  // loading screen kept up between passes. The key's last byte is left from the scene's handle.
  if (loc::locGetLanguage() == kLanguageChinese) {
    bool missing = false;
    do {
      missing = false;
      for (const uint16_t glyph : kChineseGlyphs) {
        const fontcache::GlyphKey key = {glyph, 0, static_cast<uint8_t>(scene)};
        if (fontcache::CFontCache__GetChar(fontcache::fontcacheFontCache(), &key) == nullptr) {
          fontcache::CFontCache__PutInCache(fontcache::fontcacheFontCache(), key);
          missing = true;
        } else if (fontcache::CFontCache__PeekChar(fontcache::fontcacheFontCache(), &key) == 0) {
          missing = true;
        }
      }
      fontcache::CFontCache__UpdateCache(fontcache::fontcacheFontCache());
      video::videoMainUpdateUILoadingScreen();
    } while (missing);
  }

  // The movie player let go (its XMV player stopped and released when it still has one), and the boot pad.
  movie::moviePlayerWmv_s* player = movie.moviePlayer;
  if (player->player != nullptr) {
    player->started = 0;
    player->unknown_04 = 0;
    if (player->player != nullptr) {
      audio::audioVolumeSetMute(0);
      if (player->player != nullptr) {
        platform::XmvPlayerStop(player->player, 0);
      }
      platform::XmvPlayerRelease(player->player);
      player->player = nullptr;
    }
  }
  gl::glMemFree(player);
  movie.moviePlayer = nullptr;
  pad::padManagerPop(bootPad);
  pad::padInfoRelease(bootPad);
  bootPad = nullptr;

  if (videoWorkspace->initialising != 1) {
    video::videoMainSetXDKScreenSaver(1);
  }
  videoWorkspace->initialising = 1;
  thread::threadMainResumeAllThreads();

  // appMainLoop: a frame's tick, then its draw, until the tick returns 0.
  //
  // Native only: the platform's events are taken once at the start of each frame, before the tick reads the pads (on
  // the console the system kept the pads and the screen without the game's help). While the player drags the window
  // the system's own loop holds that pump, and the pump runs the loop's frames from inside it (renderDevicePumpEvents),
  // so the game goes on; one of them may end the loop. Once the player closes the window the frame in hand is finished
  // and the loop ends, so main returns and the program shuts down.
  int32_t running = 1;
  while (running != 0) {
    const bool open = render::renderDevicePumpEvents(MainLoopFrame, &running);
    if (running != 0) {
      MainLoopFrame(&running);
    }
    if (!open) {
      running = 0;
    }
  }
  appMainFileFinishSaves();  // native only: a window closed during a save
  // Native only: the last frame's render jobs finished and the render thread stopped before the program shuts down.
  rendermanager::rendermanagerSystemPinataStopRenderThread();
  modding::Stop();  // native only: the mods' scripts and avatars let go while the game is still there
}
DETIP_NATIVE(sub_821C3D58, main_ReleaseNotOptBuild);

}  // namespace detip::native::app
