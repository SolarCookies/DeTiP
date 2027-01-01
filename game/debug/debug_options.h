#pragma once

// debug options, native only: the test options of the command line (app/app_options.h) that change what the game does, in
// one table, so the command line, a route's option step (platform_input_script.h) and a replay (game/replay) set them
// the same way. A recording keeps each one it was given, and each one a route set at the frame it set it, so its replay
// needs no option of its own (docs/native_replay.md). Options that only log or watch (--census, --budget-dump,
// --screenshots) and the run's own (the window, the renderer, the settings) are not here.

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace detip::native::debug {

// A test option as given: its name with the dashes ("--compete") and its value.
using debugOption_s = std::pair<std::string, std::string>;

// What --help says of one: its name, the form of its value and what it does.
struct debugOptionHelp_s {
  std::string_view name;
  std::string_view value;
  std::string_view help;
};

// Whether the option of this name changes what the game does (so a recording keeps it).
bool debugOptionChangesGame(std::string_view name);

// The option set from its value, as on the command line. False for a name not in the table or a value that does not
// read, with a warning saying what was asked; then the option is left as it was.
bool debugOptionApply(std::string_view name, std::string_view value);

// Whether a recording sets the option again as its frames start, after the game clock turned virtual: an option whose
// seconds count from when it was set rather than from the virtual clock's start (--spawn-pinata).
bool debugOptionRestartsWithClock(std::string_view name);

// What --help says of every option of the table, in its order.
std::vector<debugOptionHelp_s> debugOptionsHelp();

// The options the command line gave, in the table's order: the last one of a name, without those given an empty value.
std::vector<debugOption_s> debugOptionsInOrder(const std::vector<debugOption_s>& given);

}  // namespace detip::native::debug
