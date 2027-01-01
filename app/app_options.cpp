// app options, native only: the command line's options in one table (app_options.h).

#include "app/app_options.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "core/frame_stats.h"
#include "core/number_text.h"
#include "game/debug/debug_options.h"
#include "game/modding/modding.h"

namespace detip::native::app {

namespace {

struct Option {
  std::string_view name;
  std::string_view value;  // the form of its value; empty for one that takes none
  std::string_view help;
  void (*read)(ProgramOptions& options, std::string_view value);
};

struct Section {
  std::string_view title;
  std::vector<Option> options;
};

// The number a value starts with; 0 when it starts with none.
template <typename Number>
Number NumberOf(std::string_view value) {
  Number number = 0;
  NumberFromChars(value.data(), value.data() + value.size(), number);
  return number;
}

// A module reads its own option from the command line (platform::CommandLine).
void ReadByModule(ProgramOptions&, std::string_view) {}

const std::vector<Section>& Sections() {
  static const std::vector<Section> sections = {
      {"Folders and files", {
          {"--content", "<folder>", "The installed content. Without it DETIP_CONTENT_ROOT, else content beside the program.", [](ProgramOptions& options, std::string_view value) { options.platform.files.contentRoot = value; }},
          {"--saves", "<folder>", "Where saves go. Without it the player's own save folder under Documents, so a test always gives one.", [](ProgramOptions& options, std::string_view value) { options.platform.files.saveRoot = value; }},
          {"--settings", "<folder>", "The folder whose settings.ini the PC settings are read from and written to. Without it the program's folder.", [](ProgramOptions& options, std::string_view value) { options.settingsFolder = value; }},
          {"--log", "<file>", "The log. Without it detip_native.log beside the program (docs/native_builds.md says where on a Mac).", [](ProgramOptions& options, std::string_view value) { options.platform.logFile = value; }},
          {modding::kModsOption, "<folder>|off", "The folder the mods are in, or no mods. Without it mods beside the program.", ReadByModule},
      }},
      {"PC settings, for this run only", {
          {"--fps", "on|off", "The frame rate shown in the corner, never in screenshots.", [](ProgramOptions& options, std::string_view value) { options.fps = value; }},
          {"--vsync", "on|off", "Presents at the display's refresh, or as fast as frames come; off also frees a hidden window from its 60 a second.", [](ProgramOptions& options, std::string_view value) { options.vsync = value; }},
          {"--fullscreen", "on|off", "Fills the display. A hidden window stays as it is.", [](ProgramOptions& options, std::string_view value) { options.fullscreen = value; }},
          {"--window", "<width>x<height>", "The window's starting size.", [](ProgramOptions& options, std::string_view value) { options.window = value; }},
          {"--renderer", "forward|deferred|flip=<frames>", "The renderer (docs/native_deferred.md); flip changes it every that many frames, to test the switch.", [](ProgramOptions& options, std::string_view value) { options.renderer = value; }},
          {"--streamed-assets", "on|off", "Frees the game's assets when it lets them go, or keeps them in memory (docs/native_assets.md).", [](ProgramOptions& options, std::string_view value) { options.streamedAssets = value; }},
          {"--launcher", "on|off|install=<source>|shots=<folder>", "The launcher before the game (docs/native_launcher.md), else as the player's setting says and never in a test run. install begins an install from a disc image or folder at once; shots saves a picture of each of its pages and ends.", [](ProgramOptions& options, std::string_view value) { options.launcher = value; }},
          {"--device", "other|macbook-neo|steam-deck", "Goes by the settings of that machine (docs/native_settings.md), to look at them on another.", [](ProgramOptions& options, std::string_view value) { options.device = value; }},
          {"--nav-debug", "on|off", "Draws the garden's path finding over the view (docs/native_nav_debug.md).", [](ProgramOptions& options, std::string_view value) { options.navDebug = value; }},
      }},
      {"Graphics and sound", {
          {"--render-driver", "auto|vulkan|d3d12|metal|gl43|gl33|deko3d", "The graphics API (docs/native_rhi.md 7). auto takes the first that works; the variable DETIP_RENDER_REFUSE names drivers to pass over.", [](ProgramOptions& options, std::string_view value) { options.renderDriver = value; }},
          {"--render-validation", "on|off", "The graphics API's debug and validation layers, their messages in the log.", [](ProgramOptions& options, std::string_view value) { options.render.validation = value == "on"; }},
          {"--light-test", "white|off", "Every light off and every surface white, so only what glows lights the scene (docs/native_sdl_raytracing.md 18).", [](ProgramOptions& options, std::string_view value) { options.lightTest = value; }},
          {"--audio-levels", "<seconds>", "What the sound put out, logged that often.", [](ProgramOptions& options, std::string_view value) { options.platform.audio.levelLogSeconds = NumberOf<uint32_t>(value); }},
      }},
      {"Assets", {
          {"--missing-assets", "stop|report", "What an asset the install cannot give does: ends the program with exit code 3 (4 when a loader failed), or only logs.", [](ProgramOptions& options, std::string_view value) { options.assets.missing = value == "report" ? assets::MissingAssets::kReport : assets::MissingAssets::kStop; }},
          {"--asset-budget", "<MiB>", "The asset cache's size with Streamed Assets off. Without it a share of the PC's memory.", [](ProgramOptions& options, std::string_view value) { options.assets.budget = NumberOf<uint64_t>(value) * 1024 * 1024; }},
          {"--asset-workers", "<count>", "The threads that build assets ahead of the game, 0 for none. Without it the processors less two, 1 to 6.", [](ProgramOptions& options, std::string_view value) { options.assets.workers = NumberOf<uint32_t>(value); }},
          {"--read-ahead", "on|off", "Reads the small assets in the background once a garden is up, with Streamed Assets off (docs/native_assets.md).", [](ProgramOptions& options, std::string_view value) { options.assets.readAhead = value != "off"; }},
          {"--asset-verify", "", "Checks each kept asset for changes the game made to it.", [](ProgramOptions& options, std::string_view) { options.assets.verify = true; }},
          {"--asset-stats", "", "Logs figures per asset type every minute.", [](ProgramOptions& options, std::string_view) { options.assets.stats = true; }},
      }},
      {"Recording and replays (docs/native_replay.md)", {
          {"--record", "on|off", "Records the run into <saves>/replays. on, but off for a run --input drives.", [](ProgramOptions& options, std::string_view value) { options.replay.record = value == "off" ? replay::replayOptions_s::Record::kOff : replay::replayOptions_s::Record::kOn; }},
          {"--checkpoint-minutes", "<minutes>", "The play time between two checkpoints of a recording, 5 without it.", [](ProgramOptions& options, std::string_view value) { options.replay.checkpointMinutes = NumberOf<double>(value); }},
          {"--replay", "<playthrough>[/<segment>][@<checkpoint or frame>]", "Plays a recording back and checks every frame; exit code 6 when it differed.", [](ProgramOptions& options, std::string_view value) { options.replay.replay = value; }},
          {"--replay-stop", "<frame>", "The last frame a replay plays.", [](ProgramOptions& options, std::string_view value) { options.replay.stopFrame = NumberOf<int64_t>(value); }},
          {"--replay-trace", "<file>", "Every frame's fingerprints written to a file.", [](ProgramOptions& options, std::string_view value) { options.replay.trace = value; }},
          {"--replay-dump", "<frame>", "Every object's state at the end of that frame written beside the trace or the log.", [](ProgramOptions& options, std::string_view value) { options.replay.dumpFrame = NumberOf<int64_t>(value); }},
          {"--replay-compare", "<playthrough>/<segment>", "The segment replayed twice, plainly and with another memory layout, and compared; exit code 7 when they differed.", [](ProgramOptions& options, std::string_view value) { options.replay.compare = value; }},
          {"--replay-layout", "<pointer debug options>", "The other layout of --replay-compare; stubs=report,high without it.", [](ProgramOptions& options, std::string_view value) { options.replay.compareLayout = value; }},
          {"--replay-continue", "<playthrough>/<segment>/<checkpoint>", "Goes on from a checkpoint. The screen after a crash starts the program with it.", [](ProgramOptions& options, std::string_view value) { options.replay.continuation = value; }},
      }},
      {"Test runs", {
          {"--hidden", "", "The window is hidden and never takes the focus. With SDL_AUDIO_DRIVER=dummy in the environment nothing is heard either.", [](ProgramOptions& options, std::string_view) { options.render.hidden = true; }},
          {"--input", "<list or file>", "Pad and mouse input at seconds of the run (\"20:start,25:a/0.5\"), or a route (docs/native_routes.md); exit code 8 when a route's wait is not met.", [](ProgramOptions& options, std::string_view value) { options.input = value; }},
          {"--screenshots", "<folder>:<second>[x<count>],...", "The frame at each second saved as <folder>/<second>.png; f<frame> in place of a second takes a recording's frame.", [](ProgramOptions& options, std::string_view value) { options.screenshots = value; }},
          {"--quit-after", "<second>", "Quits as when the window is closed.", [](ProgramOptions& options, std::string_view value) { options.quitSeconds = NumberOf<uint32_t>(value); }},
          {"--resize", "<second>:<width>x<height>,...", "Resizes the window.", [](ProgramOptions& options, std::string_view value) { options.resizes = value; }},
          {"--drag", "<second>:<width>x<height>,...", "Resizes the window over three seconds, inside a size loop as when its edge is dragged (Windows only).", [](ProgramOptions& options, std::string_view value) { options.drags = value; }},
          {"--census", "<second>,...", "Every avatar of the garden counted by tag, in the log.", [](ProgramOptions& options, std::string_view value) { options.censuses = value; }},
          {"--budget-dump", "<second>,...", "The garden budget's view, in the log.", [](ProgramOptions& options, std::string_view value) { options.budgetDumps = value; }},
          {modding::kModsUiOption, "<second>:<what>[=<which>],...", "Opens the mods' windows (game/modding/ui/ui_test.h).", ReadByModule},
          {modding::kWearVariantOption, "<requirement>[@<share>],...", "Dresses the garden's pinatas in a mod's variants (docs/native_fabric_variants.md).", ReadByModule},
      }},
      {"Debugging", {
          {"--script-trace", "on|off", "Logs what the running pinata scripts do.", [](ProgramOptions& options, std::string_view value) { options.scriptTrace = value == "on"; }},
          {"--crash-dump", "none|small|full", "How much memory a crash's minidump holds; small without it. A crash ends the program with exit code 5.", [](ProgramOptions& options, std::string_view value) { options.platform.crash.dump = value == "full" ? platform::CrashDump::kFull : value == "none" ? platform::CrashDump::kNone : platform::CrashDump::kSmall; }},
          {"--hang-report", "<seconds>", "Writes a report when no frame ends for that long, and goes on.", [](ProgramOptions& options, std::string_view value) { options.platform.crash.hangSeconds = NumberOf<uint32_t>(value); }},
          {"--crash-test", "<second>", "Crashes on purpose, to check the reports.", [](ProgramOptions& options, std::string_view value) { options.crashTestSeconds = NumberOf<uint32_t>(value); }},
          {"--frame-stats", "<file>", "Every frame's timings written to a CSV file (docs/native_profiling.md).", [](ProgramOptions& options, std::string_view value) { options.frameStats = value; }},
          {"--frame-stats-gpu", "on|off", "Whether --frame-stats times the GPU pass by pass. off lets a phone's GPU join its render passes, as it does in play.", [](ProgramOptions&, std::string_view value) { profile::FrameStatsSetGpu(value == "on"); }},
          {"--pointer-debug", "all|stubs|high|scan|guard,...", "Makes pointer bugs fault where they happen (docs/native_pointer_debug.md).", [](ProgramOptions& options, std::string_view value) { options.pointerDebug = value; }},
          {"--memory-fill", "poison|zero|fresh=<hex>|freed[=<hex>],...", "Fills the game's memory blocks with a known byte (docs/native_uninitialised.md).", [](ProgramOptions& options, std::string_view value) { options.memoryFill = value; }},
      }},
  };
  return sections;
}

const Option* Find(std::string_view name) {
  for (const Section& section : Sections()) {
    const auto it = std::find_if(section.options.begin(), section.options.end(), [name](const Option& option) { return option.name == name; });
    if (it != section.options.end()) {
      return &*it;
    }
  }
  return nullptr;
}

void PrintOption(std::string_view name, std::string_view value, std::string_view help) {
  std::printf("  %.*s%s%.*s\n      %.*s\n", int(name.size()), name.data(), value.empty() ? "" : " ", int(value.size()), value.data(), int(help.size()), help.data());
}

void PrintHelp() {
  std::printf("detip_native [option] [option] ...\n");
  for (const Section& section : Sections()) {
    std::printf("\n%.*s\n", int(section.title.size()), section.title.data());
    for (const Option& option : section.options) {
      PrintOption(option.name, option.value, option.help);
    }
  }
  std::printf("\nWhat a test makes happen in the game, at seconds of its clock; also a route's option step\n");
  for (const debug::debugOptionHelp_s& option : debug::debugOptionsHelp()) {
    PrintOption(option.name, option.value, option.help);
  }
}

// The command line cannot be read: said where it was typed, as no log is open yet.
int Refuse(std::string_view name, const char* why) {
  std::fprintf(stderr, "detip_native: %.*s %s. The game was not started; --help lists the options.\n", int(name.size()), name.data(), why);
  return kExitOptions;
}

}  // namespace

std::optional<int> ReadOptions(int argc, char** argv, ProgramOptions& options) {
  options.replay.arguments.assign(argv, argv + argc);
  for (int i = 1; i < argc; ++i) {
    const std::string_view name = argv[i];
    if (name == "--help") {
      PrintHelp();
      return kExitOptions;
    }
    const Option* const option = Find(name);
    const bool changesGame = debug::debugOptionChangesGame(name);
    if (option == nullptr && !changesGame) {
      return Refuse(name, "is not an option");
    }
    if (option != nullptr && option->value.empty()) {
      option->read(options, {});
      continue;
    }
    if (i + 1 >= argc || std::string_view(argv[i + 1]).starts_with("--")) {
      return Refuse(name, "needs a value");
    }
    const std::string_view value = argv[++i];
    if (changesGame) {
      options.replay.gameOptions.emplace_back(name, value);
    } else {
      option->read(options, value);
    }
  }
  options.replay.gameOptions = debug::debugOptionsInOrder(options.replay.gameOptions);
  return std::nullopt;
}

}  // namespace detip::native::app
