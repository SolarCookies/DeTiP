#pragma once

// The asset service's measurements (docs/native_assets.md 7, and stage 0 of its plan), native only. Per asset type:
// the opens and where each was served from, the time spent reading files, building and in the game's type init, the
// bytes read next to the bytes built, and how often an aid is opened again after its last close and how long after.
// Per load (the boot, and each scene loading): its wall time and what it opened, read and built ("assets: load span").
//
// Measuring changes nothing the service or the game does, and nothing the game reads comes from here (D5).
//
// Logged at exit (one summary line; every type's table too with --asset-stats) and, with --asset-stats, every minute.
// Any thread: the counters are under a mutex and the timers belong to the thread that runs them.

#include <cstdint>
#include <string_view>

namespace detip::native::assets {

// Where an open was served from.
enum class OpenSource : uint8_t {
  kShared,    // the asset was open already: one reference more
  kResident,  // a built asset the cache kept after its last close (level 2)
  kBuilt,     // built by its loader, its files from the cache's bytes (level 1) or the disk
};

// Why the cache let go of something it kept.
enum class EvictReason : uint8_t {
  kBudget,    // over the budget, least recently used first
  kPolicy,    // Streamed Assets turned on, or a type found not reusable
  kVerify,    // the digest check found the game had changed a built asset (level 2)
  kShutdown,  // the program ending
  kCount,
};

// --asset-stats: every type's table at exit, and the tables every minute of the run.
void StatsSetDetailed(bool detailed);

// An open of an asset of a type: where it came from. `aid` 0 for one opened by name (a copy of its own).
void StatsNoteOpen(uint64_t aid, std::string_view type, OpenSource source);
// The last close of an aid: the open after it counts as opened again, with the time between.
void StatsNoteLastClose(uint64_t aid);
// A file read by the content layer (asset_content.h), counted to the build running on this thread (or to no type):
// its bytes, the time it took, and whether it came from the disk or from the cache's bytes.
void StatsNoteRead(uint64_t bytes, uint64_t nanoseconds, bool fromDisk);
// The cache let go of an entry of `bytes`.
void StatsNoteEvict(EvictReason reason, uint64_t bytes);
// An open begun in the background (OpenBegin), a build a worker ran, and a wait of the game thread for a worker's build
// (asset_workers.h), for the load span and long frame lines.
void StatsNoteBegun();
void StatsNoteWorkerBuilt();
void StatsNoteWait(uint64_t nanoseconds);
// The bytes the cache keeps now (Resident built assets and level 1 bytes), for the peak.
void StatsNoteResident(uint64_t bytes);

// A loader's build of one asset, timed on its thread from construction to destruction. The time of builds nested in
// it (a model's own textures, an asset its loader opens) and of the files it reads are counted apart.
class BuildTimer {
 public:
  explicit BuildTimer(std::string_view type);
  ~BuildTimer();
  BuildTimer(const BuildTimer&) = delete;
  BuildTimer& operator=(const BuildTimer&) = delete;

  // What it built: the bytes the asset system counts (CPU and GPU). Not called for a build that failed.
  void Built(uint64_t cpuBytes, uint64_t gpuBytes);
  // A file it read (StatsNoteRead gives it to the thread's innermost build).
  void Read(uint64_t bytes, uint64_t nanoseconds);
  std::string_view Type() const { return type_; }

 private:
  std::string_view type_;
  uint64_t start_ = 0;
  uint64_t nested_ = 0;   // nanoseconds in the builds nested in it
  uint64_t reading_ = 0;  // nanoseconds reading files
  uint64_t readBytes_ = 0;
  BuildTimer* outer_ = nullptr;
};

// The game's type init of an asset (game/asset/asset_man.cpp: meLoadAsset, assetManCompletedAsyncLoad), timed from
// construction to destruction and counted to the aid's type.
class InitTimer {
 public:
  explicit InitTimer(uint64_t aid);
  ~InitTimer();
  InitTimer(const InitTimer&) = delete;
  InitTimer& operator=(const InitTimer&) = delete;

 private:
  uint64_t aid_ = 0;
  uint64_t start_ = 0;
};

// A main loop frame ended (the service's frame step): whether a scene is loading, and the loading scene's name (else
// the active one's). A load span runs from the start of the first frame that ends loading to the end of the first that
// does not; the first call closes the boot's span (from the program's start). A frame of kLongFrameSeconds or more
// outside a span (a scene let go of, a checkpoint) is logged as a long frame with what it opened.
void StatsFrame(bool loading, std::string_view scene);

inline constexpr double kLongFrameSeconds = 0.1;

// The summary line (and with --asset-stats every type's table) written to the log.
void StatsLog(std::string_view when);

}  // namespace detip::native::assets
