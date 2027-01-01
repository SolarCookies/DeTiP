// cue_check: every cue of the installed sound project prepared and played through the cue engine on the mixer without
// a device (docs/native_audio.md 6), checking:
//
// * every cue prepares (a cue whose wave bank the install marks missing, the pony bank of this copy, is counted apart);
// * the engine's longest duration of each cue (CueDurationMs) equals one worked out here from the wav files themselves
//   (their frame counts read from the files, not from the bank json the engine reads);
// * each cue played and rendered ends when its instance says it will (its picks, start delay and pitch at play), within
//   two mixer blocks and half a percent; a cue that loops forever is still playing after twice its waves' length and
//   stops when told to, with release.
//
// Usage: cue_check <install content folder> [--no-render] [--longest <seconds>] [--bank <name>]. Exits 0 when all
// pass, 1 when any fails, 77 (skipped, for ctest) when the folder holds no audio install. A forever loop is held for
// twice its longest wave (at most 30 s) before it is told to stop.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "cue/cue_engine.h"
#include "platform/platform_audio.h"

namespace {

namespace audio = detip::native::platform::audio;
namespace cue = detip::native::cue;

constexpr int kSkipped = 77;
constexpr uint32_t kRate = 48000;
constexpr uint32_t kBlock = 512;
constexpr double kBlockMs = 1000.0 * kBlock / kRate;
constexpr double kToleranceBlocks = 2.0;
constexpr double kToleranceShare = 0.005;
constexpr double kReleaseLimitMs = 15000.0;

double g_renderedMs = 0.0;
std::vector<float> g_block(static_cast<size_t>(kBlock) * audio::kOutputChannels);

void RenderBlock(cue::Engine& engine) {
  audio::Render(g_block.data(), kBlock);
  g_renderedMs += kBlockMs;
  engine.DoWork();
  audio::Update();
}

struct Options {
  std::filesystem::path content;
  bool render = true;
  double longestMs = 1e12;
  std::string bank;
};

struct Tally {
  uint32_t cues = 0, prepared = 0, missingBank = 0, prepareFailed = 0;
  uint32_t durationChecked = 0, durationWrong = 0;
  uint32_t rendered = 0, renderedRight = 0, renderedWrong = 0, renderSkippedLong = 0, renderInexact = 0;
  uint32_t forever = 0, foreverRight = 0, foreverWrong = 0;
  double audioMs = 0.0;
  std::vector<std::string> failures;
};

// The frame count of an installed wav, from the file itself.
std::map<std::filesystem::path, uint32_t> g_frames;
uint32_t FileFrames(const std::filesystem::path& file) {
  const auto found = g_frames.find(file);
  if (found != g_frames.end()) return found->second;
  const audio::StreamRef stream = audio::Stream::Open(file);
  const uint32_t frames = stream ? stream->FrameCount() : 0;
  g_frames[file] = frames;
  return frames;
}

// The longest a cue plays, from the project and the wav files (XACT's duration of the longest variation).
double ExpectedLongestMs(const cue::Project& project, cue::CueRef ref, const std::vector<std::vector<cue::WaveEntry>>& entries, bool& forever, bool oncePerWave = false) {
  const cue::SoundBank& bank = project.soundBanks[ref.soundBank];
  const cue::CueDef& def = bank.cues[ref.cue];
  std::vector<uint32_t> sounds;
  if (def.sound >= 0) sounds.push_back(static_cast<uint32_t>(def.sound));
  for (const cue::CueVariationEntry& entry : def.variation) sounds.push_back(entry.sound);
  forever = false;
  double longest = 0.0;
  for (const uint32_t s : sounds) {
    for (const cue::Track& track : bank.sounds[s].tracks) {
      for (const cue::PlayEvent& event : track.events) {
        if (event.loopCount == cue::kLoopForever) forever = true;
        for (const cue::WaveChoice& wave : event.waves) {
          const std::vector<cue::WaveEntry>& list = entries[bank.waveBanks[wave.bank]];
          if (wave.entry >= list.size() || list[wave.entry].missing) continue;
          const cue::WaveEntry& entry = list[wave.entry];
          const double frames = FileFrames(entry.file);
          const double region = entry.loopLength ? entry.loopLength : frames;
          const uint32_t loops = event.loopCount == cue::kLoopForever || oncePerWave ? 0 : event.loopCount;
          const double ms = event.newWaveOnLoop ? (loops + 1) * frames * 1000.0 / entry.rate : (frames + loops * region) * 1000.0 / entry.rate;
          longest = std::max(longest, event.timeMs + ms);
        }
      }
    }
  }
  return forever && !oncePerWave ? 0.0 : longest;
}

void Fail(Tally& tally, std::string text) {
  if (tally.failures.size() < 60) tally.failures.push_back(std::move(text));
}

void CheckCue(cue::Engine& engine, const Options& options, cue::CueRef ref, const std::vector<std::vector<cue::WaveEntry>>& entries, Tally& tally) {
  const cue::Project& project = engine.project();
  const cue::CueDef& def = project.soundBanks[ref.soundBank].cues[ref.cue];
  const std::string name = project.soundBanks[ref.soundBank].name + "/" + def.name;
  ++tally.cues;

  bool missing = false;
  for (const uint32_t bank : engine.WaveBanksOf(ref)) {
    if (!engine.LoadWaveBank(bank)) missing = true;
  }
  if (missing) {
    ++tally.missingBank;
    return;
  }

  // The longest duration, the engine's against the files'.
  bool foreverEngine = false, foreverFiles = false;
  const uint32_t engineMs = engine.CueDurationMs(ref, foreverEngine);
  const double filesMs = ExpectedLongestMs(project, ref, entries, foreverFiles);
  ++tally.durationChecked;
  if (foreverEngine != foreverFiles || std::abs(engineMs - filesMs) > 1.0) {
    ++tally.durationWrong;
    Fail(tally, name + ": the engine's longest duration " + std::to_string(engineMs) + " ms, the files' " + std::to_string(filesMs) + " ms");
  }

  cue::CueId id;
  const cue::Result prepared = engine.Prepare(ref, id);
  if (prepared != cue::Result::kOk) {
    ++tally.prepareFailed;
    Fail(tally, name + ": Prepare failed (" + std::to_string(static_cast<int>(prepared)) + ")");
    return;
  }
  ++tally.prepared;
  if (!options.render) {
    engine.Destroy(id);
    return;
  }
  if (engine.Play(id) != cue::Result::kOk) {
    ++tally.prepareFailed;
    Fail(tally, name + ": Play failed");
    engine.Destroy(id);
    return;
  }
  const cue::CueProperties properties = engine.Properties(id);
  const double start = g_renderedMs;
  if (properties.instanceForever) {
    ++tally.forever;
    // Long enough for its longest wave to have looped once (at most 30 s, for the ambience beds).
    bool unused = false;
    const double waveMs = ExpectedLongestMs(project, ref, entries, unused, true);
    const double until = start + std::clamp(2.0 * waveMs + 500.0, 1000.0, 30000.0);
    while (g_renderedMs < until && !(engine.State(id) & cue::kStateStopped)) RenderBlock(engine);
    const bool stillPlaying = !(engine.State(id) & cue::kStateStopped);
    engine.Stop(id, false);
    const double released = g_renderedMs;
    while (!(engine.State(id) & cue::kStateStopped) && g_renderedMs - released < kReleaseLimitMs) RenderBlock(engine);
    const bool stopped = (engine.State(id) & cue::kStateStopped) != 0;
    if (stillPlaying && stopped) ++tally.foreverRight;
    else {
      ++tally.foreverWrong;
      Fail(tally, name + ": a forever loop " + (stillPlaying ? "did not stop when told to" : "ended by itself"));
    }
  } else if (properties.instanceDurationMs > options.longestMs) {
    ++tally.renderSkippedLong;
    engine.Stop(id, true);
  } else {
    ++tally.rendered;
    const double limit = properties.instanceDurationMs * 1.5 + 2000.0;
    while (!(engine.State(id) & cue::kStateStopped) && g_renderedMs - start < limit) RenderBlock(engine);
    const double played = g_renderedMs - start;
    const double tolerance = kToleranceBlocks * kBlockMs + kToleranceShare * properties.instanceDurationMs;
    if (!properties.instanceExact) {
      ++tally.renderInexact;
    } else if (std::abs(played - properties.instanceDurationMs) <= tolerance) {
      ++tally.renderedRight;
    } else {
      ++tally.renderedWrong;
      Fail(tally, name + ": played " + std::to_string(static_cast<int>(played)) + " ms, its instance says " + std::to_string(properties.instanceDurationMs) + " ms");
    }
  }
  tally.audioMs += g_renderedMs - start;
  engine.Destroy(id);
  // Let the mixer let go of the voices before the next cue.
  RenderBlock(engine);
}

}  // namespace

int main(int argc, char** argv) {
  Options options;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--no-render") options.render = false;
    else if (arg == "--longest" && i + 1 < argc) options.longestMs = std::atof(argv[++i]) * 1000.0;
    else if (arg == "--bank" && i + 1 < argc) options.bank = argv[++i];
    else options.content = arg;
  }
  const std::filesystem::path audioFolder = options.content / "audio";
  if (options.content.empty() || !std::filesystem::exists(audioFolder / "project.json")) {
    std::printf("cue_check: no audio install in %s; skipped\n", options.content.string().c_str());
    return kSkipped;
  }

  audio::InitOffline({kRate});
  audio::SetMasterVolume(1.0f);
  cue::Engine engine;
  cue::EngineOptions engineOptions;
  engineOptions.audioFolder = audioFolder;
  engineOptions.seed = 12345;
  engineOptions.clockMs = [] { return g_renderedMs; };
  std::string why;
  if (!engine.Open(engineOptions, &why)) {
    std::printf("cue_check: %s\n", why.c_str());
    return 1;
  }
  const cue::Project& project = engine.project();

  // Every wave bank's entries, as the installed json gives them (for the files the durations are read from).
  std::vector<std::vector<cue::WaveEntry>> entries(project.waveBanks.size());
  for (uint32_t b = 0; b < project.waveBanks.size(); ++b) {
    const std::optional<cue::InstalledWaveBank> bank = cue::LoadWaveBank(project, project.waveBanks[b], "english", &why);
    if (bank && !bank->missing) entries[b] = bank->entries;
  }

  Tally tally;
  for (uint16_t b = 0; b < project.soundBanks.size(); ++b) {
    if (!options.bank.empty() && project.soundBanks[b].name != options.bank) continue;
    for (uint16_t c = 0; c < project.soundBanks[b].cues.size(); ++c) CheckCue(engine, options, {b, c}, entries, tally);
    // In memory banks are dropped after each sound bank, so memory stays bounded.
    for (uint32_t w = 0; w < project.waveBanks.size(); ++w) {
      if (!project.waveBanks[w].streaming) engine.UnloadWaveBank(w);
    }
    audio::Update();
  }

  std::printf("Cues: %u; prepared %u, failed %u, in a wave bank missing from the install %u\n", tally.cues, tally.prepared, tally.prepareFailed, tally.missingBank);
  std::printf("Longest durations: %u checked against the wav files, %u wrong\n", tally.durationChecked, tally.durationWrong);
  if (options.render) {
    std::printf("Played to their end: %u; %u on time, %u not, %u depend on later picks (a new wave each loop), %u longer than --longest not rendered\n", tally.rendered, tally.renderedRight, tally.renderedWrong, tally.renderInexact, tally.renderSkippedLong);
    std::printf("Looping forever: %u; %u kept playing and stopped on release, %u did not\n", tally.forever, tally.foreverRight, tally.foreverWrong);
    std::printf("Audio rendered: %.1f minutes\n", tally.audioMs / 60000.0);
  }
  for (const std::string& failure : tally.failures) std::printf("  %s\n", failure.c_str());
  const bool ok = tally.prepareFailed == 0 && tally.durationWrong == 0 && tally.renderedWrong == 0 && tally.foreverWrong == 0;
  std::printf("%s\n", ok ? "cue_check: all passed" : "cue_check: FAILED");
  return ok ? 0 : 1;
}
