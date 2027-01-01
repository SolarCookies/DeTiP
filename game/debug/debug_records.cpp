// debug records, native only (debug_records.h).

#include "game/debug/debug_records.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

#include "core/number_text.h"
#include "game/app/app_scene_types.h"
#include "game/debug/debug_number.h"
#include "game/garden/garden.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

// The player's records of a species: the Master Romancer award and the first to the third variant.
constexpr uint32_t kRecords[] = {6, 7, 8, 9};

// The word in a species' place that asks for what the player has.
constexpr std::string_view kList = "list";

struct Entry {
  double second = 0.0;
  int32_t species = tags::kNullTag;  // the null tag to list the records of every species
};

struct Schedule {
  std::vector<Entry> entries;  // still to be given
  platform::Ticks start = 0;   // the game clock as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

bool ReadEntry(std::string_view text, Entry& entry) {
  const size_t colon = text.find(':');
  if (colon == std::string_view::npos || !ReadNumber(text.substr(0, colon), entry.second)) {
    return false;
  }
  const std::string_view species = text.substr(colon + 1);
  return species == kList || (ReadNumber(species, entry.species) && entry.species > tags::kNullTag);
}

// Whether it is a tag at all is asked here, as a command line is read before the mods and their tags.
void Give(int32_t species) {
  if (!tags::IsTag(species)) {
    platform::LogWarn("debug: --records: {} is no tag", species);
    return;
  }
  for (const uint32_t record : kRecords) {
    support::supportPinataMsg_Send_CheekilySetAutoPlayerStat(record, species, 1u);
  }
  platform::LogInfo("debug: --records: the player is Master Romancer of the {} and has its three variants", support::supportPinataTagName(species));
}

bool Has(uint32_t record, int32_t species) {
  return support::supportPinataMsg_Send_QueryAutoPlayerStat(record, species, player::playerGetWorkspace()->localPlayer) != 0;
}

// Whether a garden is played. The title has one behind it too, but the player's records are only read from the profile later.
bool IsGardenPlayed() {
  const app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  return support::supportSceneIsThisTheMainGardenScene(scene) != 0 && scene->mode == app::kSceneModePlay;
}

// The species the player has any of the records of, a line each.
void List() {
  for (uint32_t i = 0; i < tags::SpeciesCount(); ++i) {
    const int32_t species = tags::SpeciesTag(i);
    const auto variants = std::count_if(std::begin(kRecords) + 1, std::end(kRecords), [species](uint32_t record) { return Has(record, species); });
    const bool romancer = Has(kRecords[0], species);
    if (support::supportPinataAnimalGetBaseTag(species) == species && (romancer || variants != 0)) {
      platform::LogInfo("debug: --records: {} (tag {}): {}, {} of 3 variants", support::supportPinataTagName(species), species, romancer ? "Master Romancer" : "no Master Romancer", variants);
    }
  }
}

}  // namespace

bool debugRecordsConfigure(std::string_view list) {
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

void debugRecordsTick() {
  Schedule& wanted = Wanted();
  if (wanted.entries.empty() || !IsGardenPlayed()) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --plant-seed's do.
  const platform::Ticks elapsed = platform::GameNow() - (platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start);
  std::erase_if(wanted.entries, [elapsed](const Entry& entry) {
    const bool due = static_cast<double>(elapsed) >= entry.second * static_cast<double>(platform::kTicksPerSecond);
    if (due && entry.species == tags::kNullTag) {
      List();
    } else if (due) {
      Give(entry.species);
    }
    return due;
  });
}

}  // namespace detip::native::debug
