// pinatascript_player_stat_inst, native: a player's script stats: bit fields in three bit arrays (by the stat's kind),
// each stat with its first bit and its width.

#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_inst.h"

#include <iterator>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/cursor/cursor.h"
#include "game/ds/ds_bitarray.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_mods.h"
#include "game/player/player.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata/support_pinata_msg_ida.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"

namespace detip::native::pinatascript {

namespace {

// The stats' kinds: the bit array each lives in.
constexpr uint32_t kKindFirst = 1;
constexpr uint32_t kKindSecond = 2;
constexpr uint32_t kKindThird = 3;

// An auto stat's class when it has none, and what its base stat is offset by then.
constexpr uint32_t kAutoClassNoneFirstTag = 1;

// The tool stats a clear keeps (the first always, the other four unless asked to clear them too).
constexpr uint32_t kStatToolA = 9118;
constexpr uint32_t kKeptTools[] = {9135, 9177, 9150, 9163};

// The stat never sent to the other boxes.
constexpr uint32_t kStatNeverSent = 9194;

// A cursor level of 5 means the tools' bundles need no reload.
constexpr uint32_t kCursorLevelNone = 5;

// The garden's scene id, whose scene's cursors reload their tools' bundles.
constexpr int32_t kSceneIdGarden = 1;

pinatascriptPlayerStatLayout_s& Layout() {
  static pinatascriptPlayerStatLayout_s layout{};
  return layout;
}

// The bit array of a stat's kind, null for any other kind.
ds::dsBitArray_s* StatArray(pinatascriptPlayerStatInst_s* stats, uint32_t kind) {
  if (kind == kKindFirst) {
    return stats->arrays[0];
  }
  if (kind == kKindSecond) {
    return stats->arrays[1];
  }
  if (kind == kKindThird) {
    return stats->arrays[2];
  }
  return nullptr;
}

uint32_t QueryStat(uint32_t stat) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer());
}

// The tool upgrade stats meProcessToolUpgrades watches. Four set the cursor's tool level (0 to 3) and the upgrade stat
// 9057 with the same value, the fifth sets level 4 and stat 9182; 9026 and 9171 keep one bit per upgrade (a value n
// sets bit n), 9026 copied into stat 9056. Each upgrade unlocks a journal entry from its stat's first entry.
struct ToolUpgrade {
  uint32_t stat;
  uint32_t maxValue;
  uint32_t journalBase;
  uint32_t level;
  uint32_t upgradeStat;
  bool levelFirst;  // the level is set before the upgrade stat, not after
};

constexpr ToolUpgrade kLevelUpgrades[] = {
    {9025, 6, 928, 0, 9057, false},
    {9027, 5, 1111, 1, 9057, false},
    {9028, 6, 1133, 2, 9057, false},
    {9029, 1, 1155, 3, 9057, false},
    {9181, 12, 2206, 4, 9182, true},
};

constexpr uint32_t kStatUpgradeBitsA = 9026;  // up to 4, copied into kStatUpgradeBitsCopy
constexpr uint32_t kStatUpgradeBitsCopy = 9056;
constexpr uint32_t kUpgradeBitsAMax = 4;
constexpr uint32_t kUpgradeBitsAJournal = 950;
constexpr uint32_t kStatUpgradeBitsB = 9171;  // up to 3
constexpr uint32_t kUpgradeBitsBMax = 3;
constexpr uint32_t kUpgradeBitsBJournal = 2149;
constexpr uint32_t kNoJournalEntry = 2260;

const ToolUpgrade* LevelUpgrade(uint32_t stat) {
  for (const ToolUpgrade& upgrade : kLevelUpgrades) {
    if (upgrade.stat == stat) {
      return &upgrade;
    }
  }
  return nullptr;
}

}  // namespace

pinatascriptPlayerStatLayout_s* pinatascriptPlayerStatGetLayout() {
  return &Layout();
}

uint32_t pinatascriptPlayerStatGetArrayBytes() {
  return Layout().firstBytes;
}

const uint8_t* pinatascriptPlayerStatGetSendsNet() {
  return pinatascriptPlayerStatTableSendsNet();
}

uint32_t pinatascriptPlayerStatGetWidth(uint32_t stat) {
  if (IsModStat(stat)) {
    return ModStatWidth(stat);
  }
  return pinatascriptPlayerStatTableWidth(stat);
}

// pinatascriptPlayerStatInstIncrementStat(stats, stat, player): the stat one more unless it is at its width's maximum;
// the stat's value afterwards.
uint32_t pinatascriptPlayerStatInstIncrementStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat, player::playerInst_s* player) {
  const uint32_t value = pinatascriptPlayerStatInstGetStat(stats, stat);
  int32_t width = static_cast<int32_t>(pinatascriptPlayerStatGetWidth(stat));
  uint32_t limit = 1;
  while (width > 0) {
    limit <<= 1;
    --width;
  }
  if (!(limit - 1 > value)) {
    return value;
  }
  pinatascriptPlayerStatInstSetStat(stats, stat, value + 1, 1u, player);
  return value + 1;
}
DETIP_NATIVE(sub_82529FA8, pinatascriptPlayerStatInstIncrementStat);

// pinatascriptPlayerStatInstGetStat(stats, stat): the stat's bits read from its bit array, the first bit the highest;
// 0 for the second array when it is not there. (An unknown kind reads the array at guest address 0 in the original;
// every stat's kind is 1 to 3.) A mod tag's stat is kept beside its bit array (pinatascript_player_stat_mods.h).
uint32_t pinatascriptPlayerStatInstGetStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat) {
  if (IsModStat(stat)) {
    const ds::dsBitArray_s* const modArray = StatArray(stats, ModStatKind(stat));
    return modArray != nullptr ? ModStatGet(modArray, stat) : 0u;
  }
  const uint32_t kind = pinatascriptPlayerStatTableKind(stat);
  const ds::dsBitArray_s* array = StatArray(stats, kind);
  if (kind == kKindSecond && array == nullptr) {
    return 0;
  }
  uint32_t width = pinatascriptPlayerStatTableWidth(stat);
  uint32_t bit = Layout().firstBit[stat] + width - 1;
  uint32_t value = 0;
  if (width == 0) {
    return value;
  }
  const uint8_t* bits = array->base;
  do {
    const uint32_t set = (bits[bit >> 3] & (1u << (bit & 7))) != 0 ? 1u : 0u;
    value = set | (value << 1);
    --bit;
  } while (--width != 0);
  return value;
}
DETIP_NATIVE(sub_8252A020, pinatascriptPlayerStatInstGetStat);

// pinatascriptPlayerStatInstGetAutoStat(stat, tag): the stat of an auto stat for a tag: its base stat, moved on by the
// tag's base tag less its class's first tag (1 without a class). Natively a mod's tag, which has no place among the
// class's stats, gets a stat of its own (ModStatOf).
uint32_t pinatascriptPlayerStatInstGetAutoStat(uint32_t stat, int32_t tag) {
  const int32_t baseTag = support::supportPinataAnimalGetBaseTag(tag);
  if (baseTag >= tags::kFirstModTag) {
    return ModStatOf(stat, baseTag);
  }
  const int32_t tagClass = pinatascriptPlayerStatTableAutoClass(stat);
  const uint32_t offset = tagClass == kPinataScriptAutoClassNone ? kAutoClassNoneFirstTag : static_cast<uint32_t>(support::supportPinataTagClassFirstTag(tagClass));
  return pinatascriptPlayerStatTableAutoBase(stat) - offset + static_cast<uint32_t>(baseTag);
}
DETIP_NATIVE(sub_8252A0E0, pinatascriptPlayerStatInstGetAutoStat);

// pinatascriptPlayerStatInst_Serialise(stream, stats): the first bit array serialised ("valuesProfile"), the third
// made anew on a read; always 1. Natively the counts of the mods' tags beside the first array follow, when there are any.
int32_t pinatascriptPlayerStatInst_Serialise(serialise::serialiseStream_s* stream, pinatascriptPlayerStatInst_s* stats) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(pinatascriptPlayerStatInst_s)));
  ds::dsBitArraySerialise(stream, &stats->arrays[0], "valuesProfile");
  if (stats->arrays[0]) {
    tags::RWModStats(stream, &ModStatsOf(stats->arrays[0]));
  }
  if (stream->streamType == serialise::kStreamRead || stream->streamType == serialise::kStreamReadStub) {
    stats->arrays[2] = ds::dsBitArrayAlloc(Layout().thirdBits);
    ModStatsForget(stats->arrays[2]);
  }
  return 1;
}
DETIP_NATIVE(sub_8252A148, pinatascriptPlayerStatInst_Serialise);

// pinatascriptPlayerStatInstInit(): a new set of script stats. The first time the stats' bit layout is worked out:
// each stat gets its first bit in its kind's array. The first and third arrays are made (the second is left out) and
// all stats cleared, the tools but the first too.
pinatascriptPlayerStatInst_s* pinatascriptPlayerStatInstInit() {
  pinatascriptPlayerStatLayout_s& layout = Layout();
  if (layout.done == 0) {
    uint32_t first = 0;
    uint32_t second = 0;
    uint32_t third = 0;
    for (uint32_t stat = 0; stat < kPinataScriptStatCount; ++stat) {
      const uint32_t kind = pinatascriptPlayerStatTableKind(stat);
      const uint32_t width = pinatascriptPlayerStatTableWidth(stat);
      if (kind == kKindFirst) {
        layout.firstBit[stat] = first;
        first += width;
      } else if (kind == kKindSecond) {
        layout.firstBit[stat] = second;
        second += width;
      } else if (kind == kKindThird) {
        layout.firstBit[stat] = third;
        third += width;
      }
    }
    layout.firstBits = first;
    layout.secondBits = second;
    layout.thirdBits = third;
    layout.firstBytes = (first + 7) >> 3;
    layout.done = 1;
  }
  auto* stats = static_cast<pinatascriptPlayerStatInst_s*>(gl::glMemAlloc(sizeof(pinatascriptPlayerStatInst_s)));
  stats->arrays[0] = ds::dsBitArrayAlloc(layout.firstBits);
  stats->arrays[1] = nullptr;
  stats->arrays[2] = ds::dsBitArrayAlloc(layout.thirdBits);
  pinatascriptPlayerStatInstClear(stats, 1u);
  return stats;
}
DETIP_NATIVE(sub_82529290, pinatascriptPlayerStatInstInit);

// pinatascriptPlayerStatInstClear(stats, clearTools): every stat cleared; the player's five tool stats are read first
// and the first set back afterwards, the other four too unless clearTools is set. The mod tags' stats go with the arrays
// they are kept beside.
void pinatascriptPlayerStatInstClear(pinatascriptPlayerStatInst_s* stats, uint32_t clearTools) {
  const uint32_t toolA = QueryStat(kStatToolA);
  uint32_t kept[std::size(kKeptTools)];
  for (size_t index = 0; index < std::size(kKeptTools); ++index) {
    kept[index] = QueryStat(kKeptTools[index]);
  }
  ds::dsBitArray_s* first = stats->arrays[0];
  gl::glMemClear1(first->base, 0, first->numberOfBytes);
  ModStatsForget(first);
  ds::dsBitArray_s* second = stats->arrays[1];
  if (second != nullptr) {
    gl::glMemClear1(second->base, 0, second->numberOfBytes);
    ModStatsForget(second);
  }
  ds::dsBitArray_s* third = stats->arrays[2];
  gl::glMemClear1(third->base, 0, third->numberOfBytes);
  ModStatsForget(third);
  support::supportPinataMsg_Send_CheekilySetPlayerStat(kStatToolA, toolA);
  if (clearTools != 0) {
    return;
  }
  for (size_t index = 0; index < std::size(kKeptTools); ++index) {
    support::supportPinataMsg_Send_CheekilySetPlayerStat(kKeptTools[index], kept[index]);
  }
}
DETIP_NATIVE(sub_825293B0, pinatascriptPlayerStatInstClear);

// meProcessToolUpgrades(stats, stat, value, send, player, cursorLevel): a stat change looked at for tool upgrades
// before pinatascriptPlayerStatInstSetStat stores it. cursorLevel starts at 5 (nothing to reload). For another
// player's stats only the level is set. For the stats' own player a value past the upgrade's range refuses the change
// (0); a level upgrade sets its upgrade stat and the cursor level, a bit upgrade turns the value into its bit added to
// the bits the player has; and for a local player an upgrade above 0 unlocks its journal entry. Returns 1 otherwise.
int32_t meProcessToolUpgrades(pinatascriptPlayerStatInst_s* stats, uint32_t stat, uint32_t* value, uint32_t send, player::playerInst_s* player, uint32_t* cursorLevel) {
  *cursorLevel = kCursorLevelNone;
  player::playerInst_s* const owner = player::playerInstGetCurrentPlayer();
  const ToolUpgrade* upgrade = LevelUpgrade(stat);
  if (player != owner) {
    if (upgrade != nullptr) {
      *cursorLevel = upgrade->level;
    }
    return 1;
  }

  uint32_t journal = kNoJournalEntry;
  if (upgrade != nullptr) {
    const uint32_t level = *value;
    if (level > upgrade->maxValue) {
      return 0;
    }
    if (upgrade->levelFirst) {
      *cursorLevel = upgrade->level;
    }
    journal = level + upgrade->journalBase;
    pinatascriptPlayerStatInstSetStat(stats, upgrade->upgradeStat, level, send, player);
    if (!upgrade->levelFirst) {
      *cursorLevel = upgrade->level;
    }
  } else if (stat == kStatUpgradeBitsA || stat == kStatUpgradeBitsB) {
    const bool bitsA = stat == kStatUpgradeBitsA;
    const uint32_t bit = *value;
    if (bit > (bitsA ? kUpgradeBitsAMax : kUpgradeBitsBMax)) {
      return 0;
    }
    journal = bit + (bitsA ? kUpgradeBitsAJournal : kUpgradeBitsBJournal);
    if (bit != 0) {
      *value = 1u << bit;
      const uint32_t had = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, owner);
      *value |= had;
    }
    if (bitsA) {
      pinatascriptPlayerStatInstSetStat(stats, kStatUpgradeBitsCopy, *value, send, player);
    }
  }

  if (player::playerInstIsLocal(player) != 0 && *value > 0 && journal != kNoJournalEntry) {
    support::supportPinataMsg_Send_JournalEntryUnlock(static_cast<int32_t>(journal));
  }
  return 1;
}
DETIP_NATIVE(sub_825297B8, meProcessToolUpgrades);

// pinatascriptPlayerStatInstSetStat(stats, stat, value, send, player): the stat's bits set to value (at most 32 of
// them are cleared first). For the stats' own player a tool upgrade is processed first and may stop the change (0) or
// ask the garden's cursor of the player to load the tool bundles of a new level. A stat the other boxes see is sent
// when sending and these are the current player's stats. The original leaves its last call's result in r3: 0 when the
// garden has no cursor of the player, else the bundle load's, the current player's address or the send's, for which
// natively 1 stands. A mod tag's stat is kept beside its bit array and never sent, as no auto stat of the game is; none
// is a tool upgrade.
uint32_t pinatascriptPlayerStatInstSetStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat, uint32_t value, uint32_t send, player::playerInst_s* player) {
  if (IsModStat(stat)) {
    if (const ds::dsBitArray_s* const modArray = StatArray(stats, ModStatKind(stat)); modArray != nullptr) {
      ModStatSet(modArray, stat, value);
    }
    return 1;
  }
  uint32_t newValue = value;
  uint32_t cursorLevel = kCursorLevelNone;
  uint32_t level = kCursorLevelNone;
  if (player == player::playerInstGetCurrentPlayer()) {
    if (meProcessToolUpgrades(stats, stat, &newValue, send, player, &cursorLevel) == 0) {
      return 0;
    }
    level = cursorLevel;
  }
  ds::dsBitArray_s* array = StatArray(stats, pinatascriptPlayerStatTableKind(stat));
  const uint32_t first = Layout().firstBit[stat];
  const uint32_t width = pinatascriptPlayerStatTableWidth(stat);
  uint32_t mask = 0xFFFFFFFFu;
  uint32_t bit = first;
  for (uint32_t left = width; left != 0; --left) {
    if ((mask & 1u) != 0) {
      array->base[bit >> 3] = static_cast<uint8_t>(array->base[bit >> 3] & ~(1u << (bit & 7)));
    }
    mask >>= 1;
    ++bit;
  }
  uint32_t result = 1;
  uint32_t remaining = newValue;
  bit = first;
  for (uint32_t left = width; left != 0; --left) {
    if ((remaining & 1u) != 0) {
      array->base[bit >> 3] = static_cast<uint8_t>(array->base[bit >> 3] | (1u << (bit & 7)));
    }
    remaining >>= 1;
    ++bit;
  }
  if (level != kCursorLevelNone) {
    // The cursor of the player in the garden's scene (the first scene unit of id 1; the original reads guest address 0
    // as the cursors when there is none, natively no cursor).
    app::appScene_s* garden = app::appSceneGetThreadWorkspace(kSceneIdGarden);
    cursor::cursorMain_s* cursors = garden != nullptr ? reinterpret_cast<cursor::cursorMain_s*>(&garden->game->cursorTargets) : nullptr;
    cursor::cursorInst_s* cursor = cursors != nullptr ? cursor::cursorMainGetCursor(cursors, player->key) : nullptr;
    result = cursor != nullptr ? 1u : 0u;
    if (cursor != nullptr) {
      cursor::cursorInstLoadLevelBasedToolBundles(cursor, level);
    }
  }
  if (send == 0 || pinatascriptPlayerStatTableSendsNet()[stat] == 0 || stat == kStatNeverSent) {
    return result;
  }
  player::playerInst_s* const current = player::playerInstGetCurrentPlayer();
  if (current->profile->stats.get() != stats) {
    return 1;
  }
  player::playerNetSyncSendPinataScriptStat(current, stat);
  return 1;
}
DETIP_NATIVE(sub_82529560, pinatascriptPlayerStatInstSetStat);

}  // namespace detip::native::pinatascript
