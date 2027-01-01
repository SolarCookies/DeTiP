#pragma once

// The install's audio converter (docs/native_install.md 2.6, docs/native_audio.md 5): the two xcuelist assets of the
// pack become content/audio/project.json, and every wave bank the projects name becomes content/audio/banks/<bank>.json
// with one 16 bit PCM wav per entry in content/audio/wave/<bank>/. The localised speech bank is installed once per
// language asked for, as audio/banks/<bank>/<language>.json and audio/wave/<bank>/<language>/. XMA is decoded by the
// XMA decoder library (thirdparty/xma), the only part of the installer under the LGPL, linked as a DLL.
//
// Each wave is named after the cue that plays it (docs/native_install.md 2.6): audio/wave/<bank>/<cue>_<n>.wav, n
// counting that cue's waves in the order it plays them, left off when the cue plays one wave; a wave several cues play
// takes the first cue's name in the projects' sound bank order; where that name is taken in the folder already (another
// sound bank's cue of the same name), the sound bank's name goes before the cue's, as the cue's id string has it; a wave
// no cue plays is unused_<entry>.wav. The bank json lists every entry's file, so nothing reads a wave by its index.

#include <cstdint>
#include <filesystem>
#include <atomic>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "install/game_index.h"
#include "install/manifest.h"
#include "install/source.h"

namespace detip::install::audio {

// 2: the waves named after their cues, the project's XGS and XSB sizes and fwaudio's cue order for the xcuelist loader,
// and index.csv given the bank json of each wave bank and project.json of both xcuelists.
inline constexpr uint32_t kAudioConverterVersion = 2;
inline constexpr std::string_view kAudioConverter = "audio";

struct AudioOptions {
  std::vector<std::string> languages = {"english"};  // the speech languages to install; English is always one
  unsigned jobs = 6;
  uint64_t queue_bytes = 256ull << 20;      // Options::queue_bytes
  const std::atomic<bool>* stop = nullptr;  // Options::stop (install.h)
  std::function<void(double)> progress;     // told how much is done, 0 to 1, from the calling thread
};

struct AudioResult {
  std::map<std::string, OutputRecord> outputs;  // every audio output now installed, this run's and the kept ones
  std::vector<std::string> problems;
  std::vector<std::string> summary;  // lines for the console and the log
  // The file index.csv lists for each audio asset: project.json for both xcuelists, its bank json for each wave bank
  // (the fallback language's for the localised one).
  std::map<std::string, std::string> asset_files;
};

// Installs the audio. `previous` is what an earlier install made that is still in place. With `run` false nothing is
// converted and those are only carried over, so a run of other converters keeps them in the manifest.
AudioResult InstallAudio(Source& source, const GameIndex& index, const std::filesystem::path& content, const AudioOptions& options, const std::map<std::string, OutputRecord>& previous, bool run);

}  // namespace detip::install::audio
