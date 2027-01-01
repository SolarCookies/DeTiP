// leaderboard_read, native: reading the online service's leaderboards (stage 1 game/leaderboard/leaderboard_read.cpp):
// the read's start and next step, a view added to its request, its reset, the lookups into its results (a view by id,
// a row by XUID or by index, a stat of a row), the row comparison and the results freed.

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/leaderboard/leaderboard.h"
#include "game/leaderboard/leaderboard_pending.h"
#include "game/live/live_online_pending.h"

namespace detip::native::leaderboard {

namespace {

constexpr int32_t kViewsPerRead = 14;
constexpr uint32_t kStepEnumerateEnd = 4;  // kinds 1 to 3 enumerate, from 4 there is nothing to do
constexpr uint32_t kErrorIoPending = 997;
constexpr uint32_t kErrorInsufficientBuffer = 122;
constexpr uint32_t kErrorFail = 0x80004005u;  // E_FAIL
constexpr uint16_t kStatValue = 1;
constexpr float kReadsPerView = 1.0f / 14.0f;  // 0x82161898
constexpr float kDeadlineShort = 2.0f;         // 0x820E6F80
constexpr float kDeadlineLong = 300.0f;        // 0x821614D4

}  // namespace

float* leaderboardGetReadDeadlines() {
  static float deadlines[2] = {-1.0f, -1.0f};
  return deadlines;
}

// meStartNext(read): the read's next step started: a stats read of up to 14 of its views (kind 0) or an enumeration
// (kinds 1 to 3). A step that does not go pending fails the read (state 3, its result kept) and frees the results.
void meStartNext(leaderboardRead_s* read) {
  std::memset(&read->overlapped, 0, sizeof(read->overlapped));
  const uint32_t index = read->stepIndex;
  const uint32_t first = index * kViewsPerRead;
  int32_t views = static_cast<int32_t>(read->viewCount - first);
  views = std::min(views, kViewsPerRead);
  const uint32_t step = read->kind;
  uint32_t result = kErrorFail;
  if (step < 1) {
    result = platform::online::UserReadStats(read->titleId, read->xuidCount, read->xuids, static_cast<uint32_t>(views), &read->views[first], &read->bufferSizes[index], read->results[index], &read->overlapped);
  } else if (step < kStepEnumerateEnd) {
    result = platform::online::Enumerate(read->handles[index], read->results[index], read->bufferSizes[index], nullptr, &read->overlapped);
  }
  if (step < kStepEnumerateEnd && result == kErrorIoPending) {
    return;
  }
  read->stepResult = result;
  read->state = kReadFailed;
  meFreeReadResults(read);
}
DETIP_NATIVE(sub_82228518, meStartNext);

// leaderboardReadAddView(read, viewId) (name proposed): the view asked for in the read's request with column 1: a view
// already there gains another column 1 (up to 64), a new one is added while there is room. Whether it was added.
uint32_t leaderboardReadAddView(leaderboardRead_s* read, uint32_t viewId) {
  const uint32_t count = read->viewCount;
  uint32_t index = 0;
  for (; count != 0 && index < read->viewCount; ++index) {
    if (read->views[index].viewId == viewId) {
      break;
    }
  }
  if (index < count) {
    leaderboardView_s& spec = read->views[index];
    const uint32_t columns = spec.columnCount;
    if (columns >= kViewSpecColumns) {
      return 0;
    }
    spec.columnIds[columns] = kStatValue;
    ++spec.columnCount;
    return 1;
  }
  if (count >= read->viewCapacity) {
    return 0;
  }
  read->views[count].viewId = viewId;
  read->views[read->viewCount].columnCount = 1;
  read->views[read->viewCount].columnIds[0] = kStatValue;
  ++read->viewCount;
  return 1;
}
DETIP_NATIVE(sub_82228760, leaderboardReadAddView);

// leaderboardReadClear(read): a pending read cancelled, the results and blocks freed and the read cleared.
void leaderboardReadClear(leaderboardRead_s* read) {
  if (read->state == kReadRunning && read->overlapped.internalLow == kErrorIoPending) {
    platform::AsyncCancel(&read->overlapped);
  }
  meFreeReadResults(read);
  if (read->views) {
    gl::glMemFree(read->views);
    read->views = nullptr;
  }
  if (read->handles) {
    gl::glMemFree(read->handles);
    read->handles = nullptr;
  }
  read->viewCount = 0;
  read->viewCapacity = 0;
  read->resultCount = 0;
  read->stepIndex = 0;
  read->state = 0;
  read->xuidCount = 0;
  read->rows = 0;
  read->pivotXuid = 0;
  read->pivotRank = 0;
  read->pivotRating = 0;
  std::memset(read->xuids, 0, sizeof(read->xuids));
  std::memset(&read->overlapped, 0, sizeof(read->overlapped));
}
DETIP_NATIVE(sub_82228600, leaderboardReadClear);

// meGetLeaderboardResults(read, viewId): the view of that id in the read's results, null when there is none.
leaderboardResults_s* meGetLeaderboardResults(leaderboardRead_s* read, uint32_t viewId) {
  const uint32_t count = read->resultCount;
  for (uint32_t i = 0; i < count; ++i) {
    const leaderboardReadResults_s* block = read->results[i];
    const uint32_t views = block->viewCount;
    for (uint32_t j = 0; j < views; ++j) {
      if (block->views[j].viewId == viewId) {
        return &read->results[i]->views[j];
      }
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_822286E0, meGetLeaderboardResults);

// leaderboardReadGetStatRank_ByXUID(read, viewId, xuid, rank): *rank set to the rank of the XUID's row; whether it
// was found.
uint32_t leaderboardReadGetStatRank_ByXUID(leaderboardRead_s* read, uint32_t viewId, uint64_t xuid, uint32_t* rank) {
  const leaderboardResults_s* view = meGetLeaderboardResults(read, viewId);
  if (view == nullptr) {
    return 0;
  }
  const uint32_t count = view->rowCount;
  for (uint32_t i = 0; i < count; ++i) {
    if (view->rows[i].xuid == xuid) {
      *rank = view->rows[i].rank;
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82228850, leaderboardReadGetStatRank_ByXUID);

// meGetStatValue(read, viewId, unused, row): the value of the row's stat 1, null when there is no such row or stat.
leaderboardStat_s* meGetStatValue(leaderboardRead_s* read, uint32_t viewId, uint32_t unused, uint32_t row) {
  const leaderboardResults_s* view = meGetLeaderboardResults(read, viewId);
  if (view == nullptr || !(row < view->rowCount)) {
    return nullptr;
  }
  const leaderboardRow_s& entry = view->rows[row];
  const uint32_t count = entry.columnCount;
  for (uint32_t i = 0; i < count; ++i) {
    if (entry.columns[i].columnId == kStatValue) {
      return &entry.columns[i].value;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_822288E8, meGetStatValue);

// leaderboardReadGetStatRating_ByRow(read, viewId, row, rating): *rating set to the row's rank word (+0x08, the name
// is the original's); whether there is such a row.
uint32_t leaderboardReadGetStatRating_ByRow(leaderboardRead_s* read, uint32_t viewId, uint32_t row, uint32_t* rating) {
  const leaderboardResults_s* view = meGetLeaderboardResults(read, viewId);
  if (view == nullptr || !(row < view->rowCount)) {
    return 0;
  }
  *rating = view->rows[row].rank;
  return 1;
}
DETIP_NATIVE(sub_822289A0, leaderboardReadGetStatRating_ByRow);

// leaderboardReadGetStatXUID_ByRow(read, viewId, row, xuid): *xuid set to the row's +0x10, which is the rating in the
// row's layout (the name is the original's); whether there is such a row.
uint32_t leaderboardReadGetStatXUID_ByRow(leaderboardRead_s* read, uint32_t viewId, uint32_t row, uint64_t* xuid) {
  const leaderboardResults_s* view = meGetLeaderboardResults(read, viewId);
  if (view == nullptr || !(row < view->rowCount)) {
    return 0;
  }
  *xuid = view->rows[row].rating;
  return 1;
}
DETIP_NATIVE(sub_82228A18, leaderboardReadGetStatXUID_ByRow);

// meCompareRows(a, b) (name proposed): the sort order of two rows by their rank (0 sorts last): 1 when a's is greater
// or 0, -1 when b's is 0 or a's is less, 0 when they are equal.
int32_t meCompareRows(const void* a, const void* b) {
  const uint32_t first = static_cast<const leaderboardRow_s*>(a)->rank;
  if (first == 0) {
    return 1;
  }
  const uint32_t second = static_cast<const leaderboardRow_s*>(b)->rank;
  if (second == 0 || first < second) {
    return -1;
  }
  return first == second ? 0 : 1;
}
DETIP_NATIVE(sub_82228A90, meCompareRows);

// meFreeReadResults(read): every result block freed and the results array with them, then the buffer sizes.
void meFreeReadResults(leaderboardRead_s* read) {
  if (read->results) {
    for (uint32_t i = 0; i < read->resultCount; ++i) {
      if (read->results[i]) {
        gl::glMemFree(read->results[i]);
        read->results[i] = nullptr;
      }
    }
    if (read->results) {
      gl::glMemFree(read->results);
    }
    read->results = nullptr;
  }
  if (read->bufferSizes) {
    gl::glMemFree(read->bufferSizes);
    read->bufferSizes = nullptr;
  }
}
DETIP_NATIVE(sub_82228AD0, meFreeReadResults);

// meReadStart(read): the read's buffers made for each batch of up to 14 views: a stats read (kind 0) or the
// enumerator of its kind (1 to 3, by XUID, rank or rating, the handles made first) asked only for its buffer size,
// which is then allocated cleared. A batch whose answer is not the expected one fails the read (state 3, the answer
// kept). Otherwise the read starts (state 1), its deadlines set 2 and 300 seconds on, and its first step goes.
void meReadStart(leaderboardRead_s* read) {
  uint32_t bufferSize = 0;
  const float views = static_cast<float>(read->viewCount);
  const double rounded = std::ceil(static_cast<double>(views * kReadsPerView));
  const int32_t batches = static_cast<int32_t>(static_cast<float>(rounded));
  const uint32_t step = read->kind;
  uint32_t expected = 0;
  if (step < 1) {
    expected = kErrorInsufficientBuffer;
  } else if (step < kStepEnumerateEnd) {
    const uint32_t size = read->resultCount * static_cast<uint32_t>(sizeof(platform::Handle));
    platform::Handle* handles = static_cast<platform::Handle*>(gl::glMemAlloc(size));
    if (handles != nullptr) {
      std::memset(handles, 0, size);
    }
    read->handles = handles;
  }

  uint32_t result = kErrorFail;
  for (int32_t batch = 0; batch < batches; ++batch) {
    const uint32_t index = static_cast<uint32_t>(batch);
    const uint32_t specCount = batch < batches - 1 ? static_cast<uint32_t>(kViewsPerRead) : read->viewCount - index * kViewsPerRead;
    bufferSize = 0;
    if (step <= 3) {
      const leaderboardView_s* specs = &read->views[index * kViewsPerRead];
      const uint32_t title = read->titleId;
      const uint32_t rows = read->rows;
      platform::Handle* handle = &read->handles[index];
      switch (step) {
        case 0:
          result = platform::online::UserReadStats(title, read->xuidCount, read->xuids, specCount, specs, &bufferSize, nullptr, nullptr);
          break;
        case 1:
          result = platform::online::UserCreateStatsEnumeratorByXuid(title, read->pivotXuid, rows, specCount, specs, &bufferSize, handle);
          break;
        case 2:
          result = platform::online::UserCreateStatsEnumeratorByRank(title, read->pivotRank, rows, specCount, specs, &bufferSize, handle);
          break;
        default:
          result = platform::online::UserCreateStatsEnumeratorByRating(title, read->pivotRating, rows, specCount, specs, &bufferSize, handle);
          break;
      }
    }
    if (result != expected) {
      read->stepResult = result;
      read->state = kReadFailed;
      return;
    }
    const uint32_t size = bufferSize;
    read->bufferSizes[index] = size;
    void* buffer = gl::glMemAlloc(size);
    if (buffer != nullptr) {
      std::memset(buffer, 0, size);
    }
    read->results[index] = static_cast<leaderboardReadResults_s*>(buffer);
  }

  read->state = kReadRunning;
  const float now = app::appGetGameSeconds();
  leaderboardGetReadDeadlines()[0] = now + kDeadlineShort;
  leaderboardGetReadDeadlines()[1] = now + kDeadlineLong;
  meStartNext(read);
}
DETIP_NATIVE(sub_822282A8, meReadStart);

}  // namespace detip::native::leaderboard
