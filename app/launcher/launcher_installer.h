#pragma once

// One run of the installer (docs/native_install.md) as the launcher sees it, whichever way this system has: on a PC it is
// detip_install, the program beside this one (launcher_installer_process.cpp), on a phone, a tablet and a console, which let a
// program start no other, a thread of this one (launcher_installer_thread.cpp). Either says the same lines (install/progress.h),
// and a run that was stopped is taken up where it was by the next. One thread uses it.

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace detip::native::app::launcher {

class InstallerRun {
 public:
  // What the installed files take on this system, in gigabytes (docs/native_install.md).
  static const double kGigabytes;

  InstallerRun();
  ~InstallerRun();  // stops it

  // Starts it from a disc image or the folder of an extracted one, into the folder `content` is made in. False, with `why`, when
  // it could not be started.
  bool Start(const std::filesystem::path& source, const std::filesystem::path& out, std::string* why);
  // The lines it has said since the last call. Never waits.
  std::vector<std::string> TakeLines();
  // What it said last can be there to take after it has ended.
  bool IsRunning();
  // Ends it and forgets it. A thread is waited for until it has put away what it is working on.
  void Stop();

 private:
  struct Run;
  std::unique_ptr<Run> run_;
};

}  // namespace detip::native::app::launcher
