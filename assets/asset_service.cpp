// The native asset service (assets.h): the functions game/asset/asset_pending.h declares in namespace assets, over the
// installed index, the loader registry and the cache (asset_cache.h).

#include "assets/assets.h"

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "assets/asset_cache.h"
#include "assets/asset_index.h"
#include "assets/asset_made_store.h"
#include "assets/asset_read_ahead.h"
#include "assets/asset_shelf.h"
#include "assets/asset_stats.h"
#include "assets/asset_workers.h"
#include "assets/loaders/loader.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "core/profile.h"
#include "core/quick_exit.h"
#include "game/asset/asset_pending.h"
#include "platform/platform_files.h"
#include "platform/platform_hardware.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::assets {

// An entry of the service: an aid's asset as its loader built it. While the game holds it (references above 0) it is
// Open and among the service's open entries; at its last Close the cache may keep it Resident for the next Open
// (asset_cache.h), or it is freed. An entry opened by name (OpenNamed) is a copy of its own (aid 0), never shared or
// kept.
struct Asset_s {
  enum class State : uint8_t {
    kBuilding,  // its loader is running
    kOpen,      // the game holds it
    kResident,  // nothing holds it; the cache keeps it
  };

  uint64_t aid = 0;
  uint32_t row = 0;
  uint32_t references = 0;
  State state = State::kBuilding;
  const Loader* loader = nullptr;
  Loaded loaded;
  std::vector<std::vector<uint8_t>> asBuilt;  // with the check on (--asset-verify), a copy of each of its blocks as built
};

// An opened bundle: a language's texts (the guest's .bnl), or a package bundle once packages are installed.
struct Bundle_s {
  std::vector<LoadedText> assets;
};

// A background open. A request is done the first time the game asks (D3): either its open ran to its end when it was
// begun, or a worker builds its asset in between and the open is made at the poll (`aid`), waiting for the worker then
// if it must. The game collects it from its tick (assetSectionTick), at the same point of the frame as on the guest.
struct Request_s {
  Asset_s* asset = nullptr;
  Bundle_s* bundle = nullptr;
  int32_t error = 0;
  uint64_t aid = 0;  // non zero: the open is made when the request is finished
};

namespace {

// What a failed open reports to the game: ERROR_FILE_NOT_FOUND, as the guest's file calls gave for a missing file.
constexpr int32_t kErrorFileNotFound = 2;

constexpr std::string_view kTextsType = "loctext";
constexpr std::string_view kTextsFolder = "texts";

constexpr uint64_t kMiB = 1024ull * 1024;

// The share of the cache's budget the files read ahead (asset_read_ahead.h) may take.
constexpr uint64_t kReadAheadShare = 8;
// The most the shelf (asset_shelf.h) may hold: a start reads all of it.
constexpr uint64_t kShelfMost = 256 * kMiB;

// The asset types a worker may build (docs/native_assets.md 3.8, "Loader rules for running on a worker"): their loaders
// read only their own files through the content layer and the immutable index, allocate through core/native_alloc.h and
// keep no state of their own between builds, so a build on a worker gives what the same build on the game thread gives.
// The texture loader is not among them (it hands the texture to the renderer), nor any type not audited yet.
constexpr std::string_view kWorkerTypes[] = {"reqspinata", "taggroup"};

// What the builds ahead may hold at once before a hint is passed over: built assets the game has not opened yet are
// never freed until it does, so a hint for an aid the game then never opens must not grow without bound.
constexpr uint64_t kAheadBytesLimit = 64 * kMiB;
constexpr size_t kAheadCountLimit = 4096;

// An aid a worker builds before the game opens it (a background open, or a hint): queued, being built, built, or failed
// (the game thread's own open of it then builds it again and reports why, as before).
struct Ahead {
  enum class State : uint8_t { kQueued, kBuilding, kBuilt, kFailed };
  Asset_s* asset = nullptr;
  State state = State::kQueued;
};

struct Service {
  ServiceOptions options;
  Index index;
  std::recursive_mutex mutex;  // recursive: a loader may open the assets its asset names
  std::unordered_map<uint64_t, Asset_s*> open;
  std::unordered_set<const Loader*> notReusable;  // reusable types the check (--asset-verify) found changed in this run
  bool packagesNoted = false;
  bool shelfOpened = false;
  bool readAheadBegun = false;
  // The builds ahead (asset_workers.h), by aid, and the bytes of those built and not opened yet.
  std::unordered_map<uint64_t, Ahead> ahead;
  std::condition_variable_any aheadChanged;
  uint64_t aheadBytes = 0;
};

Service& State() {
  static Service service;
  return service;
}

// Ends the program at once with code, the log written out first. Called from whichever thread asked for the asset; the
// other threads are not waited for (the game cannot go on), and no static destructors run behind their backs.
[[noreturn]] void Stop(int code) {
  platform::LogInfo("assets: stopping with exit code {}", code);
  platform::LogCloseFile();
  std::fflush(stdout);
  std::fflush(stderr);
  QuickExit(code);
}

// Why an asset cannot be loaded, in the words of the line the install loop reads.
std::string_view MissingReason(bool hasConverter, bool hasLoader) {
  if (!hasConverter && !hasLoader) {
    return "no converter/loader for this type yet";
  }
  if (!hasConverter) {
    return "no converter for this type yet";
  }
  if (!hasLoader) {
    return "no loader for this type yet";
  }
  return "not installed: run the installer";
}

// The one line the install loop reads, then the stop (or, reporting, the game's own failure path).
void ReportMissing(std::string_view name, std::string_view id, std::string_view type, std::string_view reason) {
  Service& service = State();
  platform::LogError("asset not installed: {} {} type {} ({}; {} assets of this type)", name, id, type, reason, service.index.CountOfType(type));
  if (service.options.missing == MissingAssets::kStop) {
    Stop(kExitAssetNotInstalled);
  }
}

void ReportLoadFailed(std::string_view name, std::string_view id, std::string_view type, std::string_view problem) {
  platform::LogError("asset failed to load: {} {} type {}: {}", name, id, type, problem);
  if (State().options.missing == MissingAssets::kStop) {
    Stop(kExitAssetLoadFailed);
  }
}

// The loader of a row and its installed file, or null after reporting why there is none (only noting it on a worker,
// whose build the game did not ask for yet).
const Loader* LoaderFor(const IndexRow& row, const std::filesystem::path& file, bool report) {
  const Service& service = State();
  const Loader* loader = FindLoader(row.type);
  const bool hasConverter = !service.index.ConverterOf(row.type).empty() || !row.file.empty();
  const bool hasLoader = loader != nullptr && loader->load != nullptr;
  if (hasConverter && hasLoader && !row.file.empty() && ContentExists(file)) {
    return loader;
  }
  if (report) {
    ReportMissing(row.name, AidText(row.aid), row.type, MissingReason(hasConverter, hasLoader));
  }
  return nullptr;
}

// How a built asset's blocks are listed (Loaded::blocks): its loader's way, or its one block when it gave none and frees
// it as one block; null when they are not known.
BlockList BlocksOf(const Loaded& loaded) {
  if (loaded.blocks != nullptr) {
    return loaded.blocks;
  }
  return loaded.release == nullptr ? OneBlock : nullptr;
}

// The blocks an entry's built asset is made of now.
std::vector<std::span<const uint8_t>> Blocks(const Asset_s& asset) {
  std::vector<std::span<const uint8_t>> blocks;
  if (const BlockList list = BlocksOf(asset.loaded); list != nullptr && asset.loaded.data != nullptr) {
    list(asset.loaded.data, blocks);
  }
  return blocks;
}

// Whether the cache may keep an entry's built asset after its last Close: opened by its aid, of a type made reusable
// after its audit (loader.h) that the check (--asset-verify) has not found changed in this run, and built of blocks the
// check can read.
bool Reusable(const Asset_s& asset) {
  const Service& service = State();
  return asset.aid != 0 && asset.loader != nullptr && asset.loader->reusable && !service.notReusable.contains(asset.loader) && BlocksOf(asset.loaded) != nullptr;
}

// Frees an entry and what its loader built; also the cache's way to let go of a Resident one.
void FreeEntry(void* entry) {
  Asset_s* asset = static_cast<Asset_s*>(entry);
  ReleaseLoaded(asset->loaded);
  delete asset;
}

// With the check on (--asset-verify): a copy of each block of an entry the cache may later keep, as it was built. On
// the game thread, before the game sees the entry.
void KeepAsBuilt(Asset_s& asset) {
  if (State().options.verify && Reusable(asset)) {
    for (const std::span<const uint8_t> block : Blocks(asset)) {
      asset.asBuilt.emplace_back(block.begin(), block.end());
    }
  }
}

// Builds an entry's asset by its row's loader, timed for the figures. False after reporting why not; a worker's build
// (`report` false) only fails, and the game thread's own open of the aid reports it.
bool Build(Asset_s& asset, bool report) {
  Service& service = State();
  const IndexRow& row = service.index.Row(asset.row);
  const std::filesystem::path file = InstalledFile(service.options.content, row);
  asset.loader = LoaderFor(row, file, report);
  if (asset.loader == nullptr) {
    return false;
  }
  DETIP_ZONE("asset build");
  DETIP_ZONE_TEXT(row.name);
  BuildTimer timer(row.type);
  std::string problem;
  if (!asset.loader->load(LoadRequest{row, file, service.index}, asset.loaded, &problem)) {
    ReleaseLoaded(asset.loaded);
    if (report) {
      ReportLoadFailed(row.name, AidText(row.aid), row.type, problem.empty() ? std::string_view("its loader gave no reason") : std::string_view(problem));
    }
    return false;
  }
  timer.Built(asset.loaded.dataSize, asset.loaded.gpuSize);
  return true;
}

// With the check on (--asset-verify): whether an entry's built asset is still as it was built, now that the game let it
// go (its type's release ran before the Close, as meReleaseAsset runs it, and the type's reset after). A change means
// the game wrote into it and did not undo it, so the type cannot be reused: it is marked so for the rest of the run,
// its Resident entries are let go, and one warning names it and the first byte that differs.
bool StillAsBuilt(const Asset_s& asset) {
  Service& service = State();
  if (!service.options.verify) {
    return true;
  }
  const std::vector<std::span<const uint8_t>> now = Blocks(asset);
  size_t block = 0;
  size_t byte = 0;
  bool same = now.size() == asset.asBuilt.size();
  for (; same && block < now.size(); ++block) {
    const std::vector<uint8_t>& built = asset.asBuilt[block];
    if (now[block].size() != built.size()) {
      same = false;
      break;
    }
    const auto [differs, ignored] = std::ranges::mismatch(now[block], built);
    if (differs != now[block].end()) {
      byte = static_cast<size_t>(differs - now[block].begin());
      same = false;
      break;
    }
  }
  if (same) {
    return true;
  }
  const IndexRow& row = service.index.Row(asset.row);
  const bool inBlock = block < now.size() && block < asset.asBuilt.size() && byte < now[block].size() && byte < asset.asBuilt[block].size();
  platform::LogWarn("assets: verify: {} ({} type {}) came back changed in block {} of {} at byte {} (0x{:x}){}; the type is not reused for the rest of the run", row.name, AidText(row.aid), row.type, block, now.size(), byte, byte, inBlock ? std::format(", built 0x{:02x}, now 0x{:02x}", asset.asBuilt[block][byte], now[block][byte]) : std::string(", its blocks changed in number or size"));
  const Loader* const loader = asset.loader;
  service.notReusable.insert(loader);
  TheCache().DropBuilt([loader](const void* entry) { return static_cast<const Asset_s*>(entry)->loader == loader; }, EvictReason::kVerify);
  return false;
}

// Queues a worker's build of an aid ahead of the game's open, in a class, or moves its queued build up to it. False when
// no worker builds it: none running, the aid open or kept by the cache already, not in the index, of a type the workers
// do not build, or (`limited`, for a hint) the builds ahead at their limit. With the service's lock held.
bool QueueAhead(uint64_t aid, WorkClass workClass, bool limited) {
  Service& service = State();
  if (WorkersCount() == 0 || service.open.contains(aid) || TheCache().HasBuilt(aid)) {
    return false;
  }
  if (const auto found = service.ahead.find(aid); found != service.ahead.end()) {
    if (found->second.state == Ahead::State::kQueued) {
      WorkersPush(aid, workClass);
    }
    return true;
  }
  if (limited && (service.aheadBytes >= kAheadBytesLimit || service.ahead.size() >= kAheadCountLimit)) {
    return false;
  }
  const int32_t position = service.index.FindAid(aid);
  if (position < 0 || std::ranges::find(kWorkerTypes, std::string_view(service.index.Row(static_cast<uint32_t>(position)).type)) == std::end(kWorkerTypes)) {
    return false;
  }
  service.ahead.emplace(aid, Ahead{new Asset_s{.aid = aid, .row = static_cast<uint32_t>(position)}});
  WorkersPush(aid, workClass);
  return true;
}

// A worker's build of a queued aid (asset_workers.h). Nothing of it reaches the game until the game thread opens the aid.
void BuildAheadOnWorker(uint64_t aid) {
  Service& service = State();
  Asset_s* asset = nullptr;
  {
    std::lock_guard lock(service.mutex);
    const auto found = service.ahead.find(aid);
    if (found == service.ahead.end() || found->second.state != Ahead::State::kQueued) {
      return;
    }
    found->second.state = Ahead::State::kBuilding;
    asset = found->second.asset;
  }
  const bool built = Build(*asset, false);
  StatsNoteWorkerBuilt();
  {
    std::lock_guard lock(service.mutex);
    service.ahead.at(aid).state = built ? Ahead::State::kBuilt : Ahead::State::kFailed;
    if (built) {
      service.aheadBytes += asset->loaded.dataSize;
    }
  }
  service.aheadChanged.notify_all();
}

// The build ahead of an aid, taken for the game thread's open: its built entry, or null when there is none, it failed
// (the game thread's own build then reports why) or it was still queued (taken off the queue and built by the game
// thread itself, with no handoff). A build a worker is running is waited for: the wait at the first poll (D3).
Asset_s* TakeAhead(uint64_t aid, std::unique_lock<std::recursive_mutex>& lock) {
  Service& service = State();
  auto found = service.ahead.find(aid);
  if (found == service.ahead.end()) {
    return nullptr;
  }
  if (found->second.state == Ahead::State::kQueued && WorkersTake(aid)) {
    delete found->second.asset;
    service.ahead.erase(found);
    return nullptr;
  }
  if (found->second.state == Ahead::State::kQueued || found->second.state == Ahead::State::kBuilding) {
    DETIP_ZONE("wait for asset worker");
    const platform::Ticks start = platform::Now();
    service.aheadChanged.wait(lock, [&] {
      const Ahead::State state = service.ahead.at(aid).state;
      return state == Ahead::State::kBuilt || state == Ahead::State::kFailed;
    });
    StatsNoteWait(platform::Now() - start);
    found = service.ahead.find(aid);
  }
  const Ahead ahead = found->second;
  service.ahead.erase(found);
  if (ahead.state == Ahead::State::kFailed) {
    delete ahead.asset;
    return nullptr;
  }
  service.aheadBytes -= ahead.asset->loaded.dataSize;
  return ahead.asset;
}

// Whether files are read before the game wants them: with an install, and a cache that keeps them.
bool ReadsAhead(const Service& service) {
  return service.options.readAhead && service.index.Loaded() && TheCache().KeepsBuilt();
}

// Opens the shelf with the first asset the game opens. Not before: the window, the device and the shaders are made until then,
// and the disk is theirs.
void OpenShelfOnce(Service& service) {
  if (!service.shelfOpened && ReadsAhead(service)) {
    service.shelfOpened = true;
    ShelfOpen(service.options.content, std::min(kShelfMost, service.options.budget / kReadAheadShare));
  }
}

// Opens an aid: the open entry with one reference more, else the one the cache kept, else a worker's build of it, else
// its loader's work. Null with *error on failure.
Asset_s* OpenAsset(uint64_t aid, int32_t* error) {
  Service& service = State();
  std::unique_lock lock(service.mutex);
  *error = 0;
  if (const auto found = service.open.find(aid); found != service.open.end()) {
    Asset_s* asset = found->second;
    const IndexRow& row = service.index.Row(asset->row);
    if (asset->state == Asset_s::State::kBuilding) {
      *error = kErrorFileNotFound;
      ReportLoadFailed(row.name, AidText(aid), row.type, "its loader opened the asset it is building");
      return nullptr;
    }
    ++asset->references;
    StatsNoteOpen(aid, row.type, OpenSource::kShared);
    return asset;
  }
  OpenShelfOnce(service);
  if (Asset_s* kept = static_cast<Asset_s*>(TheCache().TakeBuilt(aid)); kept != nullptr) {
    kept->state = Asset_s::State::kOpen;
    kept->references = 1;
    service.open.emplace(aid, kept);
    StatsNoteOpen(aid, service.index.Row(kept->row).type, OpenSource::kResident);
    return kept;
  }
  if (Asset_s* built = TakeAhead(aid, lock); built != nullptr) {
    KeepAsBuilt(*built);
    built->state = Asset_s::State::kOpen;
    built->references = 1;
    service.open.emplace(aid, built);
    StatsNoteOpen(aid, service.index.Row(built->row).type, OpenSource::kBuilt);
    return built;
  }
  *error = kErrorFileNotFound;
  const int32_t position = service.index.FindAid(aid);
  if (position < 0) {
    const std::string_view type = service.index.TypeOfNumber(AidTypeNumber(aid));
    ReportMissing("(not in the index)", AidText(aid), type.empty() ? std::string_view("unknown") : type, "the install does not list this aid: an install of another build, or a wrong aid");
    return nullptr;
  }
  Asset_s* asset = new Asset_s{.aid = aid, .row = static_cast<uint32_t>(position)};
  service.open.emplace(aid, asset);
  if (!Build(*asset, true)) {
    service.open.erase(aid);
    delete asset;
    return nullptr;
  }
  KeepAsBuilt(*asset);
  asset->state = Asset_s::State::kOpen;
  asset->references = 1;
  StatsNoteOpen(aid, service.index.Row(asset->row).type, OpenSource::kBuilt);
  ReadAheadOfModel(service.index.Row(asset->row).name);
  *error = 0;
  return asset;
}

// A language's texts from the path the game names them by ("GAME:\beta\bundles\<language>.bnl" on the guest), installed
// as content/texts/<language>.csv. Null with *error on failure.
Bundle_s* OpenTexts(const char* bundlesPath, int32_t* error) {
  Service& service = State();
  *error = kErrorFileNotFound;
  std::string_view path = bundlesPath != nullptr ? bundlesPath : "";
  if (const size_t slash = path.find_last_of("\\/"); slash != std::string_view::npos) {
    path.remove_prefix(slash + 1);
  }
  const std::string bundle(path);
  if (const size_t dot = path.rfind('.'); dot != std::string_view::npos) {
    path = path.substr(0, dot);
  }
  const std::string language(path);
  const std::filesystem::path file = service.options.content / kTextsFolder / (language + ".csv");
  const Loader* loader = FindLoader(kTextsType);
  const bool hasConverter = !service.index.ConverterOf(kTextsType).empty();
  const bool hasLoader = loader != nullptr && loader->loadTexts != nullptr;
  if (!hasConverter || !hasLoader || !platform::Exists(file)) {
    ReportMissing("texts", bundle, kTextsType, MissingReason(hasConverter, hasLoader));
    return nullptr;
  }
  Bundle_s* texts = new Bundle_s;
  std::string problem;
  BuildTimer timer(kTextsType);
  if (!loader->loadTexts(TextsRequest{language, file, MadeTexts()}, texts->assets, &problem)) {
    BundleClose(texts);
    ReportLoadFailed("texts", bundle, kTextsType, problem.empty() ? std::string_view("its loader gave no reason") : std::string_view(problem));
    return nullptr;
  }
  uint64_t bytes = 0;
  for (const LoadedText& asset : texts->assets) {
    bytes += asset.loaded.dataSize;
  }
  timer.Built(bytes, 0);
  StatsNoteOpen(0, kTextsType, OpenSource::kBuilt);
  *error = 0;
  return texts;
}

Request_s* MakeRequest(Asset_s* asset, Bundle_s* bundle, int32_t error, uint64_t aid = 0) {
  return new Request_s{asset, bundle, error, aid};
}

const LoadedText* BundleAsset(const Bundle_s* bundle, uint32_t index) {
  if (bundle == nullptr || index == 0 || index > bundle->assets.size()) {
    return nullptr;
  }
  return &bundle->assets[index - 1];
}

// The cache's policy for a Streamed Assets value, with the service's budget.
CachePolicy PolicyFor(bool streamed) {
  return CachePolicy{.streamed = streamed, .budget = State().options.budget};
}

}  // namespace

// The service.

bool ServiceInit(const ServiceOptions& options) {
  Service& service = State();
  service.options = options;
  StatsSetDetailed(options.stats);
  std::string why;
  if (!service.index.Load(options.content, &why)) {
    platform::LogError("assets: no index in {}: {} (not installed: run the installer)", options.content.string(), why);
    if (options.missing == MissingAssets::kStop) {
      Stop(kExitAssetNotInstalled);
    }
    return false;
  }
  uint32_t installed = 0;
  for (uint32_t i = 0; i < service.index.Count(); ++i) {
    installed += service.index.Row(i).file.empty() ? 0 : 1;
  }
  platform::LogInfo("assets: {} assets in the index, {} installed, {} loaders registered", service.index.Count(), installed, Loaders().size());
  // The cache after the index, so the index's own file is not kept.
  const uint64_t systemBytes = uint64_t(platform::HardwareProfile().memoryMiB) * kMiB;
  if (service.options.budget == 0) {
    service.options.budget = CacheDefaultBudget(systemBytes);
  }
  TheCache().SetPolicy(PolicyFor(options.streamed));
  const uint32_t workers = options.workers == ServiceOptions::kDefaultWorkers ? WorkersDefaultCount() : options.workers;
  WorkersStart(workers, BuildAheadOnWorker);
  platform::LogInfo("assets: {} asset workers ({} of {} types built on them)", workers, std::size(kWorkerTypes), Loaders().size());
  uint32_t reusable = 0;
  for (const Loader* loader : Loaders()) {
    reusable += loader->reusable ? 1 : 0;
  }
  platform::LogInfo("assets: Streamed Assets {}: the cache keeps {} up to {} MiB ({} MiB of system memory); {} types reusable{}", options.streamed ? "on" : "off", options.streamed ? "the files read last" : "installed files and built assets", (options.streamed ? std::min(kStreamedContentWindow, service.options.budget) : service.options.budget) / kMiB, systemBytes / kMiB, reusable, options.verify ? ", each checked when it goes Resident (--asset-verify)" : "");
  return true;
}

void ServiceShutdown() {
  Service& service = State();
  ReadAheadStop();
  WorkersStop();
  ShelfClose();
  {
    std::lock_guard lock(service.mutex);
    if (!service.ahead.empty()) {
      platform::LogInfo("assets: {} builds ahead never opened by the game ({:.1f} MB built)", service.ahead.size(), static_cast<double>(service.aheadBytes) / static_cast<double>(kMiB));
    }
    for (auto& [aid, ahead] : service.ahead) {
      FreeEntry(ahead.asset);
    }
    service.ahead.clear();
    for (auto& [aid, asset] : service.open) {
      FreeEntry(asset);
    }
    service.open.clear();
  }
  TheCache().Clear(EvictReason::kShutdown);
  StatsLog("at exit");
}

void ServiceSetStreamed(bool streamed) {
  Service& service = State();
  std::lock_guard lock(service.mutex);
  if (service.options.streamed == streamed) {
    return;
  }
  service.options.streamed = streamed;
  TheCache().SetPolicy(PolicyFor(streamed));
  platform::LogInfo("assets: Streamed Assets turned {}", streamed ? "on: built assets are freed at their last close" : "off: built assets and installed files stay in memory");
}

void ServiceFrame(bool loading, std::string_view scene) {
  StatsFrame(loading, scene);
  Service& service = State();
  // With the first scene up: the boot reads its own files, and the mods' assets are in the index by now.
  if (!loading && !service.readAheadBegun && ReadsAhead(service)) {
    service.readAheadBegun = true;
    ReadAheadStart(service.index, service.options.content, service.options.budget / kReadAheadShare);
  }
}

// What the made assets add to (asset_made_store.h).

Index& ServiceIndex() {
  return State().index;
}

const std::filesystem::path& ServiceContent() {
  return State().options.content;
}

// The index.

int32_t IndexIsLoaded() {
  return State().index.Loaded() ? 1 : 0;
}

uint32_t IndexGetCount() {
  return State().index.Count();
}

uint32_t IndexGetInstalledCount() {
  return State().index.InstalledCount();
}

const char* IndexGetName(uint32_t index) {
  return State().index.Row(index).name.c_str();
}

uint64_t IndexGetAid(uint32_t index) {
  return State().index.Row(index).aid;
}

uint32_t IndexGetTimeStamp(uint32_t index) {
  return State().index.Row(index).timestamp;
}

int32_t IndexHasFile(uint32_t index) {
  return State().index.Row(index).file.empty() ? 0 : 1;
}

const char* IndexGetFile(uint32_t index) {
  return State().index.Row(index).file.c_str();
}

int32_t IndexFindAid(uint64_t aid) {
  return State().index.FindAid(aid);
}

// One asset.

Asset_s* Open(uint64_t aid, int32_t* error) {
  int32_t ignored = 0;
  return OpenAsset(aid, error != nullptr ? error : &ignored);
}

Asset_s* OpenNamed(std::string_view name) {
  Service& service = State();
  std::lock_guard lock(service.mutex);
  const int32_t position = service.index.FindName(name);
  if (position < 0) {
    platform::LogWarn("assets: the install has no {}", name);
    return nullptr;
  }
  Asset_s* asset = new Asset_s{.row = static_cast<uint32_t>(position)};
  if (!Build(*asset, true)) {
    delete asset;
    return nullptr;
  }
  KeepAsBuilt(*asset);
  asset->state = Asset_s::State::kOpen;
  asset->references = 1;
  StatsNoteOpen(0, service.index.Row(asset->row).type, OpenSource::kBuilt);
  return asset;
}

// A background open: a worker builds the asset when it can, and the open is made when the request is finished (the
// first poll, D3); else the open runs to its end here, as before the workers.
Request_s* OpenBegin(uint64_t aid) {
  StatsNoteBegun();
  {
    Service& service = State();
    std::lock_guard lock(service.mutex);
    if (QueueAhead(aid, WorkClass::kStarted, false)) {
      return MakeRequest(nullptr, nullptr, 0, aid);
    }
  }
  int32_t error = 0;
  Asset_s* asset = OpenAsset(aid, &error);
  return MakeRequest(asset, nullptr, error);
}

void OpenAhead(uint64_t aid) {
  Service& service = State();
  std::lock_guard lock(service.mutex);
  QueueAhead(aid, WorkClass::kAhead, true);
}

void Close(Asset_s* asset) {
  if (asset == nullptr) {
    return;
  }
  Service& service = State();
  std::lock_guard lock(service.mutex);
  if (--asset->references != 0) {
    return;
  }
  if (const auto found = service.open.find(asset->aid); found != service.open.end() && found->second == asset) {
    service.open.erase(found);  // one opened by name is not among them
  }
  StatsNoteLastClose(asset->aid);
  const bool keep = Reusable(*asset) && TheCache().KeepsBuilt();
  if (keep && asset->loader->reset != nullptr) {
    asset->loader->reset(asset->loaded.data);
  }
  if (keep && StillAsBuilt(*asset)) {
    asset->state = Asset_s::State::kResident;
    TheCache().KeepBuilt(asset->aid, asset, asset->loaded.dataSize, FreeEntry);
    return;
  }
  FreeEntry(asset);
}

Kind_e AssetGetKind(const Asset_s* asset) {
  return asset != nullptr ? asset->loaded.kind : kKindNone;
}

void* AssetGetData(const Asset_s* asset) {
  return asset != nullptr ? asset->loaded.data : nullptr;
}

uint32_t AssetGetDataSize(const Asset_s* asset) {
  return asset != nullptr ? asset->loaded.dataSize : 0;
}

uint32_t AssetGetGpuSize(const Asset_s* asset) {
  return asset != nullptr ? asset->loaded.gpuSize : 0;
}

// Requests.

int32_t RequestIsDone(const Request_s* request) {
  return 1;
}

Asset_s* RequestFinishAsset(Request_s* request, int32_t* error) {
  if (request == nullptr) {
    *error = kErrorFileNotFound;
    return nullptr;
  }
  Asset_s* asset = request->asset;
  *error = request->error;
  if (request->aid != 0) {
    asset = OpenAsset(request->aid, error);
  }
  delete request;
  return asset;
}

Bundle_s* RequestFinishBundle(Request_s* request, int32_t* error) {
  if (request == nullptr) {
    *error = kErrorFileNotFound;
    return nullptr;
  }
  Bundle_s* bundle = request->bundle;
  *error = request->error;
  delete request;
  return bundle;
}

// Bundles and texts.

Request_s* BundleOpenBegin(int32_t bundleId) {
  // Package bundles come with packages.json (PackagesGetTable), which no install holds yet, so the game never asks.
  ReportMissing("bundle", std::to_string(bundleId), "package", "no converter/loader for packages yet");
  return MakeRequest(nullptr, nullptr, kErrorFileNotFound);
}

Request_s* TextsOpenBegin(const char* bundlesPath) {
  int32_t error = 0;
  Bundle_s* texts = OpenTexts(bundlesPath, &error);
  return MakeRequest(nullptr, texts, error);
}

Bundle_s* TextsOpen(const char* bundlesPath, int32_t* error) {
  int32_t ignored = 0;
  return OpenTexts(bundlesPath, error != nullptr ? error : &ignored);
}

uint32_t BundleGetNumAssets(const Bundle_s* bundle) {
  return bundle != nullptr ? static_cast<uint32_t>(bundle->assets.size()) : 0;
}

const char* BundleGetAssetName(const Bundle_s* bundle, uint32_t index) {
  const LoadedText* asset = BundleAsset(bundle, index);
  return asset != nullptr ? asset->name.c_str() : "";
}

void* BundleGetAssetData(const Bundle_s* bundle, uint32_t index) {
  const LoadedText* asset = BundleAsset(bundle, index);
  return asset != nullptr ? asset->loaded.data : nullptr;
}

uint32_t BundleGetAssetDataSize(const Bundle_s* bundle, uint32_t index) {
  const LoadedText* asset = BundleAsset(bundle, index);
  return asset != nullptr ? asset->loaded.dataSize : 0;
}

uint32_t BundleGetAssetGpuSize(const Bundle_s* bundle, uint32_t index) {
  const LoadedText* asset = BundleAsset(bundle, index);
  return asset != nullptr ? asset->loaded.gpuSize : 0;
}

void BundleClose(Bundle_s* bundle) {
  if (bundle == nullptr) {
    return;
  }
  for (LoadedText& asset : bundle->assets) {
    ReleaseLoaded(asset.loaded);
  }
  delete bundle;
}

// Packages. No converter writes packages.json yet (docs/native_install.md 2.9), so the game runs as it does with no
// look up table: the package database stays empty and every asset comes through the index.

const PackageTable_s* PackagesGetTable() {
  Service& service = State();
  if (!service.packagesNoted) {
    service.packagesNoted = true;
    platform::LogInfo("assets: packages are not installed yet (no packages.json reader); the package database stays empty and every asset loads through the index");
  }
  return nullptr;
}

const PackageHeader_s* PackageGetHeader(int32_t packageId) {
  return nullptr;
}

}  // namespace detip::native::assets
