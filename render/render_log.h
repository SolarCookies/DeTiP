#pragma once

// The renderer's log lines. The renderer does not depend on the platform layer, so it writes through a sink the
// program sets once at start (the platform's log, when the app wires one); with none set, lines go to standard error.
//
//   render::LogWarn("no texture {:016x} in the install", aid);

#include <cstdint>
#include <format>
#include <string_view>

namespace detip::native::render {

enum class LogLevel : uint8_t { kInfo, kWarn, kError };

using LogSink = void (*)(LogLevel level, std::string_view text);

// Where lines go from now on; null gives standard error back. Set it before the renderer starts.
void SetLogSink(LogSink sink);

void LogWrite(LogLevel level, std::string_view text);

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

}  // namespace detip::native::render
