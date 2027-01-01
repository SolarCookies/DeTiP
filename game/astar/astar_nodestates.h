#pragma once

// astar_nodestates, native only: the clear of a graph's search states by what was written to them
// (docs/native_threading.md 9.2 and 16.2).
//
// Every search over a graph shares one array of node states (aStarNodeInst_s, one per node: the scene's for every
// pinata and the imap thread, a waypoint graph's for the stages), and aStarInstReset clears the whole array before each
// new search, though a search touches only the few nodes it reaches. Natively each array keeps a record of the states
// written since its last clear, and the reset clears only those, which leaves the array exactly as the whole clear
// leaves it: a state nothing wrote is still all zero from the clear before. An array the record has never seen, or one
// every state of which was written (aStarInstInitialiseForData numbers them all), is cleared whole the first time.
//
// The record is kept beside the array, found by the array's address. That is a lookup and never orders anything of the
// game's (docs/native_threading.md 4.7); an array's record is dropped when the scene's graph is made or freed, so a new
// array at an old one's address starts unknown. The writes are all in astar_inst.cpp, the only code that writes node
// states once the array is made.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/astar/astar_types.h"

namespace detip::native::astar {

// What one state array has had written since its last clear.
class aStarNodeStateLog {
 public:
  // A state written, noted once. A link of the open list outside the array (the search's own sentinel, which lives in
  // the search) is passed over.
  void Written(const aStarNodeInst_s* state) {
    const uintptr_t offset = reinterpret_cast<uintptr_t>(state) - reinterpret_cast<uintptr_t>(first_);
    const size_t index = offset / sizeof(aStarNodeInst_s);
    if (offset % sizeof(aStarNodeInst_s) != 0 || index >= listed_.size() || listed_[index] != 0) {
      return;
    }
    listed_[index] = 1;
    written_.push_back(static_cast<int32_t>(index));
  }

  // Every state of the array taken as written.
  void AllWritten() { all_ = true; }

  // The first `count` states cleared as aStarInstReset clears them (all zero), each one written since the last clear
  // and no other.
  void Clear(int32_t count);

 private:
  friend aStarNodeStateLog* aStarNodeStatesLog(aStarNodeInst_s* first, int32_t count);

  aStarNodeInst_s* first_ = nullptr;
  bool all_ = true;
  std::vector<uint8_t> listed_;   // per state: on written_
  std::vector<int32_t> written_;  // the states written, each once
};

// The record of the state array starting at `first` with at least `count` states, made (everything taken as written)
// when the array has none. Called with the path finder's lock held (aStarNodeStatesLock).
aStarNodeStateLog* aStarNodeStatesLog(aStarNodeInst_s* first, int32_t count);

// The record of the state array at `first` dropped: the array is new or about to be freed.
void aStarNodeStatesForget(const aStarNodeInst_s* first);

// The path finder's lock (recursive): held through every search, reset and record change, so the imap thread's searches, which
// share the scene's states, never meet the game thread's in a record. In recorded runs they never overlap anyway (the
// imap thread works in turns the game thread waits for), so the lock is never contended there.
class aStarNodeStatesLock {
 public:
  aStarNodeStatesLock();
  ~aStarNodeStatesLock();
  aStarNodeStatesLock(const aStarNodeStatesLock&) = delete;
  aStarNodeStatesLock& operator=(const aStarNodeStatesLock&) = delete;
};

}  // namespace detip::native::astar
