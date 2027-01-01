// The asset service's measurements (asset_stats.h).

#include "assets/asset_stats.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "platform/platform_log.h"
#include "platform/platform_memory.h"
#include "platform/platform_time.h"

namespace detip::native::assets {

namespace {

// The program's start, as near as a static can take it: the boot's span runs from here.
const platform::Ticks kProgramStart = platform::Now();

// How long after its last close an aid was opened again: under 1 s, 10 s, a minute, ten minutes, and later.
constexpr std::array<double, 4> kReopenBounds = {1.0, 10.0, 60.0, 600.0};
constexpr size_t kReopenBuckets = kReopenBounds.size() + 1;

constexpr double kStatsLogSeconds = 60.0;
constexpr std::string_view kNoType = "(no type)";

struct TypeStats {
  uint64_t opens = 0;
  uint64_t shared = 0;
  uint64_t resident = 0;
  uint64_t built = 0;
  uint64_t reads = 0;
  uint64_t diskReads = 0;
  uint64_t readBytes = 0;
  uint64_t diskBytes = 0;
  uint64_t readNanoseconds = 0;
  uint64_t buildNanoseconds = 0;  // inside the loader, less nested builds and reads
  uint64_t builtCpu = 0;
  uint64_t builtGpu = 0;
  uint64_t fileBytes = 0;  // the bytes the successful builds read
  uint64_t inits = 0;
  uint64_t initNanoseconds = 0;
  uint64_t reopened = 0;
  std::array<uint64_t, kReopenBuckets> reopenAfter = {};
};

// What a load span reports: the totals at its start, taken again at its end.
struct Totals {
  uint64_t opens = 0;
  uint64_t resident = 0;
  uint64_t built = 0;
  uint64_t reads = 0;
  uint64_t diskReads = 0;
  uint64_t diskBytes = 0;
  uint64_t nanoseconds = 0;  // reading, building and initialising
  uint64_t begun = 0;            // opens begun in the background (OpenBegin)
  uint64_t workerBuilt = 0;      // builds a worker ran (asset_workers.h)
  uint64_t waits = 0;            // times the game thread waited for a worker's build
  uint64_t waitNanoseconds = 0;
};

struct Stats {
  std::mutex mutex;
  bool detailed = false;
  std::map<std::string, TypeStats, std::less<>> types;
  std::unordered_map<uint32_t, std::string> typeOfNumber;  // an aid's type number (its top 7 bits) to its type
  std::unordered_map<uint64_t, platform::Ticks> lastClose;
  std::array<uint64_t, static_cast<size_t>(EvictReason::kCount)> evictions = {};
  std::array<uint64_t, static_cast<size_t>(EvictReason::kCount)> evictedBytes = {};
  uint64_t residentPeak = 0;
  Totals workers;  // only begun, workerBuilt, waits and waitNanoseconds
  // Frames and load spans.
  bool booted = false;
  bool loading = false;
  std::string spanScene;
  platform::Ticks frameEnd = 0;
  platform::Ticks spanStart = 0;
  Totals spanTotals;
  Totals frameTotals;  // at the last frame's end, for a long frame
  platform::Ticks lastLog = 0;
};

Stats& State() {
  static Stats stats;
  return stats;
}

thread_local BuildTimer* innermostBuild = nullptr;

TypeStats& TypeOf(Stats& stats, std::string_view type) {
  const auto found = stats.types.find(type);
  if (found != stats.types.end()) {
    return found->second;
  }
  return stats.types.emplace(std::string(type), TypeStats{}).first->second;
}

uint32_t AidTypeNumber(uint64_t aid) {
  return static_cast<uint32_t>(aid >> 57);
}

double Milliseconds(uint64_t nanoseconds) {
  return static_cast<double>(nanoseconds) / 1e6;
}

double Megabytes(uint64_t bytes) {
  return static_cast<double>(bytes) / (1024.0 * 1024.0);
}

Totals SumTotals(const Stats& stats) {
  Totals totals;
  for (const auto& [name, type] : stats.types) {
    totals.opens += type.opens;
    totals.resident += type.resident;
    totals.built += type.built;
    totals.reads += type.reads;
    totals.diskReads += type.diskReads;
    totals.diskBytes += type.diskBytes;
    totals.nanoseconds += type.readNanoseconds + type.buildNanoseconds + type.initNanoseconds;
  }
  totals.begun = stats.workers.begun;
  totals.workerBuilt = stats.workers.workerBuilt;
  totals.waits = stats.workers.waits;
  totals.waitNanoseconds = stats.workers.waitNanoseconds;
  return totals;
}

void LogSpan(const Stats& stats, std::string_view what, std::string_view name, platform::Ticks start, platform::Ticks end, const Totals& before) {
  const Totals after = SumTotals(stats);
  platform::LogInfo("assets: {} {} {:.0f} ms ({} opens, {} built, {} level 2, {} reads of which {} from disk ({:.1f} MB); {:.0f} ms reading, building and initialising; {} begun in the background, {} built on workers, {} waits for a worker {:.1f} ms)", what, name, Milliseconds(end - start), after.opens - before.opens, after.built - before.built, after.resident - before.resident, after.reads - before.reads, after.diskReads - before.diskReads, Megabytes(after.diskBytes - before.diskBytes), Milliseconds(after.nanoseconds - before.nanoseconds), after.begun - before.begun, after.workerBuilt - before.workerBuilt, after.waits - before.waits, Milliseconds(after.waitNanoseconds - before.waitNanoseconds));
}

void LogLocked(Stats& stats, std::string_view when) {
  const Totals totals = SumTotals(stats);
  uint64_t reopened = 0;
  uint64_t readBytes = 0;
  uint64_t readNanoseconds = 0;
  uint64_t buildNanoseconds = 0;
  uint64_t initNanoseconds = 0;
  for (const auto& [name, type] : stats.types) {
    reopened += type.reopened;
    readBytes += type.readBytes;
    readNanoseconds += type.readNanoseconds;
    buildNanoseconds += type.buildNanoseconds;
    initNanoseconds += type.initNanoseconds;
  }
  const platform::ProcessMemory memory = platform::ProcessMemoryUse();
  const auto evicted = [&](EvictReason reason) { return stats.evictions[static_cast<size_t>(reason)]; };
  platform::LogInfo("assets: {}: {} opens ({} built, {} level 2 hits, {} opened again after their last close), {} reads ({} level 1 hits, {} from disk, {:.1f} MB of {:.1f} MB from disk), {:.0f} ms reading, {:.0f} ms building, {:.0f} ms in type init; evictions {} budget, {} policy, {} verify; peak resident {:.1f} MB; process memory {:.1f} MB, peak {:.1f} MB", when, totals.opens, totals.built, totals.resident, reopened, totals.reads, totals.reads - totals.diskReads, totals.diskReads, Megabytes(totals.diskBytes), Megabytes(readBytes), Milliseconds(readNanoseconds), Milliseconds(buildNanoseconds), Milliseconds(initNanoseconds), evicted(EvictReason::kBudget), evicted(EvictReason::kPolicy), evicted(EvictReason::kVerify), Megabytes(stats.residentPeak), Megabytes(memory.current), Megabytes(memory.peak));
  platform::LogInfo("assets: {}: {} opens begun in the background, {} built on workers, the game thread waited for a worker {} times ({:.1f} ms)", when, totals.begun, totals.workerBuilt, totals.waits, Milliseconds(totals.waitNanoseconds));
  if (!stats.detailed) {
    return;
  }
  // Every type, the costliest first.
  std::vector<std::pair<std::string_view, const TypeStats*>> order;
  for (const auto& [name, type] : stats.types) {
    order.emplace_back(name, &type);
  }
  std::ranges::sort(order, std::greater<>(), [](const auto& entry) { return entry.second->readNanoseconds + entry.second->buildNanoseconds + entry.second->initNanoseconds; });
  for (const auto& [name, type] : order) {
    const auto& r = type->reopenAfter;
    platform::LogInfo("assets: type {}: {} opens ({} shared, {} level 2, {} built), {} reads ({} from disk, {:.2f} MB), {:.1f} ms reading, {:.1f} ms building, {} inits {:.1f} ms; built {:.2f} MB CPU and {:.2f} MB GPU from {:.2f} MB of files; opened again {} times (under 1 s {}, 10 s {}, 1 min {}, 10 min {}, later {})", name, type->opens, type->shared, type->resident, type->built, type->reads, type->diskReads, Megabytes(type->readBytes), Milliseconds(type->readNanoseconds), Milliseconds(type->buildNanoseconds), type->inits, Milliseconds(type->initNanoseconds), Megabytes(type->builtCpu), Megabytes(type->builtGpu), Megabytes(type->fileBytes), type->reopened, r[0], r[1], r[2], r[3], r[4]);
  }
}

}  // namespace

void StatsSetDetailed(bool detailed) {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  stats.detailed = detailed;
}

void StatsNoteOpen(uint64_t aid, std::string_view type, OpenSource source) {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  TypeStats& counted = TypeOf(stats, type);
  ++counted.opens;
  switch (source) {
    case OpenSource::kShared:
      ++counted.shared;
      return;
    case OpenSource::kResident:
      ++counted.resident;
      break;
    case OpenSource::kBuilt:
      ++counted.built;
      break;
  }
  if (aid == 0) {
    return;
  }
  stats.typeOfNumber.try_emplace(AidTypeNumber(aid), type);
  const auto closed = stats.lastClose.find(aid);
  if (closed == stats.lastClose.end()) {
    return;
  }
  const double seconds = platform::TicksToSeconds(platform::Now() - closed->second);
  const size_t bucket = static_cast<size_t>(std::ranges::upper_bound(kReopenBounds, seconds) - kReopenBounds.begin());
  ++counted.reopened;
  ++counted.reopenAfter[bucket];
  stats.lastClose.erase(closed);
}

void StatsNoteLastClose(uint64_t aid) {
  if (aid == 0) {
    return;
  }
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  stats.lastClose[aid] = platform::Now();
}

void StatsNoteRead(uint64_t bytes, uint64_t nanoseconds, bool fromDisk) {
  BuildTimer* build = innermostBuild;
  if (build != nullptr) {
    build->Read(bytes, nanoseconds);
  }
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  TypeStats& counted = TypeOf(stats, build != nullptr ? build->Type() : kNoType);
  ++counted.reads;
  counted.readBytes += bytes;
  counted.readNanoseconds += nanoseconds;
  if (fromDisk) {
    ++counted.diskReads;
    counted.diskBytes += bytes;
  }
}

void StatsNoteEvict(EvictReason reason, uint64_t bytes) {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  ++stats.evictions[static_cast<size_t>(reason)];
  stats.evictedBytes[static_cast<size_t>(reason)] += bytes;
}

void StatsNoteBegun() {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  ++stats.workers.begun;
}

void StatsNoteWorkerBuilt() {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  ++stats.workers.workerBuilt;
}

void StatsNoteWait(uint64_t nanoseconds) {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  ++stats.workers.waits;
  stats.workers.waitNanoseconds += nanoseconds;
}

void StatsNoteResident(uint64_t bytes) {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  stats.residentPeak = std::max(stats.residentPeak, bytes);
}

BuildTimer::BuildTimer(std::string_view type) : type_(type), start_(platform::Now()), outer_(innermostBuild) {
  innermostBuild = this;
}

BuildTimer::~BuildTimer() {
  const uint64_t elapsed = platform::Now() - start_;
  innermostBuild = outer_;
  if (outer_ != nullptr) {
    outer_->nested_ += elapsed;
  }
  const uint64_t own = elapsed - std::min(elapsed, nested_ + reading_);
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  TypeOf(stats, type_).buildNanoseconds += own;
}

void BuildTimer::Built(uint64_t cpuBytes, uint64_t gpuBytes) {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  TypeStats& counted = TypeOf(stats, type_);
  counted.builtCpu += cpuBytes;
  counted.builtGpu += gpuBytes;
  counted.fileBytes += readBytes_;
}

void BuildTimer::Read(uint64_t bytes, uint64_t nanoseconds) {
  readBytes_ += bytes;
  reading_ += nanoseconds;
}

InitTimer::InitTimer(uint64_t aid) : aid_(aid), start_(platform::Now()) {}

InitTimer::~InitTimer() {
  const uint64_t elapsed = platform::Now() - start_;
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  const auto type = stats.typeOfNumber.find(AidTypeNumber(aid_));
  TypeStats& counted = TypeOf(stats, type != stats.typeOfNumber.end() ? std::string_view(type->second) : kNoType);
  ++counted.inits;
  counted.initNanoseconds += elapsed;
}

void StatsFrame(bool loading, std::string_view scene) {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  const platform::Ticks now = platform::Now();
  const std::string_view name = scene.empty() ? std::string_view("(no scene)") : scene;
  if (!stats.booted) {
    stats.booted = true;
    LogSpan(stats, "load span", "boot", kProgramStart, now, Totals{});
    stats.lastLog = now;
    stats.frameEnd = now;
    stats.frameTotals = SumTotals(stats);
  }
  if (loading && !stats.loading) {
    stats.spanStart = stats.frameEnd;
    stats.spanTotals = stats.frameTotals;
  }
  if (loading) {
    stats.spanScene = name;
  } else if (stats.loading) {
    LogSpan(stats, "load span", stats.spanScene, stats.spanStart, now, stats.spanTotals);
  } else if (platform::TicksToSeconds(now - stats.frameEnd) >= kLongFrameSeconds) {
    LogSpan(stats, "long frame", name, stats.frameEnd, now, stats.frameTotals);
  }
  stats.loading = loading;
  stats.frameEnd = now;
  stats.frameTotals = SumTotals(stats);
  if (stats.detailed && platform::TicksToSeconds(now - stats.lastLog) >= kStatsLogSeconds) {
    stats.lastLog = now;
    LogLocked(stats, "so far");
  }
}

void StatsLog(std::string_view when) {
  Stats& stats = State();
  std::lock_guard lock(stats.mutex);
  LogLocked(stats, when);
}

}  // namespace detip::native::assets
