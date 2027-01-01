// pinatascript_player_stat_mods, native only: the counts a player keeps of a mod's tags. See the header.

#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_mods.h"

#include <span>
#include <unordered_map>

#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_inst.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_tables.h"
#include "game/tags/tags.h"

namespace detip::native::pinatascript {

namespace {

constexpr uint32_t kAutoStatShift = 16;
constexpr uint32_t kAutoStatMask = 0xFF;
constexpr uint32_t kTagMask = 0xFFFF;

static_assert(kPinataScriptAutoStatCount <= kAutoStatMask + 1);
static_assert(tags::kMaxEnd <= static_cast<int32_t>(kTagMask) + 1);

uint32_t AutoStatOf(uint32_t stat) {
  return (stat >> kAutoStatShift) & kAutoStatMask;
}

int32_t TagOf(uint32_t stat) {
  return static_cast<int32_t>(stat & kTagMask);
}

std::unordered_map<const ds::dsBitArray_s*, tags::ModStats>& Stores() {
  static std::unordered_map<const ds::dsBitArray_s*, tags::ModStats> stores;
  return stores;
}

// The tag of the game that stands for a tag without a base in an auto stat: the first of the stat's class. A stat that
// is kept for the tags of every class alike (such as whether the journal has the tag) takes any. kNoTag for none.
int32_t ModelTagOf(uint32_t autoStat) {
  const int32_t tagClass = pinatascriptPlayerStatTableAutoClass(autoStat);
  if (tagClass == kPinataScriptAutoClassNone) {
    return tags::kBaseSpeciesFirstTag;
  }
  const std::span<const int32_t> classTags = tags::ClassTags(tagClass);
  return !classTags.empty() && classTags.front() < tags::kBaseEnd ? classTags.front() : tags::kNoTag;
}

// The game's stat a mod stat is modelled on: the same auto stat of the tag's base, or of the tag that stands for one
// without. kPinataScriptStatCount for none.
uint32_t ModelStat(uint32_t stat) {
  const uint32_t autoStat = AutoStatOf(stat);
  if (autoStat >= kPinataScriptAutoStatCount) {
    return kPinataScriptStatCount;
  }
  int32_t model = tags::BehaviourTag(TagOf(stat));
  if (model >= tags::kBaseEnd) {
    model = ModelTagOf(autoStat);
    if (model == tags::kNoTag) {
      return kPinataScriptStatCount;
    }
  }
  return pinatascriptPlayerStatInstGetAutoStat(autoStat, model);
}

// The number a mod stat is kept by with its tag's key: its auto stat's first stat, which stays the same in every run.
uint32_t StoredStat(uint32_t stat) {
  return pinatascriptPlayerStatTableAutoBase(AutoStatOf(stat));
}

}  // namespace

uint32_t ModStatOf(uint32_t autoStat, int32_t tag) {
  return kModStatMark | autoStat << kAutoStatShift | static_cast<uint32_t>(tag);
}

uint32_t ModStatWidth(uint32_t stat) {
  const uint32_t model = ModelStat(stat);
  return model < kPinataScriptStatCount ? pinatascriptPlayerStatTableWidth(model) : 0u;
}

uint32_t ModStatKind(uint32_t stat) {
  const uint32_t model = ModelStat(stat);
  return model < kPinataScriptStatCount ? pinatascriptPlayerStatTableKind(model) : 0u;
}

uint32_t ModStatGet(const ds::dsBitArray_s* array, uint32_t stat) {
  const auto found = Stores().find(array);
  return found != Stores().end() ? found->second.Get(tags::Info(TagOf(stat)).key, StoredStat(stat)) : 0u;
}

void ModStatSet(const ds::dsBitArray_s* array, uint32_t stat, uint32_t value) {
  const uint32_t width = ModStatWidth(stat);
  const uint32_t mask = width < 32 ? (1u << width) - 1 : 0xFFFFFFFFu;
  ModStatsOf(array).Set(tags::Info(TagOf(stat)).key, StoredStat(stat), value & mask);
}

tags::ModStats& ModStatsOf(const ds::dsBitArray_s* array) {
  return Stores()[array];
}

void ModStatsForget(const ds::dsBitArray_s* array) {
  Stores().erase(array);
}

}  // namespace detip::native::pinatascript
