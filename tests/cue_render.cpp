// cue_render: one cue of the installed sound project rendered through the cue engine and the mixer without a device,
// into a stereo wav (the 5.1 mix folded down: each side its front channel plus the centre and its back channel at
// -3 dB), for listening and comparing (docs/native_audio.md 6).
//
// Usage: cue_render <install content folder> <cue> [--out <file.wav>] [--seconds <s>] [--seed <n>] [--variable <name>=<v>]
// A cue is "<sound bank>/<cue>" or a cue id as the game names it ("XACT_CUE_AMBIENT_WOODCREAKS_LONG",
// "ambient_Woodcreaks_Long"). It renders until the cue ends; a cue that loops forever (or one given --seconds) plays
// that long (10 s by default), is then stopped with release and rendered until it has stopped.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include "cue/cue_engine.h"
#include "platform/platform_audio.h"

namespace {

namespace audio = detip::native::platform::audio;
namespace cue = detip::native::cue;

constexpr uint32_t kRate = 48000;
constexpr uint32_t kBlock = 512;
constexpr float kFold = 0.70710678f;
constexpr double kDefaultForeverSeconds = 10.0;
constexpr double kReleaseLimitSeconds = 15.0;

double g_renderedMs = 0.0;

void PutU32(std::ofstream& out, uint32_t v) {
  const char bytes[4] = {char(v), char(v >> 8), char(v >> 16), char(v >> 24)};
  out.write(bytes, 4);
}

void PutU16(std::ofstream& out, uint16_t v) {
  const char bytes[2] = {char(v), char(v >> 8)};
  out.write(bytes, 2);
}

bool WriteStereoWav(const std::filesystem::path& path, const std::vector<int16_t>& samples) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  const uint32_t bytes = static_cast<uint32_t>(samples.size() * 2);
  out.write("RIFF", 4);
  PutU32(out, 36 + bytes);
  out.write("WAVEfmt ", 8);
  PutU32(out, 16);
  PutU16(out, 1);
  PutU16(out, 2);
  PutU32(out, kRate);
  PutU32(out, kRate * 4);
  PutU16(out, 4);
  PutU16(out, 16);
  out.write("data", 4);
  PutU32(out, bytes);
  out.write(reinterpret_cast<const char*>(samples.data()), bytes);
  return static_cast<bool>(out);
}

std::optional<cue::CueRef> Resolve(const cue::Engine& engine, const std::string& name) {
  const size_t slash = name.find('/');
  if (slash != std::string::npos) return engine.FindCue(name.substr(0, slash), name.substr(slash + 1));
  return engine.FindCue(cue::CueToken(name));
}

}  // namespace

int main(int argc, char** argv) {
  std::filesystem::path content;
  std::string cueName;
  std::filesystem::path outPath;
  double seconds = -1.0;
  uint32_t seed = 1;
  std::vector<std::pair<std::string, float>> variables;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--out" && i + 1 < argc) outPath = argv[++i];
    else if (arg == "--seconds" && i + 1 < argc) seconds = std::atof(argv[++i]);
    else if (arg == "--seed" && i + 1 < argc) seed = static_cast<uint32_t>(std::atoi(argv[++i]));
    else if (arg == "--variable" && i + 1 < argc) {
      const std::string text = argv[++i];
      const size_t equals = text.find('=');
      if (equals != std::string::npos) variables.emplace_back(text.substr(0, equals), static_cast<float>(std::atof(text.c_str() + equals + 1)));
    }
    else if (content.empty()) content = arg;
    else cueName = arg;
  }
  if (content.empty() || cueName.empty()) {
    std::fprintf(stderr, "usage: cue_render <install content folder> <cue> [--out <file.wav>] [--seconds <s>] [--seed <n>] [--variable <name>=<value>]\n");
    return 1;
  }
  if (outPath.empty()) {
    std::string file = cueName;
    std::replace(file.begin(), file.end(), '/', '_');
    outPath = file + ".wav";
  }

  audio::InitOffline({kRate});
  cue::Engine engine;
  cue::EngineOptions options;
  options.audioFolder = content / "audio";
  options.seed = seed;
  options.clockMs = [] { return g_renderedMs; };
  std::string why;
  if (!engine.Open(options, &why)) {
    std::fprintf(stderr, "cue_render: %s\n", why.c_str());
    return 1;
  }
  const std::optional<cue::CueRef> ref = Resolve(engine, cueName);
  if (!ref) {
    std::fprintf(stderr, "cue_render: no cue %s\n", cueName.c_str());
    return 1;
  }
  for (const uint32_t bank : engine.WaveBanksOf(*ref)) engine.LoadWaveBank(bank);
  cue::CueId id;
  if (engine.Prepare(*ref, id) != cue::Result::kOk) {
    std::fprintf(stderr, "cue_render: %s does not prepare (is its wave bank installed?)\n", cueName.c_str());
    return 1;
  }
  for (const auto& [name, value] : variables) {
    if (const std::optional<uint16_t> index = engine.FindVariable(name)) engine.SetVariable(id, *index, value);
  }
  engine.Play(id);
  const cue::CueProperties properties = engine.Properties(id);
  const double holdMs = seconds >= 0.0 ? seconds * 1000.0 : properties.instanceForever ? kDefaultForeverSeconds * 1000.0 : 1e12;

  std::vector<float> block(static_cast<size_t>(kBlock) * audio::kOutputChannels);
  std::vector<int16_t> stereo;
  double releasedAt = -1.0;
  while (!(engine.State(id) & cue::kStateStopped)) {
    if (releasedAt < 0.0 && g_renderedMs >= holdMs) {
      engine.Stop(id, false);
      releasedAt = g_renderedMs;
    }
    if (releasedAt >= 0.0 && g_renderedMs - releasedAt > kReleaseLimitSeconds * 1000.0) break;
    audio::Render(block.data(), kBlock);
    for (uint32_t f = 0; f < kBlock; ++f) {
      const float* s = &block[static_cast<size_t>(f) * audio::kOutputChannels];
      const float left = s[audio::kFrontLeft] + kFold * (s[audio::kCentre] + s[audio::kBackLeft]);
      const float right = s[audio::kFrontRight] + kFold * (s[audio::kCentre] + s[audio::kBackRight]);
      stereo.push_back(static_cast<int16_t>(std::clamp(left, -1.0f, 1.0f) * 32767.0f));
      stereo.push_back(static_cast<int16_t>(std::clamp(right, -1.0f, 1.0f) * 32767.0f));
    }
    g_renderedMs += 1000.0 * kBlock / kRate;
    engine.DoWork();
    audio::Update();
  }
  float peak = 0.0f;
  for (const int16_t s : stereo) peak = std::max(peak, std::abs(s / 32768.0f));
  if (!WriteStereoWav(outPath, stereo)) {
    std::fprintf(stderr, "cue_render: could not write %s\n", outPath.string().c_str());
    return 1;
  }
  std::printf("%s: %.0f ms rendered (the instance says %u ms%s), variation %d, peak %.3f, written to %s\n", cueName.c_str(), g_renderedMs, properties.instanceDurationMs, properties.instanceForever ? ", forever" : "", properties.variation, peak, outPath.string().c_str());
  return 0;
}
