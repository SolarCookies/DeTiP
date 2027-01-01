// astar_nodestates, native only: the clear of a graph's search states by what was written to them (astar_nodestates.h).

#include "game/astar/astar_nodestates.h"

#include <cstring>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace detip::native::astar {

namespace {

std::recursive_mutex& Lock() {
  static std::recursive_mutex lock;
  return lock;
}

std::unordered_map<const aStarNodeInst_s*, std::unique_ptr<aStarNodeStateLog>>& Logs() {
  static std::unordered_map<const aStarNodeInst_s*, std::unique_ptr<aStarNodeStateLog>> logs;
  return logs;
}

// The record last asked for, as nearly every search is of the one garden graph (read and written under the lock).
struct LastLog {
  const aStarNodeInst_s* first = nullptr;
  aStarNodeStateLog* log = nullptr;
};

LastLog& Last() {
  static LastLog last;
  return last;
}

void ClearState(aStarNodeInst_s* state) {
  std::memset(static_cast<void*>(state), 0, sizeof(aStarNodeInst_s));
}

}  // namespace

aStarNodeStatesLock::aStarNodeStatesLock() {
  Lock().lock();
}

aStarNodeStatesLock::~aStarNodeStatesLock() {
  Lock().unlock();
}

void aStarNodeStateLog::Clear(int32_t count) {
  const size_t cleared = count > 0 ? static_cast<size_t>(count) : 0;
  if (all_) {
    std::memset(static_cast<void*>(first_), 0, cleared * sizeof(aStarNodeInst_s));
    if (cleared < listed_.size()) {
      return;  // the states past `count` are still unknown, so the next clear is a whole one too
    }
    all_ = false;
    for (const int32_t index : written_) {
      listed_[static_cast<size_t>(index)] = 0;
    }
    written_.clear();
    return;
  }
  size_t kept = 0;
  for (const int32_t index : written_) {
    if (static_cast<size_t>(index) < cleared) {
      ClearState(first_ + index);
      listed_[static_cast<size_t>(index)] = 0;
    } else {
      written_[kept++] = index;
    }
  }
  written_.resize(kept);
}

aStarNodeStateLog* aStarNodeStatesLog(aStarNodeInst_s* first, int32_t count) {
  LastLog& last = Last();
  if (last.first != first) {
    std::unique_ptr<aStarNodeStateLog>& made = Logs()[first];
    if (made == nullptr) {
      made = std::make_unique<aStarNodeStateLog>();
      made->first_ = first;
    }
    last = {first, made.get()};
  }
  aStarNodeStateLog* const log = last.log;
  const size_t states = count > 0 ? static_cast<size_t>(count) : 0;
  if (states > log->listed_.size()) {
    // States the record never covered: their history is unknown, so the next clear is a whole one.
    log->listed_.resize(states, 0);
    log->all_ = true;
  }
  return log;
}

void aStarNodeStatesForget(const aStarNodeInst_s* first) {
  const aStarNodeStatesLock lock;
  Logs().erase(first);
  if (Last().first == first) {
    Last() = {};
  }
}

}  // namespace detip::native::astar
