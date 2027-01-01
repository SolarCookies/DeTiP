#pragma once

// pinatascript_player_stat_mods, native only: the counts a player keeps of a mod's tags (docs/native_fabric_pinatas.md).
//
// The original keeps one stat per tag of a class for each auto stat (how many Whirlms were born, whether the Whirlm was
// seen), all in bit arrays laid out for the game's own tags. A mod's tag has no place there: its number would run into
// the stats of the next class. The stat of an auto stat for a mod's tag is therefore a made up number, kModStatMark with
// the auto stat and the tag in it, and its value is kept beside the bit array the game's stat would be in, by the tag's
// key. The number is only good for this run, as tags are: it is never saved nor sent.
//
// A mod's stat has the width and the bit array of the same stat of the tag it is modelled on, so it stops counting at
// the same value and lives and is saved where that one is: with the profile or with the garden. Only the game's thread
// uses these, as it does the bit arrays.

#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/tags/tags_save.h"

namespace detip::native::pinatascript {

inline constexpr uint32_t kModStatMark = 0x01000000;
inline constexpr uint32_t kModStatMarkMask = 0xFF000000;

// Whether a stat is a mod tag's. The game's stats are below kPinataScriptStatCount.
inline constexpr bool IsModStat(uint32_t stat) {
  return (stat & kModStatMarkMask) == kModStatMark;
}

// The stat of an auto stat for a mod's tag.
uint32_t ModStatOf(uint32_t autoStat, int32_t tag);

// A mod stat's width in bits and its kind (which bit array it is kept beside), those of the stat it is modelled on. Both
// 0 when the class has no tag of the game to take them from.
uint32_t ModStatWidth(uint32_t stat);
uint32_t ModStatKind(uint32_t stat);

// A mod stat's value beside a bit array, 0 when it was never set, and the value set, cut to the stat's width.
uint32_t ModStatGet(const ds::dsBitArray_s* array, uint32_t stat);
void ModStatSet(const ds::dsBitArray_s* array, uint32_t stat, uint32_t value);

// Every mod stat kept beside a bit array, made empty on the first call.
tags::ModStats& ModStatsOf(const ds::dsBitArray_s* array);

// The mod stats beside a bit array dropped: for one that is freed, cleared or new (its address may have been another's).
void ModStatsForget(const ds::dsBitArray_s* array);

}  // namespace detip::native::pinatascript
