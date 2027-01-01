#pragma once

// debug pointers, native only: the --pointer-debug option (app/main.cpp; docs/native_pointer_debug.md), which makes two
// classes of bug fail loudly instead of corrupting memory far away:
//
//   stubs   a link stub that returns a pointer gives a trap address (app/stubs/stub_support.h): its first use faults
//           and the crash report names the stub; stubs=report logs each stub's first use with the instruction that
//           made it and goes on (the stub's pointer then zeroed memory, as before), to list them all in one run
//   high    the game's blocks come from the high arena (core/native_pointer_debug.h): a pointer kept in 4 bytes faults
//           at once, and the crash report says which block it was cut from and where that block was allocated
//   scan    every few seconds (scan=<seconds>, 30 unless given) the live blocks and the program's globals are walked for
//           cut and misaligned pointers; each kind of find (the same word of blocks from the same call stack) is
//           logged once, grouped, at most kMaxNewGroups a scan. Turns high on.
//   guard   blocks up to guardmax=<bytes> (64 KB unless given) get pages of their own in the high arena, each with
//           its end against a no access page (guard=start: its start, for underflows), so an overflow faults and the
//           crash report names the block and its call stack; the padding its alignment leaves holds a canary checked
//           when it is freed; freed blocks stay no access in a quarantine (quarantine=<megabytes> of address space,
//           64 unless given), so a use after free faults too. guardsample=<n> (4 unless given) guards a call stack's
//           first n blocks, then one in n, to fit the arena (1 guards every one, more than a garden has room for).
//           Turns high on.
//
// Every 30 s (or the scan's time) a line starting "pointer debug at" gives the frames' times and what the arena and
// the guard hold.
//
// Not part of the original game; nothing of it runs unless asked for.

#include <cstdint>
#include <string_view>

#include "core/native_pointer_debug.h"

namespace detip::native::debug {

struct debugPointersOptions_s {
  bool stubs = false;
  bool stubsReport = false;  // stubs=report: a trap's use is logged and the program goes on
  bool high = false;
  uint32_t scanSeconds = 0;  // 0 for no scan
  bool guard = false;
  pointer_debug::GuardOptions guardOptions;
};

// Reads a list such as "stubs,high,scan", "stubs=report", "scan=10" or "guard=start,guardmax=4096" ("all" for every
// one). False when a part does not read; the parts that did are kept.
bool debugPointersParse(std::string_view list, debugPointersOptions_s* options);

// Turns the high arena (and the guard and the scan) on and logs what is on; call before the game allocates. The stub
// traps are the program's own (app/stubs) and are turned on beside this. False when the high arena could not be
// reserved.
bool debugPointersStart(const debugPointersOptions_s& options);

// The end of each frame (renderDeviceEndFrame): the frame timed, a scan and the summary line when due.
void debugPointersTick();

// A scan now, its finds logged.
void debugPointersScan();

}  // namespace detip::native::debug
