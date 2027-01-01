#pragma once

// The install step's pipeline (docs/native_install.md 4): open the source, read the game's index, read every caff's
// lookup table, plan the outputs, convert what is not done yet on the workers while one thread reads the source in
// pack order, then write the csv files and the manifest. The converters are registered in converters/ (converter.h):
// textures to DDS, models and accessories to glb, animations to glb, audio to wav and json so far.

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace detip::install {

class ImageFile;  // image_file.h

// What RunInstall returns.
inline constexpr int kExitDone = 0;
inline constexpr int kExitFailed = 1;
inline constexpr int kExitProblems = 2;  // installed, but some of it could not be converted
inline constexpr int kExitStopped = 3;   // by Options::stop; the next run goes on from there

struct Options {
  std::filesystem::path source;      // a disc image, or the game's folder
  std::shared_ptr<ImageFile> image;  // the disc image when it is no file with a path, as one chosen on a phone; `source` only names it then
  std::filesystem::path out;         // the install folder; content/ goes inside it
  std::filesystem::path data;        // the folder of the program's own data files; data beside the program when empty
  unsigned jobs = 6;                 // worker threads
  uint64_t queue_bytes = 256ull << 20;  // how much the workers and what waits for them may hold
  bool verify = false;               // hash every recorded output and redo the ones that differ
  bool check_textures = false;       // compare every DDS with the game's own conversion afterwards
  bool pictures = true;              // PNG copies beside the textures and in the models, which only other programs show
  bool allow_unknown_build = false;  // install a build of the game this installer doesn't know
  // The converters to run, by their option names ("textures", "models"); all of them when empty. Outputs of the others
  // that are already installed are kept.
  std::vector<std::string> only;
  // Converters left out of the run, their outputs neither made nor missed.
  std::vector<std::string> leave_out;
  // Marked dirty by hand: every output of these converters (option names), and every output of these assets (names,
  // or aids as 16 hex digits; an asset's inner assets "<name>#<index>" with it), converted again even when in place.
  std::vector<std::string> redo;
  std::vector<std::string> redo_assets;
  // The speech languages to install (the folders of Beta/xwavebankloc); English is always one of them.
  std::vector<std::string> languages = {"english"};
  bool progress = false;  // lines saying how far the run is, for the program that started it (progress.h)
  const std::atomic<bool>* stop = nullptr;  // set by another thread to end the run early

  bool Stopped() const { return stop != nullptr && stop->load(std::memory_order_relaxed); }
};

// Runs the install; the process exit code.
int RunInstall(const Options& options);

}  // namespace detip::install
