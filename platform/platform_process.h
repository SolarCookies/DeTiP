#pragma once

// Processes: copies of the program run from it (a replay of a whole playthrough plays each segment in a copy of its
// own, a layout comparison replays a segment in two, a continuation after a crash starts the program again on the
// restored saves; game/replay), and programs beside it that it follows (the installer the launcher runs; app/launcher).

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace detip::native::platform {

// The running program's own file.
std::filesystem::path ExecutablePath();
// What starts the program again. The same file, but for one in an AppImage the AppImage: the program's own file is gone once the
// last of the processes started from it has ended.
std::filesystem::path RestartPath();

// The command line the program was started with, the program first, in UTF-8: for a module that reads an option of its
// own (game/modding). Only the program where the system does not say.
std::vector<std::string> CommandLine();

// Runs a program, the first argument its path, with its output going where this program's goes, and waits for it to
// end. Its exit code, or -1 when it could not be started.
int32_t RunProcess(const std::vector<std::string>& arguments);

// Starts a program the same way and leaves it running. False when it could not be started.
bool StartProcess(const std::vector<std::string>& arguments);

// A program run beside this one, its output read as it comes and no window of its own shown. One thread uses it.
class ChildProcess {
 public:
  ChildProcess() = default;
  ~ChildProcess();
  ChildProcess(const ChildProcess&) = delete;
  ChildProcess& operator=(const ChildProcess&) = delete;

  // Starts it, the first argument its path; one still running is stopped first. False (logged) when it could not be started.
  bool Start(const std::vector<std::string>& arguments);
  // The whole lines it has written since the last call, its errors among them. Never waits.
  std::vector<std::string> TakeLines();
  // Whether it still runs; what it wrote last can be there to take after it has ended. How it went is for its lines to say: a
  // program run without a console window gives SDL no exit code.
  bool IsRunning();
  // Ends it at once and forgets it.
  void Stop();

 private:
  void* process_ = nullptr;  // the SDL_Process
  std::string partial_;      // what it wrote of a line not ended yet
};

// Windows: a console window the system opened for this program alone, as when the player starts it from a folder, is let go of
// and closes. One it shares, a terminal's, stays. Nothing elsewhere. The first call of main.
void LetGoOfOwnConsole();

// The last call of main, after Shutdown: main returns what it gives. The game's own worker threads never end, and on
// Linux the static destructors that a return from main runs wait for every thread that still waits on a condition
// variable, so the program would never close. There, and on a Mac, this ends the process at once and does not return.
int EndProcess(int exitCode);

}  // namespace detip::native::platform
