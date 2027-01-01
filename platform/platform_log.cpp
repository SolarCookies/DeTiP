#include "platform/platform_log.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__SWITCH__)
#include <switch.h>
#elif defined(__ANDROID__)
#include <android/log.h>
#endif

#include "core/frame_stats.h"

namespace detip::native::platform {
namespace {

#if defined(NDEBUG)
constexpr LogLevel kDefaultLevel = LogLevel::kInfo;
#else
constexpr LogLevel kDefaultLevel = LogLevel::kDebug;
#endif

// Lines kept from before the log file opened, so the file holds the whole run. Bounded, since a program that never
// opens a file would otherwise keep every line.
constexpr size_t kEarlyLinesKept = 4096;

// How long an info or debug line may wait before the next line writes the file out.
constexpr std::chrono::seconds kFlushInterval{1};

struct LogState {
  std::timed_mutex mutex;
  std::ofstream file;
  std::filesystem::path path;  // the file opened last
  bool fileOpened = false;
  std::vector<std::string> earlyLines;
  std::chrono::steady_clock::time_point lastFlush{};
  LogLevel level = kDefaultLevel;
  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
};

LogState& State() {
  static LogState state;
  return state;
}

std::string_view LevelName(LogLevel level) {
  switch (level) {
    case LogLevel::kDebug: return "debug";
    case LogLevel::kInfo: return "info";
    case LogLevel::kWarn: return "warn";
    case LogLevel::kError: return "error";
  }
  return "?";
}

void WriteToDebugger(const std::string& line) {
#if defined(_WIN32)
  OutputDebugStringA(line.c_str());
#elif defined(__SWITCH__)
  svcOutputDebugString(line.c_str(), line.size());  // an emulator shows these in its own log
#elif defined(__ANDROID__)
  __android_log_write(ANDROID_LOG_INFO, "detip", line.c_str());  // the device's log: adb logcat -s detip
#else
  (void)line;
#endif
}

bool DebuggerAttached() {
#if defined(_WIN32)
  return IsDebuggerPresent() != 0;
#else
  return false;
#endif
}

}  // namespace

bool LogOpenFile(const std::filesystem::path& path) {
  LogState& state = State();
  std::lock_guard lock(state.mutex);
  state.file.close();
  state.path = path;
  std::error_code error;
  if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), error);
  state.file.open(path, std::ios::out | std::ios::trunc | std::ios::binary);
  if (!state.file) return false;
  if (!state.fileOpened) {
    for (const std::string& line : state.earlyLines) state.file << line;
    state.earlyLines.clear();
    state.earlyLines.shrink_to_fit();
    state.fileOpened = true;
  }
  state.file.flush();
  return true;
}

void LogCloseFile() {
  LogState& state = State();
  std::lock_guard lock(state.mutex);
  state.file.close();
}

std::filesystem::path LogFilePath() {
  LogState& state = State();
  std::lock_guard lock(state.mutex);
  return state.path;
}

void LogSetLevel(LogLevel level) {
  LogState& state = State();
  std::lock_guard lock(state.mutex);
  state.level = level;
}

namespace {

// One line written with the log already taken.
void WriteLocked(LogState& state, LogLevel level, std::string_view text) {
  if (level < state.level) return;
  const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
  const double seconds = std::chrono::duration<double>(now - state.start).count();
  const std::string line = std::format("[{:10.3f}] [{}] {}\n", seconds, LevelName(level), text);
  std::fputs(line.c_str(), stderr);
  WriteToDebugger(line);
  if (state.file.is_open()) {
    const profile::FileTimeScope time;
    state.file << line;
    // Warnings and errors reach the disk at once, so a crash right after one still leaves it in the file.
    // The rest follow at most once a second: a quiet log that keeps its last lines back looks like a hung program.
    if (level >= LogLevel::kWarn || now - state.lastFlush >= kFlushInterval) {
      state.file.flush();
      state.lastFlush = now;
    }
  } else if (!state.fileOpened && state.earlyLines.size() < kEarlyLinesKept) {
    state.earlyLines.push_back(line);
  }
}

}  // namespace

void LogWrite(LogLevel level, std::string_view text) {
  LogState& state = State();
  std::lock_guard lock(state.mutex);
  WriteLocked(state, level, text);
}

bool LogTryWrite(LogLevel level, std::string_view text, std::chrono::milliseconds wait) {
  LogState& state = State();
  std::unique_lock lock(state.mutex, wait);
  if (!lock.owns_lock()) return false;
  WriteLocked(state, level, text);
  return true;
}

void ReportAssert(const char* message, const char* file, int32_t line) {
  LogWrite(LogLevel::kError, std::format("assert failed: {} ({}:{})", message ? message : "", file ? file : "?", line));
  if (DebuggerAttached()) {
#if defined(_WIN32)
    DebugBreak();
#endif
  }
}

}  // namespace detip::native::platform
