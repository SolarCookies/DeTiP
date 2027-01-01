// DeTiP native: the native arena and the allocation API over it (native_alloc.h), and the pointer debug ranges over the
// same arena (native_pointer_debug.h).
//
// The page arena
//
// One range of address space, reserved once (address space only, no memory); its first byte is what offsets count
// from. Memory is committed as the arena grows, 1 MB at a time, and stays committed.
//
//   Pages      The arena is cut into 4 KB pages. Page 0 is never handed out, so offset 0 is never a block and stands
//              for null; it is never committed either, so a null offset plus a field offset faults. The last page is
//              never handed out, so one past the end of any block still has an offset.
//   Page runs  Runs of whole pages come from a best fit over the runs given back (kept by start, to join neighbours,
//              and by length, to find the best fit). When none fits, the arena's top moves up. A run given back next
//              to the top lowers the top instead.
//   Small      Blocks of up to 2 KB come from 24 size classes (16 to 2048 bytes, about 25% apart). A class carves 64 KB
//              slabs of pages into blocks of its size and keeps the blocks given back on a free list, linked through
//              their first word. Slabs start on a page, so a block of class size S is aligned to the largest power of
//              two dividing S; a request for more alignment than its class gives moves to a larger class. Slab pages
//              go back to no one: a class keeps what it has used.
//   Large      Anything bigger, or aligned more than any class that fits it, takes a run of whole pages (4 KB
//              aligned, the most anyone may ask for).
//   Blocks     Every live block is recorded by its offset with the size it was asked for and the room it has (and,
//              for the pointer debug, its call site). That is what Free, Reallocate and AllocationSize read, and it
//              makes a double free or a foreign pointer stop the program instead of corrupting the arena.
//
// One mutex guards it all: correctness over speed. An arena is never destroyed (it outlives every static that might
// free into it at exit).
//
// The guard (pointer debug, EnableGuard)
//
// An arena made in guard mode commits each run of pages when it hands it out and gives its memory back to the system
// when it is freed (the address space stays reserved, no access), instead of committing as its top grows.
//
//   Guarded    A block up to GuardOptions::maxBytes (of those, each call stack's first sampleEvery and then one in
//              sampleEvery) takes a run of its own: the pages it needs and one more, never committed. The block ends
//              where that page starts (it starts where it ends with atStart), so the first byte past it faults. Its
//              alignment can leave a few bytes between its end and the page (up to 15 at 16); those, and the rest of
//              its pages outside the block, are filled with kGuardCanary and checked when it is freed or moved. Guarded
//              runs take new pages from the top only below kGuardTopPercent of the arena; past it a block they
//              would take is left unguarded, so the large blocks keep room and never go to the unchecked heap.
//   Quarantine A freed guarded block, and a freed run of a large block, has its pages decommitted and waits in a queue
//              until quarantineMegabytes of address space wait after it; only then is the run used again. Small
//              blocks the guard left out go back to their class's free list as ever.
//
// 32 bit pointer mode (DETIP_NATIVE_POINTER_BITS == 32)
//
// A Ptr is a 32 bit offset, so every native object a Ptr can point at lives in one 4 GB page arena, reserved anywhere
// on the first allocation.
//
// 64 bit pointer mode
//
// Blocks are plain aligned operator new allocations. A small header in front of each block keeps the size asked for
// and the alignment (operator delete needs it), so AllocationSize and Reallocate work as in 32 bit mode. With the
// pointer debug's high arena on (EnableHighArena), new blocks come from a page arena reserved at kHighArenaBase
// instead; Free, Reallocate and AllocationSize tell the two apart by address.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iterator>
#include <optional>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/native_alloc.h"
#include "core/native_pointer_debug.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif !defined(__SWITCH__)
#include <sys/mman.h>
#endif

namespace detip::native {

namespace {

using pointer_debug::Site;

[[noreturn]] void Fail(const char* what, const void* pointer) {
  std::fprintf(stderr, "detip native: %s (%p)\n", what, pointer);
  std::abort();
}

bool IsValidAlignment(size_t alignment) {
  return alignment != 0 && (alignment & (alignment - 1)) == 0 && alignment <= kMaxAlignment;
}

// Address space with no access, which the Switch has no way to reserve (the arenas that need it, the pointer debug's and the
// 32 bit pointers', are not to be had there): at `at` exactly when one is given (null when that is taken), else anywhere.
void* ReserveAddressSpace(uint64_t bytes, uint64_t at) {
#if defined(_WIN32)
  return VirtualAlloc(reinterpret_cast<void*>(at), static_cast<SIZE_T>(bytes), MEM_RESERVE, PAGE_NOACCESS);
#elif defined(__SWITCH__)
  return nullptr;
#else
#if defined(MAP_FIXED_NOREPLACE)
  const int fixed = at != 0 ? MAP_FIXED_NOREPLACE : 0;
#else
  const int fixed = 0;  // a Mac has no such flag and takes the address as a wish
#endif
  void* const wanted = reinterpret_cast<void*>(at);
  void* const result = mmap(wanted, static_cast<size_t>(bytes), PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | fixed, -1, 0);
  if (result == MAP_FAILED) return nullptr;
  if (at != 0 && result != wanted) {
    munmap(result, static_cast<size_t>(bytes));
    return nullptr;
  }
  return result;
#endif
}

// Reserved pages made usable (zeroed). False when the system is out of memory.
bool CommitPages(void* at, size_t bytes) {
#if defined(_WIN32)
  return VirtualAlloc(at, static_cast<SIZE_T>(bytes), MEM_COMMIT, PAGE_READWRITE) != nullptr;
#elif defined(__SWITCH__)
  return false;
#else
  return mprotect(at, bytes, PROT_READ | PROT_WRITE) == 0;
#endif
}

// Committed pages given back to the system: reserved still, with no access.
void DecommitPages(void* at, size_t bytes) {
#if defined(_WIN32)
  VirtualFree(at, static_cast<SIZE_T>(bytes), MEM_DECOMMIT);
#elif defined(__APPLE__)
  mmap(at, bytes, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED, -1, 0);  // its madvise would leave what was in them
#elif !defined(__SWITCH__)
  madvise(at, bytes, MADV_DONTNEED);
  mprotect(at, bytes, PROT_NONE);
#endif
}

// Who hears of a broken canary or a second free (pointer_debug::SetGuardReportHandler).
std::atomic<pointer_debug::GuardReportHandler> g_guardReportHandler = nullptr;

// A guard report told, outside the arena's lock; a second free then stops the program.
void ReportGuard(const pointer_debug::GuardReport& report) {
  if (const pointer_debug::GuardReportHandler handler = g_guardReportHandler.load()) {
    handler(report);
  } else {
    std::fprintf(stderr, "detip native: the pointer guard found a broken canary or a second free at %p\n", reinterpret_cast<void*>(report.blockStart));
  }
  if (report.kind == pointer_debug::GuardReport::Kind::kFreedTwice) {
    Fail("a block was freed twice", reinterpret_cast<void*>(report.blockStart));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The page arena
// ---------------------------------------------------------------------------------------------------------------------

constexpr uint32_t kPageBytes = 4096;
constexpr uint32_t kFirstPage = 1;           // page 0 is never handed out: offset 0 is null
constexpr uint32_t kCommitStepPages = 256;   // memory is committed 1 MB at a time
constexpr uint32_t kSlabPages = 16;          // a size class takes 64 KB at a time

constexpr uint32_t kClassSizes[] = {16, 32, 48, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 448, 512, 640, 768, 896, 1024, 1280, 1536, 1792, 2048};
constexpr uint32_t kClasses = static_cast<uint32_t>(std::size(kClassSizes));
constexpr uint32_t kLargeClass = kClasses;  // the "class" of a block of whole pages
constexpr uint32_t kGuardedClass = kClasses + 1;  // a block on a run of its own beside a no access page (the guard)
constexpr uint8_t kCanary = pointer_debug::kGuardCanary;  // the guard's fill around a guarded block
// The share of the arena the guard's runs may grow its top into; the rest is kept for the blocks it does not guard
// (the large ones, and the slabs of those its sampling leaves out), which would otherwise go to the unchecked heap.
constexpr uint32_t kGuardTopPercent = 60;
// How long a crash report's question waits for the arena another thread holds.
constexpr std::chrono::milliseconds kDescribeWait{50};

// The alignment every block of a size class has: the largest power of two dividing its size (slabs start on a page).
constexpr uint32_t ClassAlignment(uint32_t size) {
  return size & (~size + 1);
}

static_assert(ClassAlignment(48) == 16 && ClassAlignment(2048) == 2048 && kPageBytes == kMaxAlignment);

// A live block: the bytes asked for, the room it has (its class size, its pages, or for a guarded block the bytes from
// its start to its guard page, or to its pages' end with the guard before it), its size class and its call site (0 for
// none).
struct Block {
  uint32_t requested;
  uint32_t capacity;
  uint32_t sizeClass;
  uint32_t site;
};

// A size class: the offset of its first free block (0 for none) and the part of its current slab not handed out yet.
struct SizeClass {
  uint32_t freeList = 0;
  uint32_t cursor = 0;
  uint32_t end = 0;
};

// The call sites blocks were allocated from, each kept once; id 0 is none.
class SiteTable {
 public:
  SiteTable() {
    sites_.push_back({});
    allocations_.push_back(0);
  }

  uint32_t Intern(const Site& site) {
    const auto [found, added] = ids_.try_emplace(site, static_cast<uint32_t>(sites_.size()));
    if (added) {
      sites_.push_back(site);
      allocations_.push_back(0);
    }
    return found->second;
  }

  const Site* Get(uint32_t id) const { return id != 0 && id < sites_.size() ? &sites_[id] : nullptr; }

  // How many blocks the site allocated before this one (the guard samples by it).
  uint32_t CountAllocation(uint32_t id) { return allocations_[id]++; }

 private:
  struct Hash {
    size_t operator()(const Site& site) const {
      uint64_t hash = 0xcbf29ce484222325ull;
      for (const uint64_t frame : site.frames) {
        hash = (hash ^ frame) * 0x100000001b3ull;
      }
      return static_cast<size_t>(hash);
    }
  };
  struct Equal {
    bool operator()(const Site& a, const Site& b) const { return std::memcmp(a.frames, b.frames, sizeof(a.frames)) == 0; }
  };

  std::vector<Site> sites_;
  std::vector<uint32_t> allocations_;
  std::unordered_map<Site, uint32_t, Hash, Equal> ids_;
};

constexpr uint32_t kHighArenaLow = pointer_debug::kHighArenaLow;
constexpr uint32_t kHighArenaHigh = pointer_debug::kHighArenaHigh;

// One live block for the scan's lookups: its offset, the bytes asked for and its site.
struct Span {
  uint32_t start;
  uint32_t bytes;
  uint32_t site;
};

// The words of one holder (a block or a section) checked for cut or misaligned high arena addresses.
class WordScanner {
 public:
  WordScanner(const std::vector<Span>& spans, const SiteTable* sites, uint64_t topBytes, pointer_debug::FindingSink sink, void* context) : spans_(spans), sites_(sites), topBytes_(topBytes), sink_(sink), context_(context) {}

  void Scan(const uint8_t* data, size_t bytes, pointer_debug::Finding holder) {
    for (size_t at = 0; at + 4 <= bytes; at += 4) {
      uint32_t low;
      std::memcpy(&low, data + at, sizeof(low));
      if (low < kHighArenaLow || low - kHighArenaLow >= topBytes_) {
        continue;
      }
      uint32_t next = 0;
      if (at + 8 <= bytes) {
        std::memcpy(&next, data + at + 4, sizeof(next));
      }
      const bool full = next == kHighArenaHigh;
      if (full && at % 8 == 0) {
        continue;  // a pointer, kept as it should be
      }
      const Span* target = SpanOf(low - kHighArenaLow);
      if (target == nullptr) {
        continue;
      }
      pointer_debug::Finding finding = holder;
      finding.kind = full ? pointer_debug::Finding::Kind::kMisaligned : pointer_debug::Finding::Kind::kLowHalf;
      finding.offset = at;
      finding.value = full ? (uint64_t{next} << 32 | low) : low;
      finding.target = pointer_debug::kHighArenaBase + (low - kHighArenaLow);
      finding.targetOffset = low - kHighArenaLow - target->start;
      finding.targetBytes = target->bytes;
      finding.targetSiteId = target->site;
      finding.targetSite = sites_ != nullptr ? sites_->Get(target->site) : nullptr;
      sink_(finding, context_);
      ++findings_;
      if (full) {
        at += 4;  // its high half is part of the same finding
      }
    }
  }

  size_t Findings() const { return findings_; }

 private:
  // The live block an offset lies in (one past its end counts), or null.
  const Span* SpanOf(uint32_t offset) const {
    const auto above = std::upper_bound(spans_.begin(), spans_.end(), offset, [](uint32_t value, const Span& span) { return value < span.start; });
    if (above == spans_.begin()) {
      return nullptr;
    }
    const Span& span = *std::prev(above);
    return offset <= span.start + span.bytes ? &span : nullptr;
  }

  const std::vector<Span>& spans_;
  const SiteTable* sites_;
  uint64_t topBytes_;
  pointer_debug::FindingSink sink_;
  void* context_;
  size_t findings_ = 0;
};

#if defined(_WIN32)
// Calls scan for each writable section of the program's image (its globals).
template <typename Function>
void ForEachWritableSection(Function scan) {
  const auto* const image = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
  const auto* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
  const auto* const nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(image + dos->e_lfanew);
  const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
  for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
    if ((section->Characteristics & IMAGE_SCN_MEM_WRITE) != 0) {
      scan(image + section->VirtualAddress, static_cast<size_t>(section->Misc.VirtualSize));
    }
  }
}
#endif

class Arena {
 public:
  // Reserves bytes of address space (at `at` exactly when it is not 0). False when the system refuses.
  bool Reserve(uint64_t bytes, uint64_t at) {
    base_ = static_cast<uint8_t*>(ReserveAddressSpace(bytes, at));
    if (base_ == nullptr) {
      return false;
    }
    reservedBytes_ = bytes;
    endPage_ = static_cast<uint32_t>(bytes / kPageBytes) - 1;  // nor the last page: one past any block has an offset
    return true;
  }

  // From now each block remembers the call site it is allocated with.
  void RecordSites() {
    std::lock_guard lock(mutex_);
    if (sites_ == nullptr) {
      sites_ = new SiteTable;
    }
  }

  // Guard mode (the file's head): before the arena hands out its first block.
  void Guard(const pointer_debug::GuardOptions& options) {
    std::lock_guard lock(mutex_);
    guard_ = true;
    guardOptions_ = options;
    guardOptions_.sampleEvery = std::max<uint32_t>(options.sampleEvery, 1);
    guardTopPage_ = static_cast<uint32_t>(uint64_t{endPage_} * kGuardTopPercent / 100);
  }

  bool Guarded() const { return guard_; }

  uint8_t* Base() const { return base_; }

  void* Allocate(size_t bytes, size_t alignment, const Site* site = nullptr) {
    std::lock_guard lock(mutex_);
    return AllocateLocked(bytes, alignment, site);
  }

  // freedAt: where it was freed, for the guard's reports (null for none).
  void Free(void* pointer, const Site* freedAt = nullptr) {
    if (pointer == nullptr) {
      return;
    }
    std::optional<pointer_debug::GuardReport> report;
    {
      std::lock_guard lock(mutex_);
      report = FreeLocked(OffsetOf(pointer), freedAt);
    }
    if (report) {
      ReportGuard(*report);
    }
  }

  // The block resized in place, or moved within the arena; null (the block left as it was) when the arena is full. A
  // guarded block always moves, so its end touches its guard page again and the old pages fault.
  void* Reallocate(void* pointer, size_t bytes, size_t alignment, const Site* site = nullptr) {
    if (pointer == nullptr) {
      return Allocate(bytes, alignment, site);
    }
    if (!IsValidAlignment(alignment)) {
      Fail("an allocation asked for an alignment that is not a power of two up to 4096", nullptr);
    }
    std::optional<pointer_debug::GuardReport> report;
    void* moved = nullptr;
    {
      std::lock_guard lock(mutex_);
      const uint32_t offset = OffsetOf(pointer);
      Block& block = Find(offset);
      if (block.sizeClass != kGuardedClass && bytes <= block.capacity && offset % alignment == 0) {
        liveBytes_ = liveBytes_ - block.requested + bytes;
        block.requested = static_cast<uint32_t>(bytes);
        return pointer;
      }
      const uint32_t kept = std::min<uint32_t>(block.requested, static_cast<uint32_t>(bytes));
      moved = AllocateLocked(bytes, alignment, site);
      if (moved == nullptr) {
        return nullptr;
      }
      std::memcpy(moved, pointer, kept);
      report = FreeLocked(offset, site);
    }
    if (report) {
      ReportGuard(*report);
    }
    return moved;
  }

  size_t SizeOf(const void* pointer) {
    std::lock_guard lock(mutex_);
    return Find(OffsetOf(pointer)).requested;
  }

  arena::Stats GetStats() {
    std::lock_guard lock(mutex_);
    return {blocks_.size(), liveBytes_, CommittedBytes(), base_ != nullptr ? static_cast<size_t>(reservedBytes_) : 0};
  }

  pointer_debug::GuardStats GetGuardStats() {
    std::lock_guard lock(mutex_);
    pointer_debug::GuardStats stats = guardStats_;
    stats.committedBytes = CommittedBytes();
    stats.quarantinedBlocks = quarantine_.size();
    stats.quarantinedBytes = size_t{quarantinePages_} * kPageBytes;
    return stats;
  }

  // The bytes from the arena's start to its top: every block lies below.
  size_t TopBytes() {
    std::lock_guard lock(mutex_);
    return size_t{topPage_} * kPageBytes;
  }

  bool Contains(const void* pointer) const {
    const uint8_t* at = static_cast<const uint8_t*>(pointer);
    return base_ != nullptr && at >= base_ && static_cast<uint64_t>(at - base_) < reservedBytes_;
  }

  // What an address inside the arena is; kBusy when the arena stays held for kDescribeWait (a crash report asks: it
  // never waits long, as the thread holding the arena may be the one that crashed, but another thread freeing a block
  // as the program shuts down lets go soon).
  pointer_debug::AddressInfo Describe(uint64_t address) {
    pointer_debug::AddressInfo info;
    std::unique_lock lock(mutex_, std::defer_lock);
    const auto deadline = std::chrono::steady_clock::now() + kDescribeWait;
    while (!lock.try_lock() && std::chrono::steady_clock::now() < deadline) {
      std::this_thread::yield();
    }
    if (!lock.owns_lock()) {
      info.kind = pointer_debug::AddressInfo::Kind::kBusy;
      return info;
    }
    using Kind = pointer_debug::AddressInfo::Kind;
    const uint64_t offset = address - reinterpret_cast<uint64_t>(base_);
    const uint64_t page = offset / kPageBytes;
    info.kind = Kind::kNoBlock;
    for (const auto& [start, block] : blocks_) {
      const bool inside = offset >= start && offset < uint64_t{start} + std::max<uint32_t>(block.requested, 1);
      const bool beside = !inside && block.sizeClass == kGuardedClass && RunOf(start, block.capacity).Holds(page);
      if (!inside && !beside) {
        continue;
      }
      info.kind = inside ? Kind::kLiveBlock : Kind::kBesideBlock;
      info.inGuardPage = beside && page == RunOf(start, block.capacity).guardPage;
      DescribeBlock(start, block.requested, block.site, info);
      break;
    }
    if (info.kind != Kind::kNoBlock) {
      return info;
    }
    for (size_t i = 0; i < quarantine_.size(); ++i) {
      const Quarantined& freed = quarantine_[i];
      if (page >= freed.runStart && page < uint64_t{freed.runStart} + freed.runPages) {
        info.kind = Kind::kFreedBlock;
        info.freesSince = quarantine_.size() - 1 - i;
        DescribeBlock(freed.offset, freed.requested, freed.site, info);
        if (const Site* site = sites_ != nullptr ? sites_->Get(freed.freedSite) : nullptr) {
          info.freedSite = *site;
        }
        break;
      }
    }
    return info;
  }

  // Every live block, then the program's writable sections, walked for cut or misaligned addresses of this arena.
  pointer_debug::ScanTotals Scan(pointer_debug::FindingSink sink, void* context) {
    pointer_debug::ScanTotals totals = {};
    std::lock_guard lock(mutex_);
    std::vector<Span> spans;
    spans.reserve(blocks_.size());
    for (const auto& [start, block] : blocks_) {
      spans.push_back({start, block.requested, block.site});
    }
    std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.start < b.start; });
    WordScanner scanner(spans, sites_, uint64_t{topPage_} * kPageBytes, sink, context);
    for (const Span& span : spans) {
      pointer_debug::Finding holder = {};
      holder.holder = reinterpret_cast<uint64_t>(base_) + span.start;
      holder.holderBytes = span.bytes;
      holder.holderSiteId = span.site;
      holder.holderSite = sites_ != nullptr ? sites_->Get(span.site) : nullptr;
      scanner.Scan(base_ + span.start, span.bytes, holder);
      ++totals.blocks;
      totals.blockBytes += span.bytes;
    }
#if defined(_WIN32)
    ForEachWritableSection([&](const uint8_t* data, size_t bytes) {
      pointer_debug::Finding holder = {};
      holder.inGlobals = true;
      holder.holder = reinterpret_cast<uint64_t>(data);
      holder.holderBytes = bytes;
      scanner.Scan(data, bytes, holder);
      totals.globalBytes += bytes;
    });
#endif
    totals.findings = scanner.Findings();
    return totals;
  }

 private:
  // The pages of a guarded block: its run (data pages and the guard page) and the guard page in it.
  struct GuardedRun {
    uint32_t start;
    uint32_t pages;
    uint32_t guardPage;

    bool Holds(uint64_t page) const { return page >= start && page < uint64_t{start} + pages; }
  };

  // A freed block whose pages wait, decommitted, in the quarantine.
  struct Quarantined {
    uint32_t runStart;
    uint32_t runPages;
    uint32_t offset;
    uint32_t requested;
    uint32_t site;
    uint32_t freedSite;
  };

  size_t CommittedBytes() const {
    if (guard_) {
      return size_t{guardCommittedPages_} * kPageBytes;
    }
    return committedPages_ > kFirstPage ? size_t{committedPages_ - kFirstPage} * kPageBytes : 0;
  }

  // Commits pages so that every page below endPage is usable. False when the system is out of memory.
  bool CommitBelow(uint32_t endPage) {
    if (endPage <= committedPages_) {
      return true;
    }
    const uint32_t from = std::max(committedPages_, kFirstPage);
    const uint32_t to = std::min((endPage + kCommitStepPages - 1) / kCommitStepPages * kCommitStepPages, endPage_);
    if (!CommitPages(base_ + size_t{from} * kPageBytes, size_t{to - from} * kPageBytes)) {
      return false;
    }
    committedPages_ = to;
    return true;
  }

  // Guard mode: a run's pages made usable, or given back (no access).
  bool CommitRun(uint32_t start, uint32_t count) {
    if (!CommitPages(base_ + size_t{start} * kPageBytes, size_t{count} * kPageBytes)) {
      return false;
    }
    guardCommittedPages_ += count;
    return true;
  }

  void DecommitRun(uint32_t start, uint32_t count) {
    DecommitPages(base_ + size_t{start} * kPageBytes, size_t{count} * kPageBytes);
    guardCommittedPages_ -= count;
  }

  // The offset of a pointer into the arena; stops the program for one outside it.
  uint32_t OffsetOf(const void* pointer) const {
    if (!Contains(pointer)) {
      Fail("a pointer given back to the native arena is not in it", pointer);
    }
    return static_cast<uint32_t>(static_cast<const uint8_t*>(pointer) - base_);
  }

  // The live block at offset; stops the program when there is none (a double free or a pointer into a block).
  Block& Find(uint32_t offset) {
    const auto found = blocks_.find(offset);
    if (found == blocks_.end()) {
      Fail(QuarantinedAt(offset) != nullptr ? "the native arena's block here was freed (it is in the guard's quarantine)" : "the native arena has no live block here", base_ + offset);
    }
    return found->second;
  }

  // The quarantined block that started at offset, or null.
  const Quarantined* QuarantinedAt(uint32_t offset) const {
    for (auto freed = quarantine_.rbegin(); freed != quarantine_.rend(); ++freed) {
      if (freed->offset == offset) {
        return &*freed;
      }
    }
    return nullptr;
  }

  // The smallest size class holding bytes at alignment, or kLargeClass.
  static uint32_t ClassFor(size_t bytes, size_t alignment) {
    for (uint32_t index = 0; index < kClasses; ++index) {
      if (kClassSizes[index] >= bytes && ClassAlignment(kClassSizes[index]) >= alignment) {
        return index;
      }
    }
    return kLargeClass;
  }

  // Whether the guard puts a block of this size from this site on pages of its own: one small enough, and of those
  // each site's first sampleEvery, then one in sampleEvery.
  bool ShouldGuard(size_t bytes, uint32_t siteId) {
    if (!guard_ || bytes > guardOptions_.maxBytes) {
      return false;
    }
    const uint32_t every = guardOptions_.sampleEvery;
    if (every == 1) {
      return true;
    }
    const uint32_t count = siteId != 0 ? sites_->CountAllocation(siteId) : unsitedAllocations_++;
    return count < every || count % every == 0;
  }

  void* AllocateLocked(size_t bytes, size_t alignment, const Site* site) {
    if (!IsValidAlignment(alignment)) {
      Fail("an allocation asked for an alignment that is not a power of two up to 4096", nullptr);
    }
    if (bytes > reservedBytes_ - kPageBytes) {
      return nullptr;
    }
    const uint32_t siteId = sites_ != nullptr && site != nullptr ? sites_->Intern(*site) : 0;
    const bool guarded = ShouldGuard(bytes, siteId);
    uint32_t sizeClass = kGuardedClass;
    uint32_t capacity = 0;
    uint32_t offset = guarded ? AllocateGuarded(bytes, alignment, &capacity) : 0;
    if (offset == 0) {
      guardStats_.unguardedForRoom += guarded;
      sizeClass = ClassFor(std::max<size_t>(bytes, 1), alignment);
      if (sizeClass != kLargeClass) {
        offset = AllocateSmall(sizeClass);
        capacity = kClassSizes[sizeClass];
      } else {
        const uint32_t pages = static_cast<uint32_t>((std::max<size_t>(bytes, 1) + kPageBytes - 1) / kPageBytes);
        offset = TakePages(pages) * kPageBytes;
        capacity = pages * kPageBytes;
      }
    }
    if (offset == 0) {
      return nullptr;
    }
    blocks_.emplace(offset, Block{static_cast<uint32_t>(bytes), capacity, sizeClass, siteId});
    liveBytes_ += bytes;
    return base_ + offset;
  }

  // A guarded block (the file's head): its offset and its room, or 0 when the arena has no run for it.
  uint32_t AllocateGuarded(size_t bytes, size_t alignment, uint32_t* capacity) {
    const size_t size = std::max<size_t>(bytes, 1);
    const bool atStart = guardOptions_.atStart;
    const size_t room = atStart ? (size + kPageBytes - 1) / kPageBytes * kPageBytes : (size + alignment - 1) / alignment * alignment;
    const uint32_t dataPages = static_cast<uint32_t>((room + kPageBytes - 1) / kPageBytes);
    const uint32_t start = AllocatePages(dataPages + 1, guardTopPage_);
    if (start == 0) {
      return 0;
    }
    const uint32_t dataStart = atStart ? start + 1 : start;
    if (!CommitRun(dataStart, dataPages)) {
      FreePages(start, dataPages + 1);
      return 0;
    }
    const uint32_t offset = atStart ? dataStart * kPageBytes : static_cast<uint32_t>((dataStart + dataPages) * size_t{kPageBytes} - room);
    uint8_t* const data = base_ + size_t{dataStart} * kPageBytes;
    uint8_t* const block = base_ + offset;
    std::memset(data, kCanary, block - data);
    std::memset(block + bytes, kCanary, data + size_t{dataPages} * kPageBytes - (block + bytes));
    *capacity = static_cast<uint32_t>(room);
    ++guardStats_.guardedBlocks;
    guardStats_.guardedBytes += bytes;
    guardStats_.guardedPageBytes += size_t{dataPages + 1} * kPageBytes;
    return offset;
  }

  // A guarded block's pages, from its offset and room.
  GuardedRun RunOf(uint32_t offset, uint32_t room) const {
    const uint32_t dataPages = (room + kPageBytes - 1) / kPageBytes;
    if (guardOptions_.atStart) {
      const uint32_t guardPage = offset / kPageBytes - 1;
      return {guardPage, dataPages + 1, guardPage};
    }
    const uint32_t dataStart = offset / kPageBytes;
    return {dataStart, dataPages + 1, dataStart + dataPages};
  }

  // The bytes of a guarded block's data pages outside the block that are not the canary: the first and last, from the
  // block's start. False when every one is.
  bool BrokenCanary(uint32_t offset, const Block& block, int64_t* first, int64_t* last) const {
    const GuardedRun run = RunOf(offset, block.capacity);
    const uint32_t dataStart = guardOptions_.atStart ? run.start + 1 : run.start;
    const uint8_t* const data = base_ + size_t{dataStart} * kPageBytes;
    const uint8_t* const dataEnd = data + size_t{run.pages - 1} * kPageBytes;
    const uint8_t* const start = base_ + offset;
    const uint8_t* const end = start + block.requested;
    const uint8_t* firstBad = nullptr;
    const uint8_t* lastBad = nullptr;
    for (const auto& [from, to] : {std::pair{data, start}, std::pair{end, dataEnd}}) {
      for (const uint8_t* at = from; at < to; ++at) {
        if (*at != kCanary) {
          firstBad = firstBad != nullptr ? firstBad : at;
          lastBad = at;
        }
      }
    }
    if (firstBad == nullptr) {
      return false;
    }
    *first = firstBad - start;
    *last = lastBad - start;
    return true;
  }

  // A block given back. A guarded block's canary is checked (a broken one is reported), and in guard mode a guarded or
  // large block's pages go into the quarantine. A second free of a block still in the quarantine is reported rather
  // than stopping here, so the report can be made outside the lock.
  std::optional<pointer_debug::GuardReport> FreeLocked(uint32_t offset, const Site* freedAt) {
    std::optional<pointer_debug::GuardReport> report;
    const auto found = blocks_.find(offset);
    if (found == blocks_.end()) {
      if (const Quarantined* freed = QuarantinedAt(offset)) {
        report = MakeReport(pointer_debug::GuardReport::Kind::kFreedTwice, offset, freed->requested, freed->site);
        report->freed = SiteOf(freed->freedSite);
        report->freedAgain = freedAt != nullptr ? *freedAt : Site{};
        return report;
      }
      Fail("the native arena has no live block here", base_ + offset);
    }
    const Block block = found->second;
    blocks_.erase(found);
    liveBytes_ -= block.requested;
    const uint32_t freedSite = guard_ && sites_ != nullptr && freedAt != nullptr ? sites_->Intern(*freedAt) : 0;
    if (block.sizeClass == kGuardedClass) {
      int64_t first = 0;
      int64_t last = 0;
      if (BrokenCanary(offset, block, &first, &last)) {
        report = MakeReport(pointer_debug::GuardReport::Kind::kPaddingWritten, offset, block.requested, block.site);
        report->firstBad = first;
        report->lastBad = last;
        report->freed = freedAt != nullptr ? *freedAt : Site{};
        ++guardStats_.brokenCanaries;
      }
      const GuardedRun run = RunOf(offset, block.capacity);
      --guardStats_.guardedBlocks;
      guardStats_.guardedBytes -= block.requested;
      guardStats_.guardedPageBytes -= size_t{run.pages} * kPageBytes;
      DecommitRun(guardOptions_.atStart ? run.start + 1 : run.start, run.pages - 1);
      Quarantine({run.start, run.pages, offset, block.requested, block.site, freedSite});
      return report;
    }
    if (block.sizeClass == kLargeClass) {
      const uint32_t start = offset / kPageBytes;
      const uint32_t pages = block.capacity / kPageBytes;
      if (!guard_) {
        FreePages(start, pages);
        return report;
      }
      DecommitRun(start, pages);
      Quarantine({start, pages, offset, block.requested, block.site, freedSite});
      return report;
    }
    SizeClass& sizeClass = classes_[block.sizeClass];
    std::memcpy(base_ + offset, &sizeClass.freeList, sizeof(uint32_t));
    sizeClass.freeList = offset;
    return report;
  }

  pointer_debug::GuardReport MakeReport(pointer_debug::GuardReport::Kind kind, uint32_t offset, uint32_t requested, uint32_t site) const {
    pointer_debug::GuardReport report = {};
    report.kind = kind;
    report.blockStart = reinterpret_cast<uint64_t>(base_) + offset;
    report.blockBytes = requested;
    report.allocated = SiteOf(site);
    return report;
  }

  Site SiteOf(uint32_t id) const {
    const Site* site = sites_ != nullptr ? sites_->Get(id) : nullptr;
    return site != nullptr ? *site : Site{};
  }

  void DescribeBlock(uint32_t offset, uint32_t requested, uint32_t site, pointer_debug::AddressInfo& info) const {
    info.blockStart = reinterpret_cast<uint64_t>(base_) + offset;
    info.blockBytes = requested;
    info.site = SiteOf(site);
  }

  // A freed run into the quarantine; the oldest runs leave it, to be used again, once it holds more than its budget.
  void Quarantine(const Quarantined& freed) {
    quarantine_.push_back(freed);
    quarantinePages_ += freed.runPages;
    const uint64_t budget = uint64_t{guardOptions_.quarantineMegabytes} * (1024 * 1024 / kPageBytes);
    while (quarantinePages_ > budget && !quarantine_.empty()) {
      const Quarantined oldest = quarantine_.front();
      quarantine_.pop_front();
      quarantinePages_ -= oldest.runPages;
      FreePages(oldest.runStart, oldest.runPages);
    }
  }

  // A block of size class index: the first free one, else the next one of the class's slab, else a new slab's first.
  uint32_t AllocateSmall(uint32_t index) {
    SizeClass& sizeClass = classes_[index];
    const uint32_t size = kClassSizes[index];
    if (sizeClass.freeList != 0) {
      const uint32_t offset = sizeClass.freeList;
      std::memcpy(&sizeClass.freeList, base_ + offset, sizeof(uint32_t));
      return offset;
    }
    if (sizeClass.end - sizeClass.cursor < size) {
      const uint32_t page = TakePages(kSlabPages);
      if (page == 0) {
        return 0;
      }
      sizeClass.cursor = page * kPageBytes;
      sizeClass.end = sizeClass.cursor + kSlabPages * kPageBytes;
    }
    const uint32_t offset = sizeClass.cursor;
    sizeClass.cursor += size;
    return offset;
  }

  // A run of count pages ready to use: in guard mode committed now (a run is given back to the system when freed),
  // otherwise already committed as the top grew. 0 when the arena is full or out of memory.
  uint32_t TakePages(uint32_t count) {
    const uint32_t start = AllocatePages(count);
    if (start == 0 || !guard_ || CommitRun(start, count)) {
      return start;
    }
    FreePages(start, count);
    return 0;
  }

  // The first page of a run of count pages: the best fitting run given back, else from the top while the run ends
  // below topLimit. 0 when the arena is full or (out of guard mode) memory cannot be committed.
  uint32_t AllocatePages(uint32_t count, uint32_t topLimit = UINT32_MAX) {
    const auto best = freeRunsBySize_.lower_bound({count, 0});
    if (best != freeRunsBySize_.end()) {
      const auto [pages, start] = *best;
      freeRunsBySize_.erase(best);
      freeRunsByStart_.erase(start);
      if (pages > count) {
        AddFreeRun(start + count, pages - count);
      }
      return start;
    }
    const uint32_t end = std::min(endPage_, topLimit);
    if (topPage_ > end || count > end - topPage_ || (!guard_ && !CommitBelow(topPage_ + count))) {
      return 0;
    }
    const uint32_t start = topPage_;
    topPage_ += count;
    return start;
  }

  // A run of pages given back, joined with the free runs on either side; a run that reaches the top lowers it.
  void FreePages(uint32_t start, uint32_t count) {
    const auto next = freeRunsByStart_.find(start + count);
    if (next != freeRunsByStart_.end()) {
      count += next->second;
      RemoveFreeRun(next->first, next->second);
    }
    const auto after = freeRunsByStart_.lower_bound(start);
    if (after != freeRunsByStart_.begin()) {
      const auto previous = std::prev(after);
      if (previous->first + previous->second == start) {
        start = previous->first;
        count += previous->second;
        RemoveFreeRun(previous->first, previous->second);
      }
    }
    if (start + count == topPage_) {
      topPage_ = start;
      return;
    }
    AddFreeRun(start, count);
  }

  void AddFreeRun(uint32_t start, uint32_t count) {
    freeRunsByStart_.emplace(start, count);
    freeRunsBySize_.emplace(count, start);
  }

  void RemoveFreeRun(uint32_t start, uint32_t count) {
    freeRunsBySize_.erase({count, start});
    freeRunsByStart_.erase(start);
  }

  std::mutex mutex_;
  uint8_t* base_ = nullptr;
  uint64_t reservedBytes_ = 0;
  uint32_t endPage_ = 0;              // the last page, never handed out
  uint32_t topPage_ = kFirstPage;     // no page from here up has been handed out
  uint32_t committedPages_ = 0;       // every page below this (from kFirstPage) is committed
  std::map<uint32_t, uint32_t> freeRunsByStart_;             // start page to page count
  std::set<std::pair<uint32_t, uint32_t>> freeRunsBySize_;   // (page count, start page)
  SizeClass classes_[kClasses];
  std::unordered_map<uint32_t, Block> blocks_;               // every live block, by offset
  size_t liveBytes_ = 0;
  SiteTable* sites_ = nullptr;                               // only while blocks remember their sites
  // The guard (Guard): its options, what it holds, the pages it has committed and the freed runs waiting no access.
  bool guard_ = false;
  pointer_debug::GuardOptions guardOptions_;
  pointer_debug::GuardStats guardStats_ = {};
  uint32_t guardCommittedPages_ = 0;
  uint32_t guardTopPage_ = 0;  // guarded runs take no new pages from the top past this
  uint32_t unsitedAllocations_ = 0;
  std::deque<Quarantined> quarantine_;
  uint64_t quarantinePages_ = 0;
};

// The debug fill (memory_fill, native_alloc.h): the byte fresh and freed blocks are filled with, memory_fill::kNone for
// none (the default).
std::atomic<int> g_freshFill = memory_fill::kNone;
std::atomic<int> g_freedFill = memory_fill::kNone;

// block's bytes from `from` up to `to` filled with the fresh fill when one is on; block as given, null staying null.
void* FillFresh(void* block, size_t from, size_t to) {
  const int fill = g_freshFill.load(std::memory_order_relaxed);
  if (fill != memory_fill::kNone && block != nullptr && to > from) {
    std::memset(static_cast<uint8_t*>(block) + from, fill, to - from);
  }
  return block;
}

// A block about to be given back filled with the freed fill when one is on; null does nothing.
void FillFreed(void* pointer) {
  const int fill = g_freedFill.load(std::memory_order_relaxed);
  if (fill != memory_fill::kNone && pointer != nullptr) {
    std::memset(pointer, fill, AllocationSize(pointer));
  }
}

}  // namespace

#if DETIP_NATIVE_POINTER_BITS == 32

namespace {

constexpr uint64_t kArenaBytes = uint64_t{1} << 32;

// The arena, made and reserved on first use and never destroyed. Stops the program when the system refuses the
// reservation.
Arena& TheArena() {
  static Arena* const arena = [] {
    Arena* made = new Arena;
    if (!made->Reserve(kArenaBytes, 0)) {
      Fail("the native arena could not reserve 4 GB of address space", nullptr);
    }
    detail::g_arenaBase = made->Base();
    return made;
  }();
  return *arena;
}

}  // namespace

void* Allocate(size_t bytes, size_t alignment) {
  return FillFresh(TheArena().Allocate(bytes, alignment), 0, bytes);
}

void* Reallocate(void* pointer, size_t bytes, size_t alignment) {
  const size_t before = pointer != nullptr ? TheArena().SizeOf(pointer) : 0;
  return FillFresh(TheArena().Reallocate(pointer, bytes, alignment), before, bytes);
}

void Free(void* pointer) {
  FillFreed(pointer);
  TheArena().Free(pointer);
}

size_t AllocationSize(const void* pointer) {
  return TheArena().SizeOf(pointer);
}

namespace arena {

Stats GetStats() {
  return TheArena().GetStats();
}

void Reserve() {
  TheArena();
}

bool Contains(const void* pointer) {
  return TheArena().Contains(pointer);
}

}  // namespace arena

#else  // DETIP_NATIVE_POINTER_BITS == 64

namespace {

// What sits just before every heap block: the bytes asked for and the alignment it was allocated with.
struct Header {
  size_t requested;
  size_t alignment;
};

constexpr size_t kHeaderRoom = 16;  // the header's room before a block aligned to 16 or less
static_assert(sizeof(Header) <= kHeaderRoom);

std::atomic<size_t> g_liveBlocks = 0;
std::atomic<size_t> g_liveBytes = 0;

// The pointer debug's high arena once it is on, whether its blocks remember their call sites, and the guard it is
// made with (EnableGuard before EnableHighArena), whose frees remember theirs too.
std::atomic<Arena*> g_highArena = nullptr;
bool g_recordSites = false;
bool g_guard = false;
pointer_debug::GuardOptions g_guardOptions;
std::atomic<size_t> g_highOverflows = 0;
bool g_lowMirrorReserved = false;

// The room in front of a block of this alignment: the header's, rounded up to keep the block aligned.
size_t Room(size_t alignment) {
  return std::max(alignment, kHeaderRoom);
}

Header* HeaderOf(const void* pointer) {
  return reinterpret_cast<Header*>(const_cast<uint8_t*>(static_cast<const uint8_t*>(pointer)) - sizeof(Header));
}

void* HeapAllocate(size_t bytes, size_t alignment) {
  if (!IsValidAlignment(alignment)) {
    Fail("an allocation asked for an alignment that is not a power of two up to 4096", nullptr);
  }
  const size_t room = Room(alignment);
  if (bytes > SIZE_MAX - room) {
    return nullptr;
  }
  void* raw = ::operator new(room + bytes, std::align_val_t{room}, std::nothrow);
  if (raw == nullptr) {
    return nullptr;
  }
  uint8_t* block = static_cast<uint8_t*>(raw) + room;
  *HeaderOf(block) = {bytes, alignment};
  ++g_liveBlocks;
  g_liveBytes += bytes;
  return block;
}

void HeapFree(void* pointer) {
  const Header header = *HeaderOf(pointer);
  const size_t room = Room(header.alignment);
  --g_liveBlocks;
  g_liveBytes -= header.requested;
  ::operator delete(static_cast<uint8_t*>(pointer) - room, std::align_val_t{room});
}

// The high arena when pointer lies in it, else null.
Arena* HighArenaOf(const void* pointer) {
  Arena* const high = g_highArena.load(std::memory_order_acquire);
  return high != nullptr && high->Contains(pointer) ? high : nullptr;
}

// The call stack that reached the allocation API, from the caller of this (never inlined, so there is one frame to
// skip); the pointer debug's report skips the API's own frames and its wrappers' (glMemAlloc and kin) by name.
[[gnu::noinline]] Site CaptureSite() {
  Site site = {};
#if defined(_WIN32)
  void* frames[pointer_debug::kSiteFrames] = {};
  const USHORT count = RtlCaptureStackBackTrace(1, pointer_debug::kSiteFrames, frames, nullptr);
  for (USHORT i = 0; i < count; ++i) {
    site.frames[i] = reinterpret_cast<uint64_t>(frames[i]);
  }
#endif
  return site;
}

// A block of the high arena, or null when it is full (the caller then takes one from the heap).
void* HighAllocate(Arena& high, size_t bytes, size_t alignment) {
  if (!g_recordSites) {
    return high.Allocate(bytes, alignment);
  }
  const Site site = CaptureSite();
  return high.Allocate(bytes, alignment, &site);
}

// A block from the high arena when it is on and has room, else from the heap; not filled.
void* UnfilledAllocate(size_t bytes, size_t alignment) {
  if (Arena* const high = g_highArena.load(std::memory_order_acquire)) {
    if (void* block = HighAllocate(*high, bytes, alignment)) {
      return block;
    }
    if (g_highOverflows++ == 0) {
      std::fprintf(stderr, "detip native: the high arena is full; later blocks come from the heap, unchecked\n");
    }
  }
  return HeapAllocate(bytes, alignment);
}

}  // namespace

void* Allocate(size_t bytes, size_t alignment) {
  return FillFresh(UnfilledAllocate(bytes, alignment), 0, bytes);
}

void Free(void* pointer) {
  if (pointer == nullptr) {
    return;
  }
  FillFreed(pointer);
  if (Arena* const high = HighArenaOf(pointer)) {
    if (g_guard && g_recordSites) {
      const Site site = CaptureSite();
      high->Free(pointer, &site);
    } else {
      high->Free(pointer);
    }
    return;
  }
  HeapFree(pointer);
}

void* Reallocate(void* pointer, size_t bytes, size_t alignment) {
  if (pointer == nullptr) {
    return Allocate(bytes, alignment);
  }
  size_t kept;
  if (Arena* const high = HighArenaOf(pointer)) {
    const Site site = g_recordSites ? CaptureSite() : Site{};
    const size_t before = high->SizeOf(pointer);
    if (void* moved = high->Reallocate(pointer, bytes, alignment, g_recordSites ? &site : nullptr)) {
      return FillFresh(moved, before, bytes);
    }
    kept = std::min(high->SizeOf(pointer), bytes);
  } else {
    Header& header = *HeaderOf(pointer);
    if (bytes <= header.requested && header.alignment >= alignment) {
      g_liveBytes -= header.requested - bytes;
      header.requested = bytes;
      return pointer;
    }
    kept = std::min(header.requested, bytes);
  }
  void* moved = Allocate(bytes, alignment);
  if (moved == nullptr) {
    return nullptr;
  }
  std::memcpy(moved, pointer, kept);
  Free(pointer);
  return moved;
}

size_t AllocationSize(const void* pointer) {
  if (Arena* const high = HighArenaOf(pointer)) {
    return high->SizeOf(pointer);
  }
  return HeaderOf(pointer)->requested;
}

namespace arena {

Stats GetStats() {
  Stats stats = {g_liveBlocks.load(), g_liveBytes.load(), 0, 0};
  if (Arena* const high = g_highArena.load(std::memory_order_acquire)) {
    const Stats inHigh = high->GetStats();
    stats.liveBlocks += inHigh.liveBlocks;
    stats.liveBytes += inHigh.liveBytes;
  }
  return stats;
}

void Reserve() {}

bool Contains(const void*) {
  return false;
}

}  // namespace arena

#endif

namespace memory_fill {

void SetFresh(int byte) {
  g_freshFill.store(byte, std::memory_order_relaxed);
}

void SetFreed(int byte) {
  g_freedFill.store(byte, std::memory_order_relaxed);
}

int Fresh() {
  return g_freshFill.load(std::memory_order_relaxed);
}

bool Configure(std::string_view options) {
  // A byte written as one or two hex digits, or kNone when it does not read as one.
  const auto hexByte = [](std::string_view text) {
    if (text.empty() || text.size() > 2) return kNone;
    int value = 0;
    for (const char c : text) {
      const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
      if (digit < 0) return kNone;
      value = value * 16 + digit;
    }
    return value;
  };
  bool allRead = true;
  while (!options.empty()) {
    const size_t comma = options.find(',');
    const std::string_view part = options.substr(0, comma);
    options = comma == std::string_view::npos ? std::string_view() : options.substr(comma + 1);
    int fresh = kNone, freed = kNone;
    if (part == "poison") {
      fresh = kPoison;
    } else if (part == "zero") {
      fresh = 0;
    } else if (part == "freed") {
      freed = kFreed;
    } else if (part.starts_with("fresh=")) {
      fresh = hexByte(part.substr(6));
    } else if (part.starts_with("freed=")) {
      freed = hexByte(part.substr(6));
    }
    if (fresh != kNone) {
      SetFresh(fresh);
    } else if (freed != kNone) {
      SetFreed(freed);
    } else {
      allRead = false;
    }
  }
  return allRead;
}

}  // namespace memory_fill

void* AllocateCleared(size_t bytes, size_t alignment) {
  void* block = Allocate(bytes, alignment);
  if (block != nullptr && bytes != 0) {
    std::memset(block, 0, bytes);
  }
  return block;
}

// ---------------------------------------------------------------------------------------------------------------------
// The pointer debug (native_pointer_debug.h)
// ---------------------------------------------------------------------------------------------------------------------

namespace pointer_debug {

namespace {

static_assert(kHighArenaLow >= 0x8000'0000u && kHighArenaBytes <= 0xC000'0000ull - kHighArenaLow, "the low mirror stays where text, small integers and common floats are not");
static_assert(kHighArenaBase % (64 * 1024) == 0 && kStubTrapBase % (64 * 1024) == 0);

std::atomic<bool> g_stubTraps = false;

#if DETIP_NATIVE_POINTER_BITS == 64 && defined(_WIN32)
// Reserves, with no access, every free part of [at, at + bytes): the low mirror shares the low 4 GB with whatever the
// system put there. True when all of it was free.
bool ReserveFreeParts(uint64_t at, uint64_t bytes) {
  constexpr uint64_t kGranule = 64 * 1024;
  const uint64_t end = at + bytes;
  bool all = true;
  uint64_t address = at;
  while (address < end) {
    MEMORY_BASIC_INFORMATION region = {};
    if (VirtualQuery(reinterpret_cast<void*>(address), &region, sizeof(region)) == 0) {
      return false;
    }
    const uint64_t regionEnd = std::min(reinterpret_cast<uint64_t>(region.BaseAddress) + region.RegionSize, end);
    if (region.State == MEM_FREE) {
      const uint64_t from = (address + kGranule - 1) / kGranule * kGranule;
      const uint64_t to = regionEnd / kGranule * kGranule;
      if (to <= from || VirtualAlloc(reinterpret_cast<void*>(from), static_cast<SIZE_T>(to - from), MEM_RESERVE, PAGE_NOACCESS) == nullptr) {
        all = false;
      }
    } else {
      all = false;
    }
    address = regionEnd;
  }
  return all;
}

#endif

}  // namespace

bool EnableHighArena(bool recordSites) {
#if DETIP_NATIVE_POINTER_BITS == 64
  if (g_highArena.load() != nullptr) {
    return true;
  }
  Arena* const high = new Arena;
  if (!high->Reserve(kHighArenaBytes, kHighArenaBase)) {
    delete high;
    return false;
  }
  if (recordSites) {
    high->RecordSites();
  }
  if (g_guard) {
    high->Guard(g_guardOptions);
  }
  g_recordSites = recordSites;
#if defined(_WIN32)
  g_lowMirrorReserved = ReserveFreeParts(kHighArenaLow, kHighArenaBytes);
#endif
  g_highArena.store(high, std::memory_order_release);
  return true;
#else
  return false;
#endif
}

bool EnableGuard(const GuardOptions& options) {
#if DETIP_NATIVE_POINTER_BITS == 64
  if (g_highArena.load() != nullptr) {
    return g_guard;  // too late: the arena is made already
  }
  g_guard = true;
  g_guardOptions = options;
  return true;
#else
  return false;
#endif
}

bool GuardEnabled() {
#if DETIP_NATIVE_POINTER_BITS == 64
  Arena* const high = g_highArena.load(std::memory_order_acquire);
  return high != nullptr && high->Guarded();
#else
  return false;
#endif
}

GuardStats GetGuardStats() {
#if DETIP_NATIVE_POINTER_BITS == 64
  if (Arena* const high = g_highArena.load(std::memory_order_acquire); high != nullptr && high->Guarded()) {
    return high->GetGuardStats();
  }
#endif
  return {};
}

void SetGuardReportHandler(GuardReportHandler handler) {
  g_guardReportHandler.store(handler);
}

bool HighArenaEnabled() {
#if DETIP_NATIVE_POINTER_BITS == 64
  return g_highArena.load() != nullptr;
#else
  return false;
#endif
}

HighArenaStats GetHighArenaStats() {
  HighArenaStats stats = {};
#if DETIP_NATIVE_POINTER_BITS == 64
  if (Arena* const high = g_highArena.load(std::memory_order_acquire)) {
    const arena::Stats inHigh = high->GetStats();
    stats = {inHigh.liveBlocks, inHigh.liveBytes, high->TopBytes(), inHigh.committedBytes, g_highOverflows.load(), g_lowMirrorReserved};
  }
#endif
  return stats;
}

AddressInfo DescribeAddress(uint64_t address) {
  AddressInfo info;
#if DETIP_NATIVE_POINTER_BITS == 64
  Arena* const high = g_highArena.load(std::memory_order_acquire);
  if (high == nullptr) {
    return info;
  }
  bool lowMirror = false;
  constexpr uint64_t kSignExtended = 0xFFFF'FFFF'0000'0000ull;
  const uint64_t cut = (address & kSignExtended) == kSignExtended ? (address & 0xFFFF'FFFFull) : address;
  if (cut >= kHighArenaLow && cut < kHighArenaLow + kHighArenaBytes) {
    address = kHighArenaBase + (cut - kHighArenaLow);
    lowMirror = true;
  }
  if (!high->Contains(reinterpret_cast<const void*>(address))) {
    if (!lowMirror && address >> 32 == kHighArenaHigh) {
      info.kind = AddressInfo::Kind::kTorn;
      info.high = address;
    }
    return info;
  }
  info = high->Describe(address);
  info.lowMirror = lowMirror;
  info.high = address;
#endif
  return info;
}

ScanTotals Scan(FindingSink sink, void* context) {
#if DETIP_NATIVE_POINTER_BITS == 64
  if (Arena* const high = g_highArena.load(std::memory_order_acquire)) {
    return high->Scan(sink, context);
  }
#endif
  return {};
}

bool ReserveStubTraps() {
  if (g_stubTraps.load()) {
    return true;
  }
  if (ReserveAddressSpace(kStubTrapSlotBytes * kStubTrapSlots, kStubTrapBase) == nullptr) {
    return false;
  }
  g_stubTraps.store(true);
  return true;
}

bool StubTrapsReserved() {
  return g_stubTraps.load();
}

#if defined(_WIN32)
namespace {

std::atomic<StubTrapHandler> g_stubTrapHandler = nullptr;

// A fault in the trap range: the handler told, the slot committed as zeroed memory, the instruction run again.
LONG WINAPI OnStubTrapFault(EXCEPTION_POINTERS* pointers) {
  const EXCEPTION_RECORD& record = *pointers->ExceptionRecord;
  if (record.ExceptionCode != EXCEPTION_ACCESS_VIOLATION || record.NumberParameters < 2) {
    return EXCEPTION_CONTINUE_SEARCH;
  }
  const uint64_t address = record.ExceptionInformation[1];
  uint32_t slot = 0;
  int64_t offset = 0;
  if (!StubTrapSlotOf(address, &slot, &offset)) {
    return EXCEPTION_CONTINUE_SEARCH;
  }
  void* const slotStart = reinterpret_cast<void*>(kStubTrapBase + uint64_t{slot} * kStubTrapSlotBytes);
  if (VirtualAlloc(slotStart, static_cast<SIZE_T>(kStubTrapSlotBytes), MEM_COMMIT, PAGE_READWRITE) == nullptr) {
    return EXCEPTION_CONTINUE_SEARCH;
  }
  if (const StubTrapHandler handler = g_stubTrapHandler.load()) {
    handler(slot, address, reinterpret_cast<uint64_t>(record.ExceptionAddress), record.ExceptionInformation[0] == 1);
  }
  return EXCEPTION_CONTINUE_EXECUTION;
}

}  // namespace
#endif

bool ContinueAfterStubTraps(StubTrapHandler handler) {
#if defined(_WIN32)
  g_stubTrapHandler.store(handler);
  static void* const installed = AddVectoredExceptionHandler(1, OnStubTrapFault);
  return installed != nullptr;
#else
  return false;
#endif
}

void* StubTrapPointer(uint32_t slot) {
  return reinterpret_cast<void*>(kStubTrapBase + uint64_t{slot % kStubTrapSlots} * kStubTrapSlotBytes + kStubTrapSlotBytes / 2);
}

bool StubTrapSlotOf(uint64_t address, uint32_t* slot, int64_t* offset) {
  if (address < kStubTrapBase || address >= kStubTrapBase + kStubTrapSlotBytes * kStubTrapSlots) {
    return false;
  }
  *slot = static_cast<uint32_t>((address - kStubTrapBase) / kStubTrapSlotBytes);
  *offset = static_cast<int64_t>(address - reinterpret_cast<uint64_t>(StubTrapPointer(*slot)));
  return true;
}

}  // namespace pointer_debug

}  // namespace detip::native
