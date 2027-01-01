// The native program's entry point: the platform started, then the game's own main (main_ReleaseNotOptBuild,
// game/anim/anim_table_ida.cpp), which sets the game up and runs its main loop until the player quits.
//
// The options are one table in app_options.cpp, which --help prints. A run that bothers nobody: SDL_AUDIO_DRIVER=dummy in
// the environment (the mixer runs, nothing is heard) with
//   detip_native --content <folder> --saves <scratch> --settings <scratch> --log <scratch>\run.log --hidden --screenshots <scratch>:15,30
//
// Exit codes: 0 when the player quit, 1 when the platform could not start or no graphics card or driver the renderer
// can use was found (the player is told which were tried), 2 for a recording that is not there, 3 and 4 from the asset
// service, 5 after a crash (its report written), 6 for a replay that differed from its recording, 7 for a layout
// comparison that found a difference, 8 for a route whose wait was not met or a recording made with other mods, 9 for
// --help or an option that cannot be read (app_options.h), when nothing was opened or written.

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

#include "app/app_options.h"
#include "app/launcher/launcher.h"
#include "app/stubs/stub_support.h"
#include "assets/assets.h"
#include "core/frame_stats.h"
#include "core/native_alloc.h"
#include "game/anim/anim_table_ida.h"
#include "game/app/app_install.h"
#include "game/budget/budget.h"
#include "game/budget/budget_dump.h"
#include "game/debug/debug_action.h"
#include "game/debug/debug_options.h"
#include "game/debug/debug_pointers.h"
#include "game/photos/photo_gallery.h"
#include "game/pinatascript/pinatascript_inst.h"
#include "game/render/render_device.h"
#include "game/render/render_screenshots.h"
#include "game/replay/replay.h"
#include "game/settings/settings.h"
#include "game/settings/settings_refs.h"
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "platform/platform_online.h"
#include "render/render_quality.h"

namespace platform = detip::native::platform;
namespace assets = detip::native::assets;
namespace render = detip::native::render;
namespace settings = detip::native::settings;
namespace replay = detip::native::replay;
namespace profile = detip::native::profile;

namespace {

// An on or off option as a bool setting's text.
std::string_view OnOff(std::string_view value) {
  return value == "off" ? "false" : "true";
}

// A route's option step (platform_input_script.h): the test option of that name set again from the value, as on the
// command line. One that changes the game is kept in the recording at this frame (replay.h), so its replay sets it too.
bool RouteOption(std::string_view name, std::string_view value) {
  namespace debug = detip::native::debug;
  namespace budget = detip::native::budget;
  if (debug::debugOptionChangesGame(name)) {
    if (!debug::debugOptionApply(name, value)) return false;
    replay::replayNoteTestOption(name, value);
    return true;
  }
  if (name == "--census") return debug::debugCensusConfigure(value);
  if (name == "--budget-dump") return budget::budgetDumpConfigure(value);
  if (name == "--settings-refs") return detip::native::settings::settingsRefsConfigure(value);
  return false;
}

// Whether the game's files are there. The launcher does not let a player past it without them, so they are missing only when it was
// passed over. On a phone, where nobody sees a log, the player is told so.
bool HasContent() {
  std::error_code error;
  if (platform::IsWithoutDesktop() && !std::filesystem::exists(platform::ContentRoot() / "index.csv", error)) {
    platform::LogError("the game's files are not in {}", platform::ContentRoot().string());
    platform::ShowMessage(platform::MessageKind::kError, "DeTiP: the game's files are missing", std::format("Copy the folder \"content\" of a game installed on a computer into {}, then start DeTiP again.", platform::PlayerFolderInWords()), {"OK"}, nullptr);
    return false;
  }
  return true;
}

int RunGame(int argc, char** argv) {
  platform::LetGoOfOwnConsole();
  detip::native::app::ProgramOptions options;
  if (const std::optional<int> exitCode = detip::native::app::ReadOptions(argc, argv, options)) {
    return *exitCode;
  }
  if (!platform::Init(options.platform)) {
    return 1;
  }
  detip::native::pinatascript::pinatascriptInstSetTrace(options.scriptTrace);
  // The memory fill before the game allocates.
  if (!options.memoryFill.empty()) {
    if (!detip::native::memory_fill::Configure(options.memoryFill)) {
      platform::LogWarn("--memory-fill {}: not poison, zero, fresh=<hex byte>, freed or freed=<hex byte> with commas between; only the parts that read are on", options.memoryFill);
    }
    platform::LogInfo("memory fill: {} (a debug run; docs/native_uninitialised.md)", options.memoryFill);
  }
  // The pointer debug before the game allocates or a stub runs.
  if (!options.pointerDebug.empty()) {
    detip::native::debug::debugPointersOptions_s pointerOptions;
    if (!detip::native::debug::debugPointersParse(options.pointerDebug, &pointerOptions)) {
      platform::LogWarn("--pointer-debug {}: not stubs, stubs=report, high, scan, scan=<seconds>, guard, guard=start, guardmax=<bytes>, guardsample=<n> or quarantine=<megabytes> with commas between; only the parts that read are on", options.pointerDebug);
    }
    if (pointerOptions.stubs) {
      if (detip::native::app::stubs::EnablePointerTraps(pointerOptions.stubsReport)) {
        platform::LogInfo("pointer debug: a link stub that returns a pointer gives a no access trap address (lines starting \"pointer traps\"){}", pointerOptions.stubsReport ? "; a use is logged and the program goes on" : "");
      } else {
        platform::LogError("pointer debug: the stub trap range could not be reserved; stubs give zeroed blocks as ever");
      }
    }
    detip::native::debug::debugPointersStart(pointerOptions);
  }
  if (!options.screenshots.empty() && !render::renderScreenshotsConfigure(options.screenshots)) {
    platform::LogWarn("--screenshots {}: not a folder, a colon and seconds with commas between; none are taken", options.screenshots);
  }
  if (!options.input.empty()) {
    platform::input::InputScriptSetOptionHook(RouteOption);
    platform::input::InputScriptLoad(options.input);
    options.replay.scripted = true;
  }
  // The test options that change the game: a replay sets the recording's (replay.h), any other run these.
  if (options.replay.replay.empty()) {
    for (const auto& [name, value] : options.replay.gameOptions) {
      detip::native::debug::debugOptionApply(name, value);
    }
  }
  if (!options.budgetDumps.empty() && !detip::native::budget::budgetDumpConfigure(options.budgetDumps)) {
    platform::LogWarn("--budget-dump {}: not seconds with commas between; the view is not dumped", options.budgetDumps);
  }
  if (!options.censuses.empty() && !detip::native::debug::debugCensusConfigure(options.censuses)) {
    platform::LogWarn("--census {}: not seconds with commas between; nothing is counted", options.censuses);
  }
  // Before the settings are made, whose sizes and presets go by the machine.
  if (const std::optional<platform::Device> device = platform::ParseDevice(options.device)) {
    platform::PretendDevice(*device);
  } else if (!options.device.empty()) {
    platform::LogWarn("--device {}: not other, macbook-neo or steam-deck; the settings go by this machine", options.device);
  }
  // The PC settings, from the player's folder unless --settings names another; the command line's go over them for this run.
  settings::settingsLoad(options.settingsFolder.empty() ? platform::PlayerFolder() : options.settingsFolder);
  // Before anything reads the settings or the game's files, as the player may change the one and install the other there.
  if (detip::native::app::launcher::IsWanted(options) && detip::native::app::launcher::Run(options) == detip::native::app::launcher::Outcome::kQuit) {
    platform::Shutdown();
    return platform::EndProcess(0);
  }
  if (options.crashTestSeconds != 0) {
    std::thread([crashTestSeconds = options.crashTestSeconds] {
      platform::SetCurrentThreadName("crash test");
      std::this_thread::sleep_for(std::chrono::seconds(crashTestSeconds));
      platform::CrashHandlerTest();
    }).detach();
  }
  if (options.quitSeconds != 0) {
    std::thread([quitSeconds = options.quitSeconds] {
      platform::SetCurrentThreadName("quit timer");
      std::this_thread::sleep_for(std::chrono::seconds(quitSeconds));
      platform::LogInfo("--quit-after: the program quits");
      platform::RequestQuit();
    }).detach();
  }
  if (!HasContent()) {
    platform::Shutdown();
    return platform::EndProcess(3);
  }
  // The garden budget's cost table beside the program (it stops the program when it does not read, as a loader that
  // failed does), and the budget type a new garden takes on this PC, before a recording keeps it (docs/native_budget.md).
  if (!detip::native::budget::budgetTableLoad(platform::ShippedFolder())) {
    platform::Shutdown();
    return platform::EndProcess(4);
  }
  detip::native::budget::ResolveDefaultType(!options.replay.replay.empty() || !options.replay.compare.empty());
  platform::online::PrepareNetwork();
  // Whether this run signs in to Xbox Live (docs/native_guide.md), likewise before a recording keeps it.
  settings::settingsResolveLive(!options.replay.replay.empty() || !options.replay.compare.empty());
  // The recording or the replay, before the game touches its saves (a replay moves the save root to a copy of its own)
  // and before the settings are read below (a replay takes its recording's).
  if (const int32_t exitCode = replay::replayStart(options.replay); exitCode >= 0) {
    platform::Shutdown();
    return platform::EndProcess(exitCode);
  }
  if (!options.fps.empty()) {
    settings::settingsOverride(settings::kShowFps, OnOff(options.fps));
  }
  if (!options.navDebug.empty()) {
    settings::settingsOverride(settings::kNavDebug, OnOff(options.navDebug));
  }
  if (!options.vsync.empty()) {
    settings::settingsOverride(settings::kVsync, OnOff(options.vsync));
  }
  if (!options.fullscreen.empty()) {
    settings::settingsOverride(settings::kFullscreen, OnOff(options.fullscreen));
  }
  if (!options.window.empty() && !settings::settingsOverride(settings::kWindowSize, options.window)) {
    platform::LogWarn("--window {}: not a width, an x and a height; the settings' size holds", options.window);
  }
  if (options.renderer == "forward" || options.renderer == "deferred") {
    settings::settingsOverride(settings::kRenderer, options.renderer);
  } else if (!options.renderer.empty() && !options.renderer.starts_with("flip=")) {
    platform::LogWarn("--renderer {}: not forward, deferred or flip=<frames>; the settings' renderer holds", options.renderer);
  }
  if (options.lightTest == "white") {
    render::quality::SetLightTest(render::quality::LightTest::kWhite);
    platform::LogInfo("light test: white (every game light off, every surface white, the title's logo glowing)");
  } else if (!options.lightTest.empty() && options.lightTest != "off") {
    platform::LogWarn("--light-test {}: not off or white; the scene is lit as ever", options.lightTest);
  }
  if (!options.renderDriver.empty()) {
    const std::optional<render::rhi::Driver> driver = render::rhi::ParseDriver(options.renderDriver);
    if (!driver) {
      platform::LogWarn("--render-driver {}: not auto, vulkan, d3d12, metal, gl43, gl33 or deko3d; the default order is tried", options.renderDriver);
    }
    options.render.driver = driver.value_or(render::rhi::Driver::kAuto);
  }
  options.render.hud.fps = settings::settingsBool(settings::kShowFps);
  options.render.vsync = settings::settingsBool(settings::kVsync);
  options.render.frameLimit = settings::settingsFrameLimit();
  options.render.fullscreen = settings::settingsBool(settings::kFullscreen);
  settings::settingsParseSize(settings::settingsText(settings::kWindowSize), &options.render.windowWidth, &options.render.windowHeight);
  settings::settingsApplyAtStart();
  if (options.renderer.starts_with("flip=")) {
    render::renderDeviceSetDeferredFlip(uint32_t(std::strtoul(std::string(options.renderer.substr(5)).c_str(), nullptr, 10)));
  }
  if (!options.resizes.empty() && !render::renderDeviceParseResizes(options.resizes, &options.render.resizes)) {
    platform::LogWarn("--resize {}: not seconds, colons and sizes with commas between; the window is not resized", options.resizes);
    options.render.resizes.clear();
  }
  if (!options.drags.empty() && !render::renderDeviceParseResizes(options.drags, &options.render.drags)) {
    platform::LogWarn("--drag {}: not seconds, colons and sizes with commas between; the window is not dragged", options.drags);
    options.render.drags.clear();
  }
  options.assets.content = platform::ContentRoot();
  if (!options.streamedAssets.empty()) {
    settings::settingsOverride(settings::kStreamedAssets, OnOff(options.streamedAssets));
  }
  options.assets.streamed = settings::settingsBool(settings::kStreamedAssets);
  assets::ServiceInit(options.assets);
  render::renderDeviceConfigure(options.render);  // the device itself is made by the game's video init (meVideoInit)
  detip::native::app::appInstallNativeTables();  // what the guest's image holds from its start: class getters, serialisers
  if (!options.frameStats.empty() && !profile::FrameStatsOpen(std::filesystem::path(options.frameStats))) {
    platform::LogWarn("--frame-stats {}: the file could not be made; no frame statistics are written", options.frameStats);
  }
  detip::native::app::main_ReleaseNotOptBuild();
  profile::FrameStatsClose();
  const int32_t exitCode = replay::replayShutdown();
  detip::native::photos::photoGalleryShutdown();
  assets::ServiceShutdown();
  render::renderDeviceShutdown();
  platform::Shutdown();
  return platform::EndProcess(platform::input::InputScriptExitCode() != 0 ? platform::input::InputScriptExitCode() : exitCode);
}

}  // namespace

int main(int argc, char** argv) {
  return platform::RunProgram(argc, argv, RunGame);
}
