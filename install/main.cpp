// detip_install: the install step's command line (docs/native_install.md, The installer).

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "install/converters/converter.h"
#include "install/install.h"
#include "install/progress.h"
#include "install/work_queue.h"

namespace {

constexpr unsigned kDefaultMaxJobs = 6;

constexpr char kUsage[] =
    "detip_install --source <disc image or game folder> --out <install folder> [options]\n"
    "\n"
    "Converts the player's copy of Viva Pinata: Trouble in Paradise into the native formats\n"
    "(docs/native_install.md): one converter per kind of output, each converting only what is not installed yet at\n"
    "its current version, with index.csv, each converter's csv of facts and the manifest.\n"
    "\n"
    "  --source <path>          an Xbox 360 disc image (.iso, or the .001 of one cut into parts), or the folder holding default.xex and Beta\n"
    "  --out <path>             where the install goes; content/ is made inside it\n"
    "  --jobs <n>               worker threads (default: the cores, at most 6)\n"
    "  --verify                 hash every output the manifest records and redo the ones that differ\n"
    "  --check-textures         afterwards, compare every DDS with the game's own texture conversion\n"
    "  --only <list>            run only these converters, comma separated (see below)\n"
    "  --redo <list>            convert every output of these converters again, comma separated\n"
    "  --redo-asset <list>      convert these assets again (names or aids as 16 hex digits), comma separated\n"
    "  --languages <list>       the speech languages to install, comma separated (default english; english is\n"
    "                           always installed): the folder names of Beta/xwavebankloc\n"
    "  --leave-out <list>       leave these converters out, comma separated\n"
    "  --no-pictures            no PNG copies beside the textures and in the models, which only other programs show\n"
    "  --allow-unknown-build    install a build of the game this installer does not know\n"
    "  --progress               lines for a program that shows the run: \"@progress <percent> <doing>\", \"@finished <code>\"\n";

// A comma separated list as its parts.
std::vector<std::string> SplitList(std::string_view list) {
  std::vector<std::string> parts;
  while (!list.empty()) {
    const size_t comma = list.find(',');
    if (comma != 0) parts.emplace_back(list.substr(0, comma));
    list = comma == std::string_view::npos ? std::string_view() : list.substr(comma + 1);
  }
  return parts;
}

int Usage(const char* problem) {
  if (problem) std::fprintf(stderr, "detip_install: %s\n\n", problem);
  std::fputs(kUsage, problem ? stderr : stdout);
  std::fprintf(problem ? stderr : stdout, "\nConverters: %s\n", detip::install::ConverterOptions().c_str());
  return problem ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
  detip::install::Options options;
  options.jobs = std::clamp(std::thread::hardware_concurrency(), 1u, kDefaultMaxJobs);
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    const bool has_value = i + 1 < argc;
    if (arg == "--source" && has_value) options.source = argv[++i];
    else if (arg == "--out" && has_value) options.out = argv[++i];
    else if (arg == "--jobs" && has_value) options.jobs = unsigned(std::max(1, std::atoi(argv[++i])));
    else if (arg == "--verify") options.verify = true;
    else if (arg == "--check-textures") options.check_textures = true;
    else if (arg == "--allow-unknown-build") options.allow_unknown_build = true;
    else if (arg == "--progress") options.progress = true;
    else if (arg == "--only" && has_value) options.only = SplitList(argv[++i]);
    else if (arg == "--leave-out" && has_value) options.leave_out = SplitList(argv[++i]);
    else if (arg == "--no-pictures") options.pictures = false;
    else if (arg == "--redo" && has_value) options.redo = SplitList(argv[++i]);
    else if (arg == "--redo-asset" && has_value) options.redo_assets = SplitList(argv[++i]);
    else if (arg == "--languages" && has_value) options.languages = SplitList(argv[++i]);
    else if (arg == "--help" || arg == "-h") return Usage(nullptr);
    else return Usage("unknown argument");
  }
  if (options.source.empty() || options.out.empty()) return Usage("--source and --out are needed");
  detip::install::LowerProcessPriority();
  const int result = detip::install::RunInstall(options);
  if (options.progress) detip::install::Progress::PrintFinished(result);
  return result;
}
