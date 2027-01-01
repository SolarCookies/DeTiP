#include "platform/platform.h"

#include <atomic>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_version.h>
#include <SDL3/SDL_video.h>

// Only SDL_SetMainReady is wanted from SDL_main.h: without this SDL would supply main itself.
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include "core/frame_stats.h"
#include "platform/platform_internal.h"
#include "platform/platform_save_file.h"

namespace detip::native::platform {
namespace {

std::atomic<bool> gQuit = false;
bool gStarted = false;
RawEventHook gRawEventHook = nullptr;
void* gRawEventHookUser = nullptr;

// PumpEvents calls under way on the window's thread: two while a frame runs from inside the system's size loop, which
// holds the outer one (the window's live resize callback).
int gPumpDepth = 0;

bool IsWindowEvent(uint32_t type) {
  return (type >= SDL_EVENT_WINDOW_FIRST && type <= SDL_EVENT_WINDOW_LAST) || type == SDL_EVENT_DROP_FILE;
}

// The next event to take. The outer pump runs the system's messages (SDL_PollEvent) and with them any modal loop of the
// system's; a pump inside it takes only the events already queued, since the loop holding the outer one is running the
// system's messages and pumping again under it would take them from it.
bool NextEvent(SDL_Event& event) {
  const profile::FrameStatScope stat(profile::FrameStat::kSystemEvents);
  if (gPumpDepth > 1) return SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) > 0;
  return SDL_PollEvent(&event);
}

// The controllers brought up to date, whose events the pump then takes with the window's. Apart from the system's
// messages (Init tells SDL so) to be timed by itself: when Windows says its devices have changed, SDL opens every one of
// them here to list them, and that can hold a frame. Not from a pump inside the system's size loop, as in NextEvent.
void UpdateControllers() {
  if (gPumpDepth > 1) return;
  const profile::FrameStatScope stat(profile::FrameStat::kControllers);
  SDL_UpdateJoysticks();
}

#if defined(SDL_PLATFORM_IOS)

// Whether the app is out of sight. The system says so in the middle of a pump, and SDL only to those who watch for it.
std::atomic<bool> gInBackground = false;

bool SDLCALL WatchBackground(void*, SDL_Event* event) {
  if (event->type == SDL_EVENT_DID_ENTER_BACKGROUND) gInBackground = true;
  if (event->type == SDL_EVENT_WILL_ENTER_FOREGROUND || event->type == SDL_EVENT_TERMINATING) gInBackground = false;
  return true;
}

// An app out of sight may not draw on iOS, so the game stands still until it is back. Android's part of SDL does this by itself.
void WaitForForeground() {
  constexpr uint32_t kLookAgainMs = 50;
  while (gInBackground) {
    SDL_PumpEvents();
    SDL_Delay(kLookAgainMs);
  }
}

#endif

}  // namespace

int RunProgram(int argc, char** argv, int (*program)(int argc, char** argv)) {
#if defined(SDL_PLATFORM_IOS)
  return SDL_RunApp(argc, argv, program, nullptr);
#else
  return program(argc, argv);
#endif
}

bool Init(const PlatformOptions& options) {
  if (gStarted) return true;
  // The program has its own main; SDL is told so rather than wrapping it.
  SDL_SetMainReady();
  SDL_SetHint(SDL_HINT_APP_NAME, "DeTiP");
  SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");  // UpdateControllers
  if constexpr (detail::kTouchControls) {
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");  // platform_touch.h
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
  }
#if defined(SDL_PLATFORM_IOS)
  SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");  // a swipe at the edge has to be made twice to leave the game
  SDL_AddEventWatch(WatchBackground, nullptr);
#endif
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) {
    LogError("platform: SDL could not start: {}", SDL_GetError());
    return false;
  }
  gStarted = true;
  gQuit = false;
  profile::FileTimesInto(profile::FrameStat::kFiles);  // the window's thread is the game's main thread
  FilesSetRoots(options.files);
  SaveFilesRemoveUnfinished();
  CrashOptions crash = options.crash;
  if (!options.logFile.empty()) {
    const std::filesystem::path logFile = options.logFile.is_absolute() ? options.logFile : PlayerFolder() / options.logFile;
    if (!LogOpenFile(logFile)) LogWarn("platform: the log file could not be made");
    if (crash.reportBase.empty()) crash.reportBase = logFile;
  }
  CrashHandlerInstall(crash);
  LogInfo("platform: SDL {}.{}.{}, video driver {}", SDL_VERSIONNUM_MAJOR(SDL_GetVersion()), SDL_VERSIONNUM_MINOR(SDL_GetVersion()), SDL_VERSIONNUM_MICRO(SDL_GetVersion()), SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "none");
  if (options.openAudio) audio::Init(options.audio);
  return true;
}

void Shutdown() {
  if (!gStarted) return;
  SaveFilesShutdown();
  FilesShutdown();
  detail::AudioShutdown();
  detail::InputShutdown();
  LogInfo("platform: shut down");
  LogCloseFile();
  SDL_Quit();
  gStarted = false;
}

bool PumpEvents(PumpKind kind) {
  CrashHandlerFrame();
  ++gPumpDepth;
  UpdateControllers();
  SDL_Event event;
  while (NextEvent(event)) {
    if (gRawEventHook && gRawEventHook(&event, gRawEventHookUser)) continue;
    if (event.type == SDL_EVENT_QUIT) RequestQuit();
    if (IsWindowEvent(event.type)) {
      if (Window* window = Window::Main()) {
        window->HandleEvent(&event);
        if (window->CloseRequested()) RequestQuit();
      }
    }
    detail::InputHandleEvent(event);
  }
#if defined(SDL_PLATFORM_IOS)
  WaitForForeground();
#endif
  --gPumpDepth;
  if (kind == PumpKind::kService) return !QuitRequested();
  detail::InputTakeFrame();
  // Not from a pump inside a live resize's frame: the system's size loop holds the outer one, which applies it after.
  if (gPumpDepth == 0) detail::InputApplyMouseCapture();
  // The sound's frame: finished voices let go of their sounds here, on the game's thread.
  audio::Update();
  return !QuitRequested();
}

void RequestQuit() {
  gQuit = true;
}

bool QuitRequested() {
  return gQuit;
}

void SetRawEventHook(RawEventHook hook, void* user) {
  gRawEventHook = hook;
  gRawEventHookUser = user;
}

}  // namespace detip::native::platform
