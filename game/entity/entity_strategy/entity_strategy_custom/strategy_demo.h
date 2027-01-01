#pragma once

// custom strategies, native only: a program made in code for the --strategy test option (game/debug/debug_strategy.h).
// demo:Faulty is what the runner's watchdog is for: its walk runs out of time and it then goes round without waiting.
// The checks refuse such a program from a mod, so it is added without them.

namespace detip::native::entity::custom {

void AddFaultyProgram();

}  // namespace detip::native::entity::custom
