// debug prop, native only (debug_prop.h).

#include "game/debug/debug_prop.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <vector>

#include "core/number_text.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats_members_read.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/tags/ruffian_tags.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

constexpr ml::mlRot_s kNoTurn{};
constexpr float kGameScale = 1.0f;
constexpr float kAge = 1.0f;

// One prop: the second of the run, its tag and its offset from the cursor across the ground.
struct Placing {
  uint32_t second = 0;
  int32_t tag = 0;
  float dx = 0.0f;
  float dz = 0.0f;
  bool missingLogged = false;
};

struct Schedule {
  std::vector<Placing> placings;  // still to make, in order of their seconds
  platform::Ticks start = 0;      // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// A number of the entry's fields, between at and the next colon or the end. False when it does not read.
template <typename T>
bool ReadField(std::string_view entry, size_t& at, T& value) {
  const size_t end = std::min(entry.find(':', at), entry.size());
  const std::from_chars_result read = NumberFromChars(entry.data() + at, entry.data() + end, value);
  const bool ok = end > at && read.ec == std::errc() && read.ptr == entry.data() + end;
  at = end + 1;
  return ok;
}

// One entry of the list: "<second>:<tag>" or "<second>:<tag>:<x>:<z>". False when it does not read.
bool ReadEntry(std::string_view entry, Placing& placing) {
  size_t at = 0;
  if (!ReadField(entry, at, placing.second) || !ReadField(entry, at, placing.tag)) {
    return false;
  }
  if (at > entry.size()) {
    return true;
  }
  return ReadField(entry, at, placing.dx) && ReadField(entry, at, placing.dz) && at > entry.size();
}

// A ruffian queued as a random visitor: one made as an item would be in none of the controller's lists.
void QueueRuffian(garden::gardenMain_s* garden, int32_t tag) {
  entity::scenecontrol::meAddRuffianToBeCreated(garden::gardenMainGetRuffians(garden), tag, entity::kRuffianKindRandom);
  platform::LogInfo("debug: --place-prop tag {}: a ruffian, queued as a visitor", tag);
}

// The prop made at the cursor moved by its offset (logged). False when the scene has no cursor yet.
bool PlaceProp(app::appScene_s* scene, const Placing& placing) {
  const cursor::cursorInst_s* const cursor = scene->game->cursorTargets.cursorShown;
  if (cursor == nullptr) {
    return false;
  }
  if (!tags::IsTag(placing.tag)) {
    platform::LogWarn("debug: --place-prop tag {}: there is no such tag (the game's and the mods' tags are 1 to {}); not placed", placing.tag, tags::End() - 1);
    return true;
  }
  if (tags::IsRuffianTag(placing.tag)) {
    QueueRuffian(scene->game->garden, placing.tag);
    return true;
  }
  // A tag with no stats makes an item whose class reads them unchecked (a prop's constructor): left out, logged.
  stats::statsManagerUnit_s* const unit = stats::statsOpenForTag(placing.tag);
  if (unit == nullptr) {
    platform::LogWarn("debug: --place-prop tag {}: the tag has no stats; not placed", placing.tag);
    return true;
  }
  stats::statsCloseUnit(unit);
  ml::mlVec position = cursor->position;
  position.x += placing.dx;
  position.z += placing.dz;
  avatar::avatarInst_s* const made = spawn::spawn_supportPinataCreateGeneral(scene, &position, &kNoTurn, kGameScale, placing.tag, kAge, static_cast<avatar::avatarInst_s*>(nullptr));
  platform::LogInfo("debug: --place-prop tag {}: {} at ({:.1f}, {:.1f}, {:.1f})", placing.tag, made != nullptr ? "made" : "not made", position.x, position.y, position.z);
  return true;
}

}  // namespace

bool debugPropConfigure(std::string_view list) {
  Schedule& wanted = Wanted();
  wanted = {};
  wanted.start = platform::GameNow();
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Placing placing;
    if (!ReadEntry(list.substr(at, end - at), placing)) {
      wanted.placings.clear();
      return false;
    }
    wanted.placings.push_back(placing);
    at = end + 1;
  }
  std::stable_sort(wanted.placings.begin(), wanted.placings.end(), [](const Placing& a, const Placing& b) { return a.second < b.second; });
  return true;
}

void debugPropTick(garden::gardenMain_s* gardenMain) {
  Schedule& wanted = Wanted();
  if (wanted.placings.empty() || garden::gardenMainGetGarden() != gardenMain) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --plant-seed's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  while (!wanted.placings.empty() && elapsed >= static_cast<platform::Ticks>(wanted.placings.front().second) * platform::kTicksPerSecond) {
    Placing& placing = wanted.placings.front();
    if (!PlaceProp(scene, placing)) {
      if (!placing.missingLogged) {
        platform::LogInfo("debug: --place-prop tag {}: no cursor yet; trying again each frame", placing.tag);
        placing.missingLogged = true;
      }
      return;
    }
    wanted.placings.erase(wanted.placings.begin());
  }
}

}  // namespace detip::native::debug
