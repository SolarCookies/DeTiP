#include "install/output.h"

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <utility>

namespace detip::install {

namespace {

struct Output {
  std::mutex mutex;
  std::function<void(const std::string&)> take;
  std::string partial;  // what was said of a line not ended yet
};

Output& State() {
  static Output output;
  return output;
}

void Write(std::FILE* console, const char* format, va_list arguments) {
  Output& output = State();
  std::lock_guard lock(output.mutex);
  if (!output.take) {
    std::vfprintf(console, format, arguments);
    std::fflush(console);
    return;
  }
  va_list again;
  va_copy(again, arguments);
  const int length = std::vsnprintf(nullptr, 0, format, again);
  va_end(again);
  if (length <= 0) return;
  std::string text(size_t(length) + 1, '\0');
  std::vsnprintf(text.data(), text.size(), format, arguments);
  text.pop_back();
  output.partial += text;
  for (size_t end = output.partial.find('\n'); end != std::string::npos; end = output.partial.find('\n')) {
    output.take(output.partial.substr(0, end));
    output.partial.erase(0, end + 1);
  }
}

}  // namespace

void SetOutput(std::function<void(const std::string& line)> take) {
  Output& output = State();
  std::lock_guard lock(output.mutex);
  output.take = std::move(take);
  output.partial.clear();
}

void Say(const char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  Write(stdout, format, arguments);
  va_end(arguments);
}

void Complain(const char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  Write(stderr, format, arguments);
  va_end(arguments);
}

}  // namespace detip::install
