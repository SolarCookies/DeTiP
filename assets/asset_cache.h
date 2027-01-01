#pragma once

// The asset cache (docs/native_assets.md 3.3 to 3.7): what the asset service keeps in memory after the game lets it go,
// so that loading it again costs no disk read (level 1) or no build at all (level 2).
//
// * Level 1, content bytes: an installed file's bytes (asset_content.h), kept after a loader read them.
// * Level 2, built assets: what a loader built, kept Resident after the game's last Close and handed back at its next
//   Open. Only for the types the service lets the cache keep (a reusable loader, loader.h); the service decides that
//   and checks the asset came back pristine (3.5). The cache only holds the entry and frees it through the function
//   it was given.
//
// The policy is Streamed Assets (settings.h, assets.streamed_assets):
// * off (the desktop default): Resident entries and level 1 bytes stay until their total passes the budget; then the
//   least recently used go first, until the total is under 90% of the budget (3.6).
// * on: nothing is kept Resident (the service frees a built asset at its last Close, as the original did) and level 1
//   keeps a small window of the files read last, so a file read several times inside one load is read once.
//
// What the game holds (open entries) is the service's alone: never counted here and never evicted. Nothing the cache
// does reaches the game: an open gives the same data whatever it holds (D2), and nothing it counts is read by a game
// rule (D5).
//
// Any thread: one mutex inside. A built entry is freed with the mutex let go, so a release may read content again.

#include <cstdint>
#include <functional>
#include <list>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>

#include "assets/asset_content.h"
#include "assets/asset_stats.h"

namespace detip::native::assets {

// What level 1 keeps with Streamed Assets on: the files read last, up to this many bytes.
inline constexpr uint64_t kStreamedContentWindow = 32ull * 1024 * 1024;

// The trim goes down to this share of the limit, so it does not run again at the next file.
inline constexpr double kTrimLowMark = 0.9;

struct CachePolicy {
  bool streamed = true;  // Streamed Assets: on keeps no built asset and only the window of bytes
  uint64_t budget = 0;   // with Streamed Assets off: the bytes Resident entries and level 1 together may take
};

// The budget with Streamed Assets off on a desktop (3.7): the smaller of half the system memory and the system memory
// less 4 GB, at least 512 MB.
uint64_t CacheDefaultBudget(uint64_t systemBytes);

class Cache {
 public:
  // Frees a built entry the cache lets go of (the service's entry and what its loader built).
  using FreeBuilt = void (*)(void* entry);

  Cache() = default;
  ~Cache();
  Cache(const Cache&) = delete;
  Cache& operator=(const Cache&) = delete;

  // A new policy, applied at once: what it no longer keeps is let go (kPolicy).
  void SetPolicy(const CachePolicy& policy);
  // Whether a built asset may be kept Resident now.
  bool KeepsBuilt() const;

  // Level 1: a file's kept bytes (empty when it has none; a hit makes it the most recently used), and a file's bytes
  // offered after a read (kept when the policy keeps any; a file larger than the limit is not).
  ContentBytes FindContent(std::string_view key);
  // Whether it keeps a file's bytes, their last use left as it is.
  bool HasContent(std::string_view key) const;
  void KeepContent(std::string_view key, const ContentBytes& bytes);

  // Level 2: a built entry of an aid nothing holds, kept Resident as the most recently used, `bytes` its CPU bytes.
  // The caller checked KeepsBuilt(); when the policy changed in between, the entry is freed at once.
  void KeepBuilt(uint64_t aid, void* entry, uint64_t bytes, FreeBuilt free);
  // The Resident entry of an aid taken back out for an Open: it is the caller's again. Null when there is none.
  void* TakeBuilt(uint64_t aid);
  // Whether an aid has a Resident entry, left where it is.
  bool HasBuilt(uint64_t aid) const;
  // Every Resident entry `matches` picks let go of (the entries of a type found not reusable).
  void DropBuilt(const std::function<bool(const void* entry)>& matches, EvictReason reason);

  // Everything let go of (kShutdown at the end, kPolicy for a test).
  void Clear(EvictReason reason);

  uint64_t ResidentBytes() const;  // level 1 and level 2 together
  size_t BuiltCount() const;
  size_t ContentCount() const;

 private:
  enum class Level : uint8_t { kContent = 1, kBuilt = 2 };

  // One thing kept, on the use list (front the most recently used).
  struct Item {
    Level level = Level::kContent;
    std::string key;  // level 1: the file
    uint64_t aid = 0; // level 2
    void* entry = nullptr;
    FreeBuilt free = nullptr;
    ContentBytes bytes;
    uint64_t size = 0;
  };
  using Items = std::list<Item>;

  bool KeepsBuiltLocked() const;
  // The limit the total is trimmed to under the policy.
  uint64_t LimitLocked() const;
  // Takes an item off the list and the maps; its entry is the caller's to free.
  Item RemoveLocked(Items::iterator item);
  // Items let go of to get the total under the low mark when it is over the limit, oldest first.
  Items TrimLocked();
  // Frees what came off the list (the mutex let go): level 2 entries through their free, both counted.
  static void Release(Items& items, EvictReason reason);

  mutable std::mutex mutex_;
  CachePolicy policy_;
  Items items_;
  std::unordered_map<std::string, Items::iterator> content_;
  std::unordered_map<uint64_t, Items::iterator> built_;
  uint64_t total_ = 0;
};

// The service's cache, which the content layer reads through.
Cache& TheCache();

}  // namespace detip::native::assets
