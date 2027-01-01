#pragma once

// leaderboard, native: reading and writing the online service's leaderboards (stage 1 game/leaderboard), each function
// marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/leaderboard/leaderboard_types.h"

namespace detip::native::leaderboard {

// The two deadlines a read sets from the game clock, 2 and 300 seconds on (the guest's floats at 0x82BF1C44), and when
// stats may be written again, 300 seconds after a write (0x82BF16DC). The support leaderboards read them; both start
// at -1 as the guest's data does.
float* leaderboardGetReadDeadlines();
float* leaderboardGetNextWriteTime();

// leaderboard_read.cpp
void meStartNext(leaderboardRead_s* read);
uint32_t leaderboardReadAddView(leaderboardRead_s* read, uint32_t viewId);
void leaderboardReadClear(leaderboardRead_s* read);
leaderboardResults_s* meGetLeaderboardResults(leaderboardRead_s* read, uint32_t viewId);
uint32_t leaderboardReadGetStatRank_ByXUID(leaderboardRead_s* read, uint32_t viewId, uint64_t xuid, uint32_t* rank);
leaderboardStat_s* meGetStatValue(leaderboardRead_s* read, uint32_t viewId, uint32_t unused, uint32_t row);
uint32_t leaderboardReadGetStatRating_ByRow(leaderboardRead_s* read, uint32_t viewId, uint32_t row, uint32_t* rating);
uint32_t leaderboardReadGetStatXUID_ByRow(leaderboardRead_s* read, uint32_t viewId, uint32_t row, uint64_t* xuid);
int32_t meCompareRows(const void* a, const void* b);
void meFreeReadResults(leaderboardRead_s* read);
void meReadStart(leaderboardRead_s* read);

// leaderboard_write.cpp
void leaderboardWriteSetup(leaderboardWrite_s* write, const platform::Handle* session);
void leaderboardWriteTick(leaderboardWrite_s* write);
void meSetState(leaderboardWrite_s* write, uint32_t state);
void meFreeAllPropertyMem(leaderboardWrite_s* write);
void* leaderboardWrite_meAlloc(uint32_t size);
void leaderboardWriteSetNumProperties(leaderboardWrite_s* write, uint32_t viewId, uint32_t count);
leaderboardStat_s* meFindProperty(leaderboardWrite_s* write, uint32_t viewId, uint32_t propertyId);

}  // namespace detip::native::leaderboard
