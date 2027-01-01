// bif_watermeter, native: how much water a plant has: filled by watering, drained over time (faster in the rain once it
// is well watered, and by the garden's drain factor). Also Game_Free, which the linker placed among them.
//
// Not here: the watering's net sync
// (bif_watermeter/), which packs guest network bits.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/fontcache/fontcache.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"
#include "core/native.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::bif {

namespace {

// The drain kind of a plant's stats that drains faster in the rain (its low 16 bits).
constexpr uint32_t kDrainKindRain = 1;

}  // namespace

// Game_Free(p): p freed by the gl allocator, unless it is a block of the font cache's pre cache pools (Game_Malloc's).
void Game_Free(void* p) {
  if (fontcache::fontcachePoolsContain(p)) {
    return;
  }
  gl::glMemFree(p);
}
DETIP_NATIVE(sub_8220F688, Game_Free);

// bifWatermeterCreate(watermeter, spec, owner): the watermeter at the spec's level (now and before), with its spec, its
// owner, nothing added this tick and the spec's out rate.
void bifWatermeterCreate(bifWatermeter_s* watermeter, const bifWatermeterSpec_s* spec, avatar::avatarInst_s* owner) {
  watermeter->level = spec->startLevel;
  watermeter->prevLevel = spec->startLevel;
  watermeter->spec = *spec;
  watermeter->owner = owner;
  watermeter->waterAddedThisTickCount = 0.0f;
  watermeter->waterOutRate = spec->outRate;
}
DETIP_NATIVE(sub_822BE980, bifWatermeterCreate);

// bifWatermeterSpecOf(stats): a stats record's water meter as the spec a watermeter keeps: the start level, out rate,
// dose and dry death level, the seven levels from the dry death warning to the wet death, and the two factors.
bifWatermeterSpec_s bifWatermeterSpecOf(const stats::bifWatermeterStats_s& stats) {
  bifWatermeterSpec_s spec{};
  spec.startLevel = stats.waterLevel;
  spec.outRate = stats.waterOutRate;
  spec.waterPerDose = stats.doseLevel;
  spec.minLevel = stats.dryDeathLevel;
  spec.levels[0] = stats.dryDeathWarningLevel;
  spec.levels[1] = stats.dryLevel;
  spec.levels[2] = stats.dryWarningLevel;
  spec.levels[3] = stats.wetWarningLevel;
  spec.levels[4] = stats.wetLevel;
  spec.levels[5] = stats.wetDeathWarningLevel;
  spec.levels[6] = stats.wetDeathLevel;
  spec.lowFactor = stats.dryDeathWarningScale;
  spec.midFactor = stats.dryScale;
  return spec;
}

// bifWatermeterCreate(watermeter, stats, owner): the same, from a stats record's water meter (the watermeter copies
// the spec, so the one made here lives only for the call).
void bifWatermeterCreate(bifWatermeter_s* watermeter, const stats::bifWatermeterStats_s& stats, avatar::avatarInst_s* owner) {
  const bifWatermeterSpec_s spec = bifWatermeterSpecOf(stats);
  bifWatermeterCreate(watermeter, &spec, owner);
}

// bifWatermeterTick(watermeter) (name proposed): above its minimum the level drains by the out rate over the owner's
// tick (times the low factor at or above the fifth level when the plant's stats drain it in the rain, times the
// garden's drain factor when a drain modifier is in force), not below the minimum; then what was added this tick goes
// in, and the level is set.
void bifWatermeterTick(bifWatermeter_s* watermeter) {
  avatar::avatarInst_s* const owner = watermeter->owner;
  float level = watermeter->level;
  const float minimum = watermeter->spec.minLevel;
  float drain = TickTime(owner);
  if (level > minimum) {
    const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(owner);
    const garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
    const stats::statsManagerUnit_s* unit = avatar::avatarInstGetOwnJuice(owner)->statsUnit;
    const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
    const uint32_t kind = stats::statsCommonGetDrainKind(stats);
    drain *= watermeter->waterOutRate;
    if ((kind & 0xFFFFu) == kDrainKindRain && !(level < watermeter->spec.levels[4])) {
      drain *= static_cast<float>(watermeter->spec.lowFactor);
    }
    if (garden::gardenMainGetDrainModifierCount(garden) > 0) {
      drain *= garden::gardenMainGetDrainFactor(garden);
    }
    level -= drain;
    level = std::max(level, minimum);
  }
  const float added = watermeter->waterAddedThisTickCount;
  if (added > 0.0f) {
    watermeter->waterAddedThisTickCount = 0.0f;
    level += added;
  }
  bifWatermeterSetLevel(watermeter, level);
}
DETIP_NATIVE(sub_822BE9F8, bifWatermeterTick);

// bifWatermeterAddWater(watermeter): one dose of water added this tick, counted the low or the middle factor's times
// below the first or the second level.
void bifWatermeterAddWater(bifWatermeter_s* watermeter) {
  const float level = watermeter->level;
  float dose = watermeter->spec.waterPerDose;
  if (level < watermeter->spec.levels[0]) {
    dose *= static_cast<float>(watermeter->spec.lowFactor);
  } else if (level < watermeter->spec.levels[1]) {
    dose *= static_cast<float>(watermeter->spec.midFactor);
  }
  watermeter->waterAddedThisTickCount += dose;
}
DETIP_NATIVE(sub_822BEAE0, bifWatermeterAddWater);

// bifWatermeter_Serialise(stream, watermeter): the watermeter (72 bytes): level, prevLevel, waterAddedThisTickCount,
// waterOutRate. Always 1.
int32_t bifWatermeter_Serialise(serialise::serialiseStream_s* stream, bifWatermeter_s* watermeter) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifWatermeter_s)));
  RWFloat(stream, &watermeter->level, "level");
  RWFloat(stream, &watermeter->prevLevel, "prevLevel");
  RWFloat(stream, &watermeter->waterAddedThisTickCount, "waterAddedThisTickCount");
  RWFloat(stream, &watermeter->waterOutRate, "waterOutRate");
  return 1;
}
DETIP_NATIVE(sub_822BEC50, bifWatermeter_Serialise);

}  // namespace detip::native::bif
