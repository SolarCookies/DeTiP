// debug time, native only (debug_time.h).

#include "game/debug/debug_time.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "core/number_text.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

constexpr float kSecondsPerHour = 3600.0f;
constexpr float kHoursPerDay = 24.0f;

// The title's level (the scene the front end runs) and the hours --title-time names.
constexpr const char* kTitleScene = "aid_script_pinata_game_newfrontend_garden";  // 0x82112088
constexpr float kTitleDayHour = 12.0f;   // the game's own start, sceneMainPinataConstruct's 43200 seconds
constexpr float kTitleNightHour = 0.0f;

// One setting: the second of the run and the hour of the day.
struct Setting {
  uint32_t second = 0;
  float hour = 0.0f;
};

struct Schedule {
  std::vector<Setting> settings;  // still to make, in order of their seconds
  platform::Ticks start = 0;      // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// The hour the title starts at, or none to leave it to the game.
std::optional<float>& TitleHour() {
  static std::optional<float> hour;
  return hour;
}

// An hour of the day as text, 0 up to 24. False when it does not read or is outside the day.
bool ReadHour(std::string_view text, float& hour) {
  const char* const end = text.data() + text.size();
  const std::from_chars_result read = NumberFromChars(text.data(), end, hour);
  return read.ec == std::errc() && read.ptr == end && hour >= 0.0f && hour < kHoursPerDay;
}

// One entry of the list: "<second>:<hour>". False when it does not read or the hour is outside the day.
bool ReadEntry(std::string_view entry, Setting& setting) {
  const size_t colon = entry.find(':');
  if (colon == std::string_view::npos || colon == 0) {
    return false;
  }
  const char* const secondsEnd = entry.data() + colon;
  const std::from_chars_result second = std::from_chars(entry.data(), secondsEnd, setting.second);
  return second.ec == std::errc() && second.ptr == secondsEnd && ReadHour(entry.substr(colon + 1), setting.hour);
}

// The clock put at the hour (logged under the option's name). The time before this tick is put there too, so nothing
// the day holds counts as just passed (supportPinataTimeGetJustPassedTime) for the hours skipped.
void SetClock(garden::gardenMain_s* gardenMain, float hour, std::string_view option) {
  pinata::pinataClockState_s* const clock = garden::gardenMainGetClockState(gardenMain);
  const float before = clock->time / kSecondsPerHour;
  clock->time = hour * kSecondsPerHour;
  clock->lastTime = clock->time;
  const ml::mlVec& sun = light::lightMainGetWorkspace()->dirLightDir;
  platform::LogInfo("debug: {}: the garden's clock put at {:.2f} hours (it was at {:.2f}; the sun's direction before the change ({:.3f}, {:.3f}, {:.3f}))", option, hour, before, sun.x, sun.y, sun.z);
}

}  // namespace

bool debugTimeConfigure(std::string_view list) {
  Schedule& wanted = Wanted();
  wanted = {};
  wanted.start = platform::GameNow();
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Setting setting;
    if (!ReadEntry(list.substr(at, end - at), setting)) {
      wanted.settings.clear();
      return false;
    }
    wanted.settings.push_back(setting);
    at = end + 1;
  }
  std::stable_sort(wanted.settings.begin(), wanted.settings.end(), [](const Setting& a, const Setting& b) { return a.second < b.second; });
  return true;
}

void debugTimeTick(garden::gardenMain_s* gardenMain) {
  Schedule& wanted = Wanted();
  if (wanted.settings.empty() || garden::gardenMainGetGarden() != gardenMain || garden::gardenMainGetClockState(gardenMain) == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --plant-seed's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  while (!wanted.settings.empty() && elapsed >= static_cast<platform::Ticks>(wanted.settings.front().second) * platform::kTicksPerSecond) {
    SetClock(gardenMain, wanted.settings.front().hour, "--garden-time");
    wanted.settings.erase(wanted.settings.begin());
  }
}

bool debugTitleTimeConfigure(std::string_view value) {
  std::optional<float>& wanted = TitleHour();
  float hour = 0.0f;
  if (value == "game") {
    wanted.reset();
  } else if (value == "day") {
    wanted = kTitleDayHour;
  } else if (value == "night") {
    wanted = kTitleNightHour;
  } else if (ReadHour(value, hour)) {
    wanted = hour;
  } else {
    return false;
  }
  return true;
}

void debugTitleTimeStart(garden::gardenMain_s* gardenMain) {
  const std::optional<float>& hour = TitleHour();
  const app::appScene_s* const scene = garden::gardenMainGetScene(gardenMain);
  if (!hour.has_value() || scene == nullptr || gl::glStringCompare(scene->sceneName, kTitleScene) != 0 || garden::gardenMainGetClockState(gardenMain) == nullptr) {
    return;
  }
  SetClock(gardenMain, *hour, "--title-time");
}

}  // namespace detip::native::debug
