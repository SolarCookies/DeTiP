#include "render/render_log.h"

#include <atomic>
#include <cstdio>
#include <mutex>

namespace detip::native::render {

namespace {

std::atomic<LogSink> g_sink{nullptr};

void WriteStandardError(LogLevel level, std::string_view text) {
  static std::mutex mutex;
  const char* prefix = level == LogLevel::kError ? "error" : level == LogLevel::kWarn ? "warning" : "info";
  std::lock_guard lock(mutex);
  std::fprintf(stderr, "render %s: %.*s\n", prefix, int(text.size()), text.data());
}

}  // namespace

void SetLogSink(LogSink sink) {
  g_sink.store(sink, std::memory_order_release);
}

void LogWrite(LogLevel level, std::string_view text) {
  if (const LogSink sink = g_sink.load(std::memory_order_acquire)) {
    sink(level, text);
  } else {
    WriteStandardError(level, text);
  }
}

}  // namespace detip::native::render
