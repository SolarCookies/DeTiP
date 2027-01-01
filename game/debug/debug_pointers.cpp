// debug pointers, native only (debug_pointers.h).

#include "game/debug/debug_pointers.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <format>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/native_pointer_debug.h"
#include "platform/platform_crash.h"
#include "platform/platform_log.h"

namespace detip::native::debug {

namespace {

constexpr uint32_t kDefaultScanSeconds = 30;
// The summary line's interval without a scan.
constexpr uint32_t kDefaultSummarySeconds = 30;
// New kinds of find logged a scan at most; the rest wait for the next.
constexpr size_t kMaxNewGroups = 25;
// Frames of a call stack shown, once the allocation API's own are skipped.
constexpr size_t kShownFrames = 3;
// A 4 byte word pointing inside a block (not at its start) is logged only when it points at a 4 byte aligned place of
// a block no larger than kMaxInteriorTarget and that many blocks show it in one scan: a cut pointer at an object's
// start is near certain, while a hash or a flags word lands inside one of the large asset blocks by chance now and
// then (it is the same value in every block that holds it, and often odd).
constexpr size_t kMinInteriorFinds = 4;
constexpr size_t kMaxInteriorTarget = 64 * 1024;
// A holder (the blocks of one call stack, or one global) with likely finds at more places than this holds data, not
// pointer fields: sample buffers, shadow maps and pools hold floats near 0 that read as arena addresses now and then.
// It is logged once, as one line, rather than a line a place.
constexpr size_t kMaxPlacesPerHolder = 8;

// Functions of the allocation API and its wrappers: a call site's frames in them say nothing of who allocated or freed.
constexpr std::string_view kAllocatorFunctions[] = {"CaptureSite", "HighAllocate", "Allocate", "AllocateCleared", "Reallocate", "New", "NewArray", "glMemAlloc", "glMemAllocCleared", "glMemRealloc", "XMemAlloc", "glMemRegionAlloc", "mePhysicalAlloc", "XPhysicalAlloc", "glMemPhysicalAllocNoWriteCombine", "FreeList_Alloc", "meSectionVirtualAlloc", "Free", "Delete", "DeleteArray", "glMemFree", "glMemPhysicalFree", "XMemFree", "meSectionVirtualFree"};

// A kind of find: the same word (kind and offset) of blocks from the same call stack pointing into blocks from the same
// call stack, at their start or not; for globals, the same address.
struct GroupKey {
  pointer_debug::Finding::Kind kind;
  bool inGlobals;
  bool atStart;
  bool plausible;  // inside a block: at a 4 byte aligned place of a block no larger than kMaxInteriorTarget
  uint32_t holderSite;
  uint64_t where;  // the offset in the block, or the global's address
  uint32_t targetSite;

  auto operator<=>(const GroupKey&) const = default;
};

struct Group {
  pointer_debug::Finding example;  // its sites copied, the scan's pointers do not outlive it
  pointer_debug::Site holderSite;
  pointer_debug::Site targetSite;
  bool hasHolderSite;
  bool hasTargetSite;
  size_t count;     // in the last scan that saw it
  bool reported;
};

// The frames' times between two summary lines (the scan's own time left out).
struct FrameTimes {
  uint64_t frames = 0;
  double totalMs = 0;
  double worstMs = 0;
};

struct State {
  debugPointersOptions_s options;
  bool started = false;
  std::chrono::steady_clock::time_point start;
  std::chrono::steady_clock::time_point nextScan;
  std::chrono::steady_clock::time_point nextSummary;
  std::chrono::steady_clock::time_point frameEnd;  // the last frame's end, after any scan it ran
  FrameTimes frameTimes;
  uint32_t scans = 0;
  std::map<GroupKey, Group> groups;
  std::mutex codeNamesMutex;  // guard reports name code on the freeing thread
  std::unordered_map<uint64_t, std::string> codeNames;
  std::set<std::string> dataHolders;  // holders logged as data
  std::mutex guardReportsMutex;
  std::set<std::string> guardReported;  // the allocation stacks whose broken canary was logged
};

State& TheState() {
  static State state;
  return state;
}

// The part of a code name a reader needs: the function and its offset, without the module and the namespace.
std::string ShortName(std::string_view name) {
  if (const size_t bang = name.find('!'); bang != std::string_view::npos) {
    name.remove_prefix(bang + 1);
  }
  constexpr std::string_view kNamespace = "detip::native::";
  std::string shortName(name);
  for (size_t at = shortName.find(kNamespace); at != std::string::npos; at = shortName.find(kNamespace, at)) {
    shortName.erase(at, kNamespace.size());
  }
  return shortName;
}

// The function a short name names, its last part without template arguments or offset ("glMemAlloc").
std::string_view FunctionOf(std::string_view name) {
  name = name.substr(0, name.find_first_of("<+ "));
  const size_t colons = name.rfind("::");
  return colons == std::string_view::npos ? name : name.substr(colons + 2);
}

const std::string& CodeName(State& state, uint64_t address) {
  std::lock_guard lock(state.codeNamesMutex);
  const auto found = state.codeNames.find(address);
  if (found != state.codeNames.end()) {
    return found->second;
  }
  char text[2048];
  return state.codeNames.emplace(address, ShortName(platform::CodeAddressName(address, true, text, sizeof(text)))).first->second;
}

// A call stack as "caller < its caller < ...", the allocation API's frames left out.
std::string SiteText(State& state, const pointer_debug::Site& site) {
  std::string text;
  size_t shown = 0;
  for (const uint64_t frame : site.frames) {
    if (frame == 0 || shown == kShownFrames) {
      break;
    }
    const std::string& name = CodeName(state, frame);
    if (std::find(std::begin(kAllocatorFunctions), std::end(kAllocatorFunctions), FunctionOf(name)) != std::end(kAllocatorFunctions)) {
      continue;
    }
    text += shown == 0 ? "" : " < ";
    text += name;
    ++shown;
  }
  return text.empty() ? std::string("(no call site)") : text;
}

void OnFinding(const pointer_debug::Finding& finding, void* context) {
  auto& seen = *static_cast<std::map<GroupKey, Group>*>(context);
  const bool plausible = finding.targetOffset % 4 == 0 && finding.targetBytes <= kMaxInteriorTarget;
  const GroupKey key = {finding.kind, finding.inGlobals, finding.targetOffset == 0, plausible, finding.holderSiteId, finding.inGlobals ? finding.holder + finding.offset : finding.offset, finding.targetSiteId};
  auto [entry, added] = seen.try_emplace(key);
  Group& group = entry->second;
  if (added) {
    group.example = finding;
    group.hasHolderSite = finding.holderSite != nullptr;
    group.hasTargetSite = finding.targetSite != nullptr;
    group.holderSite = group.hasHolderSite ? *finding.holderSite : pointer_debug::Site{};
    group.targetSite = group.hasTargetSite ? *finding.targetSite : pointer_debug::Site{};
    group.example.holderSite = nullptr;
    group.example.targetSite = nullptr;
  }
  ++group.count;
}

// Who holds a group's word: the blocks of one call stack (by its frames) or one global (by its name).
std::string HolderName(State& state, const Group& group) {
  if (group.example.inGlobals) {
    char text[2048];
    std::string name = ShortName(platform::CodeAddressName(group.example.holder + group.example.offset, false, text, sizeof(text)));
    return "the global " + name.substr(0, name.rfind('+'));
  }
  return std::format("the blocks from {}", group.hasHolderSite ? SiteText(state, group.holderSite) : "(no call site)");
}

void LogGroup(State& state, const Group& group) {
  const pointer_debug::Finding& example = group.example;
  const bool lowHalf = example.kind == pointer_debug::Finding::Kind::kLowHalf;
  const std::string what = lowHalf ? std::format("4 byte word 0x{:08X} is the low half of 0x{:016X}", example.value, example.target) : std::format("8 byte pointer 0x{:016X} at an offset 4 bytes off its alignment", example.value);
  const std::string into = example.targetOffset == 0 ? std::string("the start of a block") : std::format("+0x{:X} of a block", example.targetOffset);
  std::string where;
  if (example.inGlobals) {
    char text[2048];
    where = std::format("the global at {}", ShortName(platform::CodeAddressName(example.holder + example.offset, false, text, sizeof(text))));
  } else {
    where = std::format("+0x{:X} of {} byte blocks from {}", example.offset, example.holderBytes, group.hasHolderSite ? SiteText(state, group.holderSite) : "(no call site)");
  }
  const std::string target = group.hasTargetSite ? SiteText(state, group.targetSite) : "(no call site)";
  platform::LogWarn("pointer scan: {}: {} ({} found), pointing at {} from {}", where, what, group.count, into, target);
}

// A call stack's frames added to a crash note's code list.
void AddFrames(const pointer_debug::Site& site, platform::CrashAddressNote& note) {
  for (const uint64_t frame : site.frames) {
    if (frame != 0 && note.codeCount < std::size(note.code)) {
      note.code[note.codeCount++] = frame;
    }
  }
}

// Where an address lies against a block, written at `at` without allocating (a crash report asks): "+0x10 in", "0x4
// past the end of" or "0x8 before the start of".
char* WriteRelation(char* at, char* end, uint64_t address, uint64_t blockStart, size_t blockBytes) {
  if (address < blockStart) {
    return std::format_to_n(at, end - at, "0x{:X} before the start of", blockStart - address).out;
  }
  if (address >= blockStart + blockBytes) {
    return std::format_to_n(at, end - at, "0x{:X} past the end of", address - (blockStart + blockBytes)).out;
  }
  return std::format_to_n(at, end - at, "+0x{:X} in", address - blockStart).out;
}

// The crash report's note on an address of the high arena or its low mirror.
bool NameHighAddress(uint64_t address, platform::CrashAddressNote& note) {
  const pointer_debug::AddressInfo info = pointer_debug::DescribeAddress(address);
  if (info.kind == pointer_debug::AddressInfo::Kind::kNone) {
    return false;
  }
  using Kind = pointer_debug::AddressInfo::Kind;
  char* const end = note.text + sizeof(note.text) - 1;
  char* at = note.text;
  if (info.lowMirror) {
    at = std::format_to_n(at, end - at, "the low 32 bits of the high arena address 0x{:016X}: a pointer kept in 4 bytes; ", info.high).out;
  }
  if (info.kind == Kind::kLiveBlock) {
    at = std::format_to_n(at, end - at, "+0x{:X} in a live {} byte block at 0x{:016X}, allocated at", info.high - info.blockStart, info.blockBytes, info.blockStart).out;
    AddFrames(info.site, note);
  } else if (info.kind == Kind::kBesideBlock) {
    const bool after = info.high >= info.blockStart;
    const char* const what = info.inGuardPage ? (after ? "in the guard page after it: an overflow" : "in the guard page before it: an underflow") : (after ? "in the padding its alignment leaves before the guard page: an overflow" : "on its pages before it: an underflow");
    at = WriteRelation(at, end, info.high, info.blockStart, info.blockBytes);
    at = std::format_to_n(at, end - at, " a live {} byte block at 0x{:016X}, {}; allocated at", info.blockBytes, info.blockStart, what).out;
    AddFrames(info.site, note);
  } else if (info.kind == Kind::kFreedBlock) {
    at = WriteRelation(at, end, info.high, info.blockStart, info.blockBytes);
    at = std::format_to_n(at, end - at, " a {} byte block at 0x{:016X} that was freed and kept no access in the guard's quarantine ({} frees since): a use after free; allocated at", info.blockBytes, info.blockStart, info.freesSince).out;
    AddFrames(info.site, note);
    note.secondFrom = note.codeCount;
    std::format_to_n(note.secondText, sizeof(note.secondText) - 1, "freed at");
    AddFrames(info.freedSite, note);
  } else if (info.kind == Kind::kTorn) {
    at = std::format_to_n(at, end - at, "the high arena's high half with a low half outside it: a pointer whose low 4 bytes were written alone (a 4 byte store into an 8 byte pointer), or one read from a freed block (the arena keeps its free list in a freed block's first 4 bytes)").out;
  } else if (info.kind == Kind::kNoBlock) {
    at = std::format_to_n(at, end - at, "in the high arena but in no live block ({})", pointer_debug::GuardEnabled() ? "a freed block that left the guard's quarantine, a size class block freed, or past a size class block's end" : "freed, or past a block's end").out;
  } else {
    at = std::format_to_n(at, end - at, "in the high arena (held by another thread, so not looked up)").out;
  }
  *at = 0;
  return true;
}

// A signed offset from a block's start: "+0x28", "-0x8".
std::string SignedOffset(int64_t offset) {
  return std::format("{}0x{:X}", offset < 0 ? "-" : "+", static_cast<uint64_t>(offset < 0 ? -offset : offset));
}

// A guarded block's broken canary (logged once for each allocation stack) or a second free.
void OnGuardReport(const pointer_debug::GuardReport& report) {
  State& state = TheState();
  const std::string allocated = SiteText(state, report.allocated);
  const std::string freed = SiteText(state, report.freed);
  if (report.kind == pointer_debug::GuardReport::Kind::kFreedTwice) {
    platform::LogError("pointer guard: a {} byte block at 0x{:016X} was freed twice: allocated at {}, freed at {}, freed again at {}", report.blockBytes, report.blockStart, allocated, freed, SiteText(state, report.freedAgain));
    return;
  }
  {
    std::lock_guard lock(state.guardReportsMutex);
    if (!state.guardReported.insert(allocated).second) {
      return;
    }
  }
  const bool past = report.lastBad >= static_cast<int64_t>(report.blockBytes);
  const bool before = report.firstBad < 0;
  const char* const where = past && before ? "before its start and past its end" : past ? "past its end, in the padding its alignment leaves before the guard page" : "before its start, on its pages";
  platform::LogError("pointer guard: a {} byte block at 0x{:016X} was written {} (bytes {} to {} from its start), found when it was freed; allocated at {}, freed at {}", report.blockBytes, report.blockStart, where, SignedOffset(report.firstBad), SignedOffset(report.lastBad), allocated, freed);
}

// A whole number in a part's value, at least min. False when it does not read.
bool ParseNumber(std::string_view value, uint32_t min, uint32_t* number) {
  uint32_t read = 0;
  if (value.empty() || std::from_chars(value.data(), value.data() + value.size(), read).ec != std::errc() || read < min) {
    return false;
  }
  *number = read;
  return true;
}

// The line every summary interval: the frames' times since the last, what the high arena and the guard hold.
void LogSummary(State& state, std::chrono::steady_clock::time_point now) {
  const FrameTimes& times = state.frameTimes;
  const pointer_debug::HighArenaStats high = pointer_debug::GetHighArenaStats();
  std::string guard;
  if (pointer_debug::GuardEnabled()) {
    const pointer_debug::GuardStats stats = pointer_debug::GetGuardStats();
    guard = std::format("; the guard: {} blocks on pages of their own ({} MB asked for, {} MB of pages), {} freed blocks in the quarantine ({} MB), {} left unguarded for want of room, {} broken canaries", stats.guardedBlocks, stats.guardedBytes >> 20, stats.guardedPageBytes >> 20, stats.quarantinedBlocks, stats.quarantinedBytes >> 20, stats.unguardedForRoom, stats.brokenCanaries);
  }
  const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now - state.start).count();
  const double average = times.frames != 0 ? times.totalMs / static_cast<double>(times.frames) : 0.0;
  platform::LogInfo("pointer debug at {} s: {} frames, {:.2f} ms on average, {:.1f} ms at worst; the high arena: {} blocks ({} MB), its top at {} MB, {} MB committed{}", seconds, times.frames, average, times.worstMs, high.liveBlocks, high.liveBytes >> 20, high.topBytes >> 20, high.committedBytes >> 20, guard);
}

}  // namespace

bool debugPointersParse(std::string_view list, debugPointersOptions_s* options) {
  bool read = true;
  while (!list.empty()) {
    const size_t comma = list.find(',');
    std::string_view part = list.substr(0, comma);
    list = comma == std::string_view::npos ? std::string_view() : list.substr(comma + 1);
    std::string_view value;
    if (const size_t equals = part.find('='); equals != std::string_view::npos) {
      value = part.substr(equals + 1);
      part = part.substr(0, equals);
    }
    if (part == "all") {
      options->stubs = true;
      options->high = true;
      options->scanSeconds = kDefaultScanSeconds;
      options->guard = true;
    } else if (part == "guard") {
      if (!value.empty() && value != "start") {
        read = false;
        continue;
      }
      options->guard = true;
      options->high = true;
      options->guardOptions.atStart = value == "start";
    } else if (part == "guardmax" || part == "guardsample" || part == "quarantine") {
      uint32_t& setting = part == "guardmax" ? options->guardOptions.maxBytes : part == "guardsample" ? options->guardOptions.sampleEvery : options->guardOptions.quarantineMegabytes;
      if (!ParseNumber(value, part == "guardsample" ? 1 : 0, &setting)) {
        read = false;
        continue;
      }
      options->guard = true;
      options->high = true;
    } else if (part == "stubs") {
      if (!value.empty() && value != "report") {
        read = false;
        continue;
      }
      options->stubs = true;
      options->stubsReport = value == "report";
    } else if (part == "high") {
      options->high = true;
    } else if (part == "scan") {
      uint32_t seconds = kDefaultScanSeconds;
      if (!value.empty() && (std::from_chars(value.data(), value.data() + value.size(), seconds).ec != std::errc() || seconds == 0)) {
        read = false;
        continue;
      }
      options->high = true;
      options->scanSeconds = seconds;
    } else {
      read = false;
    }
  }
  return read;
}

bool debugPointersStart(const debugPointersOptions_s& options) {
  State& state = TheState();
  state.options = options;
  state.start = std::chrono::steady_clock::now();
  state.nextScan = state.start + std::chrono::seconds(options.scanSeconds);
  state.nextSummary = state.start + std::chrono::seconds(options.scanSeconds != 0 ? options.scanSeconds : kDefaultSummarySeconds);
  if (!options.high && !options.guard) {
    return true;
  }
  if (options.guard && !pointer_debug::EnableGuard(options.guardOptions)) {
    platform::LogError("pointer debug: no guard in 32 bit pointer mode (it lives in the high arena)");
  }
  if (!pointer_debug::EnableHighArena(true)) {
#if DETIP_NATIVE_POINTER_BITS == 32
    platform::LogError("pointer debug: no high arena in 32 bit pointer mode (a Ptr is an offset and cannot be cut); nothing is scanned");
#else
    platform::LogError("pointer debug: the high arena could not be reserved at 0x{:016X}; blocks stay where they were and nothing is scanned", pointer_debug::kHighArenaBase);
#endif
    state.options.scanSeconds = 0;
    return false;
  }
  platform::CrashHandlerAddAddressNamer(NameHighAddress);
  state.started = true;
  const pointer_debug::HighArenaStats stats = pointer_debug::GetHighArenaStats();
  platform::LogInfo("pointer debug: blocks come from the high arena at 0x{:016X} ({} MB), each with its call stack; a pointer cut to 32 bits lands in 0x{:08X} to 0x{:08X}{}", pointer_debug::kHighArenaBase, pointer_debug::kHighArenaBytes >> 20, pointer_debug::kHighArenaLow, pointer_debug::kHighArenaLow + pointer_debug::kHighArenaBytes, stats.lowMirrorReserved ? ", reserved with no access" : ", only partly reserved (some was in use): a cut pointer may not fault");
  if (options.scanSeconds != 0) {
    platform::LogInfo("pointer debug: the blocks and globals are scanned for cut and misaligned pointers every {} s", options.scanSeconds);
  }
  if (pointer_debug::GuardEnabled()) {
    const pointer_debug::GuardOptions& guard = options.guardOptions;
    pointer_debug::SetGuardReportHandler(OnGuardReport);
    const std::string sampled = guard.sampleEvery > 1 ? std::format(" (of those a call stack's first {}, then one in {})", guard.sampleEvery, guard.sampleEvery) : std::string();
    platform::LogInfo("pointer debug: the guard: each block up to {} bytes{} gets pages of its own, its {} against a no access page, and the rest of its pages hold a canary checked when it is freed; freed blocks stay no access until {} MB of address space were freed after them (lines starting \"pointer guard\")", guard.maxBytes, sampled, guard.atStart ? "start" : "end", guard.quarantineMegabytes);
  }
  return true;
}

void debugPointersTick() {
  State& state = TheState();
  if (!state.started) {
    return;
  }
  const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
  if (state.frameEnd != std::chrono::steady_clock::time_point()) {
    const double ms = std::chrono::duration<double, std::milli>(now - state.frameEnd).count();
    ++state.frameTimes.frames;
    state.frameTimes.totalMs += ms;
    state.frameTimes.worstMs = std::max(state.frameTimes.worstMs, ms);
  }
  if (state.options.scanSeconds != 0 && now >= state.nextScan) {
    debugPointersScan();
    state.nextScan = std::chrono::steady_clock::now() + std::chrono::seconds(state.options.scanSeconds);
  }
  if (now >= state.nextSummary) {
    LogSummary(state, now);
    state.frameTimes = {};
    state.nextSummary = now + std::chrono::seconds(state.options.scanSeconds != 0 ? state.options.scanSeconds : kDefaultSummarySeconds);
  }
  state.frameEnd = std::chrono::steady_clock::now();
}

void debugPointersScan() {
  State& state = TheState();
  if (!state.started) {
    return;
  }
  const std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
  std::map<GroupKey, Group> seen;
  const pointer_debug::ScanTotals totals = pointer_debug::Scan(OnFinding, &seen);
  const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();

  // Groups seen before keep their reported mark; the counts are this scan's. A word pointing inside a block waits until
  // enough blocks show it. A holder with likely finds at too many places is data: its groups are logged as one line.
  std::map<std::string, std::vector<Group*>> byHolder;
  for (auto& [key, group] : seen) {
    const bool loggable = key.kind == pointer_debug::Finding::Kind::kMisaligned || key.atStart || (key.plausible && group.count >= kMinInteriorFinds);
    auto [entry, added] = state.groups.try_emplace(key, group);
    entry->second.count = group.count;
    if (loggable) {
      byHolder[HolderName(state, entry->second)].push_back(&entry->second);
    }
  }
  std::vector<Group*> fresh;
  size_t sure = 0;
  for (auto& [holder, groups] : byHolder) {
    if (groups.size() > kMaxPlacesPerHolder || state.dataHolders.contains(holder)) {
      if (state.dataHolders.insert(holder).second) {
        size_t words = 0;
        for (const Group* group : groups) {
          words += group->count;
        }
        platform::LogInfo("pointer scan: {} hold {} words that read as arena addresses at {} places: data rather than pointer fields, not listed one by one", holder, words, groups.size());
      }
      for (Group* group : groups) {
        group->reported = true;
      }
      continue;
    }
    sure += groups.size();
    for (Group* group : groups) {
      if (!group->reported) {
        fresh.push_back(group);
      }
    }
  }
  std::sort(fresh.begin(), fresh.end(), [](const Group* a, const Group* b) { return a->count > b->count; });
  const pointer_debug::HighArenaStats stats = pointer_debug::GetHighArenaStats();
  const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(begin - state.start).count();
  ++state.scans;
  platform::LogInfo("pointer scan {} at {} s: {} blocks ({} MB, the arena's top at {} MB{}) and {} KB of globals in {} ms: {} suspicious words of {} kinds, {} of them likely pointers, {} not logged before", state.scans, seconds, totals.blocks, totals.blockBytes >> 20, stats.topBytes >> 20, stats.overflows != 0 ? std::format(", full {} times", stats.overflows) : std::string(), totals.globalBytes >> 10, took, totals.findings, seen.size(), sure, fresh.size());
  for (size_t i = 0; i < fresh.size() && i < kMaxNewGroups; ++i) {
    LogGroup(state, *fresh[i]);
    fresh[i]->reported = true;
  }
  if (fresh.size() > kMaxNewGroups) {
    platform::LogInfo("pointer scan: {} more kinds wait for the next scans", fresh.size() - kMaxNewGroups);
  }
}

}  // namespace detip::native::debug
