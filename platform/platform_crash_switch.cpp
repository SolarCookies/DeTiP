// Crash reports on the Switch (platform_crash.h): libnx calls the program's exception handler on a stack of its own when a
// thread faults or aborts. The report is the text one only, <report base>.crash.txt beside the log: the exception, the
// registers and the thread's call stack, each address in the program as its offset, which addr2line reads against the
// build's own detip_native.elf:
//
//   aarch64-none-elf-addr2line -Cfpie detip_native.elf 0x123456 0x23456A
//
// The program is built with frame pointers for this (cmake/switch.cmake). The console then ends the program with a report of
// its own. There are no hang reports here.

#include "platform/platform_crash.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <format>
#include <iterator>
#include <string>

#include <fcntl.h>
#include <switch.h>
#include <unistd.h>

#include "platform/platform_files.h"
#include "platform/platform_log.h"

extern "C" {
extern char __start__[];     // the program's first and last byte (libnx's switch.ld)
extern char __rodata_start[];

alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
void __libnx_exception_handler(ThreadExceptionDump* dump);
}

namespace detip::native::platform {

namespace {

constexpr size_t kMaxFrames = 64;
constexpr size_t kMaxNamers = 8;
constexpr size_t kMaxFlushers = 4;

struct Flusher {
  CrashFlusher run;
  void* user;
};

// Filled before a crash, only read in one: the heap may be the very thing that broke.
char g_path[512];
std::array<CrashAddressNamer, kMaxNamers> g_namers;
std::atomic<size_t> g_namerCount = 0;
std::array<Flusher, kMaxFlushers> g_flushers;
std::atomic<size_t> g_flusherCount = 0;
std::atomic<bool> g_reporting = false;

// The report's file, written a line at a time without the heap.
class Report {
 public:
  explicit Report(const char* path) : file_(path[0] ? open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666) : -1) {}
  ~Report() {
    if (file_ >= 0) close(file_);
  }

  template <typename... Args>
  void Line(std::format_string<Args...> format, Args&&... args) {
    char line[640];
    const auto end = std::format_to_n(line, sizeof(line) - 1, format, std::forward<Args>(args)...).out;
    *end = '\n';
    if (file_ >= 0) write(file_, line, static_cast<size_t>(end - line) + 1);
  }

 private:
  int file_;
};

const char* ExceptionName(uint32_t description) {
  switch (description) {
    case ThreadExceptionDesc_InstructionAbort: return "a jump to an address without code";
    case ThreadExceptionDesc_MisalignedPC: return "a jump to a misaligned address";
    case ThreadExceptionDesc_MisalignedSP: return "a misaligned stack";
    case ThreadExceptionDesc_SError: return "a system error";
    case ThreadExceptionDesc_BadSVC: return "a bad system call";
    case ThreadExceptionDesc_Trap: return "a trap (abort, or a check that failed)";
    case ThreadExceptionDesc_Other: return "an access to memory that is not the program's, or an abort";
    default: return "an unknown exception";
  }
}

// Whether the 16 bytes at an address can be read, so a broken frame pointer ends the stack rather than the report.
bool Readable(uint64_t address) {
  MemoryInfo info;
  u32 page = 0;
  return address % sizeof(uint64_t) == 0 && R_SUCCEEDED(svcQueryMemory(&info, &page, address)) && (info.perm & Perm_R) && address + 16 <= info.addr + info.size;
}

void WriteStack(Report& report, const ThreadExceptionDump& dump) {
  char name[96];
  report.Line("  {}", CodeAddressName(dump.pc.x, false, name, sizeof(name)));
  report.Line("  {}  (link register)", CodeAddressName(dump.lr.x, true, name, sizeof(name)));
  uint64_t frame = dump.fp.x;
  for (size_t i = 0; i < kMaxFrames && Readable(frame); ++i) {
    const auto* const words = reinterpret_cast<const uint64_t*>(frame);
    if (words[1] == 0) break;
    report.Line("  {}", CodeAddressName(words[1], true, name, sizeof(name)));
    if (words[0] <= frame) break;  // frames go up the stack
    frame = words[0];
  }
}

// What the debug tools know of an address (CrashHandlerAddAddressNamer).
void WriteNotes(Report& report, const char* what, uint64_t address) {
  static CrashAddressNote note;
  char name[96];
  for (size_t i = 0; i < g_namerCount; ++i) {
    note = {};
    if (!g_namers[i](address, note)) continue;
    report.Line("{} 0x{:X}: {}", what, address, note.text);
    for (uint32_t c = 0; c < note.codeCount && c < std::size(note.code); ++c) {
      if (note.secondText[0] && c == note.secondFrom) report.Line("    {}", note.secondText);
      report.Line("    {}", CodeAddressName(note.code[c], true, name, sizeof(name)));
    }
  }
}

void WriteReport(const ThreadExceptionDump& dump) {
  Report report(g_path);
  report.Line("DeTiP crashed: {} (description 0x{:X}, syndrome 0x{:X}), address 0x{:X}", ExceptionName(dump.error_desc), dump.error_desc, dump.esr, dump.far.x);
  report.Line("The program starts at 0x{:X}; addresses in it are offsets for addr2line and detip_native.elf.", reinterpret_cast<uint64_t>(__start__));
  report.Line("");
  report.Line("The thread's stack, innermost first:");
  WriteStack(report, dump);
  report.Line("");
  for (size_t i = 0; i < std::size(dump.cpu_gprs); ++i) report.Line("x{:<2} 0x{:016X}", i, dump.cpu_gprs[i].x);
  report.Line("fp  0x{:016X}", dump.fp.x);
  report.Line("lr  0x{:016X}", dump.lr.x);
  report.Line("sp  0x{:016X}", dump.sp.x);
  report.Line("pc  0x{:016X}", dump.pc.x);
  report.Line("");
  WriteNotes(report, "the faulting address", dump.far.x);
  for (const CpuRegister& value : dump.cpu_gprs) WriteNotes(report, "a register's value", value.x);
}

// An error nothing caught, named in the log before the abort's report.
[[noreturn]] void LogUncaught() {
  if (const std::exception_ptr error = std::current_exception()) {
    try {
      std::rethrow_exception(error);
    } catch (const std::exception& known) {
      LogError("platform: an error nothing caught ends the program: {}", known.what());
    } catch (...) {
      LogError("platform: an error nothing caught ends the program");
    }
  }
  std::abort();
}

}  // namespace

bool CrashHandlerInstall(const CrashOptions& options) {
  std::set_terminate(LogUncaught);
  std::filesystem::path path = options.reportBase.empty() ? PlayerFolder() / "detip_native" : options.reportBase;
  path.replace_extension(".crash.txt");
  std::snprintf(g_path, sizeof(g_path), "%s", path.string().c_str());
  LogInfo("platform: a crash writes {}{}", g_path, options.hangSeconds != 0 ? "; there are no hang reports on this system" : "");
  return true;
}

void CrashHandlerFrame() {}

void CrashHandlerTest() {
  LogInfo("platform: crashing on purpose to check the crash reports");
  static volatile uintptr_t address = 0x10;
  *reinterpret_cast<volatile uint32_t*>(address) = 0xDEAD;
  std::abort();
}

void CrashHandlerAddAddressNamer(CrashAddressNamer namer) {
  if (g_namerCount < kMaxNamers) {
    g_namers[g_namerCount] = namer;
    ++g_namerCount;
  }
}

void CrashHandlerAddFlusher(CrashFlusher flusher, void* user) {
  if (g_flusherCount < kMaxFlushers) {
    g_flushers[g_flusherCount] = {flusher, user};
    ++g_flusherCount;
  }
}

std::string_view CodeAddressName(uint64_t address, bool returnAddress, char* out, size_t capacity) {
  const uint64_t start = reinterpret_cast<uint64_t>(__start__);
  const uint64_t end = reinterpret_cast<uint64_t>(__rodata_start);
  const bool inside = address >= start && address < end;
  // The call is the instruction before the one it returns to.
  const auto result = inside ? std::format_to_n(out, static_cast<std::ptrdiff_t>(capacity - 1), "detip_native+0x{:X}", address - start - (returnAddress ? 4 : 0)) : std::format_to_n(out, static_cast<std::ptrdiff_t>(capacity - 1), "0x{:X}", address);
  *result.out = 0;
  return {out, static_cast<size_t>(result.out - out)};
}

}  // namespace detip::native::platform

void __libnx_exception_handler(ThreadExceptionDump* dump) {
  using namespace detip::native::platform;
  // A crash while reporting one, or a second thread's: the console ends the program.
  if (g_reporting.exchange(true)) return;
  WriteReport(*dump);
  // After the report, which is then on the card whatever these run into.
  for (size_t i = 0; i < g_flusherCount; ++i) g_flushers[i].run(g_flushers[i].user);
}
