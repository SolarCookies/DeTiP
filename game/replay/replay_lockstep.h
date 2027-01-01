#pragma once

// replay lockstep, native only: game threads whose work changes the game's state, run in step with the game's thread in
// a recorded or replayed run (docs/native_replay.md, Determinism). Left to themselves they finish whenever the PC lets
// them, so the frame their work lands on differs from run to run. In step, a worker runs only when the game's thread
// gives it a turn and waits for it to end, so its work lands at the same point of the same frame on every run:
//
// | Worker  | Thread                | Its turn                                                                    |
// |---------|-----------------------|-----------------------------------------------------------------------------|
// | kFile   | the file thread (4)   | every fsTick: the queued opens and decompresses (the asset sections' loads) |
// | kImap   | the imap thread (5)   | at each frame's start: its post, then one refresh of the influence maps     |
// | kVision | the vision thread (3) | at each frame's start, after the imap's: its post (the photo requests)      |
//
// Before the recording's first frame (the boot) the workers run free, as in any run.

#include <cstddef>
#include <cstdint>

namespace detip::native::replay {

enum class LockstepWorker : uint8_t { kFile, kImap, kVision, kCount };

// Whether the workers run in step (from the recording's or the replay's first frame on).
bool replayLockstepOn();

// The game's thread: the workers put in step. Each is woken by `wake` (its event set) so that it leaves its free wait,
// and is given a first turn, after which it only runs in turns.
using replayLockstepWake = void (*)();
void replayLockstepStart(const replayLockstepWake wakes[static_cast<size_t>(LockstepWorker::kCount)]);

// The game's thread: one turn for the worker, waited for.
void replayLockstepRun(LockstepWorker worker);

// The worker's thread: waits for the next turn, and ends the one it took. Ending without a turn taken does nothing.
void replayLockstepWaitTurn(LockstepWorker worker);
void replayLockstepEndTurn(LockstepWorker worker);

}  // namespace detip::native::replay
