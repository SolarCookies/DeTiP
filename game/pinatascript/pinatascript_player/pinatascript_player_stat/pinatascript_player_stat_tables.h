#pragma once

// pinatascript_player_stat_tables, native: the script stats' constant tables (the original's constant data at
// 0x82BA6FF0, 0x820DA940, 0x82BB9558, 0x820E3C00 and 0x820E3CC8), dumped from the IDB. Native only.

#include <cstdint>

namespace detip::native::pinatascript {

// The script stats (pinatascriptPlayerStat_e) and the auto stats (pinatascriptAutoPlayerStat_e).
inline constexpr uint32_t kPinataScriptStatCount = 9389;
inline constexpr uint32_t kPinataScriptAutoStatCount = 50;

// A stat's kind (1, 2 or 3: the bit array it lives in) and its width in bits.
uint32_t pinatascriptPlayerStatTableKind(uint32_t stat);
uint32_t pinatascriptPlayerStatTableWidth(uint32_t stat);

// A byte per stat, nonzero when a change of it is sent to the other boxes.
const uint8_t* pinatascriptPlayerStatTableSendsNet();

// The class of an auto stat that is kept for the tags of every class.
inline constexpr int32_t kPinataScriptAutoClassNone = 46;

// An auto stat's base stat (the stat of its class's first tag) and its tag class (kPinataScriptAutoClassNone for none).
uint32_t pinatascriptPlayerStatTableAutoBase(uint32_t autoStat);
int32_t pinatascriptPlayerStatTableAutoClass(uint32_t autoStat);

}  // namespace detip::native::pinatascript
