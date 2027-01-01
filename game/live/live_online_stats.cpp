// live_online_stats, native: the console's stats calls (live_online_pending.h): the leaderboards' reads, enumerations
// and writes, through RexLiveless's server (platform_guide.h stats), under the program's own title id with the
// title's SPA from the install. The game's leaderboard code (game/leaderboard) drives them as it drove the console's.
//
// Online is the player signed in to Live (platform_online.h GetSignInState). Offline every call answers as it did
// before (0, nothing written, no buffer size, no handle), so the game's reads fail at their start as they always did and
// the recorded runs replay the same.
//
// The results are laid out in the native records (leaderboard_types.h): the read results, then a view per spec, then
// each view's rows, then their columns, every record at its native size and alignment. The game asks only for number
// columns (leaderboardReadAddView's column 1), so a string column (the gamer name) is given its type and no value: a
// row's gamertag is in the row.

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstring>
#include <format>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "game/leaderboard/leaderboard_types.h"
#include "game/live/live_online_pending.h"
#include "platform/platform_files.h"
#include "platform/platform_guide.h"
#include "platform/platform_log.h"
#include "platform/platform_online.h"

namespace detip::native::platform::online {

namespace {

namespace stats = guide::stats;
using leaderboard::leaderboardColumn_s;
using leaderboard::leaderboardReadResults_s;
using leaderboard::leaderboardResults_s;
using leaderboard::leaderboardRow_s;
using leaderboard::leaderboardView_s;
using leaderboard::leaderboardWriteView_s;

constexpr uint32_t kErrorSuccess = 0;
constexpr uint32_t kErrorIoPending = 997;           // ERROR_IO_PENDING
constexpr uint32_t kErrorInsufficientBuffer = 122;  // ERROR_INSUFFICIENT_BUFFER

// XUSER_DATA's number types (the rest are strings and blobs, which the game never asks for).
constexpr uint8_t kDataInt32 = 1;
constexpr uint8_t kDataInt64 = 2;
constexpr uint8_t kDataDouble = 3;
constexpr uint8_t kDataFloat = 5;
constexpr uint8_t kDataDateTime = 7;

// The rows the console gives an enumeration at most.
constexpr uint32_t kMaxRows = 100;

bool Online() {
  return GetSignInState(0) == SignInState::kSignedInOnline;
}

// An async call ended with a result, which it answers too.
uint32_t Finish(AsyncResult_s* async, uint32_t result) {
  if (async != nullptr) {
    async->internalHigh = 0;
    async->extendedError = result;
    std::atomic_ref<uint32_t>(async->internalLow).store(result, std::memory_order_release);
  }
  return result;
}

// A call the console always ran asynchronously, done at once: given an async state it is ended with the result and the
// call answers ERROR_IO_PENDING, as the console's did (the game counts any other answer a failure); without one it
// answers the result.
uint32_t Completed(AsyncResult_s* async, uint32_t result) {
  if (async == nullptr) {
    return result;
  }
  Finish(async, result);
  return kErrorIoPending;
}

// Work that waits on the server: done now without async, else on a worker thread, the call answering ERROR_IO_PENDING
// until it has ended async with the work's result.
template <typename Work>
uint32_t RunAsync(AsyncResult_s* async, Work work) {
  if (async == nullptr) {
    return work();
  }
  async->internalHigh = 0;
  async->extendedError = 0;
  std::atomic_ref<uint32_t>(async->internalLow).store(kErrorIoPending, std::memory_order_release);
  std::thread([async, work = std::move(work)]() mutable { Finish(async, work()); }).detach();
  return kErrorIoPending;
}

std::vector<stats::Spec> SpecsOf(const void* specs, uint32_t count) {
  std::vector<stats::Spec> out;
  const auto* const views = static_cast<const leaderboardView_s*>(specs);
  for (uint32_t i = 0; views != nullptr && i < count; ++i) {
    const uint32_t columns = std::min(views[i].columnCount, leaderboard::kViewSpecColumns);
    out.push_back({views[i].viewId, std::vector<uint16_t>(views[i].columnIds, views[i].columnIds + columns)});
  }
  return out;
}

// A size rounded up to a record's alignment.
size_t Align(size_t size, size_t alignment) {
  return (size + alignment - 1) / alignment * alignment;
}

// The bytes a results buffer needs for `rows` rows of every spec's view.
uint32_t ResultsSize(const std::vector<stats::Spec>& specs, uint32_t rows) {
  size_t size = Align(sizeof(leaderboardReadResults_s), alignof(leaderboardResults_s)) + specs.size() * sizeof(leaderboardResults_s);
  for (const stats::Spec& spec : specs) {
    size = Align(size, alignof(leaderboardRow_s)) + rows * sizeof(leaderboardRow_s);
    size = Align(size, alignof(leaderboardColumn_s)) + size_t(rows) * spec.columns.size() * sizeof(leaderboardColumn_s);
  }
  return static_cast<uint32_t>(size);
}

// One column's value in the native record: a number in its own size (a real's bits for double and float).
void StoreColumn(leaderboardColumn_s& column, const stats::Column& from) {
  column.columnId = from.id;
  column.value.type = from.value.type;
  switch (from.value.type) {
    case kDataInt32: column.value.nData = static_cast<int32_t>(from.value.number); break;
    case kDataInt64:
    case kDataDateTime: column.value.i64Data = from.value.number; break;
    case kDataDouble: column.value.i64Data = std::bit_cast<int64_t>(from.value.real); break;
    case kDataFloat: column.value.nData = std::bit_cast<int32_t>(static_cast<float>(from.value.real)); break;
  }
}

// The views laid out in a results buffer (zeroed first), as far as it holds them. The rows written.
uint32_t WriteResults(void* buffer, uint32_t bufferSize, const std::vector<stats::View>& views) {
  auto* const base = static_cast<uint8_t*>(buffer);
  std::memset(base, 0, bufferSize);
  auto* const results = reinterpret_cast<leaderboardReadResults_s*>(base);
  size_t next = Align(sizeof(leaderboardReadResults_s), alignof(leaderboardResults_s));
  if (next + views.size() * sizeof(leaderboardResults_s) > bufferSize) {
    return 0;
  }
  auto* const outViews = reinterpret_cast<leaderboardResults_s*>(base + next);
  next += views.size() * sizeof(leaderboardResults_s);
  results->viewCount = static_cast<uint32_t>(views.size());
  results->views = outViews;
  uint32_t written = 0;
  for (size_t v = 0; v < views.size(); ++v) {
    const stats::View& view = views[v];
    leaderboardResults_s& out = outViews[v];
    out.viewId = view.id;
    out.totalRows = view.total;
    const size_t columns = view.rows.empty() ? 0 : view.rows[0].columns.size();
    const size_t rowsAt = Align(next, alignof(leaderboardRow_s));
    const size_t columnsAt = Align(rowsAt + view.rows.size() * sizeof(leaderboardRow_s), alignof(leaderboardColumn_s));
    const size_t end = columnsAt + view.rows.size() * columns * sizeof(leaderboardColumn_s);
    if (end > bufferSize) {
      break;
    }
    auto* const rows = reinterpret_cast<leaderboardRow_s*>(base + rowsAt);
    auto* const cells = reinterpret_cast<leaderboardColumn_s*>(base + columnsAt);
    for (size_t r = 0; r < view.rows.size(); ++r) {
      const stats::Row& from = view.rows[r];
      leaderboardRow_s& row = rows[r];
      row.xuid = from.xuid;
      row.rank = from.rank;
      row.rating = static_cast<uint64_t>(from.rating);
      from.gamertag.copy(row.gamertag, sizeof(row.gamertag) - 1);
      row.columnCount = static_cast<uint32_t>(from.columns.size());
      row.columns = from.columns.empty() ? nullptr : &cells[r * columns];
      for (size_t c = 0; c < from.columns.size() && c < columns; ++c) {
        StoreColumn(cells[r * columns + c], from.columns[c]);
      }
    }
    out.rowCount = static_cast<uint32_t>(view.rows.size());
    out.rows = view.rows.empty() ? nullptr : rows;
    written += out.rowCount;
    next = end;
  }
  return written;
}

// The title a read asks for, as the server keys it: the game asks for its own (the console's title id, which the game
// keeps), which the server knows the program by as its own title (platform_online.h kOnlineTitleId), so its boards
// are DeTiP's and never the recompilation's. Another title's id is asked for as it is.
uint32_t ServerTitle(uint32_t titleId) {
  return titleId == kTitleId ? kOnlineTitleId : titleId;
}

// What a read gave, for the log: each view's id, its rows read and its rows in all.
void LogRead(const char* what, const std::vector<stats::View>& views) {
  std::string text;
  for (const stats::View& view : views) {
    text += std::format("{}{:08X} {} of {}", text.empty() ? "" : ", ", view.id, view.rows.size(), view.total);
  }
  LogInfo("online: stats {}: {}", what, text.empty() ? std::string("no views") : text);
}

// A stats enumerator for the rows around a pivot: its one step reads them from the server.
uint32_t CreateEnumerator(uint32_t titleId, stats::Pivot by, uint64_t pivot, uint32_t rows, uint32_t specCount, const void* specs, uint32_t* bufferSize, Handle* handle) {
  if (!Online()) {
    return kErrorSuccess;
  }
  const uint32_t count = std::min(rows, kMaxRows);
  std::vector<stats::Spec> asked = SpecsOf(specs, specCount);
  const uint32_t size = ResultsSize(asked, count);
  *handle = OneStepEnumeratorCreate([title = ServerTitle(titleId), by, pivot, count, asked = std::move(asked)](void* buffer, uint32_t bufferSize, uint32_t* items) {
    const std::vector<stats::View> views = stats::Enumerate(title, by, pivot, count, asked);
    LogRead("enumerated", views);
    *items = WriteResults(buffer, bufferSize, views);
    return kErrorSuccess;
  });
  if (bufferSize != nullptr) {
    *bufferSize = size;
  }
  return kErrorSuccess;
}

}  // namespace

// XUserReadStats: with no results buffer (or one too small), the size the results need (ERROR_INSUFFICIENT_BUFFER);
// with one, the players' rows of every view read from the server.
uint32_t UserReadStats(uint32_t titleId, uint32_t xuidCount, const uint64_t* xuids, uint32_t specCount, const void* specs, uint32_t* bufferSize, void* results, AsyncResult_s* async) {
  if (!Online()) {
    return kErrorSuccess;
  }
  const std::vector<stats::Spec> asked = SpecsOf(specs, specCount);
  const uint32_t size = ResultsSize(asked, xuidCount);
  if (results == nullptr || bufferSize == nullptr || *bufferSize < size) {
    if (bufferSize != nullptr) {
      *bufferSize = size;
    }
    return Finish(async, kErrorInsufficientBuffer);
  }
  const uint32_t given = *bufferSize;
  std::vector<uint64_t> players(xuids, xuids + xuidCount);
  return RunAsync(async, [title = ServerTitle(titleId), players = std::move(players), asked, results, given] {
    const std::vector<stats::View> views = stats::ReadPlayers(title, players, asked);
    LogRead("read", views);
    WriteResults(results, given, views);
    return kErrorSuccess;
  });
}

uint32_t UserCreateStatsEnumeratorByXuid(uint32_t titleId, uint64_t xuid, uint32_t rows, uint32_t specCount, const void* specs, uint32_t* bufferSize, Handle* handle) {
  return CreateEnumerator(titleId, stats::Pivot::kXuid, xuid, rows, specCount, specs, bufferSize, handle);
}

uint32_t UserCreateStatsEnumeratorByRank(uint32_t titleId, uint32_t rank, uint32_t rows, uint32_t specCount, const void* specs, uint32_t* bufferSize, Handle* handle) {
  return CreateEnumerator(titleId, stats::Pivot::kRank, rank, rows, specCount, specs, bufferSize, handle);
}

uint32_t UserCreateStatsEnumeratorByRating(uint32_t titleId, uint64_t rating, uint32_t rows, uint32_t specCount, const void* specs, uint32_t* bufferSize, Handle* handle) {
  return CreateEnumerator(titleId, stats::Pivot::kRating, rating, rows, specCount, specs, bufferSize, handle);
}

// XSessionWriteStats: the player's views of properties sent to the server (in the background; the call is done at
// once, pending to the game as the console's was, and the game writes again five minutes later).
uint32_t SessionWriteStats([[maybe_unused]] Handle session, uint64_t xuid, uint32_t viewCount, const void* views, AsyncResult_s* async) {
  if (!Online()) {
    return kErrorSuccess;
  }
  std::vector<stats::ViewProperties> written;
  const auto* const from = static_cast<const leaderboardWriteView_s*>(views);
  for (uint32_t v = 0; from != nullptr && v < viewCount; ++v) {
    stats::ViewProperties view{from[v].viewId, {}};
    for (uint32_t p = 0; p < from[v].propertyCount; ++p) {
      const leaderboard::leaderboardProperty_s& property = from[v].properties[p];
      stats::Value value;
      value.type = property.value.type;
      switch (value.type) {
        case kDataInt32: value.number = property.value.nData; break;
        case kDataInt64:
        case kDataDateTime: value.number = property.value.i64Data; break;
        case kDataDouble: value.real = std::bit_cast<double>(property.value.i64Data); break;
        case kDataFloat: value.real = std::bit_cast<float>(property.value.nData); break;
      }
      view.properties.push_back({property.propertyId, std::move(value)});
    }
    written.push_back(std::move(view));
  }
  return Completed(async, stats::Write(xuid, written));
}

// XSessionFlushStats: the writes are already on their way, so it is done at once (pending to the game).
uint32_t SessionFlushStats([[maybe_unused]] Handle session, AsyncResult_s* async) {
  if (!Online()) {
    return kErrorSuccess;
  }
  return Completed(async, kErrorSuccess);
}

}  // namespace detip::native::platform::online
