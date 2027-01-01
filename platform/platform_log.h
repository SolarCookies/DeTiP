#pragma once

// Logging: one line per message, written to the log file (when one is open), the debugger's output window and the
// standard error stream. Every call is safe from any thread; lines from different threads never interleave.
//
//   platform::Log(platform::LogLevel::kInfo, "loaded {} sounds", count);
//   platform::LogWarn("no gamepad in slot {}", user);

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <string_view>

namespace detip::native::platform {

enum class LogLevel : uint8_t { kDebug, kInfo, kWarn, kError };

// Opens (and empties) the log file every later line is also written to. Lines logged before it are kept and written
// at the top of the file. Returns false when the file cannot be made; logging goes on without it.
bool LogOpenFile(const std::filesystem::path& path);
void LogCloseFile();
// The log file opened last (empty when none was).
std::filesystem::path LogFilePath();

// Lines below `level` are dropped. kDebug in debug builds, kInfo otherwise.
void LogSetLevel(LogLevel level);

// Writes one finished line. The formatting helpers below end here.
void LogWrite(LogLevel level, std::string_view text);

// LogWrite for a caller that must not wait for ever (the crash report, platform_crash.h: the crashed thread may hold
// the log): false, with nothing written, when the log stays taken for longer than `wait`.
bool LogTryWrite(LogLevel level, std::string_view text, std::chrono::milliseconds wait);

template <typename... Args>
void Log(LogLevel level, std::format_string<Args...> format, Args&&... args) {
  LogWrite(level, std::format(format, std::forward<Args>(args)...));
}

template <typename... Args>
void LogDebug(std::format_string<Args...> format, Args&&... args) {
  LogWrite(LogLevel::kDebug, std::format(format, std::forward<Args>(args)...));
}

template <typename... Args>
void LogInfo(std::format_string<Args...> format, Args&&... args) {
  LogWrite(LogLevel::kInfo, std::format(format, std::forward<Args>(args)...));
}

template <typename... Args>
void LogWarn(std::format_string<Args...> format, Args&&... args) {
  LogWrite(LogLevel::kWarn, std::format(format, std::forward<Args>(args)...));
}

template <typename... Args>
void LogError(std::format_string<Args...> format, Args&&... args) {
  LogWrite(LogLevel::kError, std::format(format, std::forward<Args>(args)...));
}

// A failed assertion the game reports (the original's RaiseAssertPrivate): logged as an error with where it failed,
// then the debugger is stopped in when one is attached. The game carries on afterwards, as the retail build did.
void ReportAssert(const char* message, const char* file, int32_t line);

}  // namespace detip::native::platform
