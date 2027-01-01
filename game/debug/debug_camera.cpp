// debug camera, native only (debug_camera.h).

#include "game/debug/debug_camera.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <vector>

#include "core/number_text.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/garden/garden.h"
#include "game/scene/scene_types.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// The camera tool opened as the tool menu opens it: its first level, at once.
constexpr uint32_t kCameraLevel = 1;
constexpr uint32_t kOpenNow = 1;

struct Schedule {
  std::vector<double> seconds;  // still to come, in order
  platform::Ticks start = 0;    // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

}  // namespace

bool debugCameraToolConfigure(std::string_view list) {
  std::vector<double> read;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    const std::string_view entry = list.substr(at, end - at);
    double second = 0.0;
    const std::from_chars_result result = NumberFromChars(entry.data(), entry.data() + entry.size(), second);
    if (entry.empty() || result.ec != std::errc() || result.ptr != entry.data() + entry.size()) {
      return false;
    }
    read.push_back(second);
    at = end + 1;
  }
  Schedule& schedule = Wanted();
  schedule.seconds = std::move(read);
  std::sort(schedule.seconds.begin(), schedule.seconds.end());
  schedule.start = platform::GameNow();
  return true;
}

void debugCameraToolTick(garden::gardenMain_s* gardenMain) {
  Schedule& schedule = Wanted();
  if (schedule.seconds.empty() || garden::gardenMainGetGarden() != gardenMain) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr || scene->game == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --romance's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : schedule.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  if (elapsed < static_cast<platform::Ticks>(schedule.seconds.front() * static_cast<double>(platform::kTicksPerSecond))) {
    return;
  }
  cursor::cursorInst_s* const cursor = scene->game->cursorTargets.cursorShown;
  if (cursor == nullptr) {
    return;
  }
  const uint32_t opened = cursor::cursorInstOpenToolEx(cursor, static_cast<uint32_t>(cursor::kCursorToolCamera), kCameraLevel, kOpenNow, nullptr, 0);
  platform::LogInfo("debug: --camera-tool: the cursor takes out the camera ({})", opened != 0 ? "opened" : "refused");
  schedule.seconds.erase(schedule.seconds.begin());
}

}  // namespace detip::native::debug
