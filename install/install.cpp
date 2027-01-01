#include "install/install.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <span>
#include <unordered_map>
#include <unordered_set>

#include "install/caff.h"
#include "install/converters/converter.h"
#include "install/csv.h"
#include "install/game_index.h"
#include "install/installed_files.h"
#include "install/manifest.h"
#include "install/material_table.h"
#include "install/output.h"
#include "install/progress.h"
#include "install/source.h"
#include "install/texture_check.h"
#include "install/work_queue.h"
#include "install/write_file.h"

namespace detip::install {

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

// The builds of the game this installer knows, by GameIndex::fingerprint (db_index.bin and debug_hash.bin hashed).
struct KnownBuild {
  std::string_view fingerprint;
  std::string_view name;
};
constexpr KnownBuild kKnownBuilds[] = {
    {"687349675ce9214ac1f0680c8972e89a", "Viva Pinata: Trouble in Paradise, retail (buildVersion.ver 11010000)"},
};

constexpr auto kProgressInterval = std::chrono::seconds(2);
constexpr size_t kProblemsShown = 20;

double SecondsSince(Clock::time_point start) { return std::chrono::duration<double>(Clock::now() - start).count(); }
std::string Mib(uint64_t bytes) { return std::format("{:.1f} MiB", double(bytes) / (1024.0 * 1024.0)); }

std::string Lower(std::string_view text) {
  std::string lower(text);
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return lower;
}

// A caff of the pack, as its lookup table describes it.
struct PackCaff {
  const PackEntry* entry = nullptr;
  CaffContents contents;
};

// One output a caff makes, and the converter that makes it.
struct PlannedOutput {
  std::string file;
  std::string asset;
  const Converter* converter = nullptr;
};

// One caff with something to install: its owner, every output it makes, and the converters still to run on it.
struct Unit {
  const PackCaff* caff = nullptr;
  CaffOwner owner;
  std::vector<PlannedOutput> outputs;
  std::vector<const Converter*> todo;
};

// Everything a run learns, for the summary and the log.
struct RunState {
  std::mutex mutex;
  std::map<std::string, OutputRecord> fresh;
  std::vector<std::string> problems;
  std::atomic<uint32_t> units_done{0};
  std::atomic<uint64_t> bytes_written{0};
};

// Reads every caff's header and lookup table, in pack order, until the end or Options::stop.
bool IndexPack(Source& source, const GameIndex& index, std::vector<PackCaff>& caffs, const Options& options, Progress& progress, std::string* why) {
  caffs.reserve(index.pack().size());
  std::vector<uint8_t> bytes;
  for (const PackEntry& entry : index.pack()) {
    if (options.Stopped()) break;
    progress.Update(double(caffs.size()) / double(index.pack().size()));
    bytes.resize(kCaffHeaderBytes);
    if (!source.Read(kPackFile, entry.offset, bytes.data(), bytes.size())) {
      *why = std::format("the pack ends before its caff at {:#x}", entry.offset);
      return false;
    }
    const std::optional<CaffHeader> header = CaffHeader::Parse(bytes);
    if (!header) {
      *why = std::format("the pack has no caff at {:#x}", entry.offset);
      return false;
    }
    bytes.resize(header->BytesThroughLookup());
    if (!source.Read(kPackFile, entry.offset + kCaffHeaderBytes, bytes.data() + kCaffHeaderBytes, bytes.size() - kCaffHeaderBytes)) {
      *why = std::format("the pack ends inside its caff at {:#x}", entry.offset);
      return false;
    }
    std::optional<CaffContents> contents = ReadCaffContents(bytes, why);
    if (!contents) {
      *why = std::format("the caff at {:#x}: {}", entry.offset, *why);
      return false;
    }
    caffs.push_back({&entry, std::move(*contents)});
  }
  return true;
}

// Every caff with at least one output, each output planned by the per caff converter that makes it.
std::vector<Unit> PlanUnits(const std::vector<PackCaff>& caffs, const GameIndex& index) {
  std::vector<Unit> units;
  std::vector<PlannedFile> files;
  for (const PackCaff& caff : caffs) {
    Unit unit;
    unit.caff = &caff;
    const PackEntry& entry = *caff.entry;
    unit.owner.name = entry.name >= 0 ? index.names()[entry.name].name : caff.contents.tags.front().name;
    unit.owner.type = entry.name >= 0 ? index.names()[entry.name].type : "unnamed";
    unit.owner.aid = AidText(entry.aid);
    for (const Converter* converter : Converters()) {
      if (!converter->PerCaff()) continue;
      files.clear();
      converter->plan(caff.contents, unit.owner, files);
      for (PlannedFile& file : files) unit.outputs.push_back({std::move(file.file), std::move(file.asset), converter});
    }
    if (!unit.outputs.empty()) units.push_back(std::move(unit));
  }
  return units;
}

// Output records by the converter and asset they stand for. A planned output is found by what it is, not by where it
// was written, since a converter may name its files from the data (a model's private textures, after their slots) and
// an earlier version may have named them otherwise.
class RecordsByAsset {
 public:
  explicit RecordsByAsset(const std::map<std::string, OutputRecord>& records) {
    for (const auto& [path, record] : records) records_[Key(record.converter, record.asset)].push_back(&record);
  }
  std::span<const OutputRecord* const> Find(std::string_view converter, std::string_view asset) const {
    const auto found = records_.find(Key(converter, asset));
    return found == records_.end() ? std::span<const OutputRecord* const>() : std::span<const OutputRecord* const>(found->second);
  }

 private:
  static std::string Key(std::string_view converter, std::string_view asset) { return std::string(converter) + '\n' + std::string(asset); }
  std::unordered_map<std::string, std::vector<const OutputRecord*>> records_;
};

// The record of an output made by its converter's current version from this caff, at the planned file when the plan
// names one; null when there is none.
const OutputRecord* OutputDone(const Unit& unit, const PlannedOutput& output, const RecordsByAsset& previous) {
  for (const OutputRecord* record : previous.Find(output.converter->name, output.asset)) {
    if (record->version != output.converter->version || record->input_offset != unit.caff->entry->offset) continue;
    if (output.file.empty() || record->path == output.file) return record;
  }
  return nullptr;
}

// The record this run made of a planned output, null when it made none.
const OutputRecord* OutputFresh(const Unit& unit, const PlannedOutput& output, const RecordsByAsset& fresh) {
  for (const OutputRecord* record : fresh.Find(output.converter->name, output.asset)) {
    if (record->input_offset == unit.caff->entry->offset) return record;
  }
  return nullptr;
}

// Removes the files an earlier install wrote for outputs now installed under another name (a renamed output, converted
// again by a new version), and the companions an output no longer has; returns how many went. A file some current
// output uses, as itself or as a companion, is kept.
size_t RemoveRenamedOutputs(const std::map<std::string, OutputRecord>& previous, const std::map<std::string, OutputRecord>& outputs, const fs::path& content) {
  const RecordsByAsset current(outputs);
  std::set<std::string> used;
  for (const auto& [path, record] : outputs) {
    used.insert(path);
    for (const CompanionRecord& companion : record.companions) used.insert(companion.path);
  }
  size_t removed = 0;
  const auto remove = [&](const std::string& path) {
    std::error_code error;
    if (!used.contains(path) && fs::remove(ContentPath(content, path), error)) ++removed;
  };
  for (const auto& [path, record] : previous) {
    if (current.Find(record.converter, record.asset).empty()) continue;
    remove(path);
    for (const CompanionRecord& companion : record.companions) remove(companion.path);
  }
  return removed;
}

// The names --redo-asset gives, lower case: names as they are, aids (16 hex digits) as the name of the pack's caff.
std::unordered_set<std::string> RedoAssetNames(const std::vector<std::string>& wanted, const GameIndex& index, std::vector<std::string>& unknown) {
  std::unordered_map<uint64_t, std::string> by_aid;
  std::unordered_set<std::string> names;
  for (const PackEntry& entry : index.pack()) {
    if (entry.name >= 0) by_aid[entry.aid] = index.names()[entry.name].name;
  }
  for (const GameName& name : index.names()) names.insert(Lower(name.name));
  std::unordered_set<std::string> result;
  for (const std::string& text : wanted) {
    const bool hex = text.size() == 16 && std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isxdigit(c) != 0; });
    if (hex) {
      const auto found = by_aid.find(std::stoull(text, nullptr, 16));
      if (found != by_aid.end()) {
        result.insert(Lower(found->second));
        continue;
      }
    }
    if (names.contains(Lower(text)) || text.find('#') != std::string::npos) result.insert(Lower(text));
    else unknown.push_back(text);
  }
  return result;
}

// Marks outputs dirty by hand: drops the records of the converters and assets --redo and --redo-asset name, so they
// are converted again as if never installed. Returns how many were dropped.
size_t MarkDirty(std::map<std::string, OutputRecord>& outputs, const std::set<const Converter*>& converters, const std::unordered_set<std::string>& assets) {
  size_t dropped = 0;
  for (auto it = outputs.begin(); it != outputs.end();) {
    const OutputRecord& record = it->second;
    const std::string asset = Lower(record.asset);
    const std::string owner = asset.substr(0, asset.find('#'));
    const bool redo = std::any_of(converters.begin(), converters.end(), [&](const Converter* converter) { return converter->name == record.converter; }) || assets.contains(asset) || assets.contains(owner);
    if (redo) {
      it = outputs.erase(it);
      ++dropped;
    } else {
      ++it;
    }
  }
  return dropped;
}

void Problem(RunState& state, std::string text) {
  std::lock_guard lock(state.mutex);
  state.problems.push_back(std::move(text));
}

// One file a converter made, with its companions, written in place and recorded in the journal. The companions go
// first, so an output in place has its companions in place too.
void Emit(const Unit& unit, uint64_t input_size, const std::string& input_hash, const Converter& converter, ConvertedFile& file, const fs::path& content, Journal& journal, RunState& state) {
  std::string why;
  OutputRecord record;
  for (const CompanionFile& companion : file.companions) {
    if (!WriteFileInPlace(ContentPath(content, companion.file), companion.bytes, &why)) {
      Problem(state, file.asset + ": " + why);
      return;
    }
    record.companions.push_back({companion.file, companion.bytes.size(), HashText(companion.bytes.data(), companion.bytes.size())});
    state.bytes_written += companion.bytes.size();
  }
  if (!WriteFileInPlace(ContentPath(content, file.file), file.bytes, &why)) {
    Problem(state, file.asset + ": " + why);
    return;
  }
  record.path = file.file;
  record.asset = file.asset;
  record.converter = std::string(converter.name);
  record.version = converter.version;
  record.input_file = std::string(kPackFile);
  record.input_offset = unit.caff->entry->offset;
  record.input_size = input_size;
  record.input_hash = input_hash;
  record.size = file.bytes.size();
  record.hash = HashText(file.bytes.data(), file.bytes.size());
  record.facts = std::move(file.facts);
  journal.Append(record);
  state.bytes_written += record.size;
  std::lock_guard lock(state.mutex);
  state.fresh[record.path] = std::move(record);
}

void ConvertUnit(const Unit& unit, std::vector<uint8_t> stored, const TextureLookup& lookup, const AidNames& aid_names, SharedTexturePngs* texture_pngs, const Options& options, const fs::path& content, Journal& journal, RunState& state) {
  if (options.Stopped()) return;
  std::string why;
  const std::optional<Caff> caff = ReadCaff(stored, &why);
  ++state.units_done;
  if (!caff) {
    Problem(state, unit.owner.name + ": " + why);
    return;
  }
  const uint64_t input_size = stored.size();
  const std::string input_hash = HashText(stored.data(), stored.size());
  std::vector<ConvertedFile> files;
  for (const Converter* converter : unit.todo) {
    files.clear();
    converter->convert(CaffWork{*caff, unit.owner, lookup, aid_names, texture_pngs}, files);
    for (ConvertedFile& file : files) {
      if (!file.problem.empty()) Problem(state, file.asset + ": " + file.problem);
      else Emit(unit, input_size, input_hash, *converter, file, content, journal, state);
    }
  }
}

// The run's stages as the player is told them, with their shares of a whole install's time (docs/native_install.md, how long it
// takes): reading the index, looking at what is there already, the caffs' outputs, then each whole converter.
constexpr double kReadShare = 0.04;
constexpr double kCheckShare = 0.01;
constexpr double kConvertShare = 0.55;

struct WholeStage {
  std::string_view doing;
  double share = 0.0;
};

WholeStage StageOf(const Converter& converter) {
  if (converter.option == "audio") return {"Converting sounds and music", 0.2};
  if (converter.option == "movies") return {"Converting movies", 0.13};
  if (converter.option == "fontcachesbm") return {"Converting texts and fonts", 0.025};
  return {"Converting texts and fonts", 0.005};
}

// Reads each unit's caff in pack order and hands it to the workers, printing progress as it goes.
template <typename Job>
void FeedUnits(Source& source, const std::vector<const Unit*>& units, WorkQueue& queue, const char* doing, const std::atomic<uint32_t>& done, Job job, const Options& options, Progress& progress, std::vector<std::string>& problems) {
  auto last = Clock::now();
  for (const Unit* unit : units) {
    if (options.Stopped()) break;
    std::vector<uint8_t> stored(unit->caff->contents.stored_bytes);
    if (!source.Read(kPackFile, unit->caff->entry->offset, stored.data(), stored.size())) {
      problems.push_back(unit->owner.name + ": could not read its caff");
      continue;
    }
    const uint64_t bytes = stored.size();
    queue.Submit([unit, stored = std::move(stored), &job]() mutable { job(*unit, std::move(stored)); }, bytes);
    progress.Update(double(done.load()) / double(units.size()));
    if (!progress.on() && Clock::now() - last >= kProgressInterval) {
      last = Clock::now();
      Say("  %s: %u of %zu caffs\n", doing, done.load(), units.size());
    }
  }
  queue.Wait();
}

// A converter's csv of facts, a row per output, sorted by asset name.
void WriteFactsCsv(const fs::path& content, const Converter& converter, const std::map<std::string, OutputRecord>& outputs) {
  const FactsTable& table = converter.facts_table;
  if (table.file.empty() || table.columns == nullptr || table.row == nullptr) return;
  const std::vector<std::string> columns = table.columns();
  const std::unordered_map<std::string, std::vector<std::string>> joined = table.joined != nullptr ? table.joined(outputs) : std::unordered_map<std::string, std::vector<std::string>>();
  std::vector<std::pair<std::string, std::vector<std::string>>> rows;
  for (const auto& [path, record] : outputs) {
    if (record.converter != converter.name) continue;
    std::vector<std::string> cells = table.row(record.facts);
    if (const auto found = joined.find(record.asset); found != joined.end()) cells.insert(cells.end(), found->second.begin(), found->second.end());
    cells.resize(std::max(cells.size(), columns.size()));
    rows.push_back({record.asset, std::move(cells)});
  }
  std::sort(rows.begin(), rows.end());
  CsvWriter csv;
  csv.Open(content / fs::path(table.file), columns);
  for (const auto& [asset, fields] : rows) csv.Row(fields);
  csv.Close();
}

// index.csv: every asset with its installed file, by the output naming it, or for an asset held in an output that names
// another (asset_files, from the whole converters), by that output. False when it could not be written.
bool WriteIndexCsv(const fs::path& content, const GameIndex& index, const std::map<std::string, OutputRecord>& outputs, const std::map<std::string, std::string>& asset_files) {
  std::unordered_map<int32_t, uint64_t> pack_aids;
  for (const PackEntry& entry : index.pack()) {
    if (entry.name >= 0) pack_aids[entry.name] = entry.aid;
  }
  std::unordered_map<std::string, const OutputRecord*> by_asset;
  for (const auto& [path, record] : outputs) by_asset[record.asset] = &record;
  for (const auto& [asset, path] : asset_files) {
    if (const auto output = outputs.find(path); output != outputs.end()) by_asset[asset] = &output->second;
  }

  std::vector<std::vector<std::string>> rows;
  auto add = [&](const std::string& name, const std::string& aid, const std::string& type, uint32_t timestamp, const std::string& version) {
    const auto output = by_asset.find(name);
    const OutputRecord* record = output == by_asset.end() ? nullptr : output->second;
    rows.push_back({name, aid, type, std::to_string(timestamp), version, record ? record->path : "", record ? std::to_string(record->size) : "", record ? record->hash : ""});
  };
  for (size_t i = 0; i < index.names().size(); ++i) {
    const GameName& name = index.names()[i];
    const auto pack = pack_aids.find(int32_t(i));
    const std::optional<uint64_t> aid = pack != pack_aids.end() ? std::optional<uint64_t>(pack->second) : index.AidOf(name);
    add(name.name, aid ? AidText(*aid) : "", name.type, name.timestamp, name.version);
  }
  // The assets inside another asset's caff, by "<owner>#<index>", of the type their converter says.
  for (const auto& [path, record] : outputs) {
    if (record.asset.find('#') == std::string::npos) continue;
    const Converter* converter = FindConverter(record.converter);
    if (converter == nullptr || converter->inner_type.empty()) continue;
    add(record.asset, "", std::string(converter->inner_type), record.facts.value("timestamp", 0u), record.facts.value("version", ""));
  }
  std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a[0] < b[0]; });
  CsvWriter csv;
  csv.Open(content / "index.csv", {"name", "aid", "type", "timestamp", "version", "file", "size", "hash"});
  for (const std::vector<std::string>& row : rows) csv.Row(row);
  return csv.Close();
}

std::string BuildVersion(Source& source) {
  const std::optional<std::vector<uint8_t>> bytes = source.ReadAll("buildVersion.ver");
  if (!bytes) return {};
  std::string text;
  for (const uint8_t b : *bytes) text += std::format("{:02x}", b);
  return text;
}

void WriteLog(const fs::path& content, const std::vector<std::string>& lines) {
  std::ofstream log(content / "install.log", std::ios::binary | std::ios::app);
  for (const std::string& line : lines) log << line << "\n";
}

void PrintProblems(const std::string& what, const std::vector<std::string>& problems) {
  if (problems.empty()) return;
  Say("%zu %s (all in content/install.log):\n", problems.size(), what.c_str());
  for (size_t i = 0; i < problems.size() && i < kProblemsShown; ++i) Say("  %s\n", problems[i].c_str());
}

}  // namespace

int RunInstall(const Options& options) {
  const auto start = Clock::now();
  Progress progress(options.progress);
  if (!options.data.empty()) SetProgramDataFolder(options.data);
  progress.Begin("Reading the game's files", kReadShare);
  std::string why;
  std::unique_ptr<Source> source = options.image ? Source::Open(options.image, options.source, &why) : Source::Open(options.source, &why);
  if (!source) {
    Complain("detip_install: %s\n", why.c_str());
    return kExitFailed;
  }
  GameIndex index;
  if (!index.Load(*source, &why)) {
    Complain("detip_install: %s\n", why.c_str());
    return kExitFailed;
  }
  const auto known = std::find_if(std::begin(kKnownBuilds), std::end(kKnownBuilds), [&](const KnownBuild& build) { return build.fingerprint == index.fingerprint(); });
  Say("Source: %s (%s)\n", source->Path().string().c_str(), source->Kind().c_str());
  Say("Build: %s, %s\n", index.fingerprint().c_str(), known != std::end(kKnownBuilds) ? std::string(known->name).c_str() : "not a build this installer knows");
  if (known == std::end(kKnownBuilds) && !options.allow_unknown_build) {
    Complain("detip_install: this build of the game is not one the installer knows; --allow-unknown-build installs it anyway\n");
    return kExitFailed;
  }
  Say("Index: %zu names, %zu caffs in the pack (%s)\n", index.names().size(), index.pack().size(), Mib(index.pack_bytes()).c_str());

  // Which converters run (all, or those --only names), and which are redone whole (--redo).
  std::set<const Converter*> enabled, redo;
  for (const std::string& option : options.only) {
    const Converter* converter = FindConverterOption(option);
    if (converter == nullptr) {
      Complain("detip_install: --only names %s, which is no converter (%s)\n", option.c_str(), ConverterOptions().c_str());
      return kExitFailed;
    }
    enabled.insert(converter);
  }
  if (options.only.empty()) enabled.insert(Converters().begin(), Converters().end());
  for (const std::string& option : options.leave_out) {
    const Converter* converter = FindConverterOption(option);
    if (converter == nullptr) {
      Complain("detip_install: --leave-out names %s, which is no converter (%s)\n", option.c_str(), ConverterOptions().c_str());
      return kExitFailed;
    }
    enabled.erase(converter);
  }
  for (const std::string& option : options.redo) {
    const Converter* converter = FindConverterOption(option);
    if (converter == nullptr) {
      Complain("detip_install: --redo names %s, which is no converter (%s)\n", option.c_str(), ConverterOptions().c_str());
      return kExitFailed;
    }
    if (!enabled.contains(converter)) {
      Complain("detip_install: --redo names %s, which --only leaves out\n", option.c_str());
      return kExitFailed;
    }
    redo.insert(converter);
  }
  // The type numbers the converters know that the data does not show, so index.csv gives those assets their aids.
  for (const Converter* converter : Converters()) {
    for (const TypeNumber& number : converter->type_numbers) {
      if (!index.SetTypeNumber(number.type, number.number)) Say("Warning: the data gives %s another type number than the %s converter's %u; the data's is kept\n", std::string(number.type).c_str(), std::string(converter->name).c_str(), number.number);
    }
  }
  std::vector<std::string> unknown_assets;
  const std::unordered_set<std::string> redo_assets = RedoAssetNames(options.redo_assets, index, unknown_assets);
  if (!unknown_assets.empty()) {
    Complain("detip_install: --redo-asset names %s, which is no asset name or aid of this build\n", unknown_assets.front().c_str());
    return kExitFailed;
  }

  const fs::path content = options.out / "content";
  std::error_code error;
  fs::create_directories(content, error);
  if (!fs::is_directory(content)) {
    Complain("detip_install: could not make %s\n", content.string().c_str());
    return kExitFailed;
  }
  PreviousInstall previous = LoadPreviousInstall(content);
  if (previous.source && previous.source->fingerprint != index.fingerprint()) {
    Complain("detip_install: %s holds an install of another build (%s); install into an empty folder\n", options.out.string().c_str(), previous.source->fingerprint.c_str());
    return kExitFailed;
  }
  size_t dropped = 0;
  if (!redo.empty() || !redo_assets.empty()) {
    dropped = MarkDirty(previous.outputs, redo, redo_assets);
    Say("Marked dirty: %zu installed outputs will be converted again\n", dropped);
  }
  const SourceRecord source_record{source->Kind(), source->Path().string(), index.fingerprint(), BuildVersion(*source)};
  // The manifest names the source before anything is written; outputs marked dirty leave it here, so an interrupted run still
  // redoes them. An interrupted run's journal is folded into it then, and otherwise goes on where it ended.
  if ((dropped > 0 || previous.source != source_record) && !WriteManifest(content, source_record, previous.outputs, &why)) {
    Complain("detip_install: %s\n", why.c_str());
    return kExitFailed;
  }

  // What was made until now is in the journal, where the next run finds it.
  const auto stopped = [&options] {
    if (options.Stopped()) Say("Stopped; the next run goes on from here\n");
    return options.Stopped();
  };

  auto phase = Clock::now();
  std::vector<PackCaff> caffs;
  if (!IndexPack(*source, index, caffs, options, progress, &why)) {
    Complain("detip_install: %s\n", why.c_str());
    return kExitFailed;
  }
  if (stopped()) return kExitStopped;
  const uint32_t unnamed = uint32_t(std::count_if(index.pack().begin(), index.pack().end(), [](const PackEntry& entry) { return entry.name < 0; }));
  Say("Lookup tables: %zu caffs read in %.1f s (%u without a name)\n", caffs.size(), SecondsSince(phase), unnamed);

  progress.Begin("Checking what is installed already", kCheckShare);
  phase = Clock::now();
  const size_t recorded = previous.outputs.size();
  KeepOutputsInPlace(content, options, previous.outputs, progress);
  if (stopped()) return kExitStopped;
  if (recorded > 0) Say("In place already: %zu of the %zu outputs recorded (looked up in %.1f s)\n", previous.outputs.size(), recorded, SecondsSince(phase));

  std::vector<Unit> units = PlanUnits(caffs, index);
  const RecordsByAsset previous_by_asset(previous.outputs);
  std::map<const Converter*, size_t> planned;
  std::set<fs::path> folders;
  std::vector<const Unit*> todo;
  for (Unit& unit : units) {
    for (const PlannedOutput& output : unit.outputs) {
      ++planned[output.converter];
      if (!output.file.empty()) folders.insert(ContentPath(content, output.file).parent_path());
      const bool wanted = enabled.contains(output.converter) && std::find(unit.todo.begin(), unit.todo.end(), output.converter) == unit.todo.end();
      if (wanted && OutputDone(unit, output, previous_by_asset) == nullptr) unit.todo.push_back(output.converter);
    }
    if (!unit.todo.empty()) todo.push_back(&unit);
  }
  for (const fs::path& folder : folders) fs::create_directories(folder, error);
  std::string planned_text;
  for (const Converter* converter : Converters()) {
    if (converter->PerCaff()) planned_text += std::format("{}{} {}", planned_text.empty() ? "" : ", ", planned[converter], converter->option);
  }
  Say("Planned: %s in %zu caffs; %zu caffs to convert\n", planned_text.c_str(), units.size(), todo.size());

  // The shared textures models name, by their name: their aid and installed file.
  std::unordered_map<std::string, uint64_t> texture_aids;
  for (const PackEntry& entry : index.pack()) {
    if (entry.name >= 0 && index.names()[entry.name].type == "texture") texture_aids[index.names()[entry.name].name] = entry.aid;
  }
  const TextureLookup lookup = [&](const std::string& name) -> std::optional<std::pair<std::string, std::string>> {
    const auto found = texture_aids.find(name);
    if (found == texture_aids.end()) return std::nullopt;
    return std::pair{AidText(found->second), "texture/" + name + ".dds"};
  };
  // The shared textures' PNGs the models embed, each made from its caff, read from the pack on whichever worker first
  // asks, so a model never waits on the texture converter.
  std::unordered_map<std::string, const PackCaff*> texture_caffs;
  for (const PackCaff& caff : caffs) {
    if (caff.entry->name >= 0 && index.names()[caff.entry->name].type == "texture") texture_caffs[index.names()[caff.entry->name].name] = &caff;
  }
  const SharedTexturePngs::ReadCaff read_shared_texture = [&](const std::string& name) -> std::optional<Caff> {
    const auto found = texture_caffs.find(name);
    std::vector<uint8_t> stored(found != texture_caffs.end() ? found->second->contents.stored_bytes : 0);
    std::string why;
    if (stored.empty() || !source->Read(kPackFile, found->second->entry->offset, stored.data(), stored.size())) return std::nullopt;
    return ReadCaff(stored, &why);
  };
  // Every asset's name by its aid, for the data that names assets by aid.
  AidNames aid_names;
  for (const GameName& name : index.names()) {
    if (const std::optional<uint64_t> aid = index.AidOf(name)) aid_names.emplace(*aid, name.name);
  }

  // Convert, caff by caff.
  phase = Clock::now();
  progress.Begin("Converting models, textures and animations", kConvertShare);
  RunState state;
  {
    Journal journal;
    if (!journal.Open(content)) {
      Complain("detip_install: could not open the journal in %s\n", content.string().c_str());
      return kExitFailed;
    }
    WorkQueue queue(options.jobs, options.queue_bytes);
    SharedTexturePngs texture_pngs(read_shared_texture);
    SharedTexturePngs* const pictures = options.pictures ? &texture_pngs : nullptr;
    auto job = [&](const Unit& unit, std::vector<uint8_t> stored) { ConvertUnit(unit, std::move(stored), lookup, aid_names, pictures, options, content, journal, state); };
    std::vector<std::string> read_problems;
    FeedUnits(*source, todo, queue, "converting", state.units_done, job, options, progress, read_problems);
    state.problems.insert(state.problems.end(), read_problems.begin(), read_problems.end());
    journal.Close();
  }
  if (stopped()) return kExitStopped;
  Say("Converted %zu outputs (%s) in %.1f s\n", state.fresh.size(), Mib(state.bytes_written.load()).c_str(), SecondsSince(phase));

  // Every caff output: this run's, and the ones done before that are still current. The records are moved over, as there are
  // tens of thousands of them, each with its facts; the ones left behind are of outputs that are no longer made.
  std::map<std::string, OutputRecord> outputs;
  const RecordsByAsset fresh_by_asset(state.fresh);
  for (const Unit& unit : units) {
    for (const PlannedOutput& output : unit.outputs) {
      if (const OutputRecord* fresh = OutputFresh(unit, output, fresh_by_asset)) outputs.insert(state.fresh.extract(fresh->path));
      else if (const OutputRecord* done = OutputDone(unit, output, previous_by_asset)) outputs.insert(previous.outputs.extract(done->path));
    }
  }
  if (const size_t removed = RemoveRenamedOutputs(previous.outputs, outputs, content)) Say("Removed %zu files of outputs now installed under another name\n", removed);
  for (const Converter* converter : Converters()) WriteFactsCsv(content, *converter, outputs);

  // The whole converters; one that does not run keeps its earlier outputs still in place.
  std::vector<std::string> whole_summary, whole_problems;
  std::map<std::string, std::string> asset_files;
  for (const Converter* converter : Converters()) {
    if (converter->run == nullptr) continue;
    const WholeStage stage = StageOf(*converter);
    progress.Begin(stage.doing, stage.share);
    WholeResult result = converter->run(WholeWork{*source, index, content, options, previous.outputs, enabled.contains(converter), progress});
    if (stopped()) return kExitStopped;
    for (const std::string& line : result.summary) Say("%s\n", line.c_str());
    outputs.merge(result.outputs);
    asset_files.insert(result.asset_files.begin(), result.asset_files.end());
    whole_summary.insert(whole_summary.end(), result.summary.begin(), result.summary.end());
    whole_problems.insert(whole_problems.end(), result.problems.begin(), result.problems.end());
  }

  progress.Begin("Finishing", 0.0);
  if (!WriteManifest(content, source_record, outputs, &why)) {
    Complain("detip_install: %s\n", why.c_str());
    return kExitFailed;
  }
  // Last, as the game takes a folder with an index.csv for an install that is done.
  if (!WriteIndexCsv(content, index, outputs, asset_files)) {
    Complain("detip_install: could not write %s\n", (content / "index.csv").string().c_str());
    return kExitFailed;
  }

  // The summary, converter by converter.
  std::vector<std::string> log = {std::format("install {}: {} outputs, {} problems", index.fingerprint(), outputs.size(), state.problems.size() + whole_problems.size())};
  log.insert(log.end(), state.problems.begin(), state.problems.end());
  PrintProblems("problems", state.problems);
  size_t expected = 0, have = 0;
  bool checks_failed = false;
  std::string installed_text;
  for (const Converter* converter : Converters()) {
    if (!converter->PerCaff()) continue;
    std::vector<const OutputRecord*> mine;
    uint64_t bytes = 0;
    for (const auto& [path, record] : outputs) {
      if (record.converter == converter->name) {
        mine.push_back(&record);
        bytes += record.size;
      }
    }
    installed_text += std::format("{}{} of {} {} ({})", installed_text.empty() ? "" : ", ", mine.size(), planned[converter], converter->option, Mib(bytes));
    if (enabled.contains(converter)) {
      expected += planned[converter];
      have += mine.size();
    }
    if (converter->summarise == nullptr) continue;
    ConverterSummary summary;
    converter->summarise(mine, summary);
    for (const std::string& line : summary.lines) Say("%s\n", line.c_str());
    PrintProblems(summary.notes_title, summary.notes);
    log.insert(log.end(), summary.notes.begin(), summary.notes.end());
    checks_failed = checks_failed || summary.failed;
  }
  Say("Installed: %s\n", installed_text.c_str());
  PrintProblems("problems of the whole converters", whole_problems);
  log.insert(log.end(), whole_summary.begin(), whole_summary.end());
  log.insert(log.end(), whole_problems.begin(), whole_problems.end());
  int result = state.problems.empty() && whole_problems.empty() && have == expected && !checks_failed ? kExitDone : kExitProblems;

  if (options.check_textures) {
    phase = Clock::now();
    TextureCheckReport report;
    std::mutex report_mutex;
    std::atomic<uint32_t> checked{0};
    std::vector<const Unit*> all;
    for (const Unit& unit : units) {
      if (std::any_of(unit.outputs.begin(), unit.outputs.end(), [](const PlannedOutput& output) { return output.converter->name == "texture"; })) all.push_back(&unit);
    }
    WorkQueue queue(options.jobs, options.queue_bytes);
    auto job = [&](const Unit& unit, std::vector<uint8_t> stored) {
      std::string problem;
      const std::optional<Caff> caff = ReadCaff(stored, &problem);
      TextureCheckReport part;
      if (caff) part = CheckCaffTextures(*caff, unit.owner, content);
      else part.problems.push_back(unit.owner.name + ": " + problem);
      ++checked;
      std::lock_guard lock(report_mutex);
      report.Add(part);
    };
    std::vector<std::string> read_problems;
    FeedUnits(*source, all, queue, "checking", checked, job, options, progress, read_problems);
    report.problems.insert(report.problems.end(), read_problems.begin(), read_problems.end());
    Say("Check against the game's conversion: %u textures, %u of %u base level images byte identical (%s compared) in %.1f s\n", report.textures, report.matched, report.images, Mib(report.bytes).c_str(), SecondsSince(phase));
    PrintProblems("check problems", report.problems);
    log.push_back(std::format("check: {} textures, {} of {} images identical", report.textures, report.matched, report.images));
    log.insert(log.end(), report.problems.begin(), report.problems.end());
    if (!report.problems.empty() || report.matched != report.images) result = kExitProblems;
  }
  WriteLog(content, log);
  Say("Done in %.1f s\n", SecondsSince(start));
  return result;
}

}  // namespace detip::install
