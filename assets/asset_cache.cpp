// The asset cache (asset_cache.h).

#include "assets/asset_cache.h"

#include <algorithm>
#include <utility>

namespace detip::native::assets {

namespace {

constexpr uint64_t kGiB = 1024ull * 1024 * 1024;
constexpr uint64_t kLeftToTheSystem = 4 * kGiB;
constexpr uint64_t kSmallestBudget = kGiB / 2;

}  // namespace

uint64_t CacheDefaultBudget(uint64_t systemBytes) {
  const uint64_t half = systemBytes / 2;
  const uint64_t lessReserve = systemBytes > kLeftToTheSystem ? systemBytes - kLeftToTheSystem : 0;
  return std::max(std::min(half, lessReserve), kSmallestBudget);
}

Cache::~Cache() {
  Clear(EvictReason::kShutdown);
}

void Cache::SetPolicy(const CachePolicy& policy) {
  Items released;
  {
    std::lock_guard lock(mutex_);
    policy_ = policy;
    if (!KeepsBuiltLocked()) {
      for (auto it = items_.begin(); it != items_.end();) {
        const auto next = std::next(it);
        if (it->level == Level::kBuilt) {
          released.push_back(RemoveLocked(it));
        }
        it = next;
      }
    }
    released.splice(released.end(), TrimLocked());
  }
  Release(released, EvictReason::kPolicy);
}

bool Cache::KeepsBuilt() const {
  std::lock_guard lock(mutex_);
  return KeepsBuiltLocked();
}

ContentBytes Cache::FindContent(std::string_view key) {
  std::lock_guard lock(mutex_);
  const auto found = content_.find(std::string(key));
  if (found == content_.end()) {
    return {};
  }
  items_.splice(items_.begin(), items_, found->second);
  return found->second->bytes;
}

bool Cache::HasContent(std::string_view key) const {
  std::lock_guard lock(mutex_);
  return content_.contains(std::string(key));
}

void Cache::KeepContent(std::string_view key, const ContentBytes& bytes) {
  Items released;
  {
    std::lock_guard lock(mutex_);
    const uint64_t size = bytes.Size();
    if (!bytes || size > LimitLocked() || content_.contains(std::string(key))) {
      return;
    }
    Item& item = items_.emplace_front();
    item.level = Level::kContent;
    item.key = key;
    item.bytes = bytes;
    item.size = size;
    content_.emplace(item.key, items_.begin());
    total_ += size;
    released = TrimLocked();
    StatsNoteResident(total_);
  }
  Release(released, EvictReason::kBudget);
}

void Cache::KeepBuilt(uint64_t aid, void* entry, uint64_t bytes, FreeBuilt free) {
  Items released;
  bool refused = false;
  {
    std::lock_guard lock(mutex_);
    refused = !KeepsBuiltLocked() || built_.contains(aid);
    Item& item = refused ? released.emplace_back() : items_.emplace_front();
    item.level = Level::kBuilt;
    item.aid = aid;
    item.entry = entry;
    item.free = free;
    item.size = bytes;
    if (!refused) {
      built_.emplace(aid, items_.begin());
      total_ += bytes;
      released = TrimLocked();
      StatsNoteResident(total_);
    }
  }
  Release(released, refused ? EvictReason::kPolicy : EvictReason::kBudget);
}

void* Cache::TakeBuilt(uint64_t aid) {
  std::lock_guard lock(mutex_);
  const auto found = built_.find(aid);
  if (found == built_.end()) {
    return nullptr;
  }
  return RemoveLocked(found->second).entry;
}

bool Cache::HasBuilt(uint64_t aid) const {
  std::lock_guard lock(mutex_);
  return built_.contains(aid);
}

void Cache::DropBuilt(const std::function<bool(const void* entry)>& matches, EvictReason reason) {
  Items released;
  {
    std::lock_guard lock(mutex_);
    for (auto it = items_.begin(); it != items_.end();) {
      const auto next = std::next(it);
      if (it->level == Level::kBuilt && matches(it->entry)) {
        released.push_back(RemoveLocked(it));
      }
      it = next;
    }
  }
  Release(released, reason);
}

void Cache::Clear(EvictReason reason) {
  Items released;
  {
    std::lock_guard lock(mutex_);
    released.splice(released.end(), items_);
    content_.clear();
    built_.clear();
    total_ = 0;
  }
  Release(released, reason);
}

uint64_t Cache::ResidentBytes() const {
  std::lock_guard lock(mutex_);
  return total_;
}

size_t Cache::BuiltCount() const {
  std::lock_guard lock(mutex_);
  return built_.size();
}

size_t Cache::ContentCount() const {
  std::lock_guard lock(mutex_);
  return content_.size();
}

bool Cache::KeepsBuiltLocked() const {
  return !policy_.streamed && policy_.budget > 0;
}

uint64_t Cache::LimitLocked() const {
  return policy_.streamed ? std::min(kStreamedContentWindow, policy_.budget) : policy_.budget;
}

Cache::Item Cache::RemoveLocked(Items::iterator item) {
  Item removed = std::move(*item);
  items_.erase(item);
  total_ -= removed.size;
  if (removed.level == Level::kContent) {
    content_.erase(removed.key);
  } else {
    built_.erase(removed.aid);
  }
  return removed;
}

Cache::Items Cache::TrimLocked() {
  Items released;
  const uint64_t limit = LimitLocked();
  if (total_ <= limit) {
    return released;
  }
  const uint64_t lowMark = static_cast<uint64_t>(static_cast<double>(limit) * kTrimLowMark);
  while (total_ > lowMark && !items_.empty()) {
    released.push_back(RemoveLocked(std::prev(items_.end())));
  }
  return released;
}

void Cache::Release(Items& items, EvictReason reason) {
  for (Item& item : items) {
    StatsNoteEvict(reason, item.size);
    if (item.level == Level::kBuilt && item.free != nullptr) {
      item.free(item.entry);
    }
  }
  items.clear();
}

Cache& TheCache() {
  static Cache cache;
  return cache;
}

}  // namespace detip::native::assets
