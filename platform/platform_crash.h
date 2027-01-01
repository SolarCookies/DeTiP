#pragma once

// Crash reports: a crash the program does not handle itself (an access violation, a stack overflow, abort, a pure
// virtual call, a bad argument to the C runtime) is reported before the program ends, so a run nobody watches still
// leaves what is needed to find it:
//
//   <report base>.dmp        a minidump: every thread's stack and registers, the memory they point at, the program's
//                            globals and the modules (or all memory, CrashDump::kFull)
//   <report base>.crash.txt  the exception's code and address, then every thread's stack, its frames named through the
//                            program's PDB when there is one, else through the linker's map beside the executable
//
// The same text goes to the log when the log can take it. The program then ends with kCrashExitCode. Linux and the Switch have
// the text report only, its frames named by the function and by an offset for addr2line.
//
// With a hang time set, a main loop that finishes no frame for that long gets the same report, <report base>.hang<n>.dmp
// and .hang<n>.txt, its thread first, and the program goes on (one report a stall, four in a run at most).
//
// platform::Init installs it with the report base beside the log file (run.log gives run.dmp and run.crash.txt). A
// debugger attached to the program sees the exception first, as without the handler.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace detip::native::platform {

// How much memory a crash's minidump holds.
enum class CrashDump : uint8_t {
  kNone,   // no dump, only the text report
  kSmall,  // the stacks, the memory their words point at, the globals, the modules and the threads' details: a few MB
  kFull,   // every byte of the program's memory: as large as the program was, for a crash the small dump cannot explain
};

struct CrashOptions {
  // The reports are this path with .dmp and .crash.txt in place of its extension. Empty: detip_native beside the
  // executable.
  std::filesystem::path reportBase;
  CrashDump dump = CrashDump::kSmall;
  // Seconds without a frame (PumpEvents) before a hang report; 0 for none.
  uint32_t hangSeconds = 0;
};

// The exit code of a program a crash ended (its report written).
inline constexpr int kCrashExitCode = 5;

// Installs the handler (again with new options when it is already in). False when it cannot be, logged.
bool CrashHandlerInstall(const CrashOptions& options);

// The main loop's frame, for the hang reports: PumpEvents calls it.
void CrashHandlerFrame();

// Crashes the program at once with an access violation (a write to address 0x10), to check the reports.
[[noreturn]] void CrashHandlerTest();

// What a debug tool knows about an address, for a crash report: a line of text and code addresses the report names
// under it (such as the call stack that allocated the block the address lies in), innermost first. The list can hold a
// second stack from code[secondFrom] on, under a line of its own (secondText, such as "freed at"), when that is set.
struct CrashAddressNote {
  char text[512];
  uint64_t code[16];
  uint32_t codeCount;
  uint32_t secondFrom;
  char secondText[64];
};

// Fills note and returns true when the address means something to the tool. Called on the reporter's thread while the
// program is stopped: it must not wait for a lock or allocate from the program's heap.
using CrashAddressNamer = bool (*)(uint64_t address, CrashAddressNote& note);

// Adds a namer (up to eight): a crash report then notes the faulting address and every register value it names.
void CrashHandlerAddAddressNamer(CrashAddressNamer namer);

// A function that writes out what must not be lost when the program crashes (a recording's last frames), run on the
// reporter's thread before the report is written (after it on Linux and the Switch), the crashed thread waiting. Like a namer it must not wait for a lock
// the program may hold for long or allocate from the program's heap. Up to four.
using CrashFlusher = void (*)(void* user);
void CrashHandlerAddFlusher(CrashFlusher flusher, void* user);

// The function or global an address lies in, as the crash reports name it ("module!function+0x12", or the module and
// an offset), written to out. A return address is named by the call before it. For tools that name call sites and
// globals while the program runs; thread safe, and the first call loads the program's map.
std::string_view CodeAddressName(uint64_t address, bool returnAddress, char* out, size_t capacity);

}  // namespace detip::native::platform
