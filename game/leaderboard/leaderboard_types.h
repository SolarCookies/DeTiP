#pragma once

// leaderboard, native: a leaderboard read and a leaderboard write (stage 1 game/leaderboard), and the online service's
// records they hand over and get back (the console's XUSER_STATS_SPEC, XUSER_STATS_READ_RESULTS and its views, rows
// and columns, XUSER_DATA, XUSER_PROPERTY and XSESSION_VIEW_PROPERTIES). The service fills the results in the native
// layout. support_pinata_label_pending.h has stand-ins of these structs under the same names, to be replaced by these.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/fs/fs_pending.h"

namespace detip::native::leaderboard {

// XUSER_DATA: a stat value, its type (1 a 32 bit value, 2 a 64 bit value) and the value.
struct leaderboardStat_s {
  uint8_t type;
  uint8_t unknown_01[7];
  union {
    int32_t nData;
    int64_t i64Data;
  };
};

inline constexpr uint8_t kDataInt32 = 1;
inline constexpr uint8_t kDataInt64 = 2;

// XUSER_STATS_COLUMN: a column of a row, its stat id and value.
struct leaderboardColumn_s {
  uint16_t columnId;
  uint8_t unknown_02[6];
  leaderboardStat_s value;
};

// XUSER_STATS_ROW: a row of a view's results: the XUID, the rank, the rating (stage 1 reads it as a second XUID in
// leaderboardReadGetStatXUID_ByRow), the gamertag and the columns.
struct leaderboardRow_s {
  uint64_t xuid;               // +0x00
  uint32_t rank;               // +0x08
  uint8_t unknown_0C[4];       // +0x0C
  uint64_t rating;             // +0x10
  char gamertag[16];           // +0x18
  uint32_t columnCount;        // +0x28
  Ptr<leaderboardColumn_s> columns;  // +0x2C
};

// XUSER_STATS_VIEW: the results of one view: its id, the board's total rows, the rows read and the rows.
struct leaderboardResults_s {
  uint32_t viewId;             // +0x00
  uint32_t totalRows;          // +0x04
  uint32_t rowCount;           // +0x08
  Ptr<leaderboardRow_s> rows;  // +0x0C
};

// XUSER_STATS_READ_RESULTS: a result block, its views.
struct leaderboardReadResults_s {
  uint32_t viewCount;
  Ptr<leaderboardResults_s> views;
};

// XUSER_STATS_SPEC: a view asked for, its id and up to 64 column ids.
inline constexpr uint32_t kViewSpecColumns = 64;
struct leaderboardView_s {
  uint32_t viewId;
  uint32_t columnCount;
  uint16_t columnIds[kViewSpecColumns];
};

// leaderboardRead_s (920 bytes on the guest): the title id, its state (1 reading, 3 failed), its kind (0 stats by
// XUIDs, 1 to 3 enumerated by XUID, rank or rating), the overlapped request, the result blocks (one a batch of up to
// 14 views) and the batch being read, the views asked for and the most it holds, the rows an enumeration asks for,
// the view specs, the result blocks and their buffer sizes, the enumerators, the result of a failed step, the XUIDs
// and the pivots of the enumerations.
inline constexpr uint32_t kReadXuids = 101;
inline constexpr int32_t kReadRunning = 1;
inline constexpr int32_t kReadDone = 2;
inline constexpr int32_t kReadFailed = 3;

struct leaderboardRead_s {
  uint32_t titleId;                                // +0x000
  int32_t state;                                   // +0x004
  uint32_t kind;                                   // +0x008
  platform::AsyncResult_s overlapped;              // +0x00C
  uint32_t resultCount;                            // +0x028 the batches
  uint32_t stepIndex;                              // +0x02C the batch being read
  uint32_t viewCount;                              // +0x030
  uint32_t viewCapacity;                           // +0x034
  uint32_t rows;                                   // +0x038 the rows an enumeration asks for
  Ptr<leaderboardView_s> views;                    // +0x03C
  Ptr<Ptr<leaderboardReadResults_s>> results;      // +0x040 a block a batch
  Ptr<uint32_t> bufferSizes;                       // +0x044 a size a batch
  Ptr<platform::Handle> handles;                   // +0x048 an enumerator a batch
  uint32_t stepResult;                             // +0x04C
  uint32_t xuidCount;                              // +0x050
  uint32_t unknown_54;                             // +0x054
  uint64_t xuids[kReadXuids];                      // +0x058 the request
  uint64_t pivotXuid;                              // +0x380
  uint32_t pivotRank;                              // +0x388
  uint32_t unknown_38C;                            // +0x38C
  uint64_t pivotRating;                            // +0x390
};

// XUSER_PROPERTY: a property a write sets, its id (0 for a free one) and value.
struct leaderboardProperty_s {
  uint32_t propertyId;
  uint8_t unknown_04[4];
  leaderboardStat_s value;
};

// XSESSION_VIEW_PROPERTIES: the properties of one view a write sets.
struct leaderboardWriteView_s {
  uint32_t viewId;
  uint32_t propertyCount;
  Ptr<leaderboardProperty_s> properties;
};

// leaderboardWrite_s (64 bytes on the guest): its state (0 idle, 1 writing, 2 flushing, 3 failed), the overlapped
// request, the session it writes to (its first word the session's handle), the player's XUID, the views and the last
// result.
inline constexpr int32_t kWriteFailed = 3;

struct leaderboardWrite_s {
  uint32_t unknown_00;                     // +0x00
  int32_t state;                           // +0x04
  platform::AsyncResult_s overlapped;      // +0x08
  Ptr<const platform::Handle> session;     // +0x24
  uint64_t xuid;                           // +0x28
  uint32_t viewCount;                      // +0x30
  Ptr<leaderboardWriteView_s> views;       // +0x34
  uint32_t result;                         // +0x38
  uint32_t unknown_3C;                     // +0x3C
};

static_assert(sizeof(leaderboardStat_s) == 16 && sizeof(leaderboardView_s) == 136);
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(leaderboardColumn_s) == 24 && sizeof(leaderboardRow_s) == 48 && sizeof(leaderboardResults_s) == 16);
static_assert(sizeof(leaderboardRead_s) == 920 && offsetof(leaderboardRead_s, resultCount) == 40 && offsetof(leaderboardRead_s, xuids) == 88 && offsetof(leaderboardRead_s, pivotXuid) == 896 && offsetof(leaderboardRead_s, pivotRating) == 912);
static_assert(sizeof(leaderboardProperty_s) == 24 && sizeof(leaderboardWriteView_s) == 12);
static_assert(sizeof(leaderboardWrite_s) == 64 && offsetof(leaderboardWrite_s, session) == 36 && offsetof(leaderboardWrite_s, xuid) == 40 && offsetof(leaderboardWrite_s, result) == 56);
#endif

}  // namespace detip::native::leaderboard
