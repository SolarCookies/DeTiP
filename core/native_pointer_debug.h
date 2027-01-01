#pragma once

// DeTiP native: the address ranges and heap walk behind --pointer-debug (game/debug/debug_pointers.h runs them; docs/
// native_pointer_debug.md). Pointers cut to 32 bits, link stubs standing in for objects, overflows and uses after free
// corrupt memory silently in the 64 bit program, and these make them fault or show instead:
//
//   High arena   Every block of the allocation API (native_alloc.h) comes from one range reserved at kHighArenaBase,
//                far above 4 GB, so a pointer kept in 4 bytes loses its high bits and points into the low mirror
//                (kHighArenaLow up), which is reserved with no access: it faults at once instead of working by luck.
//                Each block can remember the call stack that allocated it, for the reports.
//   Scan         The live blocks of the high arena and the program's own globals walked for 32 bit words holding the
//                low half of a high arena address (a pointer kept in a 4 byte slot, an init block written as uint32_t
//                words) and for 8 byte pointers at an offset that is 4 but not 8 byte aligned (a guest layout read as
//                a 64 bit struct).
//   Stub traps   A range of address space reserved with no access, cut into slots: a link stub that returns a pointer
//                gives an address inside a slot of its own (app/stubs/stub_support.h), so using it faults and the
//                crash report names the stub.
//   Guard        Inside the high arena, blocks up to a size (each call stack's first few, then one in a few) get pages
//                of their own with a page of no access right after their end (or before their start), so an overflow
//                faults at its first byte past the block; the bytes a block's alignment leaves between its end and
//                that page hold a canary checked when it is freed. A freed block's pages are given back to the system
//                and stay reserved, no access, in a quarantine for a while, so a use after free faults too.
//
// All of it is off unless turned on, and only in 64 bit pointer mode (in 32 bit mode a Ptr is an offset into the
// arena, which cannot be truncated).

#include <cstddef>
#include <cstdint>

namespace detip::native::pointer_debug {

// The high arena: kHighArenaBytes reserved at kHighArenaBase. Its low 32 bits run from kHighArenaLow (0x80000000) to
// 0xB8000000: no byte of text is above 0x7F, no small integer, positive float or colour without much alpha is there, and
// as a float it is a negative one closer to 0 than 3e-5, which the game hardly ever holds. A 32 bit word there is
// seldom anything but a cut pointer. A cut pointer sign extended (an int32_t widened) lands in the system's half of the
// address space and faults as well.
inline constexpr uint64_t kHighArenaBase = 0x0000'7A00'8000'0000;
inline constexpr uint64_t kHighArenaBytes = 0x3800'0000;  // 896 MB
inline constexpr uint32_t kHighArenaLow = static_cast<uint32_t>(kHighArenaBase);
inline constexpr uint32_t kHighArenaHigh = static_cast<uint32_t>(kHighArenaBase >> 32);

// The stub traps: kStubTrapSlots slots of kStubTrapSlotBytes, a trap pointer in the middle of its slot so a field
// read before or after it stays in the slot.
inline constexpr uint64_t kStubTrapBase = 0x0000'7B00'0000'0000;
inline constexpr uint64_t kStubTrapSlotBytes = 1u << 20;
inline constexpr uint32_t kStubTrapSlots = 16384;

// Call frames remembered for each block's allocation.
inline constexpr uint32_t kSiteFrames = 8;

// An allocation site: the return addresses above the allocation API, innermost first (0 past the last).
struct Site {
  uint64_t frames[kSiteFrames];
};

// Turns the high arena on: from now every Allocate comes from it, a block from before still frees where it came from.
// recordSites makes each block remember its call stack (slower allocations). Reserves the low mirror too. False, and
// nothing changes, in 32 bit pointer mode or when the address space is taken.
bool EnableHighArena(bool recordSites);
bool HighArenaEnabled();

// What the high arena holds and how often it was full (a block from the plain heap instead, not checked).
struct HighArenaStats {
  size_t liveBlocks;
  size_t liveBytes;
  size_t topBytes;       // the arena's used span: its low 32 bit range is kHighArenaLow up to kHighArenaLow + this
  size_t committedBytes;
  size_t overflows;
  bool lowMirrorReserved;
};
HighArenaStats GetHighArenaStats();

// The guard (GuardOptions): which blocks get pages of their own and how long freed ones stay no access.
inline constexpr uint32_t kGuardDefaultMaxBytes = 64 * 1024;
inline constexpr uint32_t kGuardDefaultSampleEvery = 4;
inline constexpr uint32_t kGuardDefaultQuarantineMegabytes = 64;
inline constexpr uint8_t kGuardCanary = 0xFD;

struct GuardOptions {
  // The no access page before each block instead of after it, to catch an underflow.
  bool atStart = false;
  // Larger blocks are not guarded; their pages still go through the quarantine when freed.
  uint32_t maxBytes = kGuardDefaultMaxBytes;
  // Of the blocks small enough, a call stack's first sampleEvery and then one in sampleEvery are guarded; the others
  // come from the size classes as without the guard. 1 guards them all, which a garden has no room for (the arena's
  // address space runs out and loading stalls).
  uint32_t sampleEvery = kGuardDefaultSampleEvery;
  // The address space of freed blocks kept no access before it is used again.
  uint32_t quarantineMegabytes = kGuardDefaultQuarantineMegabytes;
};

// Turns the guard on for the high arena EnableHighArena makes next: call it first. False in 32 bit pointer mode.
bool EnableGuard(const GuardOptions& options);
bool GuardEnabled();

// What the guard holds: live guarded blocks and their pages, the memory every page of the arena has committed, the
// quarantine, the blocks left unguarded because the guard's share of the arena was used up, and the canaries found
// broken.
struct GuardStats {
  size_t guardedBlocks;
  size_t guardedBytes;        // what those blocks were asked for
  size_t guardedPageBytes;    // their pages, the no access ones included (address space)
  size_t committedBytes;      // the memory the whole arena has committed
  size_t quarantinedBlocks;
  size_t quarantinedBytes;    // address space held no access by freed blocks
  size_t unguardedForRoom;
  size_t brokenCanaries;
};
GuardStats GetGuardStats();

// A guarded block whose canary was found broken when it was freed or reallocated (bytes written just past its end, in
// the padding its alignment leaves before the guard page, or just before its start), or a block freed twice.
struct GuardReport {
  enum class Kind : uint8_t { kPaddingWritten, kFreedTwice };
  Kind kind;
  uint64_t blockStart;
  size_t blockBytes;
  int64_t firstBad;     // the first and last broken canary bytes, from the block's start (negative before it)
  int64_t lastBad;
  Site allocated;
  Site freed;           // the free that found it (for kFreedTwice, the first free)
  Site freedAgain;      // kFreedTwice: the second free
};
// Called on the freeing thread, outside the arena's lock (it may log and allocate). The program goes on after a broken
// canary; a second free stops it after the report.
using GuardReportHandler = void (*)(const GuardReport& report);
void SetGuardReportHandler(GuardReportHandler handler);

// What an address is to the high arena: inside a live block (its start, size and site), inside the arena but no live
// block (freed or past an end), or in the low mirror, zero or sign extended (then `high` is the address it was cut
// from, described alike). With the guard on it can also be beside a live guarded block (in its guard page, or in the
// padding its alignment leaves) or in a freed block still in the quarantine.
struct AddressInfo {
  // kTorn: the arena's high half with a low half outside it, a pointer whose low 4 bytes were written alone (a 4 byte
  // store into an 8 byte pointer) or one read from a freed block (whose first 4 bytes the arena's free list takes).
  // kBesideBlock: outside a live guarded block but on its pages (inGuardPage when on the no access one).
  // kFreedBlock: on the pages of a freed block in the quarantine; freedSite is where it was freed.
  enum class Kind : uint8_t { kNone, kLiveBlock, kNoBlock, kBusy, kTorn, kBesideBlock, kFreedBlock };
  Kind kind = Kind::kNone;
  bool lowMirror = false;
  bool inGuardPage = false;
  uint64_t high = 0;
  uint64_t blockStart = 0;
  size_t blockBytes = 0;
  size_t freesSince = 0;  // kFreedBlock: how many blocks went into the quarantine after it
  Site site = {};
  Site freedSite = {};
};
// Never blocks (a crash report calls it): kBusy when another thread holds the arena.
AddressInfo DescribeAddress(uint64_t address);

// One suspicious word the scan found.
struct Finding {
  enum class Kind : uint8_t {
    kLowHalf,     // a 32 bit word equal to the low half of a live block's address, with no high half beside it
    kMisaligned,  // a full 8 byte high arena address at an offset 4 but not 8 byte aligned
  };
  Kind kind;
  bool inGlobals;           // in the program's writable sections rather than a block
  uint64_t holder;          // the block's start (or the section's)
  size_t holderBytes;
  size_t offset;            // of the word in the holder
  uint64_t value;           // the word as found (32 or 64 bits)
  uint64_t target;          // the high arena address it stands for
  size_t targetOffset;      // how far into its block: 0 when it is the block's start, as most pointers are
  size_t targetBytes;       // the size of the block it points into
  const Site* holderSite;   // null for globals or a block with no site
  const Site* targetSite;   // the site of the block the target lies in
  uint32_t holderSiteId;    // 0 when none: the same id is the same call stack
  uint32_t targetSiteId;
};

struct ScanTotals {
  size_t blocks;
  size_t blockBytes;
  size_t globalBytes;
  size_t findings;
};

// Walks every live block of the high arena and the program's writable sections, calling sink for each finding. The
// arena is held for the walk: sink must not use the allocation API (the C++ heap is fine).
using FindingSink = void (*)(const Finding& finding, void* context);
ScanTotals Scan(FindingSink sink, void* context);

// Reserves the stub trap range (no access). False when the address space is taken.
bool ReserveStubTraps();
bool StubTrapsReserved();

// The trap pointer of a slot, and the slot (and the offset from its trap pointer) an address lies in.
void* StubTrapPointer(uint32_t slot);
bool StubTrapSlotOf(uint64_t address, uint32_t* slot, int64_t* offset);

// What a stub trap's first use tells when the program goes on after it: the slot, the address used, the instruction
// that used it and whether it wrote. Called on the faulting thread from inside the fault.
using StubTrapHandler = void (*)(uint32_t slot, uint64_t address, uint64_t instruction, bool write);

// From now a fault in the stub trap range is not a crash: the handler is told, the slot becomes zeroed memory (what a
// stub gave before the traps) and the faulting instruction runs again, so one run lists every stub whose pointer is
// used, each at its first use. False when it cannot be installed (or on a system without it).
bool ContinueAfterStubTraps(StubTrapHandler handler);

}  // namespace detip::native::pointer_debug
