// debug drop, native only (debug_drop.h).

#include "game/debug/debug_drop.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "game/debug/debug_number.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"
#include "platform/platform_window.h"

namespace detip::native::debug {

namespace {

struct Drop {
  platform::Ticks at = 0;  // on the game clock
  std::filesystem::path file;
};

std::vector<Drop>& Wanted() {
  static std::vector<Drop> wanted;
  return wanted;
}

}  // namespace

bool debugDropConfigure(std::string_view entry) {
  const size_t colon = entry.find(':');
  uint32_t second = 0;
  if (colon == std::string_view::npos || colon + 1 == entry.size() || !ReadNumber(entry.substr(0, colon), second)) {
    return false;
  }
  const std::string_view file = entry.substr(colon + 1);
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : platform::GameNow();
  Wanted().push_back({from + static_cast<platform::Ticks>(second) * platform::kTicksPerSecond, std::filesystem::path(std::u8string(file.begin(), file.end()))});
  return true;
}

void debugDropTick() {
  platform::Window* const window = platform::Window::Main();
  if (window == nullptr) {
    return;
  }
  std::erase_if(Wanted(), [window](const Drop& drop) {
    if (platform::GameNow() < drop.at) {
      return false;
    }
    const std::u8string name = drop.file.filename().u8string();
    platform::LogInfo("debug: --drop-file: {} is dropped on the window", std::string(name.begin(), name.end()));
    window->DropFile(drop.file);
    return true;
  });
}

}  // namespace detip::native::debug
