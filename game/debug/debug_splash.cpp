// debug splash, native only (debug_splash.h).

#include "game/debug/debug_splash.h"

#include <algorithm>
#include <charconv>
#include <string_view>
#include <vector>

#include "core/number_text.h"
#include "game/app/app_access.h"
#include "game/cursor/cursor_access.h"
#include "game/cursor/cursor_types.h"
#include "game/garden/garden.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_types.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// One splash: the second of the run (fractions allowed) and its size.
struct Splash {
  double second = 0.0;
  float size = 0.0f;
};

struct Schedule {
  std::vector<Splash> wanted;  // still to make, in order of their seconds
  platform::Ticks start = 0;   // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// One entry of the list: "<second>:<size>". False when it does not read.
bool ReadEntry(std::string_view entry, Splash& splash) {
  const size_t colon = entry.find(':');
  if (colon == std::string_view::npos || colon == 0) {
    return false;
  }
  const char* const secondsEnd = entry.data() + colon;
  const char* const end = entry.data() + entry.size();
  const std::from_chars_result second = NumberFromChars(entry.data(), secondsEnd, splash.second);
  const std::from_chars_result size = NumberFromChars(secondsEnd + 1, end, splash.size);
  return second.ec == std::errc() && second.ptr == secondsEnd && size.ec == std::errc() && size.ptr == end;
}

}  // namespace

bool debugSplashConfigure(std::string_view list) {
  Schedule& schedule = Wanted();
  schedule = {};
  schedule.start = platform::GameNow();
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Splash splash;
    if (!ReadEntry(list.substr(at, end - at), splash)) {
      schedule.wanted.clear();
      return false;
    }
    schedule.wanted.push_back(splash);
    at = end + 1;
  }
  std::stable_sort(schedule.wanted.begin(), schedule.wanted.end(), [](const Splash& a, const Splash& b) { return a.second < b.second; });
  return true;
}

void debugSplashTick(garden::gardenMain_s* gardenMain) {
  Schedule& schedule = Wanted();
  if (schedule.wanted.empty() || garden::gardenMainGetGarden() != gardenMain) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  cursor::cursorInst_s* const cursor = scene != nullptr && scene->game != nullptr ? scene->game->cursorTargets.cursorShown.get() : nullptr;
  if (cursor == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --romance's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : schedule.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  const Splash splash = schedule.wanted.front();
  if (elapsed < static_cast<platform::Ticks>(splash.second * static_cast<double>(platform::kTicksPerSecond))) {
    return;
  }
  schedule.wanted.erase(schedule.wanted.begin());
  const ml::mlVec at = *cursor::cursorInstGetPosition(cursor);
  scene::scenePinataEffectCreateWaterSplash(scene, &at, splash.size);
  platform::LogInfo("debug: --water-splash: a splash of size {} at ({}, {}, {})", splash.size, at.x, at.y, at.z);
}

}  // namespace detip::native::debug
