#include "game/modding/worlds/world_traps.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "game/app/app_trap_areas.h"
#include "game/ds/ds_list2.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/worlds/mod_worlds.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/traps_manager/traps_manager.h"
#include "platform/platform_log.h"

namespace detip::native::modding::worlds {

namespace {

using json = nlohmann::json;
using traps::trapData_s;

constexpr const char* kSavePart = "worlds";
constexpr const char* kTraps = "traps";
constexpr const char* kWorld = "world";

// Those of the garden whose world, or whose trap, is not there now. They go into its next save as they are.
std::vector<json>& Waiting() {
  static std::vector<json> waiting;
  return waiting;
}

std::string TextOf(const json& record, const char* key) {
  const auto found = record.find(key);
  return found != record.end() && found->is_string() ? found->get<std::string>() : std::string();
}

float NumberOf(const json& record, const char* key) {
  const auto found = record.find(key);
  return found != record.end() && found->is_number() ? found->get<float>() : 0.0f;
}

uint32_t FlagOf(const json& record, const char* key) {
  const auto found = record.find(key);
  return found != record.end() && found->is_boolean() && found->get<bool>() ? 1 : 0;
}

bool ReadThree(const json& record, const char* key, float& x, float& y, float& z) {
  const auto found = record.find(key);
  if (found == record.end() || !found->is_array() || found->size() != 3 || !(*found)[0].is_number() || !(*found)[1].is_number() || !(*found)[2].is_number()) {
    return false;
  }
  x = (*found)[0].get<float>();
  y = (*found)[1].get<float>();
  z = (*found)[2].get<float>();
  return true;
}

// A tag as a save names it: its key, or nothing for the null tag. A mod's outlives its number.
std::string KeyOf(int32_t tag) {
  return tag <= tags::kNullTag ? std::string() : std::string(tags::Info(tag).key);
}

int32_t TagOf(const std::string& key) {
  const int32_t tag = key.empty() ? tags::kNullTag : tags::Find(key);
  return tag != tags::kNoTag ? tag : tags::kNullTag;
}

json RecordOf(const trapData_s& trap, const ModWorld& world) {
  return {
      {kWorld, world.path},
      {"trap", KeyOf(trap.trapTag)},
      {"position", {trap.pos.x, trap.pos.y, trap.pos.z}},
      {"rotation", {trap.rot.p, trap.rot.y, trap.rot.r}},
      {"bait", KeyOf(trap.baitTag)},
      {"animal", KeyOf(trap.animalTag)},
      {"triggered", trap.trapTriggered != 0},
      {"trapped", trap.animalTrapped != 0},
      {"escapes", trap.animalEscape != 0},
      {"expiry", trap.expiryTimer},
      {"expired", trap.expiryProcessed != 0},
  };
}

// The trap of a record put back into the game's list; false for one whose world or kind of trap is not there.
bool PutBack(const json& record) {
  const ModWorld* const world = ModWorldAt(TextOf(record, kWorld));
  trapData_s trap{};
  trap.trapTag = TagOf(TextOf(record, "trap"));
  if (world == nullptr || SignTo(*world) == tags::kNoTag || trap.trapTag == tags::kNullTag) {
    return false;
  }
  if (!ReadThree(record, "position", trap.pos.x, trap.pos.y, trap.pos.z) || !ReadThree(record, "rotation", trap.rot.p, trap.rot.y, trap.rot.r)) {
    return false;
  }
  trap.sceneId = world->sceneId;
  trap.baitTag = TagOf(TextOf(record, "bait"));
  trap.animalTag = TagOf(TextOf(record, "animal"));
  trap.trapTriggered = FlagOf(record, "triggered");
  trap.animalTrapped = FlagOf(record, "trapped");
  trap.animalEscape = FlagOf(record, "escapes");
  trap.expiryTimer = NumberOf(record, "expiry");
  trap.expiryProcessed = FlagOf(record, "expired");
  trap.autoTick = 1;
  *static_cast<trapData_s*>(ds::dsList2InsertAndClear(traps::trapsManagerGetTraps())) = trap;
  return true;
}

std::string Save() {
  json records = Waiting();
  const ds::dsList2_s& list = *traps::trapsManagerGetTraps();
  const auto* const first = reinterpret_cast<const trapData_s*>(list.base.get());
  for (uint32_t i = 0; i < list.listSize; ++i) {
    if (const ModWorld* const world = ModWorldOfScene(first[i].sceneId)) {
      records.push_back(RecordOf(first[i], *world));
    }
  }
  return records.empty() ? std::string() : json{{kTraps, std::move(records)}}.dump();
}

void Restore(std::string_view text) {
  Waiting().clear();
  const json saved = text.empty() ? json() : json::parse(text, nullptr, false);
  const auto records = saved.is_object() ? saved.find(kTraps) : saved.end();
  if (!saved.is_object() || records == saved.end() || !records->is_array()) {
    return;
  }
  size_t back = 0;
  for (const json& record : *records) {
    if (!record.is_object()) {
      continue;
    }
    if (PutBack(record)) {
      ++back;
    } else {
      Waiting().push_back(record);
    }
  }
  // As the game does with those of its own areas: on their timers, and what is caught already goes home.
  for (const ModWorld& world : ModWorlds()) {
    traps::trapsManager_meLeavingSubGarden(world.sceneId);
  }
  platform::LogInfo("mods: {} traps back in the mods' worlds, {} kept for worlds that aren't there", back, Waiting().size());
}

}  // namespace

void DeclareWorldTraps() {
  fabric::content::DeclareWorldSavePart({.name = kSavePart, .save = Save, .restore = Restore});
}

}  // namespace detip::native::modding::worlds
