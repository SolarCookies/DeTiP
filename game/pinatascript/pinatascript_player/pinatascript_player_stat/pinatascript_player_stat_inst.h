#pragma once

// pinatascript_player_stat_inst, native: a player's script stats: bit fields in three bit arrays (by the stat's kind),
// each stat with its first bit and its width (stage 1
// game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_inst.cpp).

#include <cstdint>

#include "game/pinatascript/pinatascript_player/pinatascript_player_stat/pinatascript_player_stat_tables.h"
#include "game/pinatascript/pinatascript_types.h"

namespace detip::native::player {
struct playerInst_s;
}  // namespace detip::native::player

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::pinatascript {

// The stats' layout, worked out by the first pinatascriptPlayerStatInstInit (the guest's 0x83DBECA0): whether it is
// done, the bits and bytes of the first array, the bits of the second and of the third, and each stat's first bit in
// its array (the second word of its 8 byte entry at 0x82BA6FF0).
struct pinatascriptPlayerStatLayout_s {
  int32_t done;              // +0x00
  uint32_t firstBits;        // +0x04
  uint32_t firstBytes;       // +0x08
  uint32_t secondBits;       // +0x0C
  uint32_t thirdBits;        // +0x10
  uint32_t firstBit[kPinataScriptStatCount];
};

// The layout (native only).
pinatascriptPlayerStatLayout_s* pinatascriptPlayerStatGetLayout();

// The accessors other modules declared for the stats' constant data and layout (native only): the bytes of a player's
// first stat array (desc), the bytes per stat that say a change is sent (player) and a stat's width (player).
uint32_t pinatascriptPlayerStatGetArrayBytes();
const uint8_t* pinatascriptPlayerStatGetSendsNet();
uint32_t pinatascriptPlayerStatGetWidth(uint32_t stat);

uint32_t pinatascriptPlayerStatInstIncrementStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat, player::playerInst_s* player);
uint32_t pinatascriptPlayerStatInstGetStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat);
uint32_t pinatascriptPlayerStatInstGetAutoStat(uint32_t stat, int32_t tag);
int32_t pinatascriptPlayerStatInst_Serialise(serialise::serialiseStream_s* stream, pinatascriptPlayerStatInst_s* stats);
pinatascriptPlayerStatInst_s* pinatascriptPlayerStatInstInit();
void pinatascriptPlayerStatInstClear(pinatascriptPlayerStatInst_s* stats, uint32_t clearTools);
uint32_t pinatascriptPlayerStatInstSetStat(pinatascriptPlayerStatInst_s* stats, uint32_t stat, uint32_t value, uint32_t send, player::playerInst_s* player);
int32_t meProcessToolUpgrades(pinatascriptPlayerStatInst_s* stats, uint32_t stat, uint32_t* value, uint32_t send, player::playerInst_s* player, uint32_t* cursorLevel);

}  // namespace detip::native::pinatascript
