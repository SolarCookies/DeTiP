// audio_player: plays the installed game's cues through the cue engine on the output device, on demand, to check them
// by ear (docs/native_audio.md 6). It starts at a low master volume.
//
// Usage: audio_player <install content folder> [--volume <0..1>] [--limit <seconds>] [--play <n or cue> --for <seconds>]
// With --play it plays that one cue for that long (stopping it with release) and exits; otherwise it reads commands:
//
//   list                     the cues of the check list, numbered
//   <n> | play <n or cue>    plays a cue of the list, or any cue by "<sound bank>/<cue>" or its game name
//   stop | kill              stops every playing cue with release | at once
//   volume <v>               the master volume, 0 to 1
//   category <name> <v>      an XACT category's volume (Music, Sfx, Speech, MusicTunes, ...)
//   variable <name> <v>      a cue variable on every playing cue (trainspeed, Distance, ...)
//   pause | resume           every cue (the Global category)
//   quit
//
// A cue that is still playing after --limit seconds (default 30) is stopped with release, so a forever loop never
// plays on unattended.

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "cue/cue_engine.h"
#include "platform/platform.h"

namespace {

namespace platform = detip::native::platform;
namespace audio = detip::native::platform::audio;
namespace cue = detip::native::cue;

constexpr float kDefaultVolume = 0.2f;
constexpr double kDefaultLimitSeconds = 30.0;
constexpr auto kFrame = std::chrono::milliseconds(16);

struct ListedCue {
  const char* name;
  const char* what;
};

// The milestone's check list (docs/native_audio.md 6).
constexpr ListedCue kList[] = {
    {"MUSstartscreen/startscreen", "title screen music, streamed"},
    {"menutools/SelectItem", "a menu cue"},
    {"ambienceday/ambience_day", "the day ambience bed, streamed, loops forever"},
    {"fox/fstpdefault", "a footstep: a random wave, pitch and volume each time"},
    {"speechdedos/character_bee", "a speech line, streamed"},
    {"ambient/Woodcreaks_Long", "a cue variation table, in order"},
    {"cursor/MagicSparkle_LOOP", "a loop with a release curve (fades out on stop)"},
    {"elephant/fuse", "a loop that plays out on stop (play release)"},
    {"train/chug_loop", "the train: pitch follows the trainspeed variable (try variable trainspeed 80)"},
    {"WEATHERrain/rain", "rain, loops"},
    {"MUSmaintune1/maintune1", "a garden tune, streamed"},
    {"alerts/alert_open", "an alert"},
};

struct Playing {
  cue::CueId id;
  std::string name;
  std::chrono::steady_clock::time_point started;
  bool released = false;
};

std::optional<cue::CueRef> Resolve(const cue::Engine& engine, const std::string& text) {
  char* end = nullptr;
  const long number = std::strtol(text.c_str(), &end, 10);
  std::string name = text;
  if (end && *end == '\0' && number >= 1 && number <= static_cast<long>(std::size(kList))) name = kList[number - 1].name;
  const size_t slash = name.find('/');
  if (slash != std::string::npos) return engine.FindCue(name.substr(0, slash), name.substr(slash + 1));
  return engine.FindCue(cue::CueToken(name));
}

void PrintList() {
  for (size_t i = 0; i < std::size(kList); ++i) std::printf("  %2zu  %-30s %s\n", i + 1, kList[i].name, kList[i].what);
}

bool Start(cue::Engine& engine, const std::string& text, std::vector<Playing>& playing) {
  const std::optional<cue::CueRef> ref = Resolve(engine, text);
  if (!ref) {
    std::printf("no cue %s\n", text.c_str());
    return false;
  }
  for (const uint32_t bank : engine.WaveBanksOf(*ref)) engine.LoadWaveBank(bank);
  cue::CueId id;
  if (engine.Prepare(*ref, id) != cue::Result::kOk || engine.Play(id) != cue::Result::kOk) {
    std::printf("%s does not play (its wave bank is not installed?)\n", text.c_str());
    if (id) engine.Destroy(id);
    return false;
  }
  const cue::SoundBank& bank = engine.project().soundBanks[ref->soundBank];
  const std::string name = bank.name + "/" + bank.cues[ref->cue].name;
  const cue::CueProperties properties = engine.Properties(id);
  std::printf("playing %s (%s)\n", name.c_str(), properties.instanceForever ? "loops until stopped" : (std::to_string(properties.instanceDurationMs) + " ms").c_str());
  playing.push_back({id, name, std::chrono::steady_clock::now()});
  return true;
}

void Command(cue::Engine& engine, const std::string& line, std::vector<Playing>& playing, bool& quit) {
  std::istringstream words(line);
  std::string verb;
  words >> verb;
  if (verb.empty()) return;
  if (verb == "quit" || verb == "exit") quit = true;
  else if (verb == "list") PrintList();
  else if (verb == "play") {
    std::string what;
    words >> what;
    Start(engine, what, playing);
  } else if (verb == "stop" || verb == "kill") {
    for (Playing& p : playing) engine.Stop(p.id, verb == "kill");
  } else if (verb == "volume") {
    float v = kDefaultVolume;
    words >> v;
    audio::SetMasterVolume(std::clamp(v, 0.0f, 1.0f));
  } else if (verb == "category") {
    std::string name;
    float v = 1.0f;
    words >> name >> v;
    if (const std::optional<uint16_t> category = engine.FindCategory(name)) engine.SetCategoryVolume(*category, v);
    else std::printf("no category %s\n", name.c_str());
  } else if (verb == "variable") {
    std::string name;
    float v = 0.0f;
    words >> name >> v;
    const std::optional<uint16_t> variable = engine.FindVariable(name);
    if (!variable) std::printf("no variable %s\n", name.c_str());
    for (Playing& p : playing) {
      if (variable) engine.SetVariable(p.id, *variable, v);
    }
  } else if (verb == "pause" || verb == "resume") {
    if (const std::optional<uint16_t> global = engine.FindCategory("Global")) engine.PauseCategory(*global, verb == "pause");
  } else {
    Start(engine, verb, playing);
  }
}

}  // namespace

int main(int argc, char** argv) {
  std::filesystem::path content;
  float volume = kDefaultVolume;
  double limit = kDefaultLimitSeconds;
  std::string playOnce;
  double playFor = 3.0;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--volume" && i + 1 < argc) volume = static_cast<float>(std::atof(argv[++i]));
    else if (arg == "--limit" && i + 1 < argc) limit = std::atof(argv[++i]);
    else if (arg == "--play" && i + 1 < argc) playOnce = argv[++i];
    else if (arg == "--for" && i + 1 < argc) playFor = std::atof(argv[++i]);
    else content = arg;
  }
  if (content.empty()) {
    std::fprintf(stderr, "usage: audio_player <install content folder> [--volume <0..1>] [--limit <seconds>] [--play <n or cue> --for <seconds>]\n");
    return 1;
  }
  platform::PlatformOptions platformOptions;
  platformOptions.logFile.clear();
  if (!platform::Init(platformOptions) || !audio::IsOpen()) {
    std::fprintf(stderr, "audio_player: no output device\n");
    return 1;
  }
  audio::SetMasterVolume(std::clamp(volume, 0.0f, 1.0f));
  cue::Engine engine;
  cue::EngineOptions options;
  options.audioFolder = content / "audio";
  std::string why;
  if (!engine.Open(options, &why)) {
    std::fprintf(stderr, "audio_player: %s\n", why.c_str());
    platform::Shutdown();
    return 1;
  }

  std::vector<Playing> playing;
  std::mutex inputMutex;
  std::deque<std::string> input;
  std::atomic<bool> inputClosed{false};
  bool quit = false;
  if (!playOnce.empty()) {
    if (!Start(engine, playOnce, playing)) quit = true;
    limit = playFor;
  } else {
    std::printf("audio_player: master volume %.2f; type list, a number, or help in the file's header\n", volume);
    PrintList();
    std::thread([&] {
      std::string line;
      while (std::getline(std::cin, line)) {
        std::lock_guard lock(inputMutex);
        input.push_back(line);
      }
      inputClosed = true;
    }).detach();
  }

  while (!quit) {
    {
      std::lock_guard lock(inputMutex);
      while (!input.empty()) {
        Command(engine, input.front(), playing, quit);
        input.pop_front();
      }
    }
    if (playOnce.empty() && inputClosed && playing.empty()) quit = true;
    const auto now = std::chrono::steady_clock::now();
    for (Playing& p : playing) {
      if (!p.released && std::chrono::duration<double>(now - p.started).count() > limit) {
        engine.Stop(p.id, false);
        p.released = true;
      }
    }
    engine.DoWork();
    audio::Update();
    for (Playing& p : playing) {
      if (engine.State(p.id) & cue::kStateStopped) {
        std::printf("ended %s\n", p.name.c_str());
        engine.Destroy(p.id);
        p.id = {};
      }
    }
    std::erase_if(playing, [](const Playing& p) { return !p.id; });
    if (!playOnce.empty() && playing.empty()) quit = true;
    std::this_thread::sleep_for(kFrame);
  }
  engine.Close();
  platform::Shutdown();
  return 0;
}
