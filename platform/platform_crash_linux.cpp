// Crash reports on Linux (platform_crash.h): a signal the program does not survive (a bad memory access, a bad instruction,
// abort) writes the text report, <report base>.crash.txt beside the log, and ends the program with kCrashExitCode. There is no
// dump of our own: systemd's coredumpctl keeps one where the system is set up for it, which the report's exit does not make.
//
// The report has the signal and the address, the crashed thread's registers and every thread's stack. A frame is named by the
// function it is in, as the linker exported it (CMakeLists.txt, -rdynamic), and by its offset in the program for addr2line:
//
//   c++filt < run.crash.txt
//   addr2line -Cfpie detip_native 0x123456
//
// The other threads are asked for their stacks with a signal of their own (StackSignal), each writing its own down. With a
// hang time set a thread watches the main loop and writes the same report, <report base>.hang<n>.txt, when it stalls.
//
// Everything a report needs is made before a crash: the heap may be the very thing that broke.

#include "platform/platform_crash.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <format>
#include <iterator>
#include <string>
#include <thread>
#include <utility>

#include <dirent.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <sys/syscall.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "platform/platform_thread.h"

namespace detip::native::platform {

namespace {

constexpr int kCrashSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP};
constexpr int kMaxFrames = 64;
constexpr size_t kMaxNamers = 8;
constexpr size_t kMaxFlushers = 4;
constexpr uint32_t kMaxHangReports = 4;
constexpr size_t kSignalStackBytes = 256 * 1024;  // a stack overflow leaves none of the thread's own
constexpr int kStackWaitMs = 200;                 // how long a thread is waited for: one stuck in the system may never answer
constexpr unsigned kReportSeconds = 20;           // a report that hangs itself (a flusher waiting for the crashed thread) ends here

struct Flusher {
  CrashFlusher run;
  void* user;
};

struct State {
  char base[512] = {};  // the reports' path without an extension
  std::array<CrashAddressNamer, kMaxNamers> namers{};
  std::atomic<size_t> namerCount = 0;
  std::array<Flusher, kMaxFlushers> flushers{};
  std::atomic<size_t> flusherCount = 0;
  std::atomic<bool> crashing = false;
  std::atomic<pid_t> mainThread = 0;
  std::atomic<int64_t> lastFrame = 0;  // the main loop's, in steady clock milliseconds; 0 before the first
  uint32_t hangSeconds = 0;
  // The stack a thread asked with StackSignal writes down: one thread at a time.
  std::atomic<pid_t> asked = 0;
  void* frames[kMaxFrames] = {};
  int frameCount = 0;
};

State g_state;
alignas(16) char g_signalStack[kSignalStackBytes];

int StackSignal() {
  return SIGRTMIN + 3;
}

pid_t ThisThread() {
  return static_cast<pid_t>(syscall(SYS_gettid));
}

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The report's file, written a line at a time without the heap.
class Report {
 public:
  explicit Report(const char* path) : file_(open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666)) {}
  ~Report() {
    if (file_ >= 0) close(file_);
  }
  Report(const Report&) = delete;
  Report& operator=(const Report&) = delete;

  template <typename... Args>
  void Line(std::format_string<Args...> format, Args&&... args) {
    char line[1024];
    const auto end = std::format_to_n(line, sizeof(line) - 1, format, std::forward<Args>(args)...).out;
    *end = '\n';
    if (file_ >= 0 && write(file_, line, static_cast<size_t>(end - line) + 1) < 0) file_ = -1;
  }

 private:
  int file_;
};

const char* SignalName(int signal) {
  switch (signal) {
    case SIGSEGV: return "an access to memory that is not the program's";
    case SIGBUS: return "an access to memory that is not there (a file cut short, or a misaligned address)";
    case SIGILL: return "a bad instruction";
    case SIGFPE: return "a division by zero";
    case SIGABRT: return "abort (a check that failed, or an error nothing caught)";
    case SIGTRAP: return "a trap (a check that failed)";
    default: return "an unknown signal";
  }
}

void WriteFrames(Report& report, void* const* frames, int count, int skipped) {
  char name[512];
  for (int i = skipped; i < count; ++i) report.Line("  {}", CodeAddressName(reinterpret_cast<uint64_t>(frames[i]), i > skipped, name, sizeof(name)));
}

// What the kernel tells of a thread: its name, and whether it lets StackSignal through. The graphics driver's threads do not.
struct ThreadStatus {
  char name[32] = {};
  bool answers = true;
};

ThreadStatus ReadThreadStatus(pid_t thread) {
  ThreadStatus status;
  char path[64];
  char text[4096] = {};
  *std::format_to_n(path, sizeof(path) - 1, "/proc/self/task/{}/status", thread).out = 0;
  const int file = open(path, O_RDONLY | O_CLOEXEC);
  if (file < 0) return status;
  const ssize_t length = read(file, text, sizeof(text) - 1);
  close(file);
  if (length <= 0) return status;
  std::sscanf(text, "Name:\t%31[^\n]", status.name);
  unsigned long long blocked = 0;
  if (const char* const line = std::strstr(text, "\nSigBlk:"); line && std::sscanf(line, "\nSigBlk:\t%llx", &blocked) == 1) {
    status.answers = (blocked >> (StackSignal() - 1) & 1) == 0;
  }
  return status;
}

// A thread's stack written down by itself, on its own stack (HandleStackSignal), and waited for.
void WriteThread(Report& report, pid_t thread, const char* what) {
  const ThreadStatus status = ReadThreadStatus(thread);
  report.Line("");
  report.Line("thread {} {}{}", thread, static_cast<const char*>(status.name), what);
  if (!status.answers) {
    report.Line("  (takes no signals)");
    return;
  }
  g_state.frameCount = 0;
  g_state.asked = thread;
  if (syscall(SYS_tgkill, getpid(), thread, StackSignal()) == 0) {
    for (int i = 0; i < kStackWaitMs && g_state.asked != 0; ++i) {
      const timespec wait = {0, 1'000'000};
      nanosleep(&wait, nullptr);
    }
  }
  if (g_state.asked.exchange(0) != 0) {
    report.Line("  (did not answer)");
    return;
  }
  WriteFrames(report, g_state.frames, g_state.frameCount, 2);  // past the handler and the frame the system puts under it
}

// Every thread but `but`, `first` before the others.
void WriteThreads(Report& report, pid_t but, pid_t first, const char* firstIs) {
  if (first != 0 && first != but) WriteThread(report, first, firstIs);
  DIR* const folder = opendir("/proc/self/task");
  if (!folder) return;
  while (const dirent* entry = readdir(folder)) {
    const pid_t thread = static_cast<pid_t>(std::atoi(entry->d_name));
    if (thread > 0 && thread != but && thread != first && thread != ThisThread()) WriteThread(report, thread, "");
  }
  closedir(folder);
}

// What the debug tools know of an address (CrashHandlerAddAddressNamer).
void WriteNotes(Report& report, const char* what, uint64_t address) {
  static CrashAddressNote note;
  char name[512];
  for (size_t i = 0; i < g_state.namerCount; ++i) {
    note = {};
    if (!g_state.namers[i](address, note)) continue;
    report.Line("{} 0x{:X}: {}", what, address, static_cast<const char*>(note.text));
    for (uint32_t c = 0; c < note.codeCount && c < std::size(note.code); ++c) {
      if (note.secondText[0] && c == note.secondFrom) report.Line("    {}", static_cast<const char*>(note.secondText));
      report.Line("    {}", CodeAddressName(note.code[c], true, name, sizeof(name)));
    }
  }
}

void WriteRegisters(Report& report, const ucontext_t& context, uint64_t address) {
  report.Line("");
  WriteNotes(report, "the faulting address", address);
#if defined(__x86_64__)
  constexpr std::pair<const char*, int> kRegisters[] = {{"rax", REG_RAX}, {"rbx", REG_RBX}, {"rcx", REG_RCX}, {"rdx", REG_RDX}, {"rsi", REG_RSI}, {"rdi", REG_RDI}, {"rbp", REG_RBP}, {"rsp", REG_RSP}, {"r8 ", REG_R8}, {"r9 ", REG_R9}, {"r10", REG_R10}, {"r11", REG_R11}, {"r12", REG_R12}, {"r13", REG_R13}, {"r14", REG_R14}, {"r15", REG_R15}, {"rip", REG_RIP}};
  for (const auto& [name, index] : kRegisters) report.Line("{} 0x{:016X}", name, static_cast<uint64_t>(context.uc_mcontext.gregs[index]));
  for (const auto& [name, index] : kRegisters) WriteNotes(report, name, static_cast<uint64_t>(context.uc_mcontext.gregs[index]));
#endif
}

// The report's path, the base with an ending.
template <typename... Args>
void PathOf(char (&path)[600], std::format_string<Args...> ending, Args&&... args) {
  char* const end = std::format_to_n(path, sizeof(path) - 100, "{}", static_cast<const char*>(g_state.base)).out;
  *std::format_to_n(end, 99, ending, std::forward<Args>(args)...).out = 0;
}

void HandleStackSignal(int, siginfo_t*, void*) {
  const int error = errno;
  if (g_state.asked == ThisThread()) {
    g_state.frameCount = backtrace(g_state.frames, kMaxFrames);
    g_state.asked = 0;
  }
  errno = error;
}

void HandleCrash(int signal, siginfo_t* info, void* context) {
  // A crash while reporting one ends the program; another thread's waits for the end the first one brings.
  static std::atomic<pid_t> reporter = 0;
  if (g_state.crashing.exchange(true)) {
    if (reporter == ThisThread()) _exit(kCrashExitCode);
    for (;;) pause();
  }
  reporter = ThisThread();
  ::signal(SIGALRM, SIG_DFL);
  alarm(kReportSeconds);
  char path[600];
  PathOf(path, ".crash.txt");
  const uint64_t address = signal == SIGABRT ? 0 : reinterpret_cast<uint64_t>(info->si_addr);
  {
    Report report(path);
    report.Line("DeTiP crashed: {} (signal {}, code {}), address 0x{:X}", SignalName(signal), signal, info->si_code, address);
    report.Line("");
    report.Line("thread {} (crashed)", ThisThread());
    void* frames[kMaxFrames];
    WriteFrames(report, frames, backtrace(frames, kMaxFrames), 2);
    WriteRegisters(report, *static_cast<const ucontext_t*>(context), address);
    WriteThreads(report, ThisThread(), g_state.mainThread, "");
  }
  // After the report, which is then on the disk whatever these run into.
  for (size_t i = 0; i < g_state.flusherCount; ++i) g_state.flushers[i].run(g_state.flushers[i].user);
  _exit(kCrashExitCode);
}

// The watching thread: a main loop that finished no frame for the hang time gets a report, once a stall.
void WatchForHangs() {
  SetCurrentThreadName("hang watch");
  bool stalled = false;
  for (uint32_t reports = 0; reports < kMaxHangReports;) {
    std::this_thread::sleep_for(std::chrono::seconds(1));
    const int64_t last = g_state.lastFrame;
    const bool late = last != 0 && NowMs() - last >= int64_t(g_state.hangSeconds) * 1000;
    if (late && !stalled && !g_state.crashing) {
      ++reports;
      char path[600];
      PathOf(path, ".hang{}.txt", reports);
      Report report(path);
      report.Line("hang: the main loop has finished no frame for {} s; the program goes on", g_state.hangSeconds);
      WriteThreads(report, ThisThread(), g_state.mainThread, " (not responding)");
      LogError("platform: the main loop has finished no frame for {} s, its stacks are in {}", g_state.hangSeconds, static_cast<const char*>(path));
    }
    stalled = late;
  }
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

bool Handle(int signal, void (*handler)(int, siginfo_t*, void*), int flags) {
  struct sigaction action = {};
  action.sa_sigaction = handler;
  action.sa_flags = SA_SIGINFO | SA_ONSTACK | flags;
  sigemptyset(&action.sa_mask);
  return sigaction(signal, &action, nullptr) == 0;
}

}  // namespace

bool CrashHandlerInstall(const CrashOptions& options) {
  std::set_terminate(LogUncaught);
  std::filesystem::path base = options.reportBase.empty() ? PlayerFolder() / "detip_native" : options.reportBase;
  base.replace_extension();
  std::snprintf(g_state.base, sizeof(g_state.base), "%s", base.c_str());
  void* first[1];
  backtrace(first, 1);  // its first call loads the unwinder, which takes the heap
  const stack_t stack = {.ss_sp = g_signalStack, .ss_flags = 0, .ss_size = sizeof(g_signalStack)};
  bool installed = sigaltstack(&stack, nullptr) == 0 && Handle(StackSignal(), HandleStackSignal, SA_RESTART);
  for (const int signal : kCrashSignals) installed &= Handle(signal, HandleCrash, 0);
  if (!installed) {
    LogWarn("platform: no crash reports: {}", std::strerror(errno));
    return false;
  }
  LogInfo("platform: a crash writes {}.crash.txt", static_cast<const char*>(g_state.base));
  if (std::exchange(g_state.hangSeconds, options.hangSeconds) == 0 && options.hangSeconds != 0) {
    LogInfo("platform: a main loop that finishes no frame for {} s writes a hang report", options.hangSeconds);
    std::thread(WatchForHangs).detach();
  }
  return true;
}

void CrashHandlerFrame() {
  if (g_state.mainThread == 0) g_state.mainThread = ThisThread();
  g_state.lastFrame = NowMs();
}

void CrashHandlerTest() {
  LogInfo("platform: crashing on purpose to check the crash reports");
  static volatile uintptr_t address = 0x10;
  *reinterpret_cast<volatile uint32_t*>(address) = 0xDEAD;
  std::abort();
}

void CrashHandlerAddAddressNamer(CrashAddressNamer namer) {
  if (g_state.namerCount < kMaxNamers) {
    g_state.namers[g_state.namerCount] = namer;
    ++g_state.namerCount;
  }
}

void CrashHandlerAddFlusher(CrashFlusher flusher, void* user) {
  if (g_state.flusherCount < kMaxFlushers) {
    g_state.flushers[g_state.flusherCount] = {flusher, user};
    ++g_state.flusherCount;
  }
}

std::string_view CodeAddressName(uint64_t address, bool returnAddress, char* out, size_t capacity) {
  const uint64_t code = address - (returnAddress && address != 0 ? 1 : 0);  // the call is what comes before its return
  const ptrdiff_t room = static_cast<ptrdiff_t>(capacity - 1);
  Dl_info info = {};
  char* end = out;
  if (dladdr(reinterpret_cast<const void*>(code), &info) == 0 || !info.dli_fname) {
    end = std::format_to_n(out, room, "0x{:X}", address).out;
  } else {
    const char* const slash = std::strrchr(info.dli_fname, '/');
    const char* const module = slash ? slash + 1 : info.dli_fname;
    const uint64_t offset = code - reinterpret_cast<uint64_t>(info.dli_fbase);
    if (info.dli_sname) {
      end = std::format_to_n(out, room, "{}+0x{:X} {}+0x{:X}", module, offset, info.dli_sname, code - reinterpret_cast<uint64_t>(info.dli_saddr)).out;
    } else {
      end = std::format_to_n(out, room, "{}+0x{:X}", module, offset).out;
    }
  }
  *end = 0;
  return {out, static_cast<size_t>(end - out)};
}

}  // namespace detip::native::platform
