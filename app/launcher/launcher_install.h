#pragma once

// Installing the game's files from the launcher: a run of the installer, which converts the player's own copy of the game
// (launcher_installer.h, docs/native_install.md), followed by the lines it says (install/progress.h), and the page that shows it.

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

#include "app/launcher/launcher_installer.h"
#include "app/launcher/launcher_sources.h"

namespace detip::native::app::launcher {

class LauncherWindow;

class GameInstall {
 public:
  enum class State {
    kIdle,
    kRunning,
    kDone,
    kDoneWithProblems,  // installed, but some of it could not be converted (content/install.log)
    kFailed,            // message says why
  };

  // Whether the game's files are in the content root.
  static bool IsInstalled();
  // Where they go.
  static std::filesystem::path Folder();

  // Starts a run from a disc image or the folder of an extracted one.
  void Start(const std::filesystem::path& source);
  void Stop();
  // Once a frame: takes what the run has written.
  void Update();
  // Back to kIdle after a run has ended.
  void Dismiss();

  State state() const { return state_; }
  int percent() const { return percent_; }
  const std::string& doing() const { return doing_; }
  const std::string& message() const { return message_; }
  std::chrono::seconds elapsed() const;

 private:
  void Fail(std::string message);
  void TakeLine(const std::string& line);

  InstallerRun run_;
  State state_ = State::kIdle;
  int percent_ = 0;
  std::string doing_;
  std::string message_;
  std::string error_;   // the last thing the installer said went wrong
  int finished_ = -1;   // its exit code, once it has said it
  std::chrono::steady_clock::time_point started_;
};

// The page: what is needed, the choice of a source, and the run's progress.
class InstallPage {
 public:
  // Draws it for a frame; true when the player leaves it.
  bool Draw(const LauncherWindow& window, GameInstall& install);

 private:
  void DrawFound();
  void DrawSource(const LauncherWindow& window, GameInstall& install);
  void DrawRun(GameInstall& install);

  char source_[1024] = {};  // the path as typed or chosen, in UTF-8
  std::vector<FoundSource> found_;
  std::chrono::steady_clock::time_point looked_;  // when FindSources was last asked
};

}  // namespace detip::native::app::launcher
