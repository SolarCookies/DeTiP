// The installer as a program of its own (launcher_installer.h).

#include "app/launcher/launcher_installer.h"

#include "platform/platform_process.h"

namespace detip::native::app::launcher {

namespace {

#if defined(_WIN32)
constexpr const char* kProgram = "detip_install.exe";
#else
constexpr const char* kProgram = "detip_install";
#endif

std::string Utf8(const std::filesystem::path& path) {
  const std::u8string text = path.u8string();
  return {text.begin(), text.end()};
}

}  // namespace

const double InstallerRun::kGigabytes = 8.5;

struct InstallerRun::Run {
  platform::ChildProcess process;
};

InstallerRun::InstallerRun() : run_(std::make_unique<Run>()) {}
InstallerRun::~InstallerRun() = default;

bool InstallerRun::Start(const std::filesystem::path& source, const std::filesystem::path& out, std::string* why) {
  const std::string program = Utf8(platform::ExecutablePath().parent_path() / kProgram);
  if (run_->process.Start({program, "--source", Utf8(source), "--out", Utf8(out), "--progress"})) {
    return true;
  }
  *why = "The installer could not be started. It should be beside the game: " + program;
  return false;
}

std::vector<std::string> InstallerRun::TakeLines() {
  return run_->process.TakeLines();
}

bool InstallerRun::IsRunning() {
  return run_->process.IsRunning();
}

void InstallerRun::Stop() {
  run_->process.Stop();
}

}  // namespace detip::native::app::launcher
