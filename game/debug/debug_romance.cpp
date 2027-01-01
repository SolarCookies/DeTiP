// debug romance, native only (debug_romance.h).

#include "game/debug/debug_romance.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <vector>

#include "game/actor/actor_support.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/cursor/cursor_types.h"
#include "game/debug/debug_cursor.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/garden/garden.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// One romance: the second of the run and the species' tag.
struct Romance {
  uint32_t second = 0;
  int32_t tag = 0;
  bool waitingLogged = false;
};

struct Schedule {
  std::vector<Romance> romances;  // still to start, in order of their seconds
  platform::Ticks start = 0;      // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// One entry of the list: "<second>:<tag>". False when it does not read.
bool ReadEntry(std::string_view entry, Romance& romance) {
  const size_t colon = entry.find(':');
  if (colon == std::string_view::npos || colon == 0) {
    return false;
  }
  const char* const secondsEnd = entry.data() + colon;
  const char* const end = entry.data() + entry.size();
  const std::from_chars_result second = std::from_chars(entry.data(), secondsEnd, romance.second);
  const std::from_chars_result tag = std::from_chars(secondsEnd + 1, end, romance.tag);
  return second.ec == std::errc() && second.ptr == secondsEnd && tag.ec == std::errc() && tag.ptr == end;
}

// A grown resident of the tag, out of its home.
bool IsFreeResident(avatar::avatarInst_s* avatar, int32_t tag) {
  if (avatar->_pinata.tag != tag || avatar->_pinata.isMature == 0 || avatar->deleteListNode.prevPtr != nullptr) {
    return false;
  }
  const uint8_t* const resident = avatar::avatarInstGetResidentFlag(avatar);
  return resident != nullptr && *resident != 0 && !debugAvatarIsIndoors(avatar);
}

// The romance started between the first two free residents of the tag, as the end of the player's direct does it (the
// juice of both marked as directed by the shown cursor's box, then the first's Mate strategy). True once it started.
bool TryStart(app::appScene_s* scene, const Romance& romance) {
  avatar::avatarInst_s* pair[2] = {};
  uint32_t found = 0;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr && found < 2; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (IsFreeResident(avatar, romance.tag)) {
      pair[found++] = avatar;
    }
  }
  const cursor::cursorInst_s* const cursor = scene->game->cursorTargets.cursorShown;
  if (found < 2 || cursor == nullptr) {
    return false;
  }
  const auto key = static_cast<uint8_t>(cursor->sessionKey);
  for (avatar::avatarInst_s* const avatar : pair) {
    static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get())->lastDirectedBy = key;
  }
  auto* const strategy = reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(actor::ActorOf(pair[0])->strategy.get());
  if (entity::entityStrategyPinataAnimalMate(strategy, pair[1], key) == 0) {
    return false;
  }
  platform::LogInfo("debug: --romance tag {}: a romance started between two residents", romance.tag);
  return true;
}

}  // namespace

bool debugRomanceConfigure(std::string_view list) {
  Schedule& wanted = Wanted();
  wanted = {};
  wanted.start = platform::GameNow();
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Romance romance;
    if (!ReadEntry(list.substr(at, end - at), romance)) {
      wanted.romances.clear();
      return false;
    }
    wanted.romances.push_back(romance);
    at = end + 1;
  }
  std::stable_sort(wanted.romances.begin(), wanted.romances.end(), [](const Romance& a, const Romance& b) { return a.second < b.second; });
  return true;
}

void debugRomanceTick(garden::gardenMain_s* gardenMain) {
  Schedule& wanted = Wanted();
  if (wanted.romances.empty() || garden::gardenMainGetGarden() != gardenMain) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr || scene->game == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --plant-seed's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  Romance& romance = wanted.romances.front();
  if (elapsed < static_cast<platform::Ticks>(romance.second) * platform::kTicksPerSecond) {
    return;
  }
  if (TryStart(scene, romance)) {
    wanted.romances.erase(wanted.romances.begin());
    return;
  }
  if (!romance.waitingLogged) {
    platform::LogInfo("debug: --romance tag {}: waiting for two grown residents out of their homes; trying again each frame", romance.tag);
    romance.waitingLogged = true;
  }
}

}  // namespace detip::native::debug
