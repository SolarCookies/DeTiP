// anim_table, native: an actor's table of named animations (and aliases for them), sorted by label, and the stream
// parameters an entry starts a mixer stream with. The lookups by label compare through glStringCompare and wait for
// its native version.

#include <cstring>

#include "game/anim/anim.h"
#include "game/anim/anim_pending.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::anim {

namespace {

constexpr float kDefaultFadeTime = 0.2f;     // 0x820C92DC
constexpr float kDefaultInfluence = -10.0f;  // 0x82BF7BFC
constexpr float kDefaultTweenTime = 0.5f;    // 0x820CC70C
constexpr float kKeepPosition = -1.0f;       // 0x820F5ABC
constexpr uint32_t kDefaultBlendMode = kBlendModeBlend;
constexpr uint32_t kDefaultTerminateMode = 64;

// A runtime table's entries and aliases where it has none set: the ones following its header.
void FixUp(animTable_s* table) {
  uint8_t* next = reinterpret_cast<uint8_t*>(table) + sizeof(animTable_s);
  if (table->entries == nullptr && table->numEntries != 0) {
    table->entries = reinterpret_cast<animTableEntry_s*>(next);
    next += static_cast<uint32_t>(table->numEntries) * sizeof(animTableEntry_s);
  }
  if (table->aliases == nullptr && table->numAliases != 0) {
    table->aliases = reinterpret_cast<animTableAlias_s*>(next);
  }
}

}  // namespace

// animTableInit(table): the table's entry and alias pointers set where they are not. Returns 1.
// Stage 1 not verified yet.
uint32_t animTableInit(animTable_s* table) {
  FixUp(table);
  return 1;
}
DETIP_NATIVE(sub_821C3968, animTableInit);

// animTableEntryInitialiseStreamParams(table, entry, params, keepPosition, noTween): params set to the defaults, then
// to the entry's animation: its duration, modes, fade, event table and start cycle (the current one when keepPosition,
// no tween when noTween). The defaults go in first, as params may overlap the entry.
void animTableEntryInitialiseStreamParams([[maybe_unused]] animTable_s* table, const animTableEntry_s* entry, animMixerStreamParams_s* params, int32_t keepPosition, int32_t noTween) {
  params->playMode = 0;
  params->duration = 0.0f;
  params->blendMode = kDefaultBlendMode;
  params->fadeTime = kDefaultFadeTime;
  params->terminateMode = kDefaultTerminateMode;
  std::memset(params->eventTableAid, 0, sizeof(params->eventTableAid));
  params->influence = kDefaultInfluence;
  params->dataPtr = nullptr;
  params->startCycle = 0.0f;
  params->anim = nullptr;
  params->tweenTime = kDefaultTweenTime;
  params->events = nullptr;
  params->duration = entry->animDuration;
  params->blendMode = static_cast<uint32_t>(static_cast<int32_t>(entry->blendMode));
  params->fadeTime = entry->fadeTime;
  params->playMode = static_cast<uint32_t>(static_cast<int32_t>(entry->playMode));
  params->terminateMode = static_cast<uint32_t>(static_cast<int32_t>(entry->terminateMode));
  if (static_cast<const uint8_t*>(params->eventTableAid) != static_cast<const uint8_t*>(entry->eventTableName)) {
    std::memcpy(params->eventTableAid, entry->eventTableName, sizeof(params->eventTableAid));
  }
  params->dataPtr = entry;
  params->tweenTime = noTween != 0 ? 0.0f : entry->tweenTime;
  params->startCycle = keepPosition != 0 ? kKeepPosition : entry->cycleStart;
}
DETIP_NATIVE(sub_821C3AB8, animTableEntryInitialiseStreamParams);

// animTableInitAsset(table): the init of the anim table asset type (the one baseAssetInit keeps). The console set the
// asset's entry and alias pointers to the 340 byte entries and the aliases following its header; the record
// (animTableAsset_s, filled by the animtable loader) holds its entries and aliases already, so nothing is left to set.
// Returns 1.
uint32_t animTableInitAsset([[maybe_unused]] const animTableAsset_s* table) {
  return 1;
}
DETIP_NATIVE(sub_821C3CB8, animTableInitAsset);

// animTableFindEntry(table, label): the entry of the label, an alias first looked up (by binary search) and followed to
// the label it stands for; null when there is none.
const animTableEntry_s* animTableFindEntry(const animTable_s* table, const char* label) {
  int32_t low = 0;
  int32_t high = table->numAliases - 1;
  const animTableAlias_s* const aliases = table->aliases;
  while (low <= high) {
    const int32_t middle = (low + high) / 2;
    const animTableAlias_s* const alias = &aliases[middle];
    const int32_t order = gl::glStringCompare(alias->label, label);
    if (order < 0) {
      low = middle + 1;
    } else if (order > 0) {
      high = middle - 1;
    } else {
      label = alias->aliasedTo;
      break;
    }
  }
  return animTableFindEntryIgnoreAliases(table, label);
}
DETIP_NATIVE(sub_821C39B8, animTableFindEntry);

// animTableFindEntryIgnoreAliases(table, label): the entry of the label by binary search, null when there is none.
const animTableEntry_s* animTableFindEntryIgnoreAliases(const animTable_s* table, const char* label) {
  int32_t low = 0;
  int32_t high = table->numEntries - 1;
  const animTableEntry_s* const entries = table->entries;
  while (low <= high) {
    const int32_t middle = (low + high) / 2;
    const animTableEntry_s* const entry = &entries[middle];
    const int32_t order = gl::glStringCompare(entry->label, label);
    if (order < 0) {
      low = middle + 1;
    } else if (order > 0) {
      high = middle - 1;
    } else {
      return entry;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821C3A48, animTableFindEntryIgnoreAliases);

// animTable_Serialise(stream, table): every entry's address recorded in a loop, by its own address as name, or when
// that fails under "entry". Returns 1.
int32_t animTable_Serialise(serialise::serialiseStream_s* stream, animTable_s* table) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(animTable_s));
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (int32_t i = 0; i < table->numEntries; ++i) {
    animTableEntry_s* const entry = &table->entries[i];
    if (serialise::serialiseStreamRW_AddressX(stream, entry, reinterpret_cast<const char*>(entry)) == 0) {
      serialise::serialiseStreamRW_AddressX(stream, &table->entries[i], "entry");
    }
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_821C3C08, animTable_Serialise);

}  // namespace detip::native::anim

namespace detip::native::app {

// mainQuitToLauncher(): the game's quit (the source map places it here; it belongs to the main loop): back to the
// title that launched the game, with its launch data handed back, or to the dashboard when that launch does not happen.
void mainQuitToLauncher() {
  const launchReturn_s* const launch = appGetLaunchReturn();
  if (launch->data != nullptr) {
    platform::LoaderSetLaunchData(launch->data, launch->size);
    platform::LaunchNewImage(reinterpret_cast<const char*>(launch->data.get() + 12), 0);
  }
  platform::LaunchNewImage("", 0);
}
DETIP_NATIVE(sub_821C3D08, mainQuitToLauncher);

}  // namespace detip::native::app
