// debug plant, native only (debug_plant.h).

#include "game/debug/debug_plant.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <vector>

#include "game/avatar/avatar_pos_ida.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/garden/garden.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// One planting: the second of the run and the tag of the seed.
struct Planting {
  uint32_t second = 0;
  int32_t tag = 0;
  bool missingLogged = false;
};

struct Schedule {
  std::vector<Planting> plantings;  // still to make, in order of their seconds
  platform::Ticks start = 0;        // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// One entry of the list: "<second>:<tag>". False when it does not read.
bool ReadEntry(std::string_view entry, Planting& planting) {
  const size_t colon = entry.find(':');
  if (colon == std::string_view::npos || colon == 0) {
    return false;
  }
  const char* const secondsEnd = entry.data() + colon;
  const char* const end = entry.data() + entry.size();
  const std::from_chars_result second = std::from_chars(entry.data(), secondsEnd, planting.second);
  const std::from_chars_result tag = std::from_chars(secondsEnd + 1, end, planting.tag);
  return second.ec == std::errc() && second.ptr == secondsEnd && tag.ec == std::errc() && tag.ptr == end;
}

// The seed of the tag closest to the cursor planted where it lies (logged). False when the scene has no cursor or no
// such seed.
bool PlantSeed(app::appScene_s* scene, const Planting& planting) {
  const cursor::cursorInst_s* const cursor = scene->game->cursorTargets.cursorShown;
  if (cursor == nullptr) {
    return false;
  }
  const int32_t tag = planting.tag;
  const scene::scenePinataSearchFlags_s anywhere{};
  avatar::avatarInst_s* const seed = scene::meFindClose(scene, nullptr, &cursor->position, 0, scene::meMatchPinataTag, &tag, &anywhere, 0, 0.0f, nullptr, 1, nullptr, nullptr, nullptr);
  if (seed == nullptr) {
    return false;
  }
  ml::mlVec position{};
  avatar::avatarPosGet(seed, &position);
  entity::entityAvatarPinataSeedSetActionPlant(seed);
  platform::LogInfo("debug: --plant-seed tag {}: the seed at ({:.1f}, {:.1f}, {:.1f}) is planted where it lies", tag, position.x, position.y, position.z);
  return true;
}

}  // namespace

bool debugPlantConfigure(std::string_view list) {
  Schedule& wanted = Wanted();
  wanted = {};
  wanted.start = platform::GameNow();
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Planting planting;
    if (!ReadEntry(list.substr(at, end - at), planting)) {
      wanted.plantings.clear();
      return false;
    }
    wanted.plantings.push_back(planting);
    at = end + 1;
  }
  std::stable_sort(wanted.plantings.begin(), wanted.plantings.end(), [](const Planting& a, const Planting& b) { return a.second < b.second; });
  return true;
}

void debugPlantTick(garden::gardenMain_s* gardenMain) {
  Schedule& wanted = Wanted();
  if (wanted.plantings.empty() || garden::gardenMainGetGarden() != gardenMain) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, the main loop's first frame, as
  // --spawn-pinata's do: the list is read before the clock becomes virtual, when GameNow() is the host's time, which
  // differs from run to run and put a replay's moves on other frames than its recording's.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  while (!wanted.plantings.empty() && elapsed >= static_cast<platform::Ticks>(wanted.plantings.front().second) * platform::kTicksPerSecond) {
    Planting& planting = wanted.plantings.front();
    if (!PlantSeed(scene, planting)) {
      if (!planting.missingLogged) {
        platform::LogInfo("debug: --plant-seed tag {}: no cursor or no seed of the tag yet; trying again each frame", planting.tag);
        planting.missingLogged = true;
      }
      return;
    }
    wanted.plantings.erase(wanted.plantings.begin());
  }
}

}  // namespace detip::native::debug
