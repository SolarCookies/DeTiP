// debug wear, native only (debug_wear.h).

#include "game/debug/debug_wear.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <utility>
#include <vector>

#include "core/number_text.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/debug/debug_number.h"
#include "game/garden/garden.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/support/support_pinata_msg.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

constexpr uint32_t kClassAnimal = 0;

struct Worn {
  double second = 0.0;
  int32_t animal = 0;
  int32_t accessory = 0;  // 0 takes off all of them
};

struct Schedule {
  std::vector<Worn> worn;    // still to be given
  platform::Ticks start = 0;  // the game clock as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

bool ReadEntry(std::string_view entry, Worn& worn) {
  const size_t first = entry.find(':');
  const size_t second = first != std::string_view::npos ? entry.find(':', first + 1) : std::string_view::npos;
  return second != std::string_view::npos && ReadNumber(entry.substr(0, first), worn.second) && ReadNumber(entry.substr(first + 1, second - first - 1), worn.animal) && ReadNumber(entry.substr(second + 1), worn.accessory);
}

void Give(app::appScene_s* scene, const Worn& worn) {
  std::vector<avatar::avatarInst_s*> animals;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->deleteListNode.prevPtr == nullptr && avatar->_pinata.tagClass == kClassAnimal && avatar->_pinata.tag == worn.animal) {
      animals.push_back(avatar);
    }
  }
  const char* const animal = support::supportPinataTagName(worn.animal);
  if (worn.accessory == 0) {
    std::ranges::for_each(animals, [](avatar::avatarInst_s* avatar) { pinataactor::pinataactorAccessoryRemoveAll(avatar, 0u, 0u); });
    platform::LogInfo("debug: --wear: {} of {} wear nothing", animals.size(), animal);
    return;
  }
  const auto given = std::ranges::count_if(animals, [&](avatar::avatarInst_s* avatar) { return pinataactor::pinataactorAccessoryAddEx(avatar, worn.accessory, 0.0f, 1.0f, 0u, 0u, 0) != 0; });
  platform::LogInfo("debug: --wear: {} of {} {} wear {}", given, animals.size(), animal, support::supportPinataTagName(worn.accessory));
}

}  // namespace

bool debugWearConfigure(std::string_view list) {
  std::vector<Worn> read;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Worn worn;
    if (!ReadEntry(list.substr(at, end - at), worn)) {
      return false;
    }
    read.push_back(worn);
    at = end + 1;
  }
  Wanted() = {.worn = std::move(read), .start = platform::GameNow()};
  return true;
}

void debugWearTick() {
  Schedule& wanted = Wanted();
  if (wanted.worn.empty()) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --romance's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  std::erase_if(wanted.worn, [scene, elapsed](const Worn& worn) {
    if (elapsed < static_cast<platform::Ticks>(worn.second * static_cast<double>(platform::kTicksPerSecond))) {
      return false;
    }
    Give(scene, worn);
    return true;
  });
}

}  // namespace detip::native::debug
