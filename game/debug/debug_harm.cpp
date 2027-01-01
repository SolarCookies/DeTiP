// debug harm, native only (debug_harm.h).

#include "game/debug/debug_harm.h"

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
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

constexpr uint32_t kClassAnimal = 0;
constexpr float kIllHealth = 0.25f;   // what a bad sweet leaves
constexpr float kWell = 0.5f;         // a pinata's health from here on
constexpr uint32_t kIllBySweet = 1;   // the game's word for how it fell ill
constexpr int32_t kStrategyNone = 1141;  // what the two do after a fight: nothing asked for

enum class Harm { kSick, kFight, kRuffian };

struct Entry {
  double second = 0.0;
  int32_t animal = 0;
  Harm harm = Harm::kSick;
  int32_t other = 0;  // a fight's second animal
};

struct Schedule {
  std::vector<Entry> entries;  // still to be done
  platform::Ticks start = 0;   // the game clock as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// Takes the text up to the next colon off the front.
std::string_view NextPart(std::string_view& text) {
  const size_t end = std::min(text.find(':'), text.size());
  const std::string_view part = text.substr(0, end);
  text.remove_prefix(std::min(end + 1, text.size()));
  return part;
}

bool ReadEntry(std::string_view text, Entry& entry) {
  if (!ReadNumber(NextPart(text), entry.second) || !ReadNumber(NextPart(text), entry.animal)) {
    return false;
  }
  const std::string_view harm = NextPart(text);
  if (harm == "fight") {
    entry.harm = Harm::kFight;
    return ReadNumber(text, entry.other);
  }
  entry.harm = harm == "ruffian" ? Harm::kRuffian : Harm::kSick;
  return text.empty() && (harm == "ruffian" || harm == "sick");
}

std::vector<avatar::avatarInst_s*> AnimalsOf(app::appScene_s* scene, int32_t tag) {
  std::vector<avatar::avatarInst_s*> animals;
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->deleteListNode.prevPtr == nullptr && avatar->_pinata.tagClass == kClassAnimal && avatar->_pinata.tag == tag) {
      animals.push_back(avatar);
    }
  }
  return animals;
}

void MakeIll(avatar::avatarInst_s* animal) {
  support::supportPinataMsg_Send_SetHealth(animal, kIllHealth, kIllBySweet, 0u);
  platform::LogInfo("debug: --harm: a {} {}", support::supportPinataTagName(animal->_pinata.tag), avatar::avatarInstGetJuice(animal)->health < kWell ? "falls ill" : "does not fall ill");
}

void StartFight(avatar::avatarInst_s* animal, avatar::avatarInst_s* other) {
  const bool fights = support::supportPinataAnimalTryToFight(animal, other, kStrategyNone) != nullptr || support::supportPinataAnimalTryToFight(other, animal, kStrategyNone) != nullptr;
  platform::LogInfo("debug: --harm: a {} and a {} {}", support::supportPinataTagName(animal->_pinata.tag), support::supportPinataTagName(other->_pinata.tag), fights ? "fight" : "do not fight");
}

void Do(app::appScene_s* scene, const Entry& entry) {
  const std::vector<avatar::avatarInst_s*> animals = AnimalsOf(scene, entry.animal);
  if (animals.empty()) {
    platform::LogInfo("debug: --harm: there is no {}", support::supportPinataTagName(entry.animal));
    return;
  }
  switch (entry.harm) {
    case Harm::kSick:
      std::ranges::for_each(animals, MakeIll);
      return;
    case Harm::kFight: {
      const std::vector<avatar::avatarInst_s*> others = AnimalsOf(scene, entry.other);
      const auto other = std::ranges::find_if(others, [&](const avatar::avatarInst_s* one) { return one != animals.front(); });
      if (other == others.end()) {
        platform::LogInfo("debug: --harm: there is no {} to fight", support::supportPinataTagName(entry.other));
        return;
      }
      StartFight(animals.front(), *other);
      return;
    }
    case Harm::kRuffian:
      for (avatar::avatarInst_s* const animal : animals) {
        platform::LogInfo("debug: --harm: a ruffian {} a {}", scene::meCanRuffianTargetCallback(nullptr, animal) != 0 ? "may go for" : "leaves alone", support::supportPinataTagName(entry.animal));
      }
      return;
  }
}

}  // namespace

bool debugHarmConfigure(std::string_view list) {
  std::vector<Entry> read;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    Entry entry;
    if (!ReadEntry(list.substr(at, end - at), entry)) {
      return false;
    }
    read.push_back(entry);
    at = end + 1;
  }
  Wanted() = {.entries = std::move(read), .start = platform::GameNow()};
  return true;
}

void debugHarmTick() {
  Schedule& wanted = Wanted();
  if (wanted.entries.empty()) {
    return;
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --romance's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  std::erase_if(wanted.entries, [scene, elapsed](const Entry& entry) {
    if (elapsed < static_cast<platform::Ticks>(entry.second * static_cast<double>(platform::kTicksPerSecond))) {
      return false;
    }
    Do(scene, entry);
    return true;
  });
}

}  // namespace detip::native::debug
