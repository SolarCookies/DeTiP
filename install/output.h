#pragma once

// What a run of the installer says: lines for whoever watches it. The command line program lets them go to the console; a program
// that runs the installer inside itself, the launcher of a phone or a console, takes them instead (SetOutput). Any thread.

#include <functional>
#include <string>

namespace detip::install {

// Takes each whole line, its end left off. Null: the lines go to the console, errors to its error stream.
void SetOutput(std::function<void(const std::string& line)> take);

// Printf's way of writing; a line ends with \n.
[[gnu::format(printf, 1, 2)]] void Say(const char* format, ...);
// Something that went wrong. It begins with "detip_install: " when it ends the run.
[[gnu::format(printf, 1, 2)]] void Complain(const char* format, ...);

}  // namespace detip::install
