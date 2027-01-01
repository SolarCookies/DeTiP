// app_main_guide, native: the Xbox guide and the system UI blades the game opens (stage 1
// game/app/app_main/app_main_guide.cpp): the keyboard, the device selector, the marketplace and the sign in, each
// started, watched until it closes, with the game paused while one is up. The file also holds appMainInit, the engine's
// set up before the first scene, where the retail link order put it.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/achievement/achievement.h"
#include "game/app/app.h"
#include "game/app/app_pending.h"
#include "game/app/app_support.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model_types.h"
#include "game/loc/loc.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_sfx.h"
#include "game/scenegraph/scenegraph_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::app {

namespace {

// What a blade's show call answers when the guide is busy (ERROR_ACCESS_DENIED): it is tried again next tick.
constexpr uint32_t kGuideBusy = 5;

// An overlapped state's first word while the blade is still up (ERROR_IO_PENDING).
constexpr uint32_t kIoPending = 997;

// The locales (XGetLocale) whose keyboard takes the layout flag.
bool LocaleHasOwnKeyboard(uint32_t locale) {
  switch (locale) {
    case 9:
    case 16:
    case 23:
    case 25:
    case 26:
    case 29:
    case 32:
      return true;
    default:
      return false;
  }
}

// A wide string copied into the guide's buffer of size characters (at most 255 copied), or the buffer emptied without
// one.
void CopyText(char16_t* dest, uint32_t size, const char16_t* source) {
  if (source != nullptr) {
    libcmt::wcsncpy_s(dest, size, source, 255);
  } else {
    dest[0] = 0;
  }
}

// appMainInit's constants.
constexpr float kTicksPerSecond = std::bit_cast<float>(0x426FFFFFu);  // 59.999996, 0x821612C8
constexpr const char* kDefaultAssetRef = "aid_misc_common_gameassetref_default";  // 0x82119AA0
constexpr float kDefaultLineWidth = 2.0f;                                         // 0x820E6F80
constexpr uint32_t kDefaultLineState = 0xFFFFFFFF;                                // 0x820E8FF8
constexpr uint32_t kAidSize = 128;

// The scene transition types appMainInit fills (the second is left as it is).
constexpr uint32_t kTransitionNone = 0;
constexpr uint32_t kTransitionTexture = 2;
constexpr uint32_t kTransitionFadeToBlack = 3;

// A transition step that does nothing (nullsub_1, 0x8249E9D0).
void NullTransition(scene::sceneTransition_s* transition) {
}

// The debug hooks appMainInit fills: the live thread's work and one that does nothing (nullsub_1).
constexpr uint32_t kDebugHookLiveThread = 21;
constexpr uint32_t kDebugHookNull = 15;

void NullHook(void* data) {
}

// The script op handlers appMainInit registers, in the guest's order: the guest calls each as handler(entry, scene, 0,
// 0), which these adapters pass on to the native versions with the arguments each takes (native only, unmarked).
uint32_t OpExecuteScriptOpcode(script::scriptListEntry_s* entry, appScene_s* scene, int32_t a, int32_t b) {
  return base::meExecuteScriptOpcode(entry);
}

uint32_t OpActors(script::scriptListEntry_s* entry, appScene_s* scene, int32_t a, int32_t b) {
  return scene::sceneScript2ActorsExecute(entry, scene);
}

uint32_t OpAvatar(script::scriptListEntry_s* entry, appScene_s* scene, int32_t a, int32_t b) {
  return scene::sceneScript2AvatarExecute(entry, scene);
}

uint32_t OpBackground(script::scriptListEntry_s* entry, appScene_s* scene, int32_t a, int32_t b) {
  return scene::sceneScript2BackgroundExecute(entry, scene, a);
}

uint32_t OpMiscGetOpcodeResult(script::scriptListEntry_s* entry, appScene_s* scene, int32_t a, int32_t b) {
  return scene::sceneScript2MiscGetOpcodeResult(entry);
}

uint32_t OpMisc(script::scriptListEntry_s* entry, appScene_s* scene, int32_t a, int32_t b) {
  return scene::sceneScript2MiscExecute(entry, scene);
}

uint32_t OpMusic(script::scriptListEntry_s* entry, appScene_s* scene, int32_t a, int32_t b) {
  return scene::sceneScript2MusicExecute(entry, scene);
}

uint32_t OpSetup(script::scriptListEntry_s* entry, appScene_s* scene, int32_t a, int32_t b) {
  return scene::sceneScript2SetupExecute(entry, scene, a);
}

constexpr script::scriptOpHandlerFunc kScriptOpHandlers[] = {
    OpExecuteScriptOpcode,  // meExecuteScriptOpcode, 0x821F0540
    OpActors,               // sceneScript2ActorsExecute, 0x8226B068
    OpAvatar,               // sceneScript2AvatarExecute, 0x8226B190
    OpBackground,           // sceneScript2BackgroundExecute, 0x8226B250
    OpMiscGetOpcodeResult,  // sceneScript2MiscGetOpcodeResult, 0x8226B338
    OpMisc,                 // sceneScript2MiscExecute, 0x8226B360
    OpMusic,                // sceneScript2MusicExecute, 0x8226B7D0
    OpSetup,                // sceneScript2SetupExecute, 0x8226BA78
};

constexpr uint32_t kScriptOpHandlerCount = sizeof(kScriptOpHandlers) / sizeof(kScriptOpHandlers[0]);

// The bounded threads with a static draw workspace.
constexpr uint32_t kStaticDrawWorkspaceCount = 6;

// The system notification areas of each listener (0x820EBEE0).
constexpr uint64_t kNotifyAreas[game::kGameNotifyTypes] = {1, 2, 4, 0x20};

}  // namespace

// appMainGuideTick(): the running blade watched: a start mode shows its UI (again next tick while the guide is busy)
// and moves to its in use mode; an in use mode ends when its overlapped completes, the keyboard calling its callback.
// While the guide or a blade other than the keyboard is up, every scene is kept paused and flagged as paused by the
// guide, unless the game is paused already or multiplayer.
void appMainGuideTick() {
  appMainGuideInst_s* guide = appMainGuideGetInst();
  switch (guide->mode) {
    case kGuideModeInactive:
      return;
    case kGuideModeKeyboardStart: {
      appMainGuideKeyboard_s& keyboard = guide->keyboard;
      const uint32_t result = platform::online::ShowKeyboardUI(static_cast<uint32_t>(keyboard.userIndex), keyboard.layout, keyboard.defaultText, keyboard.titleText, keyboard.descriptionText, keyboard.buffer, keyboard.bufferSize, &keyboard.overlapped);
      const int32_t mode = guide->mode;
      if (result != kGuideBusy && mode != kGuideModeKeyboardInUse) {
        // meAppMainGuideSetMode(KeyboardInUse), inlined: a keyboard never pauses the game.
        if (mode == kGuideModeInactive) {
          support::SendUiMsg(kMsgGuideOpened);
        } else {
          support::GuideDropBlade(mode);
        }
        guide->mode = kGuideModeKeyboardInUse;
      }
      return;
    }
    case kGuideModeKeyboardInUse: {
      appMainGuideKeyboard_s& keyboard = guide->keyboard;
      if (keyboard.overlapped.internalLow == kIoPending) {
        return;
      }
      meAppMainGuideSetMode(kGuideModeInactive);
      const appMainGuideKeyboardDoneFunc callback = keyboard.completedCallback;
      if (callback != nullptr) {
        callback(keyboard.completedCallbackData);
        keyboard.completedCallback = nullptr;
      }
      return;
    }
    case kGuideModeDeviceStart: {
      appMainGuideDeviceSelector_s& device = guide->device;
      const uint32_t result = platform::online::ShowDeviceSelectorUI(static_cast<uint32_t>(device.userIndex), device.wanted, device.flags, device.bytesRequired, device.result, &device.overlapped);
      if (result == kGuideBusy || guide->mode == kGuideModeDeviceInUse) {
        break;
      }
      support::GuideLeaveMode(guide->mode, kGuideModeDeviceInUse);
      guide->mode = kGuideModeDeviceInUse;
      break;
    }
    case kGuideModeDeviceInUse:
      if (guide->device.overlapped.internalLow != kIoPending) {
        meAppMainGuideSetMode(kGuideModeInactive);
      }
      break;
    case kGuideModeMarketplaceStart: {
      const appMainGuideMarketplace_s& marketplace = guide->marketplace;
      const uint32_t result = platform::online::ShowMarketplaceUI(marketplace.userIndex, marketplace.entryPoint, marketplace.offerId, marketplace.contentCategories);
      if (result == kGuideBusy || guide->mode == kGuideModeMarketplaceInUse) {
        break;
      }
      support::GuideLeaveMode(guide->mode, kGuideModeMarketplaceInUse);
      guide->mode = kGuideModeMarketplaceInUse;
      break;
    }
    case kGuideModeLogonStart:
      if (platform::online::ShowSigninUI(guide->logonPanes, 0) != kGuideBusy) {
        meAppMainGuideSetMode(kGuideModeLogonInUse);
      }
      break;
    default:
      break;
  }
  if (guide->mode == kGuideModeInactive) {
    return;
  }
  if (appMainPauseGetWorkspace()->mode == kPauseModePaused || support::IsMultiplayerGame()) {
    return;
  }
  pad::padHardwareRumblePause() = 1;
  support::PauseScenesAndFlag(&appScene_s::pausedByGuide);
  if (guide->pauseCounter == 0) {
    guide->pauseCounter = 1;
  }
}
DETIP_NATIVE(sub_821C76B8, appMainGuideTick);

// appMainGuideRunKeyboard(userIndex, flags, defaultText, title, description, result, resultSize, callback,
// callbackData, clearResult): the keyboard blade set up and started for the UI's user (the retail build ignores
// userIndex and flags), with the layout flag for the locales that have their own keyboard. callback(callbackData) runs
// when it closes. The default text is copied with the result's size as its buffer's (as the original does; at most 255
// characters are copied, so it fits).
void appMainGuideRunKeyboard(uint32_t a, uint32_t b, const char16_t* defaultText, const char16_t* title, const char16_t* description, char16_t* result, uint32_t length, appMainGuideKeyboardDoneFunc callback, void* data, uint32_t c) {
  const uint32_t locale = platform::GetLocale();
  const uint32_t layout = LocaleHasOwnKeyboard(locale) ? 1u : 0u;
  appMainGuideKeyboard_s& keyboard = appMainGuideGetInst()->keyboard;
  keyboard.userIndex = -1;
  keyboard.layout = layout;
  keyboard.buffer = result;
  keyboard.bufferSize = length;
  keyboard.completedCallback = callback;
  keyboard.completedCallbackData = data;
  gl::glMemClear1(&keyboard.overlapped, 0, static_cast<uint32_t>(sizeof(keyboard.overlapped)));
  CopyText(keyboard.defaultText, length, defaultText);
  CopyText(keyboard.titleText, 256, title);
  CopyText(keyboard.descriptionText, 256, description);
  if (keyboard.userIndex == -1) {
    keyboard.userIndex = static_cast<int32_t>(ui::uiSystemGetSignedInUser());
  }
  if (c != 0) {
    result[0] = 0;
  }
  meAppMainGuideSetMode(kGuideModeKeyboardStart);
}
DETIP_NATIVE(sub_821C7C40, appMainGuideRunKeyboard);

// appMainGuideClearKeyboardDone() (native only, written inline by the crate's destruct): the keyboard's completion
// callback and its data dropped, so a keyboard still up calls nothing back into what is going away.
void appMainGuideClearKeyboardDone() {
  appMainGuideKeyboard_s& keyboard = appMainGuideGetInst()->keyboard;
  keyboard.completedCallback = nullptr;
  keyboard.completedCallbackData = nullptr;
}

// appMainGuideRunLogon(panes) (proposed: the beta's appMainGuideRunLogon with meAppMainGuideTryRunLogon and the mode
// change inlined): the sign in blade started with panes, unless it already is.
void appMainGuideRunLogon(uint32_t panes) {
  appMainGuideInst_s* guide = appMainGuideGetInst();
  const int32_t mode = guide->mode;
  guide->logonPanes = panes;
  if (mode == kGuideModeLogonStart) {
    return;
  }
  support::GuideLeaveMode(mode, kGuideModeLogonStart);
  guide->mode = kGuideModeLogonStart;
  guide->activeBlades |= kBladeLogon;
}
DETIP_NATIVE(sub_821C7DE8, appMainGuideRunLogon);

// appMainGuideRunDirtyDisk(): the dirty disk screen: frames presented forever, the game goes no further.
void appMainGuideRunDirtyDisk() {
  for (;;) {
    video::videoMainAfterRender(1, 1);
  }
}
DETIP_NATIVE(sub_821C7F28, appMainGuideRunDirtyDisk);

// meAppMainGuideNotify(data): the guide opened or closed (XN_SYS_UI). Opening it while nothing runs pauses the game and
// tells the UI; closing it ends the guide, the marketplace and the sign in.
void meAppMainGuideNotify(const game::gameNotifyData_s* data) {
  const uint32_t open = data->data;
  appMainGuideInst_s* guide = appMainGuideGetInst();
  switch (guide->mode) {
    case kGuideModeInactive:
      if (open == 0) {
        return;
      }
      if (support::GuideShouldPauseGame()) {
        support::GuidePauseGame();
      }
      support::SendUiMsg(kMsgGuideOpened);
      guide->mode = kGuideModeActive;
      return;
    case kGuideModeActive:
    case kGuideModeMarketplaceInUse:
    case kGuideModeLogonInUse:
      if (open == 0) {
        meAppMainGuideSetMode(kGuideModeInactive);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_821C7F48, meAppMainGuideNotify);

// meAppMainGuideSetMode(mode): the guide's mode changed: the old mode left (see GuideLeaveMode), a start mode raises
// its blade, and going inactive unpauses what the guide paused.
void meAppMainGuideSetMode(uint32_t mode) {
  appMainGuideInst_s* guide = appMainGuideGetInst();
  const int32_t old = guide->mode;
  const int32_t next = static_cast<int32_t>(mode);
  if (old == next) {
    return;
  }
  support::GuideLeaveMode(old, next);
  guide->mode = next;
  switch (next) {
    case kGuideModeInactive:
      if (guide->pauseCounter != 0) {
        pad::padHardwareRumblePause() = 0;
        appSceneUnpauseAllScenesAfterGuide();
        --guide->pauseCounter;
        support::SendGuideStateChanged(0);
      }
      break;
    case kGuideModeKeyboardStart:
      guide->activeBlades |= kBladeKeyboard;
      break;
    case kGuideModeDeviceStart:
      guide->activeBlades |= kBladeDevice;
      break;
    case kGuideModeMarketplaceStart:
      guide->activeBlades |= kBladeMarketplace;
      break;
    case kGuideModeLogonStart:
      guide->activeBlades |= kBladeLogon;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_821C8068, meAppMainGuideSetMode);

// appMainInit(): the engine's modules set up before the first scene: the stopwatch, the ticker (glTickerInit, inlined),
// the exception filter, localisation and the base assets, the scene transition types, the demand assets, the default
// asset references, the debug hooks and the scene script op handlers, the draw state, the id master, the serialise
// manager, the system notification listeners (gameNotifyInit, inlined) and the achievement and presence tables cleared.
void appMainInit() {
  os::osStopwatchCalculateOverhead();

  // glTickerInit: the clock restarted and one retrace taken as the first frame.
  gl::glTickerWorkspace_s* ticker = gl::glTickerGetWorkspace();
  ticker->prev = 0;
  const float retrace = gl::glTickerGetRetraceSecs();
  ticker->secs = retrace;
  ticker->secsPrev = retrace;
  const float steps = retrace * kTicksPerSecond;
  ticker->count = ml::fpu::ConvertToInt32TowardZero(steps);
  ticker->remainder = steps - static_cast<float>(ticker->count);

  // The original tests meErrorHandler's address first, which is never null.
  *debug::debugGetPreviousExceptionFilter() = platform::SetUnhandledExceptionFilter(debug::meErrorHandler);
  loc::locMainInit();
  base::baseAssetInit();
  const int32_t demandAssetsLoaded = loc::locMainGetWorkspace().demandAssetsLoaded;
  scene::sceneTransitionType_s* types = scene::sceneTransitionGetTypes();
  scene::sceneTransitionType_s& none = types[kTransitionNone];
  none.registerType = NullTransition;
  none.tick = scene::sceneTransitionTextureTick;
  none.draw = NullTransition;
  none.kill = NullTransition;
  none.startFadeOut = scene::sceneTransitionNoneStartFadeOut;
  none.startFadeIn = scene::sceneTransitionNoneStartFadeIn;
  scene::sceneTransitionType_s& texture = types[kTransitionTexture];
  texture.registerType = scene::sceneTransitionRegisterType;
  texture.tick = scene::sceneTransitionTextureTick;
  texture.draw = scene::sceneTransitionTextureDraw;
  texture.kill = scene::sceneTransitionTextureKill;
  texture.startFadeOut = scene::sceneTransitionTextureStartFadeOut;
  texture.startFadeIn = scene::sceneTransitionTextureStartFadeIn;
  scene::sceneTransitionType_s& fadeToBlack = types[kTransitionFadeToBlack];
  fadeToBlack.registerType = NullTransition;
  fadeToBlack.tick = scene::sceneTransitionTextureTick;
  fadeToBlack.draw = scene::sceneTransitionFadeToBlackDraw;
  fadeToBlack.kill = NullTransition;
  fadeToBlack.startFadeOut = scene::sceneTransitionFadeToBlackStartFadeOut;
  fadeToBlack.startFadeIn = NullTransition;
  // The original passes the loctext label and meGetLoctextFilename, which the native demand add has as its own.
  if (demandAssetsLoaded == 0) {
    asset::meAssetDbDemandAdd();
  }

  char aid[kAidSize];
  asset::assetIdPrintf(aid, kDefaultAssetRef);
  game::gameAssetRefRegisterNewAssetRef(aid);

  Fn<debug::debugHookFunc>* hooks = debug::debugHookGetHooks();
  hooks[kDebugHookLiveThread] = live::liveMainThreadSuperFunctionJobby;
  hooks[kDebugHookNull] = NullHook;
  // The scene script op handlers join the table after the ones registered so far; the count is stored before the last.
  Fn<script::scriptOpHandlerFunc>* handlers = script::scriptListGetOpHandlers();
  int32_t* handlerCount = script::scriptListGetOpHandlerCount();
  int32_t opcode = *handlerCount;
  for (uint32_t i = 0; i < kScriptOpHandlerCount - 1; ++i) {
    handlers[opcode] = kScriptOpHandlers[i];
    ++opcode;
  }
  *handlerCount = opcode + 1;
  handlers[opcode] = kScriptOpHandlers[kScriptOpHandlerCount - 1];
  debug::debugHookProjectInit();

  // The dump list's blocks are glModelDumpEntry_s (8 bytes on the guest, a pointer and a word).
  *gl::glModelGetDumpList() = ds::dsListAllocX(static_cast<int32_t>(sizeof(gl::glModelDumpEntry_s)), 10);
  // Every static draw workspace after the first starts as a copy of the first.
  const scenegraph::scenegraphDrawStaticWorkspace_s* first = scenegraph::scenegraphDrawGetWorkspaceOfThread(0);
  for (uint32_t thread = 1; thread < kStaticDrawWorkspaceCount; ++thread) {
    *scenegraph::scenegraphDrawGetWorkspaceOfThread(thread) = *first;
  }
  *render::drawGetFlagsInternalSet() = 0;
  *render::drawGetFlagsInternalClear() = 0;
  *render::drawGetLineWidth() = kDefaultLineWidth;
  *render::drawGetLineState() = kDefaultLineState;
  for (obj::objNetSyncWorkspaceBuffer_s& buffer : obj::objNetSyncGetWorkspace()->buffers) {
    buffer.inUse = 0;
  }
  render::drawOffscreenInit();
  appMainGetStatics()->unusedList = ds::dsListAllocX(24, 4);
  game::gameIdMasterInit();
  serialise::serialiseManagerConstruct();

  // gameNotifyInit: a listener for each notification type, its callback list empty.
  game::gameNotifyWorkspace_s* notify = game::gameNotifyGetWorkspace();
  for (uint32_t type = 0; type < game::kGameNotifyTypes; ++type) {
    game::gameNotifyWorkUnit_s& unit = notify->units[type];
    unit.handle = platform::NotifyCreateListener(kNotifyAreas[type]);
    unit.requestListSentinel.prevPtr = nullptr;
    unit.requestListSentinel.nextPtr = nullptr;
  }

  // The achievement queues cleared: each one's overlapped, its entries and its busy flag.
  for (achievement::achievementQueue_s& queue : achievement::achievementGetWorkspace()->queue) {
    queue.overlapped = {};
    std::memset(queue.list, 0, sizeof(queue.list));
    queue.isBusy = 0;
  }
  std::memset(presence::presenceGetWorkspace(), 0, sizeof(presence::presenceWorkspace_s));
}
DETIP_NATIVE(sub_821C8268, appMainInit);

}  // namespace detip::native::app
