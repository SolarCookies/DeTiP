#include "install/audio/audio_install.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <format>
#include <memory>
#include <mutex>
#include <set>

#include <nlohmann/json.hpp>

#include "install/asset_reader.h"
#include "install/audio/wav_file.h"
#include "install/audio/xact_project.h"
#include "install/audio/xwb.h"
#include "install/caff.h"
#include "install/output.h"
#include "install/work_queue.h"
#include "install/write_file.h"
#include "thirdparty/xma/xma_decoder.h"

namespace detip::install::audio {

namespace {

namespace fs = std::filesystem;
using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

// The two projects fwaudio loads (docs/re/audio.md 2.1); the second is the localised speech.
constexpr std::string_view kProjects[] = {"aid_xcuelist_pinata_default", "aid_xcuelist_pinata_loc_speech"};
constexpr std::string_view kLocalisedProject = "aid_xcuelist_pinata_loc_speech";
constexpr std::string_view kFallbackLanguage = "english";
constexpr std::string_view kProjectFile = "audio/project.json";
constexpr std::string_view kBanksFolder = "audio/banks/";
constexpr uint32_t kProjectFormat = 1;
// What the survey counted (docs/native_audio.md 1.2), checked after the parse.
constexpr uint32_t kExpectedCues = 5305;
constexpr uint32_t kExpectedSounds = 5325;
constexpr uint32_t kExpectedTracks = 3550;
constexpr uint32_t kExpectedRpcUses = 3852;
constexpr uint64_t kWaveBankHeadBytes = 64 * 1024;
constexpr auto kProgressInterval = std::chrono::seconds(2);

// Whether an output of the previous install is current: made by this converter's version from the same input.
bool RecordCurrent(const std::map<std::string, OutputRecord>& previous, const std::string& path, const std::string& input_file, uint64_t input_offset) {
  const auto found = previous.find(path);
  if (found == previous.end()) return false;
  const OutputRecord& record = found->second;
  return record.converter == kAudioConverter && record.version == kAudioConverterVersion && record.input_file == input_file && record.input_offset == input_offset;
}

// A whole caff of the pack, by its asset's name.
std::optional<Caff> ReadPackAsset(Source& source, const GameIndex& index, std::string_view name, std::string* why) {
  const PackEntry* entry = nullptr;
  for (const PackEntry& candidate : index.pack()) {
    if (candidate.name >= 0 && index.names()[candidate.name].name == name) entry = &candidate;
  }
  if (!entry) {
    *why = std::string(name) + " is not in the pack";
    return std::nullopt;
  }
  std::vector<uint8_t> bytes(kCaffHeaderBytes);
  if (!source.Read(kPackFile, entry->offset, bytes.data(), bytes.size())) {
    *why = std::string(name) + ": the pack ends before its caff";
    return std::nullopt;
  }
  const std::optional<CaffHeader> header = CaffHeader::Parse(bytes);
  if (!header) {
    *why = std::string(name) + ": no caff header";
    return std::nullopt;
  }
  bytes.resize(header->BytesThroughLookup());
  if (!source.Read(kPackFile, entry->offset + kCaffHeaderBytes, bytes.data() + kCaffHeaderBytes, bytes.size() - kCaffHeaderBytes)) return std::nullopt;
  const std::optional<CaffContents> contents = ReadCaffContents(bytes, why);
  if (!contents) return std::nullopt;
  bytes.resize(contents->stored_bytes);
  if (!source.Read(kPackFile, entry->offset, bytes.data(), bytes.size())) {
    *why = std::string(name) + ": the pack ends inside its caff";
    return std::nullopt;
  }
  return ReadCaff(bytes, why);
}

// One wave bank file to install: the project's record of it, where it is read from and where it goes.
struct BankPlan {
  json record;              // the project's wave bank record
  std::string language;     // for the localised bank, else empty
  std::string input_file;   // from the source's root
  std::string json_file;    // from the content folder
  std::string wave_folder;  // from the content folder
  std::string asset;        // the wave bank's aid name
  std::optional<WaveBankFile> parsed;
  std::vector<std::string> files;   // per entry: its wav from the content folder, named by NameBankFiles
  std::vector<uint8_t> entry_done;  // per entry: 1 converted or current, 0 failed
};

const std::string& WaveFile(const BankPlan& bank, uint32_t entry) { return bank.files[entry]; }

// ---------------------------------------------------------------------------------------------------------------------
// The waves' names (audio_install.h, docs/native_install.md 2.6)

// One wave: its wave bank's name and its entry in the bank.
using WaveKey = std::pair<std::string, uint32_t>;

// What the cues give a wave: the stem of its file and how many cues play it.
struct WaveName {
  std::string stem;
  uint32_t cues = 0;
};

// Every wave some cue plays, named, and the stems taken in each wave bank's folder (lower case, as Windows compares).
struct WaveNames {
  std::map<WaveKey, WaveName> waves;
  std::map<std::string, std::set<std::string>> taken;
  uint32_t prefixed = 0;  // waves whose cue's name was taken in the folder, named with the sound bank's name before it
};

// What the naming gave the installed entries, for the summary (the fallback language's speech, counted once).
struct NamingCounts {
  uint32_t named = 0;   // named after a cue
  uint32_t shared = 0;  // of those, played by more than one cue
  uint32_t unused = 0;  // played by no cue
};

std::string Lower(std::string_view text) {
  std::string lower(text);
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return lower;
}

// A name as a file name every system takes: the characters Windows refuses become '_', as do trailing dots and spaces.
std::string FileSafe(std::string_view name) {
  std::string safe(name);
  for (char& c : safe) {
    if (static_cast<unsigned char>(c) < 0x20 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) c = '_';
  }
  while (!safe.empty() && (safe.back() == '.' || safe.back() == ' ')) safe.back() = '_';
  return safe.empty() ? std::string("_") : safe;
}

// The stem taken in a folder: `stem` when no other file of the folder has it, else `stem` with the entry after it.
std::string TakeStem(std::set<std::string>& taken, const std::string& stem, uint32_t entry) {
  if (taken.insert(Lower(stem)).second) return stem;
  std::string unique = std::format("{}_entry{}", stem, entry);
  taken.insert(Lower(unique));
  return unique;
}

// The waves a cue plays, each once, in the order it plays them: its sound, or the sounds of its variation table in
// order; a simple sound's wave, a complex sound's tracks' events' waves (every choice of a wave variation).
std::vector<WaveKey> CueWaves(const json& sound_bank, const json& cue) {
  const json& sounds = sound_bank["sounds"];
  const json& wave_banks = sound_bank["waveBanks"];
  std::vector<uint32_t> played;
  if (!cue["sound"].is_null()) {
    played.push_back(cue["sound"].get<uint32_t>());
  } else if (!cue["variation"].is_null()) {
    for (const json& entry : cue["variation"]["entries"]) {
      if (!entry["sound"].is_null()) played.push_back(entry["sound"].get<uint32_t>());
    }
  }
  std::vector<WaveKey> waves;
  auto add = [&](const json& wave) {
    const uint32_t bank = wave["bank"].get<uint32_t>();
    if (bank >= wave_banks.size()) return;
    WaveKey key{wave_banks[bank].get<std::string>(), wave["entry"].get<uint32_t>()};
    if (std::find(waves.begin(), waves.end(), key) == waves.end()) waves.push_back(std::move(key));
  };
  for (const uint32_t index : played) {
    if (index >= sounds.size()) continue;
    const json& sound = sounds[index];
    if (sound.contains("wave")) {
      add(sound["wave"]);
      continue;
    }
    for (const json& track : sound["tracks"]) {
      for (const json& event : track["events"]) {
        for (const json& wave : event["waves"]) add(wave);
      }
    }
  }
  return waves;
}

// Every wave the projects' cues play named after the first cue to play it, the projects and their sound banks and cues
// in the json's order: <cue>_<n>, n counting the cue's waves from 1, or <cue> alone for a cue of one wave. A stem taken
// in the wave bank's folder already becomes <sound bank>_<cue>_<n>, the cue's id string; one taken even so gets its
// entry after it.
WaveNames NameWaves(const json& project) {
  WaveNames names;
  for (const json& p : project["projects"]) {
    for (const json& sound_bank : p["soundBanks"]) {
      const std::string bank_name = sound_bank["name"].get<std::string>();
      for (const json& cue : sound_bank["cues"]) {
        const std::string cue_name = cue["name"].get<std::string>();
        const std::vector<WaveKey> waves = CueWaves(sound_bank, cue);
        for (size_t i = 0; i < waves.size(); ++i) {
          WaveName& name = names.waves[waves[i]];
          ++name.cues;
          if (!name.stem.empty()) continue;
          const std::string suffix = waves.size() == 1 ? std::string() : std::format("_{}", i + 1);
          std::set<std::string>& taken = names.taken[waves[i].first];
          const std::string stem = FileSafe(cue_name + suffix);
          if (taken.insert(Lower(stem)).second) {
            name.stem = stem;
          } else {
            name.stem = TakeStem(taken, FileSafe(bank_name + "_" + cue_name + suffix), waves[i].second);
            ++names.prefixed;
          }
        }
      }
    }
  }
  return names;
}

// Each entry's wav in the bank's folder: the stem its cue gave it, or unused_<entry> when no cue plays it.
void NameBankFiles(BankPlan& bank, const WaveNames& names, NamingCounts* counts) {
  const std::string bank_name = bank.record["name"].get<std::string>();
  const auto found = names.taken.find(bank_name);
  std::set<std::string> taken = found != names.taken.end() ? found->second : std::set<std::string>();
  const uint32_t count = uint32_t(bank.parsed->entries.size());
  bank.files.resize(count);
  for (uint32_t e = 0; e < count; ++e) {
    const auto wave = names.waves.find({bank_name, e});
    std::string stem;
    if (wave != names.waves.end()) {
      stem = wave->second.stem;
      if (counts) {
        ++counts->named;
        if (wave->second.cues > 1) ++counts->shared;
      }
    } else {
      stem = TakeStem(taken, std::format("unused_{}", e), e);
      if (counts) ++counts->unused;
    }
    bank.files[e] = std::format("{}/{}.wav", bank.wave_folder, stem);
  }
}

// The wav files in each named bank's folder that the bank no longer lists (a wave's earlier name), removed. Returns
// their paths from the content folder.
std::vector<std::string> RemoveStaleWaves(const std::vector<BankPlan>& banks, const fs::path& content) {
  std::vector<std::string> removed;
  for (const BankPlan& bank : banks) {
    if (bank.files.empty()) continue;
    const std::set<std::string> listed(bank.files.begin(), bank.files.end());
    std::error_code error;
    const fs::path folder = ContentPath(content, bank.wave_folder);
    std::vector<std::string> stale;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, error)) {
      if (!entry.is_regular_file(error) || entry.path().extension() != ".wav") continue;
      const std::u8string name = entry.path().filename().u8string();
      std::string path = bank.wave_folder + "/" + std::string(name.begin(), name.end());
      if (!listed.contains(path)) stale.push_back(std::move(path));
    }
    for (std::string& path : stale) {
      if (fs::remove(ContentPath(content, path), error)) removed.push_back(std::move(path));
    }
  }
  return removed;
}

// The file index.csv lists for each audio asset, from the outputs installed: project.json for both projects, and for a
// wave bank its bank json (the fallback language's for the localised bank).
std::map<std::string, std::string> AssetFiles(const std::map<std::string, OutputRecord>& outputs) {
  std::map<std::string, std::string> files;
  if (outputs.contains(std::string(kProjectFile))) {
    for (const std::string_view project : kProjects) files[std::string(project)] = std::string(kProjectFile);
  }
  const std::string fallback = std::format("/{}.json", kFallbackLanguage);
  for (const auto& [path, record] : outputs) {
    if (!path.starts_with(kBanksFolder) || record.asset.empty()) continue;
    const auto have = files.find(record.asset);
    if (have == files.end() || path.ends_with(fallback)) files[record.asset] = path;
  }
  return files;
}

// Interleaved big endian 16 bit PCM to host order.
std::vector<int16_t> SwapPcm(std::span<const uint8_t> bytes) {
  std::vector<int16_t> samples(bytes.size() / 2);
  for (size_t i = 0; i < samples.size(); ++i) samples[i] = int16_t(LoadBigU16(bytes.data() + i * 2));
  return samples;
}

// One entry decoded to its installed samples: the decoder's output cut to the entry's sample count (the decoder gives
// 512 frames more for one and two channel waves; docs/native_audio.md 5.2), padded with silence if it gave fewer.
std::optional<std::vector<int16_t>> DecodeEntry(const WaveEntry& entry, std::span<const uint8_t> bytes, std::string* why) {
  std::vector<int16_t> samples;
  if (entry.format == WaveFormat::kPcm) {
    if (!entry.pcm16) {
      *why = "8 bit PCM, which the game's banks never hold";
      return std::nullopt;
    }
    samples = SwapPcm(bytes);
  } else if (entry.format == WaveFormat::kXma) {
    int16_t* pcm = nullptr;
    size_t frames = 0;
    const int result = detip_xma_decode(bytes.data(), bytes.size(), int(entry.channels), int(entry.rate), &pcm, &frames);
    if (result != 0) {
      *why = std::format("the XMA decoder failed ({})", result);
      return std::nullopt;
    }
    samples.assign(pcm, pcm + frames * entry.channels);
    detip_xma_free(pcm);
  } else {
    *why = "a format other than PCM or XMA, which the game's banks never hold";
    return std::nullopt;
  }
  samples.resize(size_t(entry.samples) * entry.channels, 0);
  return samples;
}

struct RunState {
  std::mutex mutex;
  std::map<std::string, OutputRecord> fresh;
  std::vector<std::string> problems;
  std::atomic<uint32_t> entries_done{0};
  std::atomic<uint64_t> bytes_written{0};
};

void Record(RunState& state, Journal& journal, OutputRecord record) {
  journal.Append(record);
  state.bytes_written += record.size;
  std::lock_guard lock(state.mutex);
  state.fresh[record.path] = std::move(record);
}

void Problem(RunState& state, std::string text) {
  std::lock_guard lock(state.mutex);
  state.problems.push_back(std::move(text));
}

// What an entry takes while it is converted: its bytes and its samples twice, as decoded and as the wav. A piece of music takes
// tens of megabytes, so without the samples counted a few of them at a time would fill a phone.
uint64_t BytesToConvert(const WaveEntry& entry) {
  return entry.data_bytes + 2 * uint64_t(entry.samples) * entry.channels * sizeof(int16_t);
}

void ConvertEntry(BankPlan& bank, uint32_t index, std::span<const uint8_t> bytes, const fs::path& content, Journal& journal, RunState& state) {
  const WaveEntry& entry = bank.parsed->entries[index];
  std::string why;
  const std::optional<std::vector<int16_t>> samples = DecodeEntry(entry, bytes, &why);
  if (!samples) {
    Problem(state, std::format("{} entry {}: {}", bank.input_file, index, why));
    return;
  }
  const std::vector<uint8_t> wav = MakeWav(*samples, entry.channels, entry.rate, {entry.loop_start, entry.loop_length});
  const std::string path = WaveFile(bank, index);
  if (!WriteFileInPlace(ContentPath(content, path), wav, &why)) {
    Problem(state, why);
    return;
  }
  OutputRecord record;
  record.path = path;
  record.asset = bank.asset;
  record.converter = std::string(kAudioConverter);
  record.version = kAudioConverterVersion;
  record.input_file = bank.input_file;
  record.input_offset = entry.data_offset;
  record.input_size = entry.data_bytes;
  record.input_hash = HashText(bytes.data(), bytes.size());
  record.size = wav.size();
  record.hash = HashText(wav.data(), wav.size());
  record.facts = {{"entry", index}, {"rate", entry.rate}, {"channels", entry.channels}, {"frames", entry.samples}, {"loopStart", entry.loop_start}, {"loopLength", entry.loop_length}};
  Record(state, journal, std::move(record));
  bank.entry_done[index] = 1;
  ++state.entries_done;
}

json BankJson(const BankPlan& bank) {
  json out = {{"name", bank.record["name"]}, {"file", bank.record["file"]}, {"id", bank.record["id"]}, {"streaming", bank.record["streaming"]}, {"compressed", bank.record["compressed"]}};
  if (!bank.language.empty()) out["language"] = bank.language;
  out["missing"] = !bank.parsed.has_value();
  json entries = json::array();
  if (bank.parsed) {
    for (uint32_t e = 0; e < bank.parsed->entries.size(); ++e) {
      const WaveEntry& entry = bank.parsed->entries[e];
      const std::string file = WaveFile(bank, e);
      entries.push_back({{"file", file.substr(std::string("audio/").size())}, {"rate", entry.rate}, {"channels", entry.channels}, {"frames", entry.samples}, {"loopStart", entry.loop_start}, {"loopLength", entry.loop_length}, {"missing", bank.entry_done[e] == 0}});
    }
  }
  out["entries"] = std::move(entries);
  return out;
}

void WriteJsonOutput(const json& document, const std::string& path, const std::string& asset, const std::string& input_file, const fs::path& content, Journal& journal, RunState& state) {
  const std::string text = document.dump(1);
  const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t*>(text.data()), text.size());
  std::string why;
  if (!WriteFileInPlace(ContentPath(content, path), bytes, &why)) {
    Problem(state, why);
    return;
  }
  OutputRecord record;
  record.path = path;
  record.asset = asset;
  record.converter = std::string(kAudioConverter);
  record.version = kAudioConverterVersion;
  record.input_file = input_file;
  record.size = bytes.size();
  record.hash = HashText(bytes.data(), bytes.size());
  Record(state, journal, std::move(record));
}

// The project: both xcuelists read and joined under the one XGS, with the checks of the survey's counts.
std::optional<json> BuildProject(Source& source, const GameIndex& index, const AudioOptions& options, std::vector<std::string>& summary, std::string* why) {
  json projects = json::array();
  json globals;
  ProjectCounts total;
  for (const std::string_view name : kProjects) {
    const std::optional<Caff> caff = ReadPackAsset(source, index, name, why);
    if (!caff) return std::nullopt;
    const AssetReader asset(*caff, 0);
    const std::span<const uint8_t> xgs = ProjectGlobalSettings(asset);
    if (globals.is_null()) {
      std::optional<json> parsed = ParseGlobalSettings(xgs, why);
      if (!parsed) return std::nullopt;
      globals = std::move(*parsed);
    }
    ProjectCounts counts;
    std::optional<json> project = ReadProject(asset, std::string(name), xgs, counts, why);
    if (!project) return std::nullopt;
    for (json& bank : (*project)["waveBanks"]) bank["localized"] = name == kLocalisedProject;
    projects.push_back(std::move(*project));
    total.Add(counts);
  }
  summary.push_back(std::format("Sound project: {} sound banks, {} cues ({} simple, {} complex, {} with a variation table), {} sounds, {} tracks, {} events, {} RPC uses, {} wave banks; {} of fwaudio's cue records joined", total.sound_banks, total.cues, total.simple_cues, total.complex_cues, total.variation_cues, total.sounds, total.tracks, total.events, total.rpc_uses, total.wave_banks, total.cue_records_matched));
  if (total.cues != kExpectedCues || total.sounds != kExpectedSounds || total.tracks != kExpectedTracks || total.rpc_uses != kExpectedRpcUses || total.cue_records_matched != total.cues) {
    *why = "the sound project's counts differ from the survey's (docs/native_audio.md 1.2)";
    return std::nullopt;
  }
  json languages = json::array();
  for (const std::string& language : options.languages) languages.push_back(language);
  return json{{"format", kProjectFormat}, {"languages", std::move(languages)}, {"globals", std::move(globals)}, {"projects", std::move(projects)}};
}

// Every wave bank the projects name, the localised one once per language.
std::vector<BankPlan> PlanBanks(const json& project, const AudioOptions& options) {
  std::vector<BankPlan> banks;
  for (const json& p : project["projects"]) {
    for (const json& record : p["waveBanks"]) {
      const std::string name = record["name"];
      const std::string file = record["file"];
      std::vector<std::string> languages = record["localized"].get<bool>() ? options.languages : std::vector<std::string>{std::string()};
      for (const std::string& language : languages) {
        BankPlan bank;
        bank.record = record;
        bank.language = language;
        bank.asset = (language.empty() ? "aid_xwavebank_pinata_" : "aid_xwavebankloc_pinata_") + name;
        if (language.empty()) {
          bank.input_file = std::format("{}/xwavebank/{}", kDataFolder, file);
          bank.json_file = std::format("audio/banks/{}.json", name);
          bank.wave_folder = std::format("audio/wave/{}", name);
        } else {
          bank.input_file = std::format("{}/xwavebankloc/{}/{}", kDataFolder, language, file);
          bank.json_file = std::format("audio/banks/{}/{}.json", name, language);
          bank.wave_folder = std::format("audio/wave/{}/{}", name, language);
        }
        banks.push_back(std::move(bank));
      }
    }
  }
  return banks;
}

// The audio outputs of the previous install.
std::map<std::string, OutputRecord> CarriedOver(const std::map<std::string, OutputRecord>& previous) {
  std::map<std::string, OutputRecord> kept;
  for (const auto& [path, record] : previous) {
    if (record.converter == kAudioConverter) kept[path] = record;
  }
  return kept;
}

}  // namespace

AudioResult InstallAudio(Source& source, const GameIndex& index, const fs::path& content, const AudioOptions& options_in, const std::map<std::string, OutputRecord>& previous, bool run) {
  AudioResult result;
  if (!run) {
    result.outputs = CarriedOver(previous);
    result.asset_files = AssetFiles(result.outputs);
    return result;
  }
  AudioOptions options = options_in;
  if (std::find(options.languages.begin(), options.languages.end(), kFallbackLanguage) == options.languages.end()) options.languages.insert(options.languages.begin(), std::string(kFallbackLanguage));

  const auto start = Clock::now();
  std::string why;
  const std::optional<json> project = BuildProject(source, index, options, result.summary, &why);
  if (!project) {
    result.problems.push_back("audio: " + why);
    result.outputs = CarriedOver(previous);
    result.asset_files = AssetFiles(result.outputs);
    return result;
  }

  RunState state;
  Journal journal;
  if (!journal.Open(content)) {
    result.problems.push_back("audio: could not open the journal");
    return result;
  }
  WriteJsonOutput(*project, std::string(kProjectFile), std::string(kProjects[0]), std::string(kPackFile), content, journal, state);

  // Read each bank's header, name its entries after their cues, and queue the entries not done yet, bank after bank.
  std::vector<BankPlan> banks = PlanBanks(*project, options);
  const auto stopped = [&options] { return options.stop != nullptr && options.stop->load(std::memory_order_relaxed); };
  const WaveNames names = NameWaves(*project);
  NamingCounts naming;
  uint32_t entries_total = 0, entries_current = 0, banks_missing = 0;
  uint64_t bytes_total = 0, bytes_begun = 0;  // of the banks' files: all of them, and those begun
  for (const BankPlan& bank : banks) bytes_total += source.Size(bank.input_file).value_or(0);
  {
    WorkQueue queue(options.jobs, options.queue_bytes);
    auto last = Clock::now();
    for (BankPlan& bank : banks) {
      if (stopped()) break;
      const std::optional<uint64_t> size = source.Size(bank.input_file);
      if (!size) {
        // Not a problem of the install: this copy of the game lacks the file (the pony bank, docs/re/audio.md 2.3).
        ++banks_missing;
        result.summary.push_back(std::format("Audio: {} ({}) is not in the source; installed as missing", bank.input_file, bank.record["name"].get<std::string>()));
        continue;
      }
      const uint64_t bytes_before = std::exchange(bytes_begun, bytes_begun + *size);
      std::vector<uint8_t> head(std::min(*size, kWaveBankHeadBytes));
      uint64_t needed = 0;
      if (!source.Read(bank.input_file, 0, head.data(), head.size())) {
        Problem(state, bank.input_file + ": could not be read");
        continue;
      }
      bank.parsed = ParseWaveBank(head, *size, &why, &needed);
      if (!bank.parsed && needed > head.size() && needed <= *size) {
        head.resize(needed);
        if (source.Read(bank.input_file, 0, head.data(), head.size())) bank.parsed = ParseWaveBank(head, *size, &why);
      }
      if (!bank.parsed) {
        Problem(state, bank.input_file + ": " + why);
        continue;
      }
      if (bank.parsed->name != bank.record["name"].get<std::string>()) Problem(state, std::format("{}: the file calls itself {}, the project {}", bank.input_file, bank.parsed->name, bank.record["name"].get<std::string>()));
      const uint32_t count = uint32_t(bank.parsed->entries.size());
      NameBankFiles(bank, names, bank.language.empty() || bank.language == kFallbackLanguage ? &naming : nullptr);
      entries_total += count;
      bank.entry_done.assign(count, 0);
      std::vector<uint32_t> todo;
      for (uint32_t e = 0; e < count; ++e) {
        if (RecordCurrent(previous, WaveFile(bank, e), bank.input_file, bank.parsed->entries[e].data_offset)) {
          bank.entry_done[e] = 1;
          ++entries_current;
        } else {
          todo.push_back(e);
        }
      }
      if (todo.empty()) continue;
      for (const uint32_t e : todo) {
        if (stopped()) break;
        const WaveEntry& entry = bank.parsed->entries[e];
        if (options.progress) options.progress(double(bytes_before + entry.data_offset) / double(bytes_total));
        std::vector<uint8_t> bytes(entry.data_bytes);
        if (!source.Read(bank.input_file, entry.data_offset, bytes.data(), bytes.size())) {
          Problem(state, std::format("{} entry {}: could not be read", bank.input_file, e));
          continue;
        }
        queue.Submit([&bank, e, bytes = std::move(bytes), &content, &journal, &state, &stopped] { if (!stopped()) ConvertEntry(bank, e, bytes, content, journal, state); }, BytesToConvert(entry));
        if (Clock::now() - last >= kProgressInterval) {
          last = Clock::now();
          Say("  audio: %u of %u entries converted\n", state.entries_done.load(), entries_total - entries_current);
        }
      }
    }
    queue.Wait();
  }
  if (stopped()) {  // the waves made so far are in the journal
    journal.Close();
    return result;
  }
  for (const BankPlan& bank : banks) WriteJsonOutput(BankJson(bank), bank.json_file, bank.asset, bank.input_file, content, journal, state);
  journal.Close();
  const std::vector<std::string> removed = RemoveStaleWaves(banks, content);

  // Every audio output now installed: this run's, and the earlier ones still current.
  result.outputs = CarriedOver(previous);
  for (const std::string& path : removed) result.outputs.erase(path);
  for (auto& [path, record] : state.fresh) result.outputs[path] = std::move(record);
  result.asset_files = AssetFiles(result.outputs);
  uint32_t failed = 0;
  for (const BankPlan& bank : banks) failed += uint32_t(std::count(bank.entry_done.begin(), bank.entry_done.end(), uint8_t(0)));
  result.summary.push_back(std::format("Audio: {} wave banks ({} missing from the source), {} entries: {} converted now, {} current from before, {} failed; {:.1f} MiB written in {:.1f} s", banks.size(), banks_missing, entries_total, state.entries_done.load(), entries_current, failed, double(state.bytes_written.load()) / (1024.0 * 1024.0), std::chrono::duration<double>(Clock::now() - start).count()));
  result.summary.push_back(std::format("Audio wave names: {} named after a cue ({} of them played by several cues, named after the first; {} with the sound bank's name before the cue's, which another bank's cue had taken in the folder), {} unused; {} files of earlier names removed", naming.named, naming.shared, names.prefixed, naming.unused, removed.size()));
  result.problems = std::move(state.problems);
  return result;
}

}  // namespace detip::install::audio
