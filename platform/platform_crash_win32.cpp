// Crash reports on Windows (platform_crash.h): an unhandled exception filter hands the crash to a reporter thread made
// at install, which writes the minidump, walks every thread's stack, names its frames and writes the text report. The
// same thread watches the main loop for hangs and writes the same report for one, the program left running.
//
// The reporter runs on a thread of its own so that a crashed thread with no stack left (a stack overflow) is still
// reported, and the minidump is written from outside the thread it describes. It allocates only from a heap of its own,
// so a crash that broke the program's heap does not break the report; what it cannot avoid (the system's dump and
// symbol calls) is bounded by the crashed thread's wait, after which the program ends anyway.

#include "platform/platform_crash.h"

#include <windows.h>
#include <dbghelp.h>
#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <format>
#include <iterator>
#include <mutex>
#include <string>
#include <string_view>

#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::platform {
namespace {

// The exception a fatal C runtime error (abort, a pure virtual call, a bad argument) raises so that it is reported as
// any crash; its one parameter is the error's name.
constexpr DWORD kRuntimeErrorCode = 0xE0DE0001;
// STATUS_HEAP_CORRUPTION, which the system's heap raises when it finds a block's header or a free list broken.
constexpr DWORD kHeapCorruptionCode = 0xC0000374;

constexpr size_t kMaxThreads = 512;
constexpr uint32_t kMaxFrames = 64;
constexpr size_t kTextCapacity = 8u << 20;
// How long the crashed thread waits for the report before the program ends without the rest of it.
constexpr DWORD kReportTimeoutMs = 90'000;
// Hang reports in one run at most, so a program that keeps stalling does not fill the disk.
constexpr uint32_t kMaxHangReports = 4;
// A map symbol farther than this below an address does not name it (the address is in code the map does not list).
constexpr uint64_t kMaxSymbolDistance = 1u << 20;
// Address namers debug tools may add, and the flushers run before a crash's report.
constexpr uint32_t kMaxAddressNamers = 8;
constexpr uint32_t kMaxFlushers = 4;

// ---------------------------------------------------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------------------------------------------------

struct CrashState {
  std::filesystem::path base;
  std::wstring dumpPath;
  std::wstring textPath;
  std::wstring mapPath;
  std::wstring exeFolder;
  CrashDump dump = CrashDump::kSmall;
  uint32_t hangSeconds = 0;

  // The main loop's last frame (GetTickCount64) and its thread, from CrashFrame.
  std::atomic<uint64_t> lastFrame = 0;
  std::atomic<DWORD> frameThread = 0;

  HANDLE heap = nullptr;      // the reporter's own heap
  HANDLE start = nullptr;     // set by the filter: a crash to report
  HANDLE done = nullptr;      // set by the reporter: the report is written
  HANDLE reporter = nullptr;
  DWORD reporterId = 0;

  std::atomic<LONG> crashing = 0;
  EXCEPTION_POINTERS* pointers = nullptr;
  DWORD threadId = 0;

  // The debug tools' address namers (CrashHandlerAddAddressNamer).
  std::atomic<CrashAddressNamer> namers[kMaxAddressNamers] = {};
  std::atomic<uint32_t> namerCount = 0;
  // What CrashHandlerAddFlusher added.
  std::atomic<CrashFlusher> flushers[kMaxFlushers] = {};
  std::atomic<void*> flusherUsers[kMaxFlushers] = {};
  std::atomic<uint32_t> flusherCount = 0;
};

CrashState& State() {
  static CrashState state;
  return state;
}

// ---------------------------------------------------------------------------------------------------------------------
// The report's text, in a buffer of the reporter's heap (formatting into it never allocates)
// ---------------------------------------------------------------------------------------------------------------------

class ReportText {
 public:
  explicit ReportText(HANDLE heap) : heap_(heap), data_(static_cast<char*>(HeapAlloc(heap, 0, kTextCapacity))) {}
  ~ReportText() {
    if (data_ != nullptr) HeapFree(heap_, 0, data_);
  }
  ReportText(const ReportText&) = delete;
  ReportText& operator=(const ReportText&) = delete;

  bool Valid() const { return data_ != nullptr; }

  template <typename... Args>
  void Line(std::format_string<Args...> format, Args&&... args) {
    if (data_ == nullptr || size_ + 2 >= kTextCapacity) return;
    const auto result = std::format_to_n(data_ + size_, static_cast<std::ptrdiff_t>(kTextCapacity - size_ - 2), format, std::forward<Args>(args)...);
    size_ = static_cast<size_t>(result.out - data_);
    data_[size_++] = '\r';
    data_[size_++] = '\n';
  }

  // What was added since the last call, for writing out as it grows.
  std::string_view TakeNew() {
    const std::string_view added(data_ + written_, size_ - written_);
    written_ = size_;
    return added;
  }

  std::string_view All() const { return {data_, size_}; }

 private:
  HANDLE heap_ = nullptr;
  char* data_ = nullptr;
  size_t size_ = 0;
  size_t written_ = 0;
};

void WriteOut(HANDLE file, std::string_view text) {
  if (file == INVALID_HANDLE_VALUE || text.empty()) return;
  DWORD written = 0;
  WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
  FlushFileBuffers(file);
}

// A wide string as UTF-8 in a fixed buffer.
struct Utf8 {
  char text[512] = {};

  explicit Utf8(const wchar_t* wide) {
    if (wide == nullptr || WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, sizeof(text), nullptr, nullptr) == 0) text[0] = 0;
  }
};

const wchar_t* FileNameOf(const wchar_t* path) {
  const wchar_t* name = path;
  for (const wchar_t* c = path; *c != 0; ++c) {
    if (*c == L'\\' || *c == L'/') name = c + 1;
  }
  return name;
}

std::string_view ExceptionName(DWORD code) {
  switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "access violation";
    case EXCEPTION_STACK_OVERFLOW: return "stack overflow";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
    case EXCEPTION_PRIV_INSTRUCTION: return "privileged instruction";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "integer divide by zero";
    case EXCEPTION_INT_OVERFLOW: return "integer overflow";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "array bounds exceeded";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "misaligned data";
    case EXCEPTION_IN_PAGE_ERROR: return "in page error";
    case EXCEPTION_BREAKPOINT: return "breakpoint";
    case EXCEPTION_NONCONTINUABLE_EXCEPTION: return "noncontinuable exception";
    case kHeapCorruptionCode: return "heap corruption (found at this allocation or free, written earlier)";
    case 0xC0000409: return "stack buffer overrun or fast fail";
    case 0xE06D7363: return "C++ exception not caught";
    case kRuntimeErrorCode: return "C runtime error";
    default: return "exception";
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The linker's map: the program's functions by address, for a build with no PDB
// ---------------------------------------------------------------------------------------------------------------------

struct MapSymbol {
  uint64_t address;  // at the map's preferred load address
  const char* name;  // mangled, not terminated
  uint32_t nameLength;
};

bool ParseHex(std::string_view text, uint64_t* value) {
  if (text.empty() || text.size() > 16) return false;
  uint64_t result = 0;
  for (const char c : text) {
    uint32_t digit;
    if (c >= '0' && c <= '9') digit = static_cast<uint32_t>(c - '0');
    else if (c >= 'a' && c <= 'f') digit = static_cast<uint32_t>(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') digit = static_cast<uint32_t>(c - 'A' + 10);
    else return false;
    result = result << 4 | digit;
  }
  *value = result;
  return true;
}

// Reads `detip_native.map` (lld-link's /MAP, the MSVC layout): the preferred load address from its header, then every
// line of its public and static symbols, " <section>:<offset>  <name>  <rva+base> [f] [i]  <object>".
class MapSymbols {
 public:
  bool Load(HANDLE heap, const wchar_t* path) {
    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool read = GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart < (1ll << 31);
    if (read) {
      text_ = static_cast<char*>(HeapAlloc(heap, 0, static_cast<size_t>(size.QuadPart)));
      DWORD got = 0;
      read = text_ != nullptr && ReadFile(file, text_, static_cast<DWORD>(size.QuadPart), &got, nullptr) && got == static_cast<uint64_t>(size.QuadPart);
      length_ = got;
    }
    CloseHandle(file);
    if (!read) return false;

    const std::string_view all(text_, length_);
    constexpr std::string_view kPreferred = "Preferred load address is ";
    const size_t preferred = all.find(kPreferred);
    if (preferred == std::string_view::npos) return false;
    const size_t start = preferred + kPreferred.size();
    if (!ParseHex(all.substr(start, all.find_first_of("\r\n", start) - start), &preferredBase_)) return false;

    size_t lines = 0;
    for (size_t i = 0; i < length_; ++i) lines += text_[i] == '\n';
    symbols_ = static_cast<MapSymbol*>(HeapAlloc(heap, 0, (lines + 1) * sizeof(MapSymbol)));
    if (symbols_ == nullptr) return false;
    size_t at = 0;
    while (at < length_) {
      size_t end = all.find('\n', at);
      if (end == std::string_view::npos) end = length_;
      AddLine(all.substr(at, end - at));
      at = end + 1;
    }
    std::sort(symbols_, symbols_ + count_, [](const MapSymbol& a, const MapSymbol& b) { return a.address < b.address; });
    return count_ != 0;
  }

  uint64_t PreferredBase() const { return preferredBase_; }

  // The symbol at or below the address (at the preferred load address), or null.
  const MapSymbol* Find(uint64_t address) const {
    const MapSymbol* const begin = symbols_;
    const MapSymbol* const above = std::upper_bound(begin, begin + count_, address, [](uint64_t value, const MapSymbol& symbol) { return value < symbol.address; });
    if (above == begin) return nullptr;
    const MapSymbol* symbol = above - 1;
    return address - symbol->address <= kMaxSymbolDistance ? symbol : nullptr;
  }

 private:
  static std::string_view NextToken(std::string_view& line) {
    const size_t start = line.find_first_not_of(" \t\r");
    if (start == std::string_view::npos) {
      line = {};
      return {};
    }
    size_t end = line.find_first_of(" \t\r", start);
    if (end == std::string_view::npos) end = line.size();
    const std::string_view token = line.substr(start, end - start);
    line.remove_prefix(end);
    return token;
  }

  void AddLine(std::string_view line) {
    const std::string_view place = NextToken(line);
    // "0001:00002340": a section and an offset; section 0 holds the linker's absolute symbols.
    if (place.size() != 13 || place[4] != ':' || place.substr(0, 4) == "0000") return;
    const std::string_view name = NextToken(line);
    uint64_t address = 0;
    if (name.empty() || !ParseHex(NextToken(line), &address) || address < preferredBase_) return;
    symbols_[count_++] = {address, name.data(), static_cast<uint32_t>(name.size())};
  }

  char* text_ = nullptr;
  size_t length_ = 0;
  uint64_t preferredBase_ = 0;
  MapSymbol* symbols_ = nullptr;
  size_t count_ = 0;
};

// "module!function+0x12" for the code at rva (back: how far the address named is past the one looked up), or the module
// and an offset when the map has no symbol there.
char* FormatMapName(const MapSymbols& map, uint64_t rva, uint64_t back, const char* module, char* at, char* end) {
  const MapSymbol* symbol = map.Find(map.PreferredBase() + rva);
  if (symbol == nullptr) return std::format_to_n(at, end - at, "{}+0x{:X}", module, rva + back).out;
  char mangled[1024];
  const size_t length = std::min<size_t>(symbol->nameLength, sizeof(mangled) - 1);
  std::copy_n(symbol->name, length, mangled);
  mangled[length] = 0;
  char plain[1024];
  const char* name = UnDecorateSymbolName(mangled, plain, sizeof(plain), UNDNAME_NAME_ONLY) != 0 ? plain : mangled;
  return std::format_to_n(at, end - at, "{}!{}+0x{:X}", module, name, map.PreferredBase() + rva + back - symbol->address).out;
}

// ---------------------------------------------------------------------------------------------------------------------
// Naming an address: the PDB through DbgHelp when the module has one, else the map for the program, else the module's
// exports, else the module and an offset
// ---------------------------------------------------------------------------------------------------------------------

class Symbolizer {
 public:
  void Init(CrashState& state) {
    if (initialised_) {
      SymRefreshModuleList(process_);  // the modules loaded since the last report
      return;
    }
    initialised_ = true;
    process_ = GetCurrentProcess();
    exe_ = reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr));
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
    // The executable's folder only: no symbol server, so nothing is fetched over the network while the program waits.
    symbols_ = SymInitializeW(process_, state.exeFolder.c_str(), TRUE) != FALSE;
    if (symbols_) {
      IMAGEHLP_MODULEW64 module{};
      module.SizeOfStruct = sizeof(module);
      exeHasPdb_ = SymGetModuleInfoW64(process_, exe_, &module) && module.SymType == SymPdb;
    }
    if (!exeHasPdb_) mapLoaded_ = map_.Load(state.heap, state.mapPath.c_str());
  }

  std::string_view Source() const {
    if (exeHasPdb_) return "the program's PDB";
    if (mapLoaded_) return "the program's map";
    return "the modules' exports only (no PDB or map for the program)";
  }

  // The address named in `out`. A return address is named by the call before it (lookup one byte back).
  std::string_view Name(uint64_t address, bool returnAddress, char* out, size_t capacity) {
    const uint64_t lookup = returnAddress ? address - 1 : address;
    HMODULE module = nullptr;
    wchar_t modulePath[MAX_PATH] = L"?";
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(lookup), &module)) {
      GetModuleFileNameW(module, modulePath, MAX_PATH);
    }
    const Utf8 moduleName(FileNameOf(modulePath));
    const uint64_t base = reinterpret_cast<uint64_t>(module);
    char* const end = out + capacity - 1;
    char* at = out;
    if (module == nullptr) {
      at = std::format_to_n(at, end - at, "?").out;
    } else if (base == exe_ && !exeHasPdb_ && mapLoaded_) {
      at = NameFromMap(lookup - base, address - lookup, moduleName.text, at, end);
    } else if (!NameFromDbgHelp(lookup, address - lookup, moduleName.text, &at, end)) {
      at = std::format_to_n(at, end - at, "{}+0x{:X}", moduleName.text, address - base).out;
    }
    *at = 0;
    return {out, static_cast<size_t>(at - out)};
  }

 private:
  char* NameFromMap(uint64_t rva, uint64_t back, const char* module, char* at, char* end) { return FormatMapName(map_, rva, back, module, at, end); }

  bool NameFromDbgHelp(uint64_t lookup, uint64_t back, const char* module, char** at, char* end) {
    if (!symbols_) return false;
    alignas(SYMBOL_INFO) char storage[sizeof(SYMBOL_INFO) + 1024];
    SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(storage);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = 1024;
    DWORD64 displacement = 0;
    if (!SymFromAddr(process_, lookup, &displacement, symbol)) return false;
    *at = std::format_to_n(*at, end - *at, "{}!{}+0x{:X}", module, std::string_view(symbol->Name, symbol->NameLen), displacement + back).out;
    IMAGEHLP_LINE64 line{};
    line.SizeOfStruct = sizeof(line);
    DWORD column = 0;
    if (SymGetLineFromAddr64(process_, lookup, &column, &line) && line.FileName != nullptr) {
      *at = std::format_to_n(*at, end - *at, " ({}:{})", line.FileName, line.LineNumber).out;
    }
    return true;
  }

  HANDLE process_ = nullptr;
  uint64_t exe_ = 0;
  bool initialised_ = false;
  bool symbols_ = false;
  bool exeHasPdb_ = false;
  bool mapLoaded_ = false;
  MapSymbols map_;
};

// ---------------------------------------------------------------------------------------------------------------------
// Stacks
// ---------------------------------------------------------------------------------------------------------------------

struct ThreadStack {
  DWORD id;
  bool crashed;
  char name[128];
  uint32_t frameCount;
  uint64_t frames[kMaxFrames];
};

// What one report is about: a crash (its exception, the program ends after it) or a hang (the main loop's thread, which
// is read like the others and left running).
struct ReportRequest {
  const EXCEPTION_POINTERS* pointers;  // null for a hang
  DWORD threadId;                      // the crashed thread, or the main loop's
  const wchar_t* dumpPath;             // pointers, not strings: a crash's request is made without the program's heap
  const wchar_t* textPath;
};

// One frame up. The unwinder reads the stack directly, so a broken stack can fault: the fault is caught here and ends
// the walk. False at the stack's end or when it cannot go on.
bool UnwindOneFrame(CONTEXT& context) {
  const DWORD64 rsp = context.Rsp;
  __try {
    DWORD64 imageBase = 0;
    if (PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(context.Rip, &imageBase, nullptr)) {
      void* handlerData = nullptr;
      DWORD64 establisher = 0;
      RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, context.Rip, function, &context, &handlerData, &establisher, nullptr);
    } else {
      // A leaf function, or a call into something that is not code: the return address is on top of the stack.
      DWORD64 returnAddress = 0;
      SIZE_T read = 0;
      if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(rsp), &returnAddress, sizeof(returnAddress), &read) || read != sizeof(returnAddress)) return false;
      context.Rip = returnAddress;
      context.Rsp = rsp + sizeof(returnAddress);
    }
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
  return context.Rip != 0 && context.Rsp > rsp;
}

void WalkStack(CONTEXT context, ThreadStack& stack) {
  stack.frameCount = 0;
  do {
    stack.frames[stack.frameCount++] = context.Rip;
  } while (stack.frameCount < kMaxFrames && UnwindOneFrame(context));
}

void ReadThreadName(HANDLE thread, ThreadStack& stack) {
  stack.name[0] = 0;
  PWSTR description = nullptr;
  if (SUCCEEDED(GetThreadDescription(thread, &description)) && description != nullptr) {
    const Utf8 name(description);
    std::copy_n(name.text, sizeof(stack.name) - 1, stack.name);
    stack.name[sizeof(stack.name) - 1] = 0;
    LocalFree(description);
  }
}

// Every thread of the program but the reporter: the crashed one from the exception's context, the others (and a hung
// one) stopped for a moment to read theirs and let go again.
size_t CollectStacks(const CrashState& state, const ReportRequest& request, ThreadStack* stacks) {
  const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return 0;
  const DWORD process = GetCurrentProcessId();
  size_t count = 0;
  THREADENTRY32 entry{};
  entry.dwSize = sizeof(entry);
  for (BOOL more = Thread32First(snapshot, &entry); more && count < kMaxThreads; more = Thread32Next(snapshot, &entry)) {
    if (entry.th32OwnerProcessID != process || entry.th32ThreadID == state.reporterId) continue;
    const HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ThreadID);
    if (thread == nullptr) continue;
    ThreadStack& stack = stacks[count];
    stack.id = entry.th32ThreadID;
    stack.crashed = entry.th32ThreadID == request.threadId;
    ReadThreadName(thread, stack);
    if (stack.crashed && request.pointers != nullptr) {
      WalkStack(*request.pointers->ContextRecord, stack);
      ++count;
    } else if (SuspendThread(thread) != static_cast<DWORD>(-1)) {
      CONTEXT context{};
      context.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
      if (GetThreadContext(thread, &context)) {
        WalkStack(context, stack);
        ++count;
      }
      ResumeThread(thread);
    }
    CloseHandle(thread);
  }
  CloseHandle(snapshot);
  // The crashed (or hung) thread first, the rest in the order the system lists them (rotate, unlike a partition, never allocates).
  ThreadStack* const crashed = std::find_if(stacks, stacks + count, [](const ThreadStack& stack) { return stack.crashed; });
  if (crashed != stacks + count) std::rotate(stacks, crashed, crashed + 1);
  return count;
}

// ---------------------------------------------------------------------------------------------------------------------
// The report
// ---------------------------------------------------------------------------------------------------------------------

MINIDUMP_TYPE DumpType(CrashDump dump) {
  const int common = MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules | MiniDumpWithHandleData;
  if (dump == CrashDump::kFull) return static_cast<MINIDUMP_TYPE>(common | MiniDumpWithFullMemory | MiniDumpWithFullMemoryInfo);
  return static_cast<MINIDUMP_TYPE>(common | MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithDataSegs | MiniDumpWithProcessThreadData);
}

void WriteDump(const CrashState& state, const ReportRequest& request, ReportText& text) {
  if (state.dump == CrashDump::kNone) return;
  const HANDLE file = CreateFileW(request.dumpPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    text.Line("minidump: could not make {} (error {})", Utf8(request.dumpPath).text, GetLastError());
    return;
  }
  MINIDUMP_EXCEPTION_INFORMATION exception{};
  exception.ThreadId = request.threadId;
  exception.ExceptionPointers = const_cast<EXCEPTION_POINTERS*>(request.pointers);
  exception.ClientPointers = FALSE;
  const bool written = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, DumpType(state.dump), request.pointers != nullptr ? &exception : nullptr, nullptr, nullptr) != FALSE;
  const DWORD error = written ? 0 : GetLastError();
  LARGE_INTEGER size{};
  GetFileSizeEx(file, &size);
  CloseHandle(file);
  if (written) {
    text.Line("minidump: {} ({} MB)", Utf8(request.dumpPath).text, (size.QuadPart + (1 << 19)) >> 20);
  } else {
    text.Line("minidump: failed (error 0x{:08X})", static_cast<uint32_t>(error));
  }
}

void WriteException(const ReportRequest& request, Symbolizer& symbolizer, ReportText& text) {
  const EXCEPTION_RECORD& record = *request.pointers->ExceptionRecord;
  const CONTEXT& context = *request.pointers->ContextRecord;
  char where[2048];
  text.Line("crash: {} (0x{:08X}) at 0x{:016X} {}", ExceptionName(record.ExceptionCode), static_cast<uint32_t>(record.ExceptionCode), reinterpret_cast<uint64_t>(record.ExceptionAddress), symbolizer.Name(reinterpret_cast<uint64_t>(record.ExceptionAddress), false, where, sizeof(where)));
  if ((record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || record.ExceptionCode == EXCEPTION_IN_PAGE_ERROR) && record.NumberParameters >= 2) {
    const ULONG_PTR kind = record.ExceptionInformation[0];
    const std::string_view action = kind == 0 ? "reading" : kind == 1 ? "writing" : kind == 8 ? "executing" : "touching";
    text.Line("crash: {} address 0x{:016X}", action, static_cast<uint64_t>(record.ExceptionInformation[1]));
  } else if (record.ExceptionCode == kRuntimeErrorCode && record.NumberParameters >= 1) {
    text.Line("crash: {}", reinterpret_cast<const char*>(record.ExceptionInformation[0]));
  }
  text.Line("crash: on thread {}", request.threadId);
  text.Line("registers: rax {:016X} rbx {:016X} rcx {:016X} rdx {:016X}", context.Rax, context.Rbx, context.Rcx, context.Rdx);
  text.Line("registers: rsi {:016X} rdi {:016X} rbp {:016X} rsp {:016X}", context.Rsi, context.Rdi, context.Rbp, context.Rsp);
  text.Line("registers: r8  {:016X} r9  {:016X} r10 {:016X} r11 {:016X}", context.R8, context.R9, context.R10, context.R11);
  text.Line("registers: r12 {:016X} r13 {:016X} r14 {:016X} r15 {:016X}", context.R12, context.R13, context.R14, context.R15);
  text.Line("registers: rip {:016X} eflags {:08X}", context.Rip, static_cast<uint32_t>(context.EFlags));
}

// What the debug tools' namers know of the faulting address and of each register's value, each with its code
// addresses named.
void WriteAddressNotes(const ReportRequest& request, Symbolizer& symbolizer, ReportText& text) {
  CrashState& state = State();
  const uint32_t namers = std::min(state.namerCount.load(), kMaxAddressNamers);
  if (namers == 0) return;
  const EXCEPTION_RECORD& record = *request.pointers->ExceptionRecord;
  const CONTEXT& context = *request.pointers->ContextRecord;
  const bool access = (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || record.ExceptionCode == EXCEPTION_IN_PAGE_ERROR) && record.NumberParameters >= 2;
  const struct {
    std::string_view name;
    uint64_t value;
  } values[] = {
      {"the address", access ? static_cast<uint64_t>(record.ExceptionInformation[1]) : 0},
      {"rax", context.Rax}, {"rbx", context.Rbx}, {"rcx", context.Rcx}, {"rdx", context.Rdx}, {"rsi", context.Rsi}, {"rdi", context.Rdi}, {"rbp", context.Rbp},
      {"r8", context.R8}, {"r9", context.R9}, {"r10", context.R10}, {"r11", context.R11}, {"r12", context.R12}, {"r13", context.R13}, {"r14", context.R14}, {"r15", context.R15},
  };
  char name[2048];
  for (const auto& value : values) {
    if (value.value == 0) continue;
    for (uint32_t n = 0; n < namers; ++n) {
      const CrashAddressNamer namer = state.namers[n].load();
      CrashAddressNote note = {};
      if (namer == nullptr || !namer(value.value, note)) continue;
      note.text[sizeof(note.text) - 1] = 0;
      text.Line("note: {} 0x{:016X}: {}", value.name, value.value, note.text);
      note.secondText[sizeof(note.secondText) - 1] = 0;
      for (uint32_t c = 0; c < std::min<uint32_t>(note.codeCount, static_cast<uint32_t>(std::size(note.code))); ++c) {
        if (c == note.secondFrom && note.secondText[0] != 0) text.Line("  {}", note.secondText);
        const uint32_t frame = c >= note.secondFrom && note.secondText[0] != 0 ? c - note.secondFrom : c;
        text.Line("  #{:02} {:016X} {}", frame, note.code[c], symbolizer.Name(note.code[c], true, name, sizeof(name)));
      }
      break;
    }
  }
}

void WriteStacks(const ThreadStack* stacks, size_t count, bool hang, Symbolizer& symbolizer, ReportText& text) {
  text.Line("stacks: {} threads, named through {}", count, symbolizer.Source());
  char name[2048];
  for (size_t t = 0; t < count; ++t) {
    const ThreadStack& stack = stacks[t];
    text.Line("thread {}{}{}{}", stack.id, stack.name[0] != 0 ? " " : "", stack.name, !stack.crashed ? "" : hang ? " (not responding)" : " (crashed)");
    for (uint32_t f = 0; f < stack.frameCount; ++f) {
      text.Line("  #{:02} {:016X} {}", f, stack.frames[f], symbolizer.Name(stack.frames[f], f != 0, name, sizeof(name)));
    }
  }
}

// The report into the log, a line at a time, while the log can be taken (the crashed or hung thread may hold it).
void CopyToLog(std::string_view report) {
  while (!report.empty()) {
    const size_t end = report.find('\n');
    std::string_view line = report.substr(0, end);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (!LogTryWrite(LogLevel::kError, line, std::chrono::milliseconds(500))) return;
    report.remove_prefix(end == std::string_view::npos ? report.size() : end + 1);
  }
}

void Report(CrashState& state, const ReportRequest& request, Symbolizer& symbolizer) {
  ReportText text(state.heap);
  if (!text.Valid()) return;
  const HANDLE file = CreateFileW(request.textPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  const bool hang = request.pointers == nullptr;

  // What matters most first, written out as it is known: the exception, the dump, then the stacks.
  symbolizer.Init(state);
  if (hang) {
    text.Line("hang: the main loop's thread {} has finished no frame for {} s; the program goes on", request.threadId, state.hangSeconds);
  } else {
    WriteException(request, symbolizer, text);
    WriteAddressNotes(request, symbolizer, text);
  }
  WriteOut(file, text.TakeNew());
  WriteDump(state, request, text);
  WriteOut(file, text.TakeNew());

  auto* const stacks = static_cast<ThreadStack*>(HeapAlloc(state.heap, 0, sizeof(ThreadStack) * kMaxThreads));
  if (stacks != nullptr) {
    WriteStacks(stacks, CollectStacks(state, request, stacks), hang, symbolizer, text);
    WriteOut(file, text.TakeNew());
    HeapFree(state.heap, 0, stacks);
  }
  if (!hang) text.Line("crash: the program ends with exit code {}", kCrashExitCode);
  WriteOut(file, text.TakeNew());
  if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
  CopyToLog(text.All());
}

std::wstring HangPath(const CrashState& state, uint32_t number, std::wstring_view extension) {
  std::filesystem::path path = state.base;
  path.replace_extension(std::format(L".hang{}{}", number, extension));
  return path.wstring();
}

// Waits for a crash; meanwhile, once a second, looks at the main loop's last frame. A main loop that finished no frame
// for the hang time gets a hang report, once per stall (another after frames come again), kMaxHangReports at most.
DWORD WINAPI ReporterMain(void*) {
  CrashState& state = State();
  Symbolizer symbolizer;
  uint32_t hangReports = 0;
  bool stalled = false;
  for (;;) {
    const DWORD wait = WaitForSingleObject(state.start, state.hangSeconds != 0 ? 1000 : INFINITE);
    if (wait == WAIT_OBJECT_0) break;
    const uint64_t lastFrame = state.lastFrame.load();
    if (state.hangSeconds == 0 || lastFrame == 0) continue;
    const bool late = GetTickCount64() - lastFrame >= state.hangSeconds * 1000ull;
    if (late && !stalled && hangReports < kMaxHangReports) {
      ++hangReports;
      const std::wstring dumpPath = HangPath(state, hangReports, L".dmp");
      const std::wstring textPath = HangPath(state, hangReports, L".txt");
      Report(state, {nullptr, state.frameThread.load(), dumpPath.c_str(), textPath.c_str()}, symbolizer);
    }
    stalled = late;
  }
  // What must not be lost first, while the crashed thread waits.
  for (uint32_t i = 0; i < std::min(state.flusherCount.load(), kMaxFlushers); ++i) {
    if (const CrashFlusher flusher = state.flushers[i].load(); flusher != nullptr) flusher(state.flusherUsers[i].load());
  }
  Report(state, {state.pointers, state.threadId, state.dumpPath.c_str(), state.textPath.c_str()}, symbolizer);
  SetEvent(state.done);
  return 0;
}

LONG WINAPI UnhandledFilter(EXCEPTION_POINTERS* pointers) {
  CrashState& state = State();
  if (state.crashing.exchange(1) != 0) {
    // A second crash: in the reporter itself (the report is as far as it got), or another thread while the first is
    // reported, which waits for the end.
    if (GetCurrentThreadId() == state.reporterId) TerminateProcess(GetCurrentProcess(), kCrashExitCode);
    for (;;) Sleep(INFINITE);
  }
  state.pointers = pointers;
  state.threadId = GetCurrentThreadId();
  SetEvent(state.start);
  WaitForSingleObject(state.done, kReportTimeoutMs);
  TerminateProcess(GetCurrentProcess(), kCrashExitCode);
  return EXCEPTION_EXECUTE_HANDLER;
}

// Heap corruption (0xC0000374) is raised by ntdll inside a handler of its own, which ends the program from there: the
// unhandled exception filter never sees it, and the program would just be gone. A vectored handler runs before any
// frame's handler, so it hands that one to the filter to be reported as any crash. Everything else goes on as usual.
LONG WINAPI FatalVectoredHandler(EXCEPTION_POINTERS* pointers) {
  if (pointers->ExceptionRecord->ExceptionCode != kHeapCorruptionCode) return EXCEPTION_CONTINUE_SEARCH;
  return UnhandledFilter(pointers);
}

[[noreturn]] void RaiseRuntimeError(const char* what) {
  const ULONG_PTR argument = reinterpret_cast<ULONG_PTR>(what);
  RaiseException(kRuntimeErrorCode, EXCEPTION_NONCONTINUABLE, 1, &argument);
  TerminateProcess(GetCurrentProcess(), kCrashExitCode);
  for (;;) Sleep(INFINITE);
}

void OnAbortSignal(int) {
  RaiseRuntimeError("abort (std::terminate, a failed assert or abort itself)");
}

void OnPureCall() {
  RaiseRuntimeError("a pure virtual function called");
}

void OnInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t) {
  RaiseRuntimeError("a bad argument to a C runtime function");
}

}  // namespace

bool CrashHandlerInstall(const CrashOptions& options) {
  CrashState& state = State();
  const std::filesystem::path base = options.reportBase.empty() ? ExecutableFolder() / "detip_native" : options.reportBase;
  state.base = base;
  state.dumpPath = std::filesystem::path(base).replace_extension(".dmp").wstring();
  state.textPath = std::filesystem::path(base).replace_extension(".crash.txt").wstring();
  wchar_t exePath[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, exePath, MAX_PATH);
  state.mapPath = std::filesystem::path(exePath).replace_extension(".map").wstring();
  state.exeFolder = std::filesystem::path(exePath).parent_path().wstring();
  state.dump = options.dump;
  state.hangSeconds = options.hangSeconds;

  if (state.reporter == nullptr) {
    state.heap = HeapCreate(0, 0, 0);
    state.start = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    state.done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (state.heap == nullptr || state.start == nullptr || state.done == nullptr) {
      LogError("platform: the crash handler could not be made (error {})", GetLastError());
      return false;
    }
    state.reporter = CreateThread(nullptr, 1u << 20, ReporterMain, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, &state.reporterId);
    if (state.reporter == nullptr) {
      LogError("platform: the crash reporter's thread could not be made (error {})", GetLastError());
      return false;
    }
    SetThreadDescription(state.reporter, L"crash reporter");
    AddVectoredExceptionHandler(1, FatalVectoredHandler);
  }

  SetUnhandledExceptionFilter(UnhandledFilter);
  // The C runtime's own fatal errors are raised as exceptions so they reach the same report (and abort shows no box).
  std::signal(SIGABRT, OnAbortSignal);
  _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
  _set_purecall_handler(OnPureCall);
  _set_invalid_parameter_handler(OnInvalidParameter);
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);

  const std::string_view dump = options.dump == CrashDump::kFull ? "full" : options.dump == CrashDump::kSmall ? "small" : "no";
  LogInfo("platform: a crash writes {} ({} dump) and {}", Utf8(state.dumpPath.c_str()).text, dump, Utf8(state.textPath.c_str()).text);
  if (options.hangSeconds != 0) LogInfo("platform: a main loop that finishes no frame for {} s writes a hang report", options.hangSeconds);
  return true;
}

void CrashHandlerFrame() {
  CrashState& state = State();
  state.frameThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
  state.lastFrame.store(GetTickCount64(), std::memory_order_relaxed);
}

void CrashHandlerAddFlusher(CrashFlusher flusher, void* user) {
  CrashState& state = State();
  const uint32_t slot = state.flusherCount.load();
  if (slot >= kMaxFlushers) {
    LogWarn("platform: the crash reports take {} flushers at most; one more is left out", kMaxFlushers);
    return;
  }
  state.flusherUsers[slot].store(user);
  state.flushers[slot].store(flusher);
  state.flusherCount.store(slot + 1);
}

void CrashHandlerAddAddressNamer(CrashAddressNamer namer) {
  CrashState& state = State();
  const uint32_t slot = state.namerCount.load();
  if (slot >= kMaxAddressNamers) {
    LogWarn("platform: the crash reports take {} address namers at most; one more is left out", kMaxAddressNamers);
    return;
  }
  state.namers[slot].store(namer);
  state.namerCount.store(slot + 1);
}

std::string_view CodeAddressName(uint64_t address, bool returnAddress, char* out, size_t capacity) {
  const uint64_t lookup = returnAddress ? address - 1 : address;  // a return address: the call before it
  // The map only: DbgHelp belongs to the crash reporter's thread (its calls must not run on two threads at once).
  static std::mutex mutex;
  static MapSymbols map;
  static bool mapLoaded = false;
  static bool mapTried = false;
  std::lock_guard lock(mutex);
  if (!mapTried) {
    mapTried = true;
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    const HANDLE heap = HeapCreate(0, 0, 0);
    mapLoaded = heap != nullptr && map.Load(heap, std::filesystem::path(exePath).replace_extension(".map").wstring().c_str());
  }
  HMODULE module = nullptr;
  wchar_t modulePath[MAX_PATH] = L"?";
  if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(lookup), &module)) {
    GetModuleFileNameW(module, modulePath, MAX_PATH);
  }
  const Utf8 moduleName(FileNameOf(modulePath));
  const uint64_t base = reinterpret_cast<uint64_t>(module);
  char* const end = out + capacity - 1;
  char* at = out;
  if (module == nullptr) {
    at = std::format_to_n(at, end - at, "0x{:X}", address).out;
  } else if (module == GetModuleHandleW(nullptr) && mapLoaded) {
    at = FormatMapName(map, lookup - base, address - lookup, moduleName.text, at, end);
  } else {
    at = std::format_to_n(at, end - at, "{}+0x{:X}", moduleName.text, address - base).out;
  }
  *at = 0;
  return {out, static_cast<size_t>(at - out)};
}

void CrashHandlerTest() {
  LogInfo("platform: crashing on purpose to check the crash reports");
  static volatile uintptr_t address = 0x10;
  *reinterpret_cast<volatile uint32_t*>(address) = 0xDEAD;
  TerminateProcess(GetCurrentProcess(), kCrashExitCode);
  for (;;) Sleep(INFINITE);
}

}  // namespace detip::native::platform
