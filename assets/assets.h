#pragma once

// The native asset service: the installed content (detip_install, docs/native_install.md) found by asset id. At start
// it reads content/index.csv and the converter table of content/manifest.json (asset_index.h). The game's asset system
// (game/asset) asks it for assets through the functions game/asset/asset_pending.h declares in this namespace:
// the index, Open and Close, the background requests, bundles, texts and packages.
//
// Opening an asset finds its index row and hands its installed file to the loader registered for its type
// (loaders/loader.h). The service keeps what the loader built, one copy per aid with a reference count, until the last
// Close; then the cache (asset_cache.h) may keep it Resident for the next Open, under the Streamed Assets setting
// (docs/native_assets.md). Nothing converts at load time: an asset whose type the installer does not convert yet, or that has no loader
// yet, or whose file is missing, stops the program with one line in the log saying which, and the exit code below. That
// is the install loop (docs/native_install.md, Adding an asset type): run the game, read the line, write that type's
// converter and loader, install again, run again.

#include <cstdint>
#include <filesystem>
#include <string_view>

namespace detip::native::assets {

// The exit codes the service ends the program with.
inline constexpr int kExitAssetNotInstalled = 3;  // an asset with no converter or loader for its type yet, or not installed
inline constexpr int kExitAssetLoadFailed = 4;    // a loader failed on an installed file (a bug in the loader or the converter)

// What happens when the game asks for an asset that cannot be loaded.
enum class MissingAssets : uint8_t {
  kStop,    // log it and end the program (the default: the install loop)
  kReport,  // log it and let the game go on as if the file could not be read (its dirty disc path)
};

struct ServiceOptions {
  std::filesystem::path content;  // the content root (platform::ContentRoot())
  MissingAssets missing = MissingAssets::kStop;
  // Streamed Assets (settings.h, docs/native_assets.md): on frees a built asset at its last Close, as the original did;
  // off keeps built assets of the reusable types and installed files' bytes in memory (asset_cache.h) up to `budget`.
  bool streamed = false;
  uint64_t budget = 0;  // the cache's budget in bytes with Streamed Assets off; 0 for the default from the system memory
  bool verify = false;  // --asset-verify: every built asset checked for changes when it goes Resident (3.5)
  bool stats = false;   // --asset-stats: every type's figures in the log every minute and at exit (asset_stats.h)
  // --asset-workers: the asset workers (asset_workers.h) that build ahead of the game thread; kDefaultWorkers for the
  // count from the processors, 0 for none (every build on the thread that asks, as before stage 5).
  uint32_t workers = kDefaultWorkers;
  static constexpr uint32_t kDefaultWorkers = ~0u;
  // --read-ahead: with Streamed Assets off, small files are read before the game asks for them (asset_read_ahead.h).
  bool readAhead = true;
};

// Reads the index. False (logged) when the install has no readable index.csv; with kStop the program then ends with
// kExitAssetNotInstalled before returning.
bool ServiceInit(const ServiceOptions& options);
// Frees every asset still open and everything the cache keeps, and logs the figures (asset_stats.h).
void ServiceShutdown();

// Streamed Assets changed on the PC settings screen: applied at once (on the game thread), what the cache no longer
// keeps let go of.
void ServiceSetStreamed(bool streamed);

// A hint that the game will open aid soon (a background load queued behind others, the next assets of a walk): an asset
// worker (asset_workers.h) may build it ahead of the game thread. Changes nothing the game sees (docs/native_assets.md
// 4.2); without workers, or for a type the workers do not build, it does nothing.
void OpenAhead(uint64_t aid);

// The service's frame step, once a main loop frame on the game thread after the game's own asset tick: whether a scene
// is loading and its name, for the load spans of the figures (asset_stats.h).
void ServiceFrame(bool loading, std::string_view scene);

// An asset opened by its name, for the types the index gives no aid (the font caches, which the game read as plain files).
// Every call builds a copy of its own, let go with Close. Null (logged) when the install has none of that name.
struct Asset_s;
Asset_s* OpenNamed(std::string_view name);

}  // namespace detip::native::assets
